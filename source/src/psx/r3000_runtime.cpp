#include <functional>
#include <chrono>
#include <unordered_map>
#include <map>
#include <cstring>
#include "sf/psx/r3000_runtime.hpp"

#include "sf/core/error.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <bit>
#include <limits>

namespace sf::psx {

void (*g_read_watch)(std::uint32_t, std::uint32_t, std::uint32_t) = nullptr;
void (*g_write_watch)(std::uint32_t, int) = nullptr; std::uint32_t g_write_watch_val = 0;
std::uint32_t g_read_watch_lo = 0, g_read_watch_hi = 0;

std::uint32_t* g_cov = nullptr; int g_cov_fase = 0;

std::uint32_t g_traza_fa = 0, g_traza_ret = 0, g_traza_sp = 0; bool g_traza_armada = false, g_traza_on = false; int g_traza_saltar = 0, g_traza_veces = 1; std::FILE* g_traza_f = nullptr;
namespace {

constexpr std::uint32_t physical_address_mask = 0x1fffffffU;
constexpr std::uint32_t ram_mirror_end = 0x00800000U;
constexpr std::uint32_t scratchpad_address = 0x1f800000U;
constexpr std::uint32_t mmio_address = 0x1f801000U;

std::uint32_t signExtend16(std::uint32_t value) noexcept {
    const auto signed_value = static_cast<std::int16_t>(value & 0xffffU);
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(signed_value));
}

std::int32_t asSigned(std::uint32_t value) noexcept {
    return std::bit_cast<std::int32_t>(value);
}

std::uint32_t arithmeticShiftRight(std::uint32_t value, std::uint32_t amount) noexcept {
    amount &= 31U;
    if (amount == 0U) {
        return value;
    }
    const auto fill = (value & 0x80000000U) != 0U
        ? std::numeric_limits<std::uint32_t>::max() << (32U - amount)
        : 0U;
    return (value >> amount) | fill;
}

bool addOverflows(std::uint32_t left, std::uint32_t right, std::uint32_t& result) noexcept {
    const auto wide = static_cast<std::int64_t>(asSigned(left)) +
        static_cast<std::int64_t>(asSigned(right));
    if (wide < std::numeric_limits<std::int32_t>::min() ||
        wide > std::numeric_limits<std::int32_t>::max()) {
        return true;
    }
    result = static_cast<std::uint32_t>(static_cast<std::int32_t>(wide));
    return false;
}

bool subtractOverflows(
    std::uint32_t left,
    std::uint32_t right,
    std::uint32_t& result) noexcept {
    const auto wide = static_cast<std::int64_t>(asSigned(left)) -
        static_cast<std::int64_t>(asSigned(right));
    if (wide < std::numeric_limits<std::int32_t>::min() ||
        wide > std::numeric_limits<std::int32_t>::max()) {
        return true;
    }
    result = static_cast<std::uint32_t>(static_cast<std::int32_t>(wide));
    return false;
}

}

std::string_view toString(R3000StopReason reason) noexcept {
    switch (reason) {
    case R3000StopReason::running: return "running";
    case R3000StopReason::returned: return "returned";
    case R3000StopReason::instruction_budget: return "instruction budget";
    case R3000StopReason::unsupported_instruction: return "unsupported instruction";
    case R3000StopReason::memory_fault: return "memory fault";
    case R3000StopReason::alignment_fault: return "alignment fault";
    case R3000StopReason::arithmetic_overflow: return "arithmetic overflow";
    case R3000StopReason::syscall: return "syscall";
    case R3000StopReason::breakpoint: return "breakpoint";
    }
    return "unknown";
}

R3000Runtime::R3000Runtime() : ram_(ram_size + extra_ram_size + arms_ram_size) {}

void R3000Runtime::clearMemory() noexcept {
    std::ranges::fill(ram_, std::byte{0});
    std::ranges::fill(scratchpad_, std::byte{0});
    std::ranges::fill(mmio_, std::byte{0});
}

void R3000Runtime::loadExecutable(const Executable& executable) {
    clearMemory();
    const auto& header = executable.header();
    if (!loadBytes(header.text_address, executable.text())) {
        throw core::Error{
            core::ErrorCode::invalid_format,
            "PS-X EXE text does not fit emulated RAM"};
    }
    const auto stack_pointer = header.stack_address == 0U
        ? 0U
        : header.stack_address + header.stack_size;
    reset(header.initial_pc, header.initial_gp, stack_pointer);
}

bool R3000Runtime::loadBytes(
    std::uint32_t address,
    std::span<const std::byte> bytes) noexcept {
    auto candidate = address;
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        if (memoryByte(candidate) == nullptr ||
            (candidate == std::numeric_limits<std::uint32_t>::max() && index + 1U < bytes.size())) {
            return false;
        }
        ++candidate;
    }
    for (const auto byte : bytes) {
        *memoryByte(address) = byte;
        ++address;
    }
    return true;
}

bool R3000Runtime::copyBytes(
    std::uint32_t address,
    std::span<std::byte> destination) const noexcept {
    auto candidate = address;
    for (std::size_t index = 0; index < destination.size(); ++index) {
        if (memoryByte(candidate) == nullptr ||
            (candidate == std::numeric_limits<std::uint32_t>::max() &&
             index + 1U < destination.size())) {
            return false;
        }
        ++candidate;
    }
    for (auto& byte : destination) {
        byte = *memoryByte(address);
        ++address;
    }
    return true;
}

bool R3000Runtime::restoreRam(std::span<const std::byte> bytes) noexcept {
    if (bytes.size() != ram_size) {
        return false;
    }
    std::ranges::copy(bytes, ram_.begin());
    return true;
}

bool R3000Runtime::restoreScratchpad(std::span<const std::byte> bytes) noexcept {
    if (bytes.size() != scratchpad_.size()) {
        return false;
    }
    std::ranges::copy(bytes, scratchpad_.begin());
    return true;
}

bool R3000Runtime::restoreMmio(std::span<const std::byte> bytes) noexcept {
    if (bytes.size() != mmio_.size()) {
        return false;
    }
    std::ranges::copy(bytes, mmio_.begin());
    return true;
}

void R3000Runtime::reset(std::uint32_t pc, std::uint32_t gp, std::uint32_t sp) noexcept {
    state_ = {};
    state_.pc = pc;
    state_.next_pc = pc + 4U;
    state_.gpr[28] = gp;
    state_.gpr[29] = sp;
    clearLoadDelay();
}

void R3000Runtime::restoreCpuState(const R3000State& state) noexcept {
    state_ = state;
    state_.gpr[0] = 0U;
}

bool R3000Runtime::beginCall(
    std::uint32_t address,
    std::span<const std::uint32_t> arguments) noexcept {
    if (arguments.size() > 4U) {
        const auto extra_count = arguments.size() - 4U;
        if (extra_count >
            (std::numeric_limits<std::uint32_t>::max() - 16U) / sizeof(std::uint32_t)) {
            return false;
        }
        const auto required_bytes =
            16U + static_cast<std::uint32_t>(extra_count * sizeof(std::uint32_t));
        const auto stack_offset = state_.gpr[29] & static_cast<std::uint32_t>(ram_size - 1U);
        if (required_bytes > ram_size || (state_.gpr[29] & 3U) != 0U ||
            stack_offset > ram_size - required_bytes) {
            return false;
        }
        for (std::size_t index = 4U; index < arguments.size(); ++index) {
            const auto offset = 16U + static_cast<std::uint32_t>((index - 4U) * 4U);
            std::uint32_t existing{};
            if (!read32(state_.gpr[29] + offset, existing)) {
                return false;
            }
        }
    }

    clearLoadDelay();
    for (std::size_t index = 0; index < 4U; ++index) {
        state_.gpr[4U + index] = index < arguments.size() ? arguments[index] : 0U;
    }
    for (std::size_t index = 4U; index < arguments.size(); ++index) {
        const auto stack_offset = 16U + static_cast<std::uint32_t>((index - 4U) * 4U);
        if (!write32(state_.gpr[29] + stack_offset, arguments[index])) {
            return false;
        }
    }
    state_.gpr[31] = return_sentinel;
    state_.pc = address;
    state_.next_pc = address + 4U;
    state_.branch_pc = 0U;
    state_.branch_delay_slot = false;
    return true;
}

void R3000Runtime::completeHostCall() noexcept {
    flushLoadDelay();
    state_.pc = state_.gpr[31];
    state_.next_pc = state_.pc + 4U;
    state_.branch_pc = 0U;
    state_.branch_delay_slot = false;
}

void R3000Runtime::settleLoadDelay() noexcept {
    flushLoadDelay();
}

void R3000Runtime::setRegister(std::uint8_t reg, std::uint32_t value) noexcept {
    if (reg < state_.gpr.size()) {
        writeRegister(reg, value);
    }
}

bool R3000Runtime::physicalAddress(
    std::uint32_t address,
    std::uint32_t& physical) noexcept {
    physical = address;
    if (address >= 0x80000000U && address < 0xc0000000U) {
        physical &= physical_address_mask;

        if (address >= 0xa0000000U &&
            physical >= scratchpad_address &&
            physical < scratchpad_address + scratchpad_size) {
            return false;
        }
    } else if (address >= 0x20000000U) {
        return false;
    }
    return true;
}

std::byte* R3000Runtime::memoryByte(std::uint32_t address) noexcept {
    std::uint32_t physical{};
    if (!physicalAddress(address, physical)) {
        return nullptr;
    }

    if (physical < ram_mirror_end) {
        return &ram_[ramIndex(physical)];
    }
    if (physical >= scratchpad_address &&
        physical < scratchpad_address + scratchpad_size) {
        return &scratchpad_[physical - scratchpad_address];
    }
    if (physical >= mmio_address && physical < mmio_address + mmio_size) {
        return &mmio_[physical - mmio_address];
    }
    return nullptr;
}

const std::byte* R3000Runtime::memoryByte(std::uint32_t address) const noexcept {
    return const_cast<R3000Runtime*>(this)->memoryByte(address);
}

bool R3000Runtime::readMmio(
    std::uint32_t address,
    R3000AccessWidth width,
    std::uint32_t& value) const noexcept {
    std::uint32_t physical{};
    return mmio_bus_ != nullptr && physicalAddress(address, physical) &&
        physical >= mmio_address && physical < mmio_address + mmio_size &&
        mmio_bus_->readMmio(physical, width, value);
}

bool R3000Runtime::writeMmio(
    std::uint32_t address,
    R3000AccessWidth width,
    std::uint32_t value) noexcept {
    std::uint32_t physical{};
    return mmio_bus_ != nullptr && physicalAddress(address, physical) &&
        physical >= mmio_address && physical < mmio_address + mmio_size &&
        mmio_bus_->writeMmio(physical, width, value);
}

bool R3000Runtime::read8(std::uint32_t address, std::uint8_t& value) const noexcept {
    std::uint32_t physical{};
    if (!physicalAddress(address, physical)) {
        physical = 0xffffffffU;
    } else if (physical < ram_mirror_end) {
        value = std::to_integer<std::uint8_t>(
            ram_[ramIndex(physical)]);
        return true;
    }

    if (physical >= scratchpad_address && physical - scratchpad_address <= scratchpad_size - 1U) {
        const std::uint32_t o = physical - scratchpad_address;
        value = std::to_integer<std::uint8_t>(scratchpad_[o]);
        return true;
    }
    std::uint32_t mmio_value{};
    if (readMmio(address, R3000AccessWidth::byte, mmio_value)) {
        value = static_cast<std::uint8_t>(mmio_value);
        return true;
    }
    const auto* source = memoryByte(address);
    if (source == nullptr) {
        return false;
    }
    value = std::to_integer<std::uint8_t>(*source);
    return true;
}

bool R3000Runtime::read16(std::uint32_t address, std::uint16_t& value) const noexcept {
    if ((address & 1U) != 0U) {
        return false;
    }
    std::uint32_t physical{};
    if (!physicalAddress(address, physical)) {
        physical = 0xffffffffU;
    } else if (physical < ram_mirror_end) {
        const auto offset =
            ramIndex(physical);
        value = static_cast<std::uint16_t>(
            std::to_integer<std::uint8_t>(ram_[offset]) |
            (static_cast<std::uint16_t>(
                 std::to_integer<std::uint8_t>(ram_[offset + 1U]))
             << 8U));
        return true;
    }

    if (physical >= scratchpad_address && physical - scratchpad_address <= scratchpad_size - 2U) {
        const std::uint32_t o = physical - scratchpad_address;
        value = static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(scratchpad_[o]) | (std::to_integer<std::uint8_t>(scratchpad_[o + 1U]) << 8U));
        return true;
    }
    std::uint32_t mmio_value{};
    if (readMmio(address, R3000AccessWidth::halfword, mmio_value)) {
        value = static_cast<std::uint16_t>(mmio_value);
        return true;
    }
    const auto* byte0 = memoryByte(address);
    const auto* byte1 = memoryByte(address + 1U);
    if (byte0 == nullptr || byte1 == nullptr) {
        return false;
    }
    value = std::to_integer<std::uint8_t>(*byte0) |
        static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(*byte1) << 8U);
    return true;
}

bool R3000Runtime::read32(std::uint32_t address, std::uint32_t& value) const noexcept {
    if ((address & 3U) != 0U) {
        return false;
    }
    std::uint32_t physical{};
    if (!physicalAddress(address, physical)) {
        physical = 0xffffffffU;
    } else if (physical < ram_mirror_end) {
        const auto offset =
            ramIndex(physical);
        value = std::to_integer<std::uint8_t>(ram_[offset]) |
            (static_cast<std::uint32_t>(
                 std::to_integer<std::uint8_t>(ram_[offset + 1U]))
             << 8U) |
            (static_cast<std::uint32_t>(
                 std::to_integer<std::uint8_t>(ram_[offset + 2U]))
             << 16U) |
            (static_cast<std::uint32_t>(
                 std::to_integer<std::uint8_t>(ram_[offset + 3U]))
             << 24U);
        return true;
    }

    if (physical >= scratchpad_address && physical - scratchpad_address <= scratchpad_size - 4U) {
        const std::uint32_t o = physical - scratchpad_address;
        value = std::to_integer<std::uint8_t>(scratchpad_[o]) | (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(scratchpad_[o + 1U])) << 8U) | (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(scratchpad_[o + 2U])) << 16U) | (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(scratchpad_[o + 3U])) << 24U);
        return true;
    }
    std::uint32_t mmio_value{};
    if (readMmio(address, R3000AccessWidth::word, mmio_value)) {
        value = mmio_value;
        return true;
    }
    const auto* byte0 = memoryByte(address);
    const auto* byte1 = memoryByte(address + 1U);
    const auto* byte2 = memoryByte(address + 2U);
    const auto* byte3 = memoryByte(address + 3U);
    if (byte0 == nullptr || byte1 == nullptr || byte2 == nullptr || byte3 == nullptr) {
        return false;
    }
    value = std::to_integer<std::uint8_t>(*byte0) |
        (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(*byte1)) << 8U) |
        (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(*byte2)) << 16U) |
        (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(*byte3)) << 24U);
    return true;
}

bool R3000Runtime::write8(std::uint32_t address, std::uint8_t value) noexcept {
    if (g_write_watch != nullptr) { std::uint32_t ph{}; g_write_watch_val = value; if (physicalAddress(address, ph) && ph < 0x200000U) g_write_watch(ph, 1); }
    std::uint32_t physical{};
    if (!physicalAddress(address, physical)) {
        physical = 0xffffffffU;
    } else if (physical < ram_mirror_end) {
        ram_[ramIndex(physical)] =
            static_cast<std::byte>(value);
        return true;
    }

    if (physical >= scratchpad_address && physical - scratchpad_address <= scratchpad_size - 1U) {
        const std::uint32_t o = physical - scratchpad_address;
        scratchpad_[o] = static_cast<std::byte>(value);
        return true;
    }
    if (writeMmio(address, R3000AccessWidth::byte, value)) {
        return true;
    }
    auto* destination = memoryByte(address);
    if (destination == nullptr) {
        return false;
    }
    *destination = static_cast<std::byte>(value);
    return true;
}

std::uint32_t sf3_watch_dyn = 0;

static const bool g_watch32 = std::getenv("SF3N_VIGILAR") != nullptr;
static void watchWrite(const R3000State& st, std::uint32_t physical, std::uint32_t value, int width) {
    if (sf3_watch_dyn && ((physical & 0x1fffffU) == (sf3_watch_dyn & 0x1fffffU) || (physical & 0x1fffffU) == ((sf3_watch_dyn + 2) & 0x1fffffU))) {
        static std::FILE* f = std::fopen("vigilar_vida.txt", "w");
        static int n = 0;
        if (f && n++ < 20000) { std::fprintf(f, "pc %08x ra %08x dir %08x val %d s0 %08x s1 %08x a0 %08x a1 %08x a2 %08x\n", st.pc, st.gpr[31], physical | 0x80000000U, int(std::int16_t(value)), st.gpr[16], st.gpr[17], st.gpr[4], st.gpr[5], st.gpr[6]); std::fflush(f); }
    }
    static std::vector<std::uint32_t> addrs = [] {
        std::vector<std::uint32_t> v;
        if (const char* e = std::getenv("SF3N_VIGILAR")) { std::string s = e; std::size_t p = 0;
            while (p <= s.size()) { auto q = s.find(',', p); if (q == std::string::npos) q = s.size(); v.push_back(std::uint32_t(std::strtoul(s.substr(p, q - p).c_str(), nullptr, 16)) & 0x1fffffU); p = q + 1; } }
        return v; }();

    static const std::pair<std::uint32_t, std::uint32_t> zona = [] {
        std::pair<std::uint32_t, std::uint32_t> z{0, 0};
        if (const char* e = std::getenv("SF3N_VIGILAR_ZONA")) { const char* g = std::strchr(e, '-'); if (g) { z.first = std::uint32_t(std::strtoul(e, nullptr, 16)) & 0x1fffffU; z.second = std::uint32_t(std::strtoul(g + 1, nullptr, 16)) & 0x1fffffU; } }
        return z; }();
    if (zona.second && (physical & 0x1fffffU) >= zona.first && (physical & 0x1fffffU) < zona.second) {
        static std::FILE* f = std::fopen("vigilar_zona.txt", "w");
        static int n = 0;
        if (f && n++ < 400000) std::fprintf(f, "%08x %08x %08x %u\n", st.pc, st.gpr[31], physical | 0x80000000U, unsigned(width));
    }
    if (addrs.empty()) return;
    for (auto a : addrs)
        if ((physical & 0x1fffffU) <= a && a < (physical & 0x1fffffU) + std::uint32_t(width)) {
            static std::FILE* f = std::fopen("vigilar.txt", "w");
            static int n = 0;
            if (f && n++ < 20000) { std::fprintf(f, "pc %08x ra %08x dir %08x val %08x (%u bytes) s0 %08x a0 %08x a1 %08x s4 %08x s7 %08x\n", st.pc, st.gpr[31], physical | 0x80000000U, unsigned(value), unsigned(width), st.gpr[16], st.gpr[4], st.gpr[5], st.gpr[20], st.gpr[23]); std::fflush(f); }
        }
}

bool R3000Runtime::write16(std::uint32_t address, std::uint16_t value) noexcept {
    if (g_write_watch != nullptr) { std::uint32_t ph{}; g_write_watch_val = value; if (physicalAddress(address, ph) && ph < 0x200000U) g_write_watch(ph, 2); }
    if ((address & 1U) != 0U) {
        return false;
    }
    std::uint32_t physical{};
    if (!physicalAddress(address, physical)) {
        physical = 0xffffffffU;
    } else if (physical < ram_mirror_end) {
        watchWrite(state_, physical, value, 2);
        const auto offset =
            ramIndex(physical);
        ram_[offset] = static_cast<std::byte>(value);
        ram_[offset + 1U] = static_cast<std::byte>(value >> 8U);
        return true;
    }

    if (physical >= scratchpad_address && physical - scratchpad_address <= scratchpad_size - 2U) {
        const std::uint32_t o = physical - scratchpad_address;
        scratchpad_[o] = static_cast<std::byte>(value); scratchpad_[o + 1U] = static_cast<std::byte>(value >> 8U);
        return true;
    }
    if (writeMmio(address, R3000AccessWidth::halfword, value)) {
        return true;
    }
    auto* byte0 = memoryByte(address);
    auto* byte1 = memoryByte(address + 1U);
    if (byte0 == nullptr || byte1 == nullptr) {
        return false;
    }
    *byte0 = static_cast<std::byte>(value);
    *byte1 = static_cast<std::byte>(value >> 8U);
    return true;
}

bool R3000Runtime::write32(std::uint32_t address, std::uint32_t value) noexcept {
    if (g_write_watch != nullptr) { std::uint32_t ph{}; g_write_watch_val = value; if (physicalAddress(address, ph) && ph < 0x200000U) g_write_watch(ph, 4); }
    if ((address & 3U) != 0U) {
        return false;
    }
    std::uint32_t physical{};
    if (!physicalAddress(address, physical)) {
        physical = 0xffffffffU;
    } else if (physical < ram_mirror_end) {
        if (g_watch32) watchWrite(state_, physical, value, 4);
        const auto offset =
            ramIndex(physical);
        ram_[offset] = static_cast<std::byte>(value);
        ram_[offset + 1U] = static_cast<std::byte>(value >> 8U);
        ram_[offset + 2U] = static_cast<std::byte>(value >> 16U);
        ram_[offset + 3U] = static_cast<std::byte>(value >> 24U);
        return true;
    }

    if (physical >= scratchpad_address && physical - scratchpad_address <= scratchpad_size - 4U) {
        const std::uint32_t o = physical - scratchpad_address;
        scratchpad_[o] = static_cast<std::byte>(value); scratchpad_[o + 1U] = static_cast<std::byte>(value >> 8U); scratchpad_[o + 2U] = static_cast<std::byte>(value >> 16U); scratchpad_[o + 3U] = static_cast<std::byte>(value >> 24U);
        return true;
    }
    if (writeMmio(address, R3000AccessWidth::word, value)) {
        return true;
    }
    auto* byte0 = memoryByte(address);
    auto* byte1 = memoryByte(address + 1U);
    auto* byte2 = memoryByte(address + 2U);
    auto* byte3 = memoryByte(address + 3U);
    if (byte0 == nullptr || byte1 == nullptr || byte2 == nullptr || byte3 == nullptr) {
        return false;
    }
    *byte0 = static_cast<std::byte>(value);
    *byte1 = static_cast<std::byte>(value >> 8U);
    *byte2 = static_cast<std::byte>(value >> 16U);
    *byte3 = static_cast<std::byte>(value >> 24U);
    return true;
}

void R3000Runtime::writeRegister(std::uint8_t reg, std::uint32_t value) noexcept {
    if (reg == 0U) {
        return;
    }
    state_.gpr[reg] = value;
    if (state_.load_delay.valid && state_.load_delay.reg == reg) {
        state_.load_delay.valid = false;
    }
}

void R3000Runtime::scheduleLoad(std::uint8_t reg, std::uint32_t value) noexcept {
    if (reg == 0U) {
        return;
    }
    if (state_.load_delay.valid && state_.load_delay.reg == reg) {
        state_.load_delay.valid = false;
    }
    state_.next_load_delay = R3000DelayedLoadState{reg, value, true};
}

void R3000Runtime::advanceLoadDelay() noexcept {
    if (!state_.next_load_delay.valid) {
        if (state_.load_delay.valid) {
            if (state_.load_delay.reg != 0U) state_.gpr[state_.load_delay.reg] = state_.load_delay.value;
            state_.load_delay = {};
        } else if (state_.load_delay.reg != 0U || state_.load_delay.value != 0U) {
            state_.load_delay = {};
        }
        state_.gpr[0] = 0U;
        return;
    }
    if (state_.load_delay.valid && state_.load_delay.reg != 0U) {
        state_.gpr[state_.load_delay.reg] = state_.load_delay.value;
    }
    state_.load_delay = state_.next_load_delay;
    state_.next_load_delay = {};
    state_.gpr[0] = 0U;
}

void R3000Runtime::flushLoadDelay() noexcept {
    advanceLoadDelay();
    advanceLoadDelay();
    clearLoadDelay();
}

void R3000Runtime::clearLoadDelay() noexcept {
    state_.load_delay = {};
    state_.next_load_delay = {};
}

void R3000Runtime::setExternalInterrupt(bool active) noexcept {
    constexpr std::uint32_t hardware_interrupt_bit = 1U << 10U;
    if (active) {
        state_.cop0_cause |= hardware_interrupt_bit;
    } else {
        state_.cop0_cause &= ~hardware_interrupt_bit;
    }
}

bool R3000Runtime::interruptPending() const noexcept {
    constexpr std::uint32_t interrupt_enable_current = 1U;
    constexpr std::uint32_t interrupt_mask = 0x0000ff00U;
    return (state_.cop0_status & interrupt_enable_current) != 0U &&
        (state_.cop0_status & state_.cop0_cause & interrupt_mask) != 0U;
}

void R3000Runtime::takeInterrupt() noexcept {
    constexpr std::uint32_t bootstrap_exception_vector = 1U << 22U;
    constexpr std::uint32_t branch_delay_bit = 1U << 31U;
    constexpr std::uint32_t exception_code_mask = 0x0000007cU;
    constexpr std::uint32_t mode_stack_mask = 0x0000003fU;

    const auto interrupted_pc = state_.pc;
    state_.cop0_epc = state_.branch_delay_slot ? state_.branch_pc : interrupted_pc;
    state_.cop0_cause &= ~(branch_delay_bit | exception_code_mask);
    if (state_.branch_delay_slot) {
        state_.cop0_cause |= branch_delay_bit;
    }
    state_.cop0_status = (state_.cop0_status & ~mode_stack_mask) |
        ((state_.cop0_status << 2U) & mode_stack_mask);
    const auto vector = (state_.cop0_status & bootstrap_exception_vector) != 0U
        ? 0xbfc00180U
        : 0x80000080U;
    flushLoadDelay();
    state_.pc = vector;
    state_.next_pc = vector + 4U;
    state_.branch_pc = 0U;
    state_.branch_delay_slot = false;
}

R3000RunResult R3000Runtime::step() noexcept {
    const auto instruction_pc = state_.pc;
    if (g_cov != nullptr && !interruptPending()) ++g_cov[std::size_t(g_cov_fase) * 0x80000U + ((instruction_pc & 0x1ffffcU) >> 2)];
    if (interruptPending()) {
        takeInterrupt();
        return {R3000StopReason::running, 0U, instruction_pc, 0U};
    }
    std::uint32_t instruction{};
    if ((instruction_pc & 3U) != 0U) {
        return {R3000StopReason::alignment_fault, 0U, instruction_pc, 0U};
    }
    if (g_traza_armada) {
        if (!g_traza_on && instruction_pc == g_traza_fa && g_traza_saltar-- <= 0) { g_traza_on = true; g_traza_ret = state_.gpr[31]; g_traza_sp = state_.gpr[29]; if (g_traza_f) std::fprintf(g_traza_f, "---- inicio %08x (vuelve a %08x) a0 %08x a1 %08x a2 %08x a3 %08x\n", g_traza_fa, g_traza_ret, state_.gpr[4], state_.gpr[5], state_.gpr[6], state_.gpr[7]); }
        if (g_traza_on && instruction_pc == g_traza_ret && state_.gpr[29] >= g_traza_sp) { g_traza_on = false; if (--g_traza_veces <= 0) g_traza_armada = false; if (g_traza_f) { std::fprintf(g_traza_f, "---- fin\n"); std::fflush(g_traza_f); } }
        if (g_traza_on && g_traza_f) {
            std::uint32_t x = 0; (void)read32(instruction_pc, x);
            const std::uint32_t op = x >> 26, fn = x & 63u;
            if (op == 0u && fn == 8u && ((x >> 21) & 31u) == 31u && state_.gpr[31] == g_traza_ret && state_.gpr[29] == g_traza_sp) {
                std::fprintf(g_traza_f, "---- fin\n"); std::fflush(g_traza_f); g_traza_on = false; if (--g_traza_veces <= 0) g_traza_armada = false;
            }
            else if (op == 3u || (op == 0u && fn == 9u)) {
                const std::uint32_t dst = op == 3u ? ((instruction_pc & 0xf0000000u) | ((x & 0x3ffffffu) << 2)) : state_.gpr[(x >> 21) & 31u];
                std::fprintf(g_traza_f, "%08x -> %08x  a0 %08x a1 %08x a2 %08x s0 %08x s1 %08x sp %08x\n", instruction_pc, dst, state_.gpr[4], state_.gpr[5], state_.gpr[6], state_.gpr[16], state_.gpr[17], state_.gpr[29]);
            }
        }
    }
    const auto fetch_physical = instruction_pc >= 0x80000000U &&
            instruction_pc < 0xc0000000U
        ? instruction_pc & physical_address_mask
        : instruction_pc;
    if (fetch_physical < ram_mirror_end) {
        const auto offset =
            ramIndex(fetch_physical);
        instruction = std::to_integer<std::uint8_t>(ram_[offset]) |
            (static_cast<std::uint32_t>(
                 std::to_integer<std::uint8_t>(ram_[offset + 1U]))
             << 8U) |
            (static_cast<std::uint32_t>(
                 std::to_integer<std::uint8_t>(ram_[offset + 2U]))
             << 16U) |
            (static_cast<std::uint32_t>(
                 std::to_integer<std::uint8_t>(ram_[offset + 3U]))
             << 24U);
    } else if (!read32(instruction_pc, instruction)) {
        return {R3000StopReason::memory_fault, 0U, instruction_pc, 0U};
    }

    const auto opcode = static_cast<std::uint8_t>(instruction >> 26U);
    const auto rs = static_cast<std::uint8_t>((instruction >> 21U) & 31U);
    const auto rt = static_cast<std::uint8_t>((instruction >> 16U) & 31U);
    const auto rd = static_cast<std::uint8_t>((instruction >> 11U) & 31U);
    const auto shift = static_cast<std::uint8_t>((instruction >> 6U) & 31U);
    const auto function = static_cast<std::uint8_t>(instruction & 63U);
    const auto immediate = instruction & 0xffffU;
    const auto left = state_.gpr[rs];
    const auto right = state_.gpr[rt];

    state_.branch_delay_slot = false;
    state_.pc = state_.next_pc;
    state_.next_pc += 4U;

    auto stop = R3000StopReason::running;
    auto memoryAddress = [&]() noexcept {
        return left + signExtend16(immediate);
    };
    auto branch = [&](bool taken) noexcept {
        state_.branch_pc = instruction_pc;
        state_.branch_delay_slot = true;
        if (taken) {
            state_.next_pc = instruction_pc + 4U + (signExtend16(immediate) << 2U);
        }
    };
    auto loadWord = [&](std::uint32_t address, std::uint32_t& value) noexcept {
        if ((address & 3U) != 0U) {
            stop = R3000StopReason::alignment_fault;
            return false;
        }
        if (!read32(address, value)) {
            stop = R3000StopReason::memory_fault;
            return false;
        }
        return true;
    };
    auto storeWord = [&](std::uint32_t address, std::uint32_t value) noexcept {
        if ((address & 3U) != 0U) {
            stop = R3000StopReason::alignment_fault;
            return false;
        }
        if (!write32(address, value)) {
            stop = R3000StopReason::memory_fault;
            return false;
        }
        return true;
    };

    switch (opcode) {
    case 0x00: {
        switch (function) {
        case 0x00: writeRegister(rd, right << shift); break;
        case 0x02: writeRegister(rd, right >> shift); break;
        case 0x03: writeRegister(rd, arithmeticShiftRight(right, shift)); break;
        case 0x04: writeRegister(rd, right << (left & 31U)); break;
        case 0x06: writeRegister(rd, right >> (left & 31U)); break;
        case 0x07: writeRegister(rd, arithmeticShiftRight(right, left)); break;
        case 0x08:
            state_.branch_pc = instruction_pc;
            state_.branch_delay_slot = true;
            state_.next_pc = left;
            break;
        case 0x09: {
            const auto target = left;
            writeRegister(rd, instruction_pc + 8U);
            state_.branch_pc = instruction_pc;
            state_.branch_delay_slot = true;
            state_.next_pc = target;
            break;
        }
        case 0x0c: stop = R3000StopReason::syscall; break;
        case 0x0d: stop = R3000StopReason::breakpoint; break;
        case 0x10: writeRegister(rd, state_.hi); break;
        case 0x11: state_.hi = left; break;
        case 0x12: writeRegister(rd, state_.lo); break;
        case 0x13: state_.lo = left; break;
        case 0x18: {
            const auto product = static_cast<std::int64_t>(asSigned(left)) *
                static_cast<std::int64_t>(asSigned(right));
            const auto bits = static_cast<std::uint64_t>(product);
            state_.lo = static_cast<std::uint32_t>(bits);
            state_.hi = static_cast<std::uint32_t>(bits >> 32U);
            break;
        }
        case 0x19: {
            const auto product = static_cast<std::uint64_t>(left) * right;
            state_.lo = static_cast<std::uint32_t>(product);
            state_.hi = static_cast<std::uint32_t>(product >> 32U);
            break;
        }
        case 0x1a: {
            const auto numerator = asSigned(left);
            const auto denominator = asSigned(right);
            if (denominator == 0) {
                state_.lo = numerator >= 0 ? 0xffffffffU : 1U;
                state_.hi = left;
            } else if (left == 0x80000000U && denominator == -1) {
                state_.lo = 0x80000000U;
                state_.hi = 0U;
            } else {
                state_.lo = static_cast<std::uint32_t>(numerator / denominator);
                state_.hi = static_cast<std::uint32_t>(numerator % denominator);
            }
            break;
        }
        case 0x1b:
            if (right == 0U) {
                state_.lo = 0xffffffffU;
                state_.hi = left;
            } else {
                state_.lo = left / right;
                state_.hi = left % right;
            }
            break;
        case 0x20: {
            std::uint32_t value{};
            if (addOverflows(left, right, value)) {
                stop = R3000StopReason::arithmetic_overflow;
            } else {
                writeRegister(rd, value);
            }
            break;
        }
        case 0x21: writeRegister(rd, left + right); break;
        case 0x22: {
            std::uint32_t value{};
            if (subtractOverflows(left, right, value)) {
                stop = R3000StopReason::arithmetic_overflow;
            } else {
                writeRegister(rd, value);
            }
            break;
        }
        case 0x23: writeRegister(rd, left - right); break;
        case 0x24: writeRegister(rd, left & right); break;
        case 0x25: writeRegister(rd, left | right); break;
        case 0x26: writeRegister(rd, left ^ right); break;
        case 0x27: writeRegister(rd, ~(left | right)); break;
        case 0x2a: writeRegister(rd, asSigned(left) < asSigned(right) ? 1U : 0U); break;
        case 0x2b: writeRegister(rd, left < right ? 1U : 0U); break;
        default: stop = R3000StopReason::unsupported_instruction; break;
        }
        break;
    }
    case 0x01: {
        const auto kind = rt;
        const auto greater_equal = (kind & 1U) != 0U;
        const auto link = (kind & 0x1eU) == 0x10U;
        if ((kind & 0x0eU) != 0U && !link) {
            stop = R3000StopReason::unsupported_instruction;
            break;
        }
        if (link) {
            writeRegister(31U, instruction_pc + 8U);
        }
        const auto is_negative = asSigned(left) < 0;
        branch(is_negative != greater_equal);
        break;
    }
    case 0x02:
        state_.branch_pc = instruction_pc;
        state_.branch_delay_slot = true;
        state_.next_pc = (state_.pc & 0xf0000000U) | ((instruction & 0x03ffffffU) << 2U);
        break;
    case 0x03:
        writeRegister(31U, instruction_pc + 8U);
        state_.branch_pc = instruction_pc;
        state_.branch_delay_slot = true;
        state_.next_pc = (state_.pc & 0xf0000000U) | ((instruction & 0x03ffffffU) << 2U);
        break;
    case 0x04: branch(left == right); break;
    case 0x05: branch(left != right); break;
    case 0x06: branch(asSigned(left) <= 0); break;
    case 0x07: branch(asSigned(left) > 0); break;
    case 0x08: {
        std::uint32_t value{};
        if (addOverflows(left, signExtend16(immediate), value)) {
            stop = R3000StopReason::arithmetic_overflow;
        } else {
            writeRegister(rt, value);
        }
        break;
    }
    case 0x09: writeRegister(rt, left + signExtend16(immediate)); break;
    case 0x0a:
        writeRegister(rt, asSigned(left) < asSigned(signExtend16(immediate)) ? 1U : 0U);
        break;
    case 0x0b: writeRegister(rt, left < signExtend16(immediate) ? 1U : 0U); break;
    case 0x0c: writeRegister(rt, left & immediate); break;
    case 0x0d: writeRegister(rt, left | immediate); break;
    case 0x0e: writeRegister(rt, left ^ immediate); break;
    case 0x0f: writeRegister(rt, immediate << 16U); break;
    case 0x10: {
        if (instruction == 0x42000010U) {
            state_.cop0_status = (state_.cop0_status & ~0x0fU) |
                ((state_.cop0_status >> 2U) & 0x0fU);
            break;
        }
        if ((instruction & 0x7ffU) != 0U) {
            stop = R3000StopReason::unsupported_instruction;
            break;
        }
        if (rs == 0U) {
            std::uint32_t value{};
            switch (rd) {
            case 8U: value = state_.cop0_bad_vaddr; break;
            case 12U: value = state_.cop0_status; break;
            case 13U: value = state_.cop0_cause; break;
            case 14U: value = state_.cop0_epc; break;
            default: stop = R3000StopReason::unsupported_instruction; break;
            }
            if (stop == R3000StopReason::running) {
                scheduleLoad(rt, value);
            }
        } else if (rs == 4U) {
            switch (rd) {
            case 12U: state_.cop0_status = right; break;
            case 13U:
                state_.cop0_cause = (state_.cop0_cause & ~0x00000300U) |
                    (right & 0x00000300U);
                break;
            case 14U: state_.cop0_epc = right; break;
            default: stop = R3000StopReason::unsupported_instruction; break;
            }
        } else {
            stop = R3000StopReason::unsupported_instruction;
        }
        break;
    }
    case 0x12:
        if (rs == 0U) {
            scheduleLoad(rt, GteRuntime::readData(state_.gte, rd));
        } else if (rs == 2U) {
            scheduleLoad(rt, GteRuntime::readControl(state_.gte, rd));
        } else if (rs == 4U) {
            GteRuntime::writeData(state_.gte, rd, right);
        } else if (rs == 6U) {
            GteRuntime::writeControl(state_.gte, rd, right);
        } else if ((rs & 0x10U) != 0U) {
            if (!GteRuntime::executeCommand(state_.gte, instruction)) {
                stop = R3000StopReason::unsupported_instruction;
            }
        } else {
            stop = R3000StopReason::unsupported_instruction;
        }
        break;
    case 0x20:
    case 0x24: {
        std::uint8_t value{};
        if (g_read_watch != nullptr) {
            const std::uint32_t a = memoryAddress() & 0x1fffffU;
            if (a >= g_read_watch_lo && a < g_read_watch_hi) g_read_watch(a, state_.pc, state_.gpr[31]);
        }
        if (!read8(memoryAddress(), value)) {
            stop = R3000StopReason::memory_fault;
        } else if (opcode == 0x20) {
            scheduleLoad(rt, static_cast<std::uint32_t>(
                static_cast<std::int32_t>(static_cast<std::int8_t>(value))));
        } else {
            scheduleLoad(rt, value);
        }
        break;
    }
    case 0x21:
    case 0x25: {
        if (g_read_watch != nullptr) {
            const std::uint32_t a = memoryAddress() & 0x1fffffU;
            if (a >= g_read_watch_lo && a < g_read_watch_hi) g_read_watch(a, state_.pc, state_.gpr[31]);
        }
        const auto address = memoryAddress();
        if ((address & 1U) != 0U) {
            stop = R3000StopReason::alignment_fault;
            break;
        }
        std::uint16_t value{};
        if (!read16(address, value)) {
            stop = R3000StopReason::memory_fault;
        } else if (opcode == 0x21) {
            scheduleLoad(rt, static_cast<std::uint32_t>(
                static_cast<std::int32_t>(static_cast<std::int16_t>(value))));
        } else {
            scheduleLoad(rt, value);
        }
        break;
    }
    case 0x22:
    case 0x26: {
        const auto address = memoryAddress();
        std::uint32_t aligned_value{};
        if (!loadWord(address & ~3U, aligned_value)) {
            break;
        }
        const auto existing = state_.load_delay.valid && state_.load_delay.reg == rt
            ? state_.load_delay.value
            : right;
        const auto amount = (address & 3U) * 8U;
        std::uint32_t value{};
        if (opcode == 0x22) {
            const auto mask = 0x00ffffffU >> amount;
            value = (existing & mask) | (aligned_value << (24U - amount));
        } else {
            const auto mask = 0xffffff00U << (24U - amount);
            value = (existing & mask) | (aligned_value >> amount);
        }
        scheduleLoad(rt, value);
        break;
    }
    case 0x23: {
        if (g_read_watch != nullptr) {
            const std::uint32_t a = memoryAddress() & 0x1fffffU;
            if (a >= g_read_watch_lo && a < g_read_watch_hi) g_read_watch(a, state_.pc, state_.gpr[31]);
        }
        std::uint32_t value{};
        if (loadWord(memoryAddress(), value)) {
            scheduleLoad(rt, value);
        }
        break;
    }
    case 0x28:
        if (!write8(memoryAddress(), static_cast<std::uint8_t>(right))) {
            stop = R3000StopReason::memory_fault;
        }
        break;
    case 0x29: {
        const auto address = memoryAddress();
        if ((address & 1U) != 0U) {
            stop = R3000StopReason::alignment_fault;
        } else if (!write16(address, static_cast<std::uint16_t>(right))) {
            stop = R3000StopReason::memory_fault;
        }
        break;
    }
    case 0x2a:
    case 0x2e: {
        const auto address = memoryAddress();
        const auto aligned_address = address & ~3U;
        std::uint32_t memory_value{};
        if (!loadWord(aligned_address, memory_value)) {
            break;
        }
        const auto amount = (address & 3U) * 8U;
        std::uint32_t value{};
        if (opcode == 0x2a) {
            const auto mask = 0xffffff00U << amount;
            value = (memory_value & mask) | (right >> (24U - amount));
        } else {
            const auto mask = 0x00ffffffU >> (24U - amount);
            value = (memory_value & mask) | (right << amount);
        }
        static_cast<void>(storeWord(aligned_address, value));
        break;
    }
    case 0x2b: static_cast<void>(storeWord(memoryAddress(), right)); break;
    case 0x32: {
        std::uint32_t value{};
        if (loadWord(memoryAddress(), value)) {
            GteRuntime::writeData(state_.gte, rt, value);
        }
        break;
    }
    case 0x3a:
        static_cast<void>(storeWord(memoryAddress(), GteRuntime::readData(state_.gte, rt)));
        break;
    default: stop = R3000StopReason::unsupported_instruction; break;
    }

    if (stop != R3000StopReason::running) {
        state_.next_load_delay = {};
        advanceLoadDelay();
        return {stop, 0U, instruction_pc, instruction};
    }
    advanceLoadDelay();
    return {R3000StopReason::running, 1U, instruction_pc, instruction};
}

namespace {
enum PureOp : std::uint8_t {
    P_STOP = 0, P_SLL, P_SRL, P_SRA, P_SLLV, P_SRLV, P_SRAV, P_JR, P_JALR, P_MFHI, P_MTHI, P_MFLO, P_MTLO,
    P_MULT, P_MULTU, P_DIV, P_DIVU, P_ADD, P_ADDU, P_SUB, P_SUBU, P_AND, P_OR, P_XOR, P_NOR, P_SLT, P_SLTU,
    P_BCOND, P_J, P_JAL, P_BEQ, P_BNE, P_BLEZ, P_BGTZ, P_ADDI, P_ADDIU, P_SLTI, P_SLTIU, P_ANDI, P_ORI, P_XORI, P_LUI,
    P_MFC0, P_MFC2, P_CFC2, P_MTC2, P_CTC2, P_GTE,
    P_LB, P_LH, P_LWL, P_LW, P_LBU, P_LHU, P_LWR, P_SB, P_SH, P_SWL, P_SW, P_SWR, P_LWC2, P_SWC2,
};
std::uint8_t pureDecode(std::uint32_t ins) noexcept {
    const std::uint32_t op = ins >> 26U, rs = (ins >> 21U) & 31U, rt = (ins >> 16U) & 31U, rd = (ins >> 11U) & 31U;
    switch (op) {
    case 0x00:
        switch (ins & 63U) {
        case 0x00: return P_SLL; case 0x02: return P_SRL; case 0x03: return P_SRA; case 0x04: return P_SLLV;
        case 0x06: return P_SRLV; case 0x07: return P_SRAV; case 0x08: return P_JR; case 0x09: return P_JALR;
        case 0x10: return P_MFHI; case 0x11: return P_MTHI; case 0x12: return P_MFLO; case 0x13: return P_MTLO;
        case 0x18: return P_MULT; case 0x19: return P_MULTU; case 0x1a: return P_DIV; case 0x1b: return P_DIVU;
        case 0x20: return P_ADD; case 0x21: return P_ADDU; case 0x22: return P_SUB; case 0x23: return P_SUBU;
        case 0x24: return P_AND; case 0x25: return P_OR; case 0x26: return P_XOR; case 0x27: return P_NOR;
        case 0x2a: return P_SLT; case 0x2b: return P_SLTU;
        default: return P_STOP;
        }
    case 0x01: return ((rt & 0x0eU) != 0U && (rt & 0x1eU) != 0x10U) ? P_STOP : P_BCOND;
    case 0x02: return P_J; case 0x03: return P_JAL; case 0x04: return P_BEQ; case 0x05: return P_BNE;
    case 0x06: return P_BLEZ; case 0x07: return P_BGTZ; case 0x08: return P_ADDI; case 0x09: return P_ADDIU;
    case 0x0a: return P_SLTI; case 0x0b: return P_SLTIU; case 0x0c: return P_ANDI; case 0x0d: return P_ORI;
    case 0x0e: return P_XORI; case 0x0f: return P_LUI;
    case 0x10: return ((ins & 0x7ffU) == 0U && rs == 0U && (rd == 8U || rd == 12U || rd == 13U || rd == 14U)) ? P_MFC0 : P_STOP;
    case 0x12:
        if ((rs & 0x10U) != 0U) {
            switch (ins & 0x3fU) {
            case 0x01: case 0x06: case 0x0c: case 0x10: case 0x11: case 0x12: case 0x13: case 0x16:
            case 0x28: case 0x29: case 0x2a: case 0x2d: case 0x2e: case 0x30: case 0x3d: return P_GTE;
            default: return P_STOP;
            }
        }
        return rs == 0U ? P_MFC2 : rs == 2U ? P_CFC2 : rs == 4U ? P_MTC2 : rs == 6U ? P_CTC2 : P_STOP;
    case 0x20: return P_LB; case 0x21: return P_LH; case 0x22: return P_LWL; case 0x23: return P_LW;
    case 0x24: return P_LBU; case 0x25: return P_LHU; case 0x26: return P_LWR; case 0x28: return P_SB;
    case 0x29: return P_SH; case 0x2a: return P_SWL; case 0x2b: return P_SW; case 0x2e: return P_SWR;
    case 0x32: return P_LWC2; case 0x3a: return P_SWC2;
    default: return P_STOP;
    }
}
struct PureEntry { std::uint32_t raw; std::uint8_t op; std::uint8_t valid; };
std::vector<PureEntry> g_pure_cache;
}

#if defined(__x86_64__) || defined(_M_X64)
#define SF3_JIT 1
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif
namespace {

struct JitCtx {
    R3000State* st;
    std::byte* ram;
    std::byte* spad;
    std::uint32_t pend[2];
    std::uint32_t next;
    std::uint32_t executed;
    std::uint32_t remaining;
    std::uint32_t gen;
    void* table;
    std::uint32_t idle;
    std::uint32_t lastpc;
    std::uint32_t inval;
    std::uint32_t entry;
    std::byte* const* pages;
    std::uint32_t* idlePc;
    std::uint32_t* idleRegs;
    int* idleCount;
};
constexpr int kCtxPend = 24, kCtxNext = 32, kCtxExec = 36, kCtxRem = 40, kCtxGen = 44, kCtxTable = 48, kCtxIdle = 56, kCtxLast = 60, kCtxInval = 64, kCtxEntry = 68, kCtxPages = 72;

struct Asm {
    std::uint8_t* p;
    void b(std::uint8_t x) { *p++ = x; }
    void d(std::uint32_t x) { std::memcpy(p, &x, 4); p += 4; }
    void q(std::uint64_t x) { std::memcpy(p, &x, 8); p += 8; }

    void rex(bool w, int reg, int index, int base) {
        const std::uint8_t r = std::uint8_t(0x40 | (w ? 8 : 0) | ((reg & 8) ? 4 : 0) | ((index & 8) ? 2 : 0) | ((base & 8) ? 1 : 0));
        if (r != 0x40) b(r);
    }
    void rexForce(bool w, int reg, int index, int base) { b(std::uint8_t(0x40 | (w ? 8 : 0) | ((reg & 8) ? 4 : 0) | ((index & 8) ? 2 : 0) | ((base & 8) ? 1 : 0))); }

    void memDisp(int reg, int base, std::int32_t disp) {
        if (disp >= -128 && disp <= 127) {
            b(std::uint8_t(0x40 | ((reg & 7) << 3) | (base & 7)));
            if ((base & 7) == 4) b(0x24);
            b(std::uint8_t(std::int8_t(disp)));
            return;
        }
        b(std::uint8_t(0x80 | ((reg & 7) << 3) | (base & 7)));
        if ((base & 7) == 4) b(0x24);
        d(std::uint32_t(disp));
    }

    void memIdx(int reg, int base, int index) {
        if ((base & 7) == 5) { b(std::uint8_t(0x44 | ((reg & 7) << 3))); b(std::uint8_t(((index & 7) << 3) | (base & 7))); b(0); }
        else { b(std::uint8_t(0x04 | ((reg & 7) << 3))); b(std::uint8_t(((index & 7) << 3) | (base & 7))); }
    }
    void movLoad(int dst, int base, std::int32_t disp) { rex(false, dst, 0, base); b(0x8b); memDisp(dst, base, disp); }
    void movStore(int base, std::int32_t disp, int src) { rex(false, src, 0, base); b(0x89); memDisp(src, base, disp); }
    void movStoreImm(int base, std::int32_t disp, std::uint32_t imm) { rex(false, 0, 0, base); b(0xc7); memDisp(0, base, disp); d(imm); }
    void movStoreImm8(int base, std::int32_t disp, std::uint8_t imm) { rex(false, 0, 0, base); b(0xc6); memDisp(0, base, disp); b(imm); }
    void movImm(int dst, std::uint32_t imm) { rex(false, 0, 0, dst); b(std::uint8_t(0xb8 + (dst & 7))); d(imm); }
    void movImm64(int dst, std::uint64_t imm) { rex(true, 0, 0, dst); b(std::uint8_t(0xb8 + (dst & 7))); q(imm); }
    void movRR(int dst, int src) { rex(false, src, 0, dst); b(0x89); b(std::uint8_t(0xc0 | ((src & 7) << 3) | (dst & 7))); }
    void movRR64(int dst, int src) { rex(true, src, 0, dst); b(0x89); b(std::uint8_t(0xc0 | ((src & 7) << 3) | (dst & 7))); }
    void alu(std::uint8_t op, int dst, int src) { rex(false, src, 0, dst); b(op); b(std::uint8_t(0xc0 | ((src & 7) << 3) | (dst & 7))); }
    void aluImm(int ext, int dst, std::uint32_t imm) { rex(false, 0, 0, dst); b(0x81); b(std::uint8_t(0xc0 | (ext << 3) | (dst & 7))); d(imm); }
    void shiftImm(int ext, int dst, std::uint8_t n) { rex(false, 0, 0, dst); b(0xc1); b(std::uint8_t(0xc0 | (ext << 3) | (dst & 7))); b(n); }
    void shiftCl(int ext, int dst) { rex(false, 0, 0, dst); b(0xd3); b(std::uint8_t(0xc0 | (ext << 3) | (dst & 7))); }
    void notR(int dst) { rex(false, 0, 0, dst); b(0xf7); b(std::uint8_t(0xd0 | (dst & 7))); }
    void setcc(std::uint8_t cc, int dst) { rexForce(false, 0, 0, dst); b(0x0f); b(std::uint8_t(0x90 | cc)); b(std::uint8_t(0xc0 | (dst & 7))); }
    void movzx8(int dst, int src) { rexForce(false, dst, 0, src); b(0x0f); b(0xb6); b(std::uint8_t(0xc0 | ((dst & 7) << 3) | (src & 7))); }

    void loadIdx32(int dst, int base, int index) { rex(false, dst, index, base); b(0x8b); memIdx(dst, base, index); }
    void loadIdx16z(int dst, int base, int index) { rex(false, dst, index, base); b(0x0f); b(0xb7); memIdx(dst, base, index); }
    void loadIdx16s(int dst, int base, int index) { rex(false, dst, index, base); b(0x0f); b(0xbf); memIdx(dst, base, index); }
    void loadIdx8z(int dst, int base, int index) { rex(false, dst, index, base); b(0x0f); b(0xb6); memIdx(dst, base, index); }
    void loadIdx8s(int dst, int base, int index) { rex(false, dst, index, base); b(0x0f); b(0xbe); memIdx(dst, base, index); }
    void storeIdx32(int base, int index, int src) { rex(false, src, index, base); b(0x89); memIdx(src, base, index); }
    void storeIdx16(int base, int index, int src) { b(0x66); rex(false, src, index, base); b(0x89); memIdx(src, base, index); }
    void storeIdx8(int base, int index, int src) { rexForce(false, src, index, base); b(0x88); memIdx(src, base, index); }
    void lea(int dst, int src, std::int32_t disp) { rex(false, dst, 0, src); b(0x8d); memDisp(dst, src, disp); }
    std::uint8_t* jcc(std::uint8_t cc) { b(0x0f); b(std::uint8_t(0x80 | cc)); std::uint8_t* at = p; d(0); return at; }
    std::uint8_t* jmp() { b(0xe9); std::uint8_t* at = p; d(0); return at; }
    static void patch(std::uint8_t* at, const std::uint8_t* target) { const std::int32_t rel = std::int32_t(target - (at + 4)); std::memcpy(at, &rel, 4); }
    void push(int r) { if (r & 8) b(0x41); b(std::uint8_t(0x50 + (r & 7))); }
    void pop(int r) { if (r & 8) b(0x41); b(std::uint8_t(0x58 + (r & 7))); }
    void callAbs(const void* fn) { movImm64(0, reinterpret_cast<std::uint64_t>(fn)); b(0xff); b(0xd0); }
    void subRsp(std::uint8_t n) { b(0x48); b(0x83); b(0xec); b(n); }
    void addRsp(std::uint8_t n) { b(0x48); b(0x83); b(0xc4); b(n); }
    void ret() { b(0xc3); }
};
enum : int { RAX = 0, RCX = 1, RDX = 2, RBX = 3, RBP = 5, RSI = 6, RDI = 7, R8 = 8, R9 = 9, R10 = 10, R11 = 11, R12 = 12, R13 = 13, R14 = 14, R15 = 15 };
enum : std::uint8_t { CC_O = 0, CC_B = 2, CC_AE = 3, CC_E = 4, CC_NE = 5, CC_BE = 6, CC_A = 7, CC_L = 12, CC_GE = 13, CC_LE = 14, CC_G = 15 };
#ifdef _WIN32
constexpr int ARG0 = RCX, ARG1 = RDX, ARG2 = R8;
#else
constexpr int ARG0 = RDI, ARG1 = RSI, ARG2 = RDX;
#endif

std::uint32_t jitGteReadData(R3000State* st, std::uint32_t i) { return GteRuntime::readData(st->gte, std::uint8_t(i)); }
std::uint32_t jitGteReadControl(R3000State* st, std::uint32_t i) { return GteRuntime::readControl(st->gte, std::uint8_t(i)); }
void jitGteWriteData(R3000State* st, std::uint32_t i, std::uint32_t v) { GteRuntime::writeData(st->gte, std::uint8_t(i), v); }
void jitGteWriteControl(R3000State* st, std::uint32_t i, std::uint32_t v) { GteRuntime::writeControl(st->gte, std::uint8_t(i), v); }
void jitGteCommand(R3000State* st, std::uint32_t ins) { static_cast<void>(GteRuntime::executeCommand(st->gte, ins)); }
void jitDiv(R3000State* st, std::uint32_t left, std::uint32_t right) {
    const auto numerator = std::bit_cast<std::int32_t>(left), denominator = std::bit_cast<std::int32_t>(right);
    if (denominator == 0) { st->lo = numerator >= 0 ? 0xffffffffU : 1U; st->hi = left; }
    else if (left == 0x80000000U && denominator == -1) { st->lo = 0x80000000U; st->hi = 0U; }
    else { st->lo = static_cast<std::uint32_t>(numerator / denominator); st->hi = static_cast<std::uint32_t>(numerator % denominator); }
}
void jitDivu(R3000State* st, std::uint32_t left, std::uint32_t right) {
    if (right == 0U) { st->lo = 0xffffffffU; st->hi = left; }
    else { st->lo = left / right; st->hi = left % right; }
}

std::uint32_t jitIdle(R3000State* st, std::uint32_t pc, JitCtx* c) {
    if (c->idlePc == nullptr) return 1U;
    std::uint32_t now[34];
    std::memcpy(now, st->gpr.data(), 32 * 4); now[32] = st->hi; now[33] = st->lo;
    if (pc == *c->idlePc && std::memcmp(now + 1, c->idleRegs + 1, 33 * 4) == 0) return 1U;
    *c->idlePc = pc; std::memcpy(c->idleRegs, now, sizeof now); *c->idleCount = 0;
    return 0U;
}
void jitWatch16(R3000State* st, std::uint32_t physical, std::uint32_t value) { watchWrite(*st, physical, value & 0xffffU, 2); }

struct JitBlock { std::uint8_t* code = nullptr; std::uint16_t len = 0; std::uint16_t hits = 0; std::uint32_t gen = 0; };
static_assert(sizeof(JitBlock) == 16, "JitBlock");
int g_jit_prologue = 0;
struct JitCache {
    std::uint8_t* mem = nullptr; std::size_t cap = 0, used = 0;
    std::size_t coldUsed = 0;
    std::vector<JitBlock> blocks;
    std::uint32_t gen = 1;
    std::uint64_t hookGen = ~0ull;
    bool ok = false, tried = false;
    void flush();
    bool init() {
        if (tried) return ok;
        tried = true;
        if (std::getenv("SF3N_SIN_JIT") || std::getenv("SF3N_VIGILAR") || std::getenv("SF3N_COBERTURA") || (std::getenv("SF3N_DECOMP") && std::string_view(std::getenv("SF3N_DECOMP")) == "comprobar") || (std::getenv("SF3N_RC") && std::string_view(std::getenv("SF3N_RC")) == "comprobar")) return false;
        cap = 64u << 20;
#ifdef _WIN32
        mem = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, cap, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
#else
        void* m = mmap(nullptr, cap, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        mem = m == MAP_FAILED ? nullptr : static_cast<std::uint8_t*>(m);
#endif
        if (!mem) return false;
        blocks.assign(R3000Runtime::ram_size / 4U, JitBlock{});
        ok = true;
        return true;
    }
};
JitCache g_jit;

struct JitLink { std::uint8_t* cmpImm; std::uint8_t* subImm; std::uint8_t* jmpRel; std::uint32_t gen; };
std::unordered_map<std::uint32_t, std::vector<JitLink>> g_jit_incoming;
void jitPatchLink(const JitLink& l, const JitBlock& t) {
    const std::uint32_t len = t.len;
    std::memcpy(l.cmpImm, &len, 4); std::memcpy(l.subImm, &len, 4);
    const std::uint8_t* target = t.code + g_jit_prologue;
    const std::int32_t rel = std::int32_t(target - (l.jmpRel + 4)); std::memcpy(l.jmpRel, &rel, 4);
}
void JitCache::flush() { used = 0; coldUsed = 0; ++gen; g_jit_incoming.clear(); }

struct InsInfo { std::uint8_t op; std::int8_t writes; std::int8_t loads; };
InsInfo jitInfo(std::uint32_t ins, std::uint8_t op) {
    const int rt = int((ins >> 16U) & 31U), rd = int((ins >> 11U) & 31U);
    InsInfo f{op, -1, -1};
    switch (op) {
    case P_SLL: case P_SRL: case P_SRA: case P_SLLV: case P_SRLV: case P_SRAV: case P_MFHI: case P_MFLO:
    case P_ADD: case P_ADDU: case P_SUB: case P_SUBU: case P_AND: case P_OR: case P_XOR: case P_NOR: case P_SLT: case P_SLTU: case P_JALR:
        f.writes = std::int8_t(rd); break;
    case P_ADDI: case P_ADDIU: case P_SLTI: case P_SLTIU: case P_ANDI: case P_ORI: case P_XORI: case P_LUI: f.writes = std::int8_t(rt); break;
    case P_JAL: f.writes = 31; break;
    case P_BCOND: if ((rt & 0x1e) == 0x10) f.writes = 31; break;
    case P_MFC0: case P_MFC2: case P_CFC2: case P_LB: case P_LH: case P_LWL: case P_LW: case P_LBU: case P_LHU: case P_LWR: f.loads = std::int8_t(rt); break;
    default: break;
    }
    if (f.writes == 0) f.writes = -1;
    if (f.loads == 0) f.loads = -1;
    return f;
}
bool jitIsBranch(std::uint8_t op) { return op == P_JR || op == P_JALR || op == P_BCOND || op == P_J || op == P_JAL || op == P_BEQ || op == P_BNE || op == P_BLEZ || op == P_BGTZ; }

}

bool R3000Runtime::jitCompile(std::uint32_t pc, const R3000PureRun& run) noexcept {
    auto& C = g_jit;
    const std::uint32_t phys0 = pc & physical_address_mask;

    std::uint32_t ins[66]; std::uint8_t ops[66]; int count = 0; int branchAt = -1;
    for (int i = 0; i < 64; ++i) {
        const std::uint32_t ipc = pc + std::uint32_t(i) * 4U;
        const std::uint32_t ph = ipc & physical_address_mask;
        if (ph + 4U > ram_size) break;
        if (i > 0) {
            if (run.hook_bits) { const auto k = (ipc & 0x1ffffcU) >> 2; if ((run.hook_bits[k >> 6] >> (k & 63U)) & 1U) break; }
            if (ipc >= run.range_lo && ipc < run.range_hi) break;
        }
        std::uint32_t w; std::memcpy(&w, ram_.data() + ph, 4);
        const std::uint8_t op = pureDecode(w);
        if (op == P_STOP) break;
        if (branchAt >= 0 && jitIsBranch(op)) break;
        ins[count] = w; ops[count] = op; ++count;
        if (branchAt >= 0) break;
        if (jitIsBranch(op)) branchAt = i;
    }
    if (branchAt >= 0 && count == branchAt + 1) --count, branchAt = -1;
    if (count < 2) return false;
    if (C.used + (256u << 10) > C.cap / 2 || C.coldUsed + (256u << 10) > C.cap / 2) { C.flush(); if (std::getenv("SF3N_JIT_STATS")) { static FILE* f = std::fopen("jit_flush.txt", "w"); std::fprintf(f, "lleno\n"); std::fflush(f); } }
    Asm a{C.mem + C.used};
    std::uint8_t* const start = a.p;

    a.push(RBX); a.push(R12); a.push(R13); a.push(R14); a.push(R15); a.push(RBP); a.push(RSI); a.push(RDI); a.subRsp(40);
    a.movRR64(RBX, ARG0);
    a.movRR64(R14, ARG0);
    { a.rex(true, RBX, 0, R14); a.b(0x8b); a.memDisp(RBX, R14, 0); }
    { a.rex(true, R12, 0, R14); a.b(0x8b); a.memDisp(R12, R14, 8); }
    g_jit_prologue = int(a.p - start);
    const std::int32_t offGpr = std::int32_t(offsetof(R3000State, gpr));
    auto G = [&](int r) { return offGpr + r * 4; };
    const std::int32_t offHi = std::int32_t(offsetof(R3000State, hi)), offLo = std::int32_t(offsetof(R3000State, lo));
    const std::int32_t offPc = std::int32_t(offsetof(R3000State, pc)), offNpc = std::int32_t(offsetof(R3000State, next_pc));
    const std::int32_t offBpc = std::int32_t(offsetof(R3000State, branch_pc)), offBds = std::int32_t(offsetof(R3000State, branch_delay_slot));
    const std::int32_t offLd = std::int32_t(offsetof(R3000State, load_delay));
    const std::int32_t offLdReg = offLd + std::int32_t(offsetof(R3000DelayedLoadState, reg));
    const std::int32_t offLdVal = offLd + std::int32_t(offsetof(R3000DelayedLoadState, value));
    const std::int32_t offLdValid = offLd + std::int32_t(offsetof(R3000DelayedLoadState, valid));
    const std::int32_t offCop0[4] = {std::int32_t(offsetof(R3000State, cop0_bad_vaddr)), std::int32_t(offsetof(R3000State, cop0_status)), std::int32_t(offsetof(R3000State, cop0_cause)), std::int32_t(offsetof(R3000State, cop0_epc))};

    struct Exit { std::uint8_t* at; int idx; int pendReg; int pendSlot; };
    std::vector<Exit> exits;
    auto exitHere = [&](std::uint8_t cc, int idx, int pendReg, int pendSlot) { exits.push_back({a.jcc(cc), idx, pendReg, pendSlot}); };
    auto exitAlways = [&](int idx, int pendReg, int pendSlot) { exits.push_back({a.jmp(), idx, pendReg, pendSlot}); };

    int slotOf[32]; for (auto& x : slotOf) x = -1;
    static constexpr int kSlots[5] = {RBP, R15, R13, RSI, RDI};
    {
        int uses[32] = {};
        for (int i = 0; i < count; ++i) {
            const std::uint32_t w = ins[i];
            ++uses[(w >> 21) & 31]; ++uses[(w >> 16) & 31];
            if ((w >> 26) == 0) ++uses[(w >> 11) & 31];
        }
        uses[0] = 0;
        for (int k = 0; k < 5; ++k) {
            int best = -1;
            for (int r = 1; r < 32; ++r) if (slotOf[r] < 0 && uses[r] >= 2 && (best < 0 || uses[r] > uses[best])) best = r;
            if (best < 0) break;
            slotOf[best] = kSlots[k];
        }
    }
    auto loadSlots = [&](bool onlyVolatile) {
        for (int r = 1; r < 32; ++r) {
            if (slotOf[r] < 0) continue;
            if (onlyVolatile && slotOf[r] != RSI && slotOf[r] != RDI) continue;
            a.movLoad(slotOf[r], RBX, G(r));
        }
    };

    auto afterCall = [&]() {
#ifndef _WIN32
        loadSlots(true);
#endif
    };
    std::uint8_t* const mk0 = a.p;

    std::uint8_t* cp = C.mem + C.cap / 2 + C.coldUsed;
    cp = reinterpret_cast<std::uint8_t*>((reinterpret_cast<std::uintptr_t>(cp) + 15) & ~std::uintptr_t(15));
    const int nchunks = count / 4;
    if (nchunks > 0) {
        a.b(0x66); a.b(0x0f); a.b(0xef); a.b(0xc9);
        for (int k = 0; k < nchunks; ++k) {
            std::memcpy(cp, ins + 4 * k, 16); const std::uint8_t* const cst = cp; cp += 16;
            a.b(0xf3); a.b(0x41); a.b(0x0f); a.b(0x6f); a.b(0x84); a.b(0x24); a.d(phys0 + std::uint32_t(16 * k));
            a.b(0x66); a.b(0x0f); a.b(0xef); a.b(0x05); a.d(std::uint32_t(std::int32_t(cst - (a.p + 4))));
            a.b(0x66); a.b(0x0f); a.b(0xeb); a.b(0xc8);
        }
        a.b(0x66); a.b(0x0f); a.b(0x38); a.b(0x17); a.b(0xc9);
        exits.push_back({a.jcc(CC_NE), -1, -1, 0});
    }
    for (int i = 4 * nchunks; i < count; ++i) {
        a.rex(false, 0, 0, R12); a.b(0x81); a.memDisp(7, R12, std::int32_t(phys0 + std::uint32_t(i) * 4U)); a.d(ins[i]);
        exits.push_back({a.jcc(CC_NE), -1, -1, 0});
    }
    std::uint8_t* const mk1 = a.p;
    loadSlots(false);

    { a.rex(false, 0, 0, R14); a.b(0x83); a.memDisp(7, R14, kCtxEntry); a.b(0); }
    std::uint8_t* const toMid = a.jcc(CC_NE);
    std::uint8_t* entryAt[66]; for (auto& x : entryAt) x = nullptr;

    std::vector<std::function<void()>> cold;
    auto addrToPtr = [&](int width, int idx, int pendReg, int pendSlot, int& baseOut) {
        a.movRR(RDX, RAX); a.shiftImm(5, RDX, 16);
        { a.rex(true, R8, 0, R14); a.b(0x8b); a.memDisp(R8, R14, kCtxPages); }
        a.b(0x4d); a.b(0x8b); a.b(0x04); a.b(0xd0);
        a.b(0x4d); a.b(0x85); a.b(0xc0);
        std::uint8_t* const toSlow = a.jcc(CC_E);
        a.b(0x0f); a.b(0xb7); a.b(0xd0);
        std::uint8_t* const done = a.p;
        baseOut = R8;
        cold.push_back([&a, &exitAlways, toSlow, done, width, idx, pendReg, pendSlot]() {
            Asm::patch(toSlow, a.p);
            std::uint8_t* toSp[2];
            a.lea(RDX, RAX, std::int32_t(-0x1f800000)); a.aluImm(7, RDX, std::uint32_t(scratchpad_size - std::size_t(width))); toSp[0] = a.jcc(CC_BE);
            a.lea(RDX, RAX, std::int32_t(0x60800000U)); a.aluImm(7, RDX, std::uint32_t(scratchpad_size - std::size_t(width))); toSp[1] = a.jcc(CC_BE);
            exitAlways(idx, pendReg, pendSlot);
            Asm::patch(toSp[0], a.p); Asm::patch(toSp[1], a.p);
            { a.rex(true, R8, 0, R14); a.b(0x8b); a.memDisp(R8, R14, 16); }
            Asm::patch(a.jmp(), done);
        });
    };

    int pendReg = -1, pendSlot = 0;
    int slot = 0;
    const int lastIdx = count - 1;
    for (int i = 0; i < count; ++i) {
        const std::uint32_t w = ins[i];
        const std::uint8_t op = ops[i];
        const std::uint32_t ipc = pc + std::uint32_t(i) * 4U;
        const int rs = int((w >> 21U) & 31U), rt = int((w >> 16U) & 31U), rd = int((w >> 11U) & 31U), sh = int((w >> 6U) & 31U);
        const std::uint32_t imm = w & 0xffffU, simm = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(imm)));
        const InsInfo info = jitInfo(w, op);
        if (i > 0 && pendReg < 0 && !(branchAt >= 0 && i == branchAt + 1)) entryAt[i] = a.p;

        int newPend = info.loads;
        const int newSlot = slot ^ 1;
        bool pendCanceled = pendReg >= 0 && (info.writes == pendReg || info.loads == pendReg);
        auto loadReg = [&](int dst, int r) { if (r == 0) a.alu(0x31, dst, dst); else if (slotOf[r] >= 0) a.movRR(dst, slotOf[r]); else a.movLoad(dst, RBX, G(r)); };
        auto writeReg = [&](int r, int src) { if (r != 0) { a.movStore(RBX, G(r), src); if (slotOf[r] >= 0) a.movRR(slotOf[r], src); } };
        auto schedule = [&](int src) { if (newPend >= 0) a.movStore(R14, kCtxPend + newSlot * 4, src); };
        switch (op) {
        case P_SLL: loadReg(RAX, rt); if (sh) a.shiftImm(4, RAX, std::uint8_t(sh)); writeReg(rd, RAX); break;
        case P_SRL: loadReg(RAX, rt); if (sh) a.shiftImm(5, RAX, std::uint8_t(sh)); writeReg(rd, RAX); break;
        case P_SRA: loadReg(RAX, rt); if (sh) a.shiftImm(7, RAX, std::uint8_t(sh)); writeReg(rd, RAX); break;
        case P_SLLV: loadReg(RAX, rt); loadReg(RCX, rs); a.shiftCl(4, RAX); writeReg(rd, RAX); break;
        case P_SRLV: loadReg(RAX, rt); loadReg(RCX, rs); a.shiftCl(5, RAX); writeReg(rd, RAX); break;
        case P_SRAV: loadReg(RAX, rt); loadReg(RCX, rs); a.shiftCl(7, RAX); writeReg(rd, RAX); break;
        case P_MFHI: a.movLoad(RAX, RBX, offHi); writeReg(rd, RAX); break;
        case P_MFLO: a.movLoad(RAX, RBX, offLo); writeReg(rd, RAX); break;
        case P_MTHI: loadReg(RAX, rs); a.movStore(RBX, offHi, RAX); break;
        case P_MTLO: loadReg(RAX, rs); a.movStore(RBX, offLo, RAX); break;
        case P_MULT: case P_MULTU:
            if (op == P_MULT) { a.rex(true, RAX, 0, RBX); a.b(0x63); a.memDisp(RAX, RBX, G(rs)); a.rex(true, RCX, 0, RBX); a.b(0x63); a.memDisp(RCX, RBX, G(rs == rt ? rs : rt)); }
            else { loadReg(RAX, rs); loadReg(RCX, rt); }
            if (rs == 0 && op == P_MULT) a.alu(0x31, RAX, RAX);
            if (rt == 0 && op == P_MULT) a.alu(0x31, RCX, RCX);
            a.b(0x48); a.b(0x0f); a.b(0xaf); a.b(0xc1);
            a.movStore(RBX, offLo, RAX); a.b(0x48); a.b(0xc1); a.b(0xe8); a.b(32); a.movStore(RBX, offHi, RAX);
            break;
        case P_DIV: case P_DIVU:
            loadReg(R10, rs); loadReg(R11, rt); a.movRR(ARG1, R10); a.movRR(ARG2, R11); a.movRR64(ARG0, RBX);
            a.callAbs(op == P_DIV ? reinterpret_cast<const void*>(&jitDiv) : reinterpret_cast<const void*>(&jitDivu));
            afterCall();
            break;
        case P_ADD: case P_SUB:
            loadReg(RAX, rs); loadReg(RCX, rt); a.alu(op == P_ADD ? 0x01 : 0x29, RAX, RCX);
            exitHere(CC_O, i, pendReg, pendSlot);
            writeReg(rd, RAX); break;
        case P_ADDU: loadReg(RAX, rs); loadReg(RCX, rt); a.alu(0x01, RAX, RCX); writeReg(rd, RAX); break;
        case P_SUBU: loadReg(RAX, rs); loadReg(RCX, rt); a.alu(0x29, RAX, RCX); writeReg(rd, RAX); break;
        case P_AND: loadReg(RAX, rs); loadReg(RCX, rt); a.alu(0x21, RAX, RCX); writeReg(rd, RAX); break;
        case P_OR: loadReg(RAX, rs); loadReg(RCX, rt); a.alu(0x09, RAX, RCX); writeReg(rd, RAX); break;
        case P_XOR: loadReg(RAX, rs); loadReg(RCX, rt); a.alu(0x31, RAX, RCX); writeReg(rd, RAX); break;
        case P_NOR: loadReg(RAX, rs); loadReg(RCX, rt); a.alu(0x09, RAX, RCX); a.notR(RAX); writeReg(rd, RAX); break;
        case P_SLT: case P_SLTU: loadReg(RCX, rs); loadReg(RDX, rt); a.alu(0x31, RAX, RAX); a.alu(0x39, RCX, RDX); a.setcc(op == P_SLT ? CC_L : CC_B, RAX); writeReg(rd, RAX); break;
        case P_ADDI: loadReg(RAX, rs); a.aluImm(0, RAX, simm); exitHere(CC_O, i, pendReg, pendSlot); writeReg(rt, RAX); break;
        case P_ADDIU: loadReg(RAX, rs); if (simm) a.aluImm(0, RAX, simm); writeReg(rt, RAX); break;
        case P_SLTI: case P_SLTIU: loadReg(RCX, rs); a.alu(0x31, RAX, RAX); a.aluImm(7, RCX, simm); a.setcc(op == P_SLTI ? CC_L : CC_B, RAX); writeReg(rt, RAX); break;
        case P_ANDI: loadReg(RAX, rs); a.aluImm(4, RAX, imm); writeReg(rt, RAX); break;
        case P_ORI: loadReg(RAX, rs); if (imm) a.aluImm(1, RAX, imm); writeReg(rt, RAX); break;
        case P_XORI: loadReg(RAX, rs); if (imm) a.aluImm(6, RAX, imm); writeReg(rt, RAX); break;
        case P_LUI: a.movImm(RAX, imm << 16U); writeReg(rt, RAX); break;
        case P_MFC0: a.movLoad(RAX, RBX, offCop0[rd == 8 ? 0 : rd == 12 ? 1 : rd == 13 ? 2 : 3]); schedule(RAX); break;
        case P_MFC2: case P_CFC2:
            a.movRR64(ARG0, RBX); a.movImm(ARG1, std::uint32_t(rd));
            a.callAbs(op == P_MFC2 ? reinterpret_cast<const void*>(&jitGteReadData) : reinterpret_cast<const void*>(&jitGteReadControl));
            afterCall();
            schedule(RAX); break;
        case P_MTC2: case P_CTC2:
            loadReg(RAX, rt); a.movRR(ARG2, RAX); a.movRR64(ARG0, RBX); a.movImm(ARG1, std::uint32_t(rd));
            a.callAbs(op == P_MTC2 ? reinterpret_cast<const void*>(&jitGteWriteData) : reinterpret_cast<const void*>(&jitGteWriteControl));
            afterCall();
            break;
        case P_GTE: a.movRR64(ARG0, RBX); a.movImm(ARG1, w); a.callAbs(reinterpret_cast<const void*>(&jitGteCommand)); afterCall(); break;
        case P_LB: case P_LBU: case P_LH: case P_LHU: case P_LW: case P_LWC2: {
            const int width = (op == P_LB || op == P_LBU) ? 1 : (op == P_LH || op == P_LHU) ? 2 : 4;
            loadReg(RAX, rs); if (simm) a.aluImm(0, RAX, simm);
            if (width > 1) { a.rex(false, 0, 0, RAX); a.b(0xa9); a.d(std::uint32_t(width - 1)); exitHere(CC_NE, i, pendReg, pendSlot); }
            int base; addrToPtr(width, i, pendReg, pendSlot, base);
            if (op == P_LB) a.loadIdx8s(RAX, base, RDX); else if (op == P_LBU) a.loadIdx8z(RAX, base, RDX);
            else if (op == P_LH) a.loadIdx16s(RAX, base, RDX); else if (op == P_LHU) a.loadIdx16z(RAX, base, RDX);
            else a.loadIdx32(RAX, base, RDX);
            if (op == P_LWC2) { a.movRR(ARG2, RAX); a.movRR64(ARG0, RBX); a.movImm(ARG1, std::uint32_t(rt)); a.callAbs(reinterpret_cast<const void*>(&jitGteWriteData)); afterCall(); }
            else schedule(RAX);
            break; }
        case P_LWL: case P_LWR: {
            loadReg(RAX, rs); if (simm) a.aluImm(0, RAX, simm);
            a.movRR(R9, RAX);
            a.aluImm(4, RAX, ~3U);
            int base; addrToPtr(4, i, pendReg, pendSlot, base);
            a.loadIdx32(RAX, base, RDX);

            if (pendReg >= 0 && pendReg == rt) a.movLoad(R10, R14, kCtxPend + pendSlot * 4); else loadReg(R10, rt);
            a.movRR(RCX, R9); a.aluImm(4, RCX, 3U); a.shiftImm(4, RCX, 3);
            if (op == P_LWL) {

                a.movImm(R11, 0x00ffffffU); a.shiftCl(5, R11); a.alu(0x21, R10, R11);
                a.movRR(R11, RCX); a.movImm(RCX, 24); a.alu(0x29, RCX, R11); a.shiftCl(4, RAX);
            } else {

                a.shiftCl(5, RAX);
                a.movRR(R11, RCX); a.movImm(RCX, 24); a.alu(0x29, RCX, R11);
                a.movImm(R11, 0xffffff00U); a.shiftCl(4, R11); a.alu(0x21, R10, R11);
            }
            a.alu(0x09, RAX, R10);
            schedule(RAX);
            break; }
        case P_SB: case P_SH: case P_SW: case P_SWC2: {
            const int width = op == P_SB ? 1 : op == P_SH ? 2 : 4;
            loadReg(RAX, rs); if (simm) a.aluImm(0, RAX, simm);
            if (width > 1) { a.rex(false, 0, 0, RAX); a.b(0xa9); a.d(std::uint32_t(width - 1)); exitHere(CC_NE, i, pendReg, pendSlot); }
            a.movRR(R9, RAX);
            int base; addrToPtr(width, i, pendReg, pendSlot, base);
            if (op == P_SH) {

                a.movImm64(RAX, reinterpret_cast<std::uint64_t>(&sf3_watch_dyn)); a.b(0x83); a.b(0x38); a.b(0x00);
                std::uint8_t* const skip = a.jcc(CC_E);
                a.push(RDX); a.push(R8); a.subRsp(48);
                a.movImm(RAX, i == lastIdx && branchAt >= 0 ? 0U : ipc + 4U);
                if (i == lastIdx && branchAt >= 0) a.movLoad(RAX, R14, kCtxNext);
                a.movStore(RBX, offPc, RAX);
                loadReg(R10, rt);
                a.movRR(ARG1, R9); a.aluImm(4, ARG1, 0x1fffffffU);
                a.movRR(ARG2, R10); a.movRR64(ARG0, RBX);
                a.callAbs(reinterpret_cast<const void*>(&jitWatch16));
                a.addRsp(48); a.pop(R8); a.pop(RDX);
                afterCall();
                Asm::patch(skip, a.p);
            }
            if (op == P_SWC2) {
                a.push(RDX); a.push(R8); a.subRsp(48);
                a.movRR64(ARG0, RBX); a.movImm(ARG1, std::uint32_t(rt)); a.callAbs(reinterpret_cast<const void*>(&jitGteReadData));
                a.addRsp(48); a.pop(R8); a.pop(RDX);
                afterCall();
                a.movRR(RCX, RAX);
            } else loadReg(RCX, rt);
            if (width == 1) a.storeIdx8(base, RDX, RCX); else if (width == 2) a.storeIdx16(base, RDX, RCX); else a.storeIdx32(base, RDX, RCX);
            break; }
        case P_SWL: case P_SWR: {
            loadReg(RAX, rs); if (simm) a.aluImm(0, RAX, simm);
            a.movRR(R9, RAX);
            a.aluImm(4, RAX, ~3U);
            int base; addrToPtr(4, i, pendReg, pendSlot, base);
            a.loadIdx32(R10, base, RDX);
            loadReg(RAX, rt);
            a.movRR(RCX, R9); a.aluImm(4, RCX, 3U); a.shiftImm(4, RCX, 3);
            if (op == P_SWL) {

                a.movImm(R11, 0xffffff00U); a.shiftCl(4, R11); a.alu(0x21, R10, R11);
                a.movRR(R11, RCX); a.movImm(RCX, 24); a.alu(0x29, RCX, R11); a.shiftCl(5, RAX);
            } else {

                a.shiftCl(4, RAX);
                a.movRR(R11, RCX); a.movImm(RCX, 24); a.alu(0x29, RCX, R11);
                a.movImm(R11, 0x00ffffffU); a.shiftCl(5, R11); a.alu(0x21, R10, R11);
            }
            a.alu(0x09, RAX, R10);
            a.storeIdx32(base, RDX, RAX);
            break; }

        case P_J: case P_JAL:
            if (op == P_JAL) { a.movImm(RAX, ipc + 8U); writeReg(31, RAX); }
            a.movStoreImm(R14, kCtxNext, ((ipc + 4U) & 0xf0000000U) | ((w & 0x03ffffffU) << 2U));
            break;
        case P_JR: case P_JALR:
            loadReg(RAX, rs); a.movStore(R14, kCtxNext, RAX);
            if (op == P_JALR) { a.movImm(RAX, ipc + 8U); writeReg(rd, RAX); }
            break;
        case P_BEQ: case P_BNE: case P_BLEZ: case P_BGTZ: case P_BCOND: {
            const std::uint32_t taken = ipc + 4U + (simm << 2U), notTaken = ipc + 8U;
            std::uint8_t cc;
            if (op == P_BCOND) {
                const bool ge = (rt & 1) != 0, link = (rt & 0x1e) == 0x10;
                loadReg(RCX, rs);
                if (link) { a.movImm(RAX, ipc + 8U); writeReg(31, RAX); }
                a.aluImm(7, RCX, 0); cc = ge ? CC_GE : CC_L;
            } else if (op == P_BEQ || op == P_BNE) { loadReg(RCX, rs); loadReg(RDX, rt); a.alu(0x39, RCX, RDX); cc = op == P_BEQ ? CC_E : CC_NE; }
            else { loadReg(RCX, rs); a.aluImm(7, RCX, 0); cc = op == P_BLEZ ? CC_LE : CC_G; }
            a.movImm(RAX, notTaken); a.movImm(RDX, taken);
            a.b(0x0f); a.b(std::uint8_t(0x40 | cc)); a.b(0xc2);
            a.movStore(R14, kCtxNext, RAX);
            break; }
        default: break;
        }

        if (pendReg >= 0 && !pendCanceled) { a.movLoad(RAX, R14, kCtxPend + pendSlot * 4); a.movStore(RBX, G(pendReg), RAX); if (slotOf[pendReg] >= 0) a.movRR(slotOf[pendReg], RAX); }
        pendReg = newPend; pendSlot = newSlot; slot = newSlot;
    }

    auto writeLd = [&](int pr, int ps) {
        if (pr >= 0) { a.movLoad(RAX, R14, kCtxPend + ps * 4); a.movStore(RBX, offLdVal, RAX); a.movStoreImm8(RBX, offLdReg, std::uint8_t(pr)); a.movStoreImm8(RBX, offLdValid, 1); }
        else { a.movStoreImm(RBX, offLdVal, 0); a.movStoreImm8(RBX, offLdReg, 0); a.movStoreImm8(RBX, offLdValid, 0); }
    };
    std::vector<std::uint8_t*> toRet;
    struct PendLink { std::uint8_t* cmpImm; std::uint8_t* subImm; std::uint8_t* jmpRel; std::uint32_t phys; };
    std::vector<PendLink> pendingLinks;
    auto retTotal = [&]() {
        a.movLoad(RAX, R14, kCtxExec);
        a.addRsp(40); a.pop(RDI); a.pop(RSI); a.pop(RBP); a.pop(R15); a.pop(R14); a.pop(R13); a.pop(R12); a.pop(RBX); a.ret();
    };
    std::uint8_t* const mk2 = a.p;

    const std::uint32_t lastPc = pc + std::uint32_t(count - 1) * 4U;
    if (branchAt >= 0) { a.movLoad(RAX, R14, kCtxNext); a.movStoreImm(RBX, offBpc, pc + std::uint32_t(branchAt) * 4U); }
    else a.movImm(RAX, pc + std::uint32_t(count) * 4U);
    a.movStoreImm(R14, kCtxLast, lastPc);
    { a.rex(false, 0, 0, R14); a.b(0x81); a.memDisp(0, R14, kCtxExec); a.d(std::uint32_t(count)); }
    auto storePcRet = [&](int pr, int ps) {
        a.movStore(RBX, offPc, RAX); a.lea(RDX, RAX, 4); a.movStore(RBX, offNpc, RDX);
        a.movStoreImm8(RBX, offBds, 0);
        writeLd(pr, ps);
        retTotal();
    };

    std::uint32_t succ[2]; int ns = 0;
    if (branchAt < 0) succ[ns++] = pc + std::uint32_t(count) * 4U;
    else {
        const std::uint32_t bw = ins[branchAt], bip = pc + std::uint32_t(branchAt) * 4U;
        const std::uint8_t bop = ops[branchAt];
        const std::uint32_t bsimm = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(bw & 0xffffU)));
        if (bop == P_J || bop == P_JAL) succ[ns++] = ((bip + 4U) & 0xf0000000U) | ((bw & 0x03ffffffU) << 2U);
        else if (bop != P_JR && bop != P_JALR) { succ[ns++] = bip + 4U + (bsimm << 2U); succ[ns++] = bip + 8U; }
    }
    std::vector<std::uint8_t*> toChain;
    if (pendReg >= 0) {

        for (int k = 0; k < ns; ++k) {
            const std::uint32_t t = succ[k];
            if ((t & 3U) != 0U || t < 0x80000000U || t - 0x80000000U + 4U > std::uint32_t(R3000Runtime::ram_size)) continue;
            std::uint32_t wt; std::memcpy(&wt, ram_.data() + (t - 0x80000000U), 4);
            const std::uint8_t ot = pureDecode(wt);
            bool ok = ot != P_STOP;
            switch (ot) {
            case P_LB: case P_LBU: case P_LH: case P_LHU: case P_LW: case P_LWC2: case P_LWL: case P_LWR:
            case P_SB: case P_SH: case P_SW: case P_SWC2: case P_SWL: case P_SWR:
            case P_ADD: case P_SUB: case P_ADDI: case P_MFC0: case P_MFC2: case P_CFC2: case P_MTC2: case P_CTC2: case P_GTE: ok = false; break;
            default: break;
            }
            if (t < lastPc && lastPc - t < 256U) continue;
            if (!ok || int((wt >> 21) & 31U) == pendReg || int((wt >> 16) & 31U) == pendReg || int((wt >> 11) & 31U) == pendReg) continue;
            a.aluImm(7, RAX, t); std::uint8_t* const nk = a.jcc(CC_NE);
            a.rex(false, 0, 0, R12); a.b(0x81); a.memDisp(7, R12, std::int32_t(t - 0x80000000U)); a.d(wt);
            std::uint8_t* const nk2 = a.jcc(CC_NE);
            a.movLoad(RCX, R14, kCtxPend + pendSlot * 4); a.movStore(RBX, G(pendReg), RCX);
            toChain.push_back(a.jmp());
            Asm::patch(nk, a.p); Asm::patch(nk2, a.p);
        }
        storePcRet(pendReg, pendSlot);
    }
    if (pendReg < 0 || !toChain.empty()) {
        for (auto* t : toChain) Asm::patch(t, a.p);

        { a.rex(false, 0, 0, R14); a.b(0x83); a.memDisp(7, R14, kCtxIdle); a.b(0); }
        std::uint8_t* const noIdle = a.jcc(CC_E);
        a.aluImm(7, RAX, lastPc); std::uint8_t* const fwd = a.jcc(CC_AE);
        a.movImm(RCX, lastPc); a.alu(0x29, RCX, RAX); a.aluImm(7, RCX, 256); std::uint8_t* const fwd2 = a.jcc(CC_AE);

        a.movRR(R15, RAX);
        a.movRR(ARG1, RAX); a.movRR64(ARG0, RBX); a.movRR64(ARG2, R14);
        a.callAbs(reinterpret_cast<const void*>(&jitIdle));
        a.b(0x85); a.b(0xc0);
        a.movRR(RAX, R15);
        toRet.push_back(a.jcc(CC_NE));
        Asm::patch(fwd, a.p); Asm::patch(noIdle, a.p); Asm::patch(fwd2, a.p);

        {
            std::vector<std::uint8_t*> toLookup;
            for (int k = 0; k < ns; ++k) {
                const std::uint32_t t = succ[k];
                if ((t & 3U) != 0U || t < 0x80000000U || t - 0x80000000U >= std::uint32_t(R3000Runtime::ram_size)) continue;
                a.aluImm(7, RAX, t); std::uint8_t* const nextK = a.jcc(CC_NE);
                { a.rex(false, 0, 0, R14); a.b(0x81); a.memDisp(7, R14, kCtxRem); } std::uint8_t* const cmpImm = a.p; a.d(0x7fffffffU);
                toLookup.push_back(a.jcc(CC_B));
                { a.rex(false, 0, 0, R14); a.b(0x81); a.memDisp(5, R14, kCtxRem); } std::uint8_t* const subImm = a.p; a.d(0U);
                std::uint8_t* const jmpRel = a.jmp();
                toLookup.push_back(jmpRel);
                pendingLinks.push_back({cmpImm, subImm, jmpRel, t - 0x80000000U});
                Asm::patch(nextK, a.p);
            }
            for (auto* t : toLookup) Asm::patch(t, a.p);
        }
        a.lea(RDX, RAX, std::int32_t(0x80000000U)); a.aluImm(7, RDX, std::uint32_t(R3000Runtime::ram_size)); toRet.push_back(a.jcc(CC_AE));
        a.rex(false, 0, 0, RAX); a.b(0xa9); a.d(3U); toRet.push_back(a.jcc(CC_NE));
        a.b(0x48); a.b(0xc1); a.b(0xe2); a.b(2);
        { a.rex(true, RDX, 0, R14); a.b(0x03); a.memDisp(RDX, R14, kCtxTable); }
        a.movLoad(RCX, R14, kCtxGen); { a.rex(false, RCX, 0, RDX); a.b(0x39); a.memDisp(RCX, RDX, 12); }
        std::uint8_t* const notHead = a.jcc(CC_NE);
        std::uint8_t* const headOk = a.jmp();
        {
            Asm::patch(notHead, a.p);
            a.movLoad(R10, RDX, 12); a.aluImm(4, R10, 0x80ffffffU); a.aluImm(1, RCX, 0x80000000U); a.alu(0x39, R10, RCX); toRet.push_back(a.jcc(CC_NE));
            a.movLoad(R10, RDX, 12); a.shiftImm(5, R10, 24); a.aluImm(4, R10, 0x7fU); a.shiftImm(4, R10, 16);
            { a.rex(false, R11, 0, RDX); a.b(0x0f); a.b(0xb7); a.memDisp(R11, RDX, 10); }
            a.alu(0x09, R10, R11);
            a.movStore(R14, kCtxEntry, R10);
        }
        Asm::patch(headOk, a.p);
        { a.rex(true, R9, 0, RDX); a.b(0x8b); a.memDisp(R9, RDX, 0); }
        a.b(0x4d); a.b(0x85); a.b(0xc9); toRet.push_back(a.jcc(CC_E));
        { a.rex(false, RCX, 0, RDX); a.b(0x0f); a.b(0xb7); a.memDisp(RCX, RDX, 8); }
        { a.rex(false, RCX, 0, R14); a.b(0x39); a.memDisp(RCX, R14, kCtxRem); } toRet.push_back(a.jcc(CC_B));
        { a.rex(false, RCX, 0, R14); a.b(0x29); a.memDisp(RCX, R14, kCtxRem); }
        a.b(0x49); a.b(0x81); a.b(0xc1); a.d(std::uint32_t(g_jit_prologue));
        a.b(0x41); a.b(0xff); a.b(0xe1);
        std::uint8_t* const r = a.p;
        for (auto* t : toRet) Asm::patch(t, r);
        storePcRet(-1, 0);
    }

    std::uint8_t* const hotEnd = a.p;
    a.p = cp;
    std::uint8_t* const mk3 = a.p;
    for (auto& f : cold) f();
    std::uint8_t* const mk4 = a.p;

    std::uint8_t* stubFor[66]; for (auto& x : stubFor) x = nullptr;
    std::uint8_t* invalStub = nullptr;
    std::uint8_t* commonExit = nullptr;
    std::vector<std::uint8_t*> toCommon;
    for (const auto& e : exits) {
        std::uint8_t*& known = e.idx < 0 ? invalStub : stubFor[e.idx];
        if (known) { Asm::patch(e.at, known); continue; }
        known = a.p;
        Asm::patch(e.at, a.p);
        if (e.idx > 0 && e.pendReg < 0 && !(branchAt >= 0 && e.idx == branchAt + 1)) {
            a.movImm(RCX, std::uint32_t(e.idx));
            toCommon.push_back(a.jmp());
            continue;
        }
        if (e.idx < 0) {
            a.movLoad(RAX, R14, kCtxEntry); a.shiftImm(5, RAX, 16);
            a.b(0x8d); a.b(0x04); a.b(0x85); a.d(pc);
            a.movStore(RBX, offPc, RAX); a.lea(RDX, RAX, 4); a.movStore(RBX, offNpc, RDX);
            a.movStoreImm8(RBX, offBds, 0);
            a.movStoreImm(RBX, offLdVal, 0); a.movStoreImm8(RBX, offLdReg, 0); a.movStoreImm8(RBX, offLdValid, 0);
            a.movStoreImm(R14, kCtxEntry, 0);
            a.movStoreImm(R14, kCtxInval, 1); retTotal(); continue;
        }
        const std::uint32_t ipc = pc + std::uint32_t(e.idx) * 4U;
        a.movStoreImm(RBX, offPc, ipc);
        if (branchAt >= 0 && e.idx == branchAt + 1) {
            a.movLoad(RAX, R14, kCtxNext); a.movStore(RBX, offNpc, RAX);
            a.movStoreImm8(RBX, offBds, 1);
            a.movStoreImm(RBX, offBpc, pc + std::uint32_t(branchAt) * 4U);
        } else {
            a.movStoreImm(RBX, offNpc, ipc + 4U);
            a.movStoreImm8(RBX, offBds, 0);
        }
        writeLd(e.pendReg, e.pendSlot);
        a.movStoreImm(R14, kCtxInval, 2);
        if (e.idx > 0) {
            a.movStoreImm(R14, kCtxLast, ipc - 4U);
            a.rex(false, 0, 0, R14); a.b(0x81); a.memDisp(0, R14, kCtxExec); a.d(std::uint32_t(e.idx));
        }
        retTotal();
    }
    if (!toCommon.empty()) {
        commonExit = a.p;
        for (auto* t : toCommon) Asm::patch(t, commonExit);

        a.b(0x8d); a.b(0x04); a.b(0x8d); a.d(pc);
        a.movStore(RBX, offPc, RAX);
        a.lea(RDX, RAX, 4); a.movStore(RBX, offNpc, RDX);
        a.movStoreImm8(RBX, offBds, 0);
        a.movStoreImm(RBX, offLdVal, 0); a.movStoreImm8(RBX, offLdReg, 0); a.movStoreImm8(RBX, offLdValid, 0);
        a.movStoreImm(R14, kCtxInval, 2);
        a.lea(RDX, RAX, -4); a.movStore(R14, kCtxLast, RDX);
        { a.rex(false, RCX, 0, R14); a.b(0x01); a.memDisp(RCX, R14, kCtxExec); }
        retTotal();
    }
    std::uint8_t* const mk5 = a.p;

    Asm::patch(toMid, a.p);
    a.movLoad(RAX, R14, kCtxEntry); a.movStoreImm(R14, kCtxEntry, 0);
    a.movRR(RCX, RAX); a.shiftImm(5, RCX, 16);
    { a.rex(false, RCX, 0, R14); a.b(0x29); a.memDisp(RCX, R14, kCtxExec); }
    a.b(0x0f); a.b(0xb7); a.b(0xc0);
    a.movImm64(RCX, reinterpret_cast<std::uint64_t>(start));
    a.b(0x48); a.b(0x01); a.b(0xc1);
    a.b(0xff); a.b(0xe1);
    C.coldUsed = std::size_t(a.p - (C.mem + C.cap / 2));
    C.coldUsed = (C.coldUsed + 15) & ~std::size_t(15);
    C.used = std::size_t(hotEnd - C.mem);
    C.used = (C.used + 15) & ~std::size_t(15);
    JitBlock& blk = C.blocks[phys0 >> 2];
    blk.code = start; blk.len = std::uint16_t(count); blk.gen = C.gen;
    for (int i = 1; i < count; ++i) {
        if (!entryAt[i]) continue;
        JitBlock& m = C.blocks[(phys0 >> 2) + std::uint32_t(i)];
        if (m.gen == C.gen) continue;
        const std::size_t off = std::size_t(entryAt[i] - start);
        if (off > 0xffffU) continue;
        m.code = start; m.len = std::uint16_t(count - i); m.hits = std::uint16_t(off); m.gen = 0x80000000U | (std::uint32_t(i) << 24) | C.gen;
    }

    for (const auto& pl : pendingLinks) {
        const JitLink l{pl.cmpImm, pl.subImm, pl.jmpRel, C.gen};
        const JitBlock& t = C.blocks[pl.phys >> 2];
        if (t.code && t.gen == C.gen) jitPatchLink(l, t);
        g_jit_incoming[pl.phys].push_back(l);
    }
    if (auto it = g_jit_incoming.find(phys0); it != g_jit_incoming.end())
        for (const auto& l : it->second) if (l.gen == C.gen) jitPatchLink(l, blk);
    if (std::getenv("SF3N_JIT_STATS")) {
        static std::uint64_t z[7]; z[0] += std::uint64_t(mk0 - start); z[1] += std::uint64_t(mk1 - mk0); z[2] += std::uint64_t(mk2 - mk1); z[3] += std::uint64_t(hotEnd - mk2); z[4] += std::uint64_t(mk4 - mk3); z[5] += std::uint64_t(mk5 - mk4); z[6] += std::uint64_t(count);
        static FILE* g = std::fopen("jit_tam.txt", "w"); std::rewind(g);
        std::fprintf(g, "por instruccion: prologo %.1f comprobacion %.1f cuerpo %.1f final %.1f lento %.1f salidas %.1f\n", double(z[0]) / z[6], double(z[1]) / z[6], double(z[2]) / z[6], double(z[3]) / z[6], double(z[4]) / z[6], double(z[5]) / z[6]); std::fflush(g);
    }
    if (std::getenv("SF3N_JIT_STATS")) { static FILE* f = std::fopen("jit_comp.txt", "w"); static long k = 0; ++k; if ((k & 1023) == 0) { std::fprintf(f, "compilados %ld usado %zu ultimo %08x len %d bytes %ld\n", k, C.used, pc, count, long(a.p - start)); std::fflush(f); } }
    return true;
}
#endif

void R3000Runtime::runPure(R3000PureRun& run) noexcept {
    run.executed = 0;
    if (run.budget == 0 || g_read_watch != nullptr || interruptPending()) return;
    if (g_pure_cache.size() != ram_.size() / 4U) g_pure_cache.assign(ram_.size() / 4U, PureEntry{0, 0, 0});
    PureEntry* const cache = g_pure_cache.data();
    std::uint32_t pc = state_.pc, npc = state_.next_pc, bpc = state_.branch_pc;
    bool bds = state_.branch_delay_slot;
    R3000DelayedLoadState ld = state_.load_delay, nld = state_.next_load_delay;
    std::uint32_t* const gpr = state_.gpr.data();
    std::byte* const ram = ram_.data();
    std::byte* const spad = scratchpad_.data();
    std::uint32_t idleLast = run.idle_last_pc, prev = run.prev_pc;
    std::uint64_t n = 0;
    const std::uint64_t budget = run.budget;
    const std::uint64_t* const hooks = run.hook_bits;
    const std::uint32_t rangeLo = run.range_lo, rangeHi = run.range_hi;
    const bool idleCheck = run.idle_check;
    bool resume = false;
    bool atHead = true;
#ifdef SF3_JIT
    const bool jitOn = g_jit.init();
    static std::vector<std::byte*> pages;
    static std::byte* pagesRam = nullptr;
    if (jitOn && pagesRam != ram) {
        pagesRam = ram; pages.assign(65536, nullptr);
        for (std::uint32_t pg = 0; pg < 65536U; ++pg) {
            const std::uint32_t addr = pg << 16;
            std::uint32_t phys;
            if (addr >= 0x80000000U && addr < 0xc0000000U) phys = addr & physical_address_mask;
            else if (addr < 0x20000000U) phys = addr;
            else continue;
            if (phys < ram_mirror_end) pages[pg] = ram + ramIndex(phys);
        }
    }
    if (jitOn && run.hook_gen != g_jit.hookGen) { if (std::getenv("SF3N_JIT_STATS")) { static FILE* f = std::fopen("jit_flush2.txt", "w"); std::fprintf(f, "enganches %llu -> %llu\n", (unsigned long long)g_jit.hookGen, (unsigned long long)run.hook_gen); std::fflush(f); } g_jit.hookGen = run.hook_gen; g_jit.flush(); }
#endif

    auto writeReg = [&](std::uint32_t r, std::uint32_t v) {
        if (r == 0U) return;
        gpr[r] = v;
        if (ld.valid && ld.reg == r) ld.valid = false;
    };
    auto schedule = [&](std::uint32_t r, std::uint32_t v) {
        if (r == 0U) return;
        if (ld.valid && ld.reg == r) ld.valid = false;
        nld = R3000DelayedLoadState{static_cast<std::uint8_t>(r), v, true};
    };
    auto dataPtr = [&](std::uint32_t address, std::uint32_t width) -> std::byte* {
        std::uint32_t physical = address;
        if (address >= 0x80000000U && address < 0xc0000000U) {
            physical &= physical_address_mask;
            if (address >= 0xa0000000U && physical >= scratchpad_address && physical < scratchpad_address + scratchpad_size) return nullptr;
        } else if (address >= 0x20000000U) {
            return nullptr;
        }
        if (physical < ram_mirror_end) return ram + ramIndex(physical);
        if (physical >= scratchpad_address && physical - scratchpad_address <= scratchpad_size - width) return spad + (physical - scratchpad_address);
        return nullptr;
    };
    auto rd32 = [](const std::byte* p) { std::uint32_t v; std::memcpy(&v, p, 4); return v; };
    auto rd16 = [](const std::byte* p) { std::uint16_t v; std::memcpy(&v, p, 2); return v; };
    auto wr32 = [](std::byte* p, std::uint32_t v) { std::memcpy(p, &v, 4); };
    auto wr16 = [](std::byte* p, std::uint16_t v) { std::memcpy(p, &v, 2); };

    while (n < budget) {
        const std::uint32_t ipc = pc;
        if (hooks) { const auto i = (ipc & 0x1ffffcU) >> 2; if ((hooks[i >> 6] >> (i & 63U)) & 1U) break; }
        if (ipc >= rangeLo && ipc < rangeHi) break;
        if (idleCheck && ipc < idleLast && idleLast - ipc < 256 && !bds) {

            if (run.idle_pc == nullptr) break;
            std::uint32_t now[34];
            std::memcpy(now, gpr, 32 * 4); now[32] = state_.hi; now[33] = state_.lo;
            if (ipc == *run.idle_pc && std::memcmp(now + 1, run.idle_regs + 1, 33 * 4) == 0) break;
            *run.idle_pc = ipc; std::memcpy(run.idle_regs, now, sizeof now); *run.idle_count = 0;
        }
        if ((ipc & 3U) != 0U) break;
        if (g_cov != nullptr) ++g_cov[std::size_t(g_cov_fase) * 0x80000U + ((ipc & 0x1ffffcU) >> 2)];
        const std::uint32_t fphys = ipc >= 0x80000000U && ipc < 0xc0000000U ? ipc & physical_address_mask : ipc;
        if (fphys >= ram_mirror_end) break;
#ifdef SF3_JIT
        if (jitOn && !bds && !ld.valid && !nld.valid && fphys + 4U <= ram_size) {
            if (resume) { resume = false; atHead = true; }
            JitBlock& blk = g_jit.blocks[fphys >> 2];
            const bool isHead = blk.code != nullptr && blk.gen == g_jit.gen;

            const bool isMid = !isHead && blk.code != nullptr && (blk.gen & 0x80ffffffU) == (0x80000000U | g_jit.gen);
            if (isHead || isMid) {
                if (n + blk.len <= budget) {
                    const std::uint32_t midIdx = isMid ? (blk.gen >> 24) & 0x7fU : 0U;
                    state_.pc = pc; state_.next_pc = npc; state_.branch_pc = bpc; state_.branch_delay_slot = bds;
                    state_.load_delay = ld; state_.next_load_delay = nld;
                    JitCtx ctx{&state_, ram, spad, {0, 0}, 0, 0, std::uint32_t(budget - n - blk.len), g_jit.gen, g_jit.blocks.data(), idleCheck ? 1U : 0U, prev, 0, isMid ? ((midIdx << 16) | std::uint32_t(blk.hits)) : 0U, pages.data(), run.idle_pc, run.idle_regs, run.idle_count};
                    const auto fn = reinterpret_cast<std::uint32_t (*)(JitCtx*)>(blk.code);
                    static const bool jt = std::getenv("SF3N_JIT_TIEMPO") != nullptr;
                    std::uint32_t r;
                    if (jt) {
                        static std::uint64_t ns = 0, ins = 0, calls = 0;
                        const auto t0 = std::chrono::steady_clock::now();
                        r = fn(&ctx);
                        ns += std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count());
                        ins += r;
                        if ((++calls & 0xfffff) == 0) { static FILE* f = std::fopen("jit_tiempo.txt", "w"); std::fprintf(f, "JIT %llu instrucciones, %.2f ns cada una, %.1f por llamada\n", (unsigned long long)ins, double(ns) / double(ins ? ins : 1), double(ins) / double(calls)); std::fflush(f); }
                    } else r = fn(&ctx);
                    atHead = ctx.inval != 2;
                    resume = ctx.inval == 2 || state_.load_delay.valid || state_.next_load_delay.valid;
                    if (static const bool jsy = std::getenv("SF3N_JIT_STATS") != nullptr; jsy && ctx.inval == 2) {
                        static std::unordered_map<std::uint32_t, std::uint64_t> h; static std::uint64_t k = 0;
                        ++h[state_.pc];
                        if ((++k & 0x3ffff) == 0) {
                            std::vector<std::pair<std::uint64_t, std::uint32_t>> v; for (auto& [pp, c] : h) v.push_back({c, pp});
                            std::sort(v.rbegin(), v.rend());
                            FILE* f = std::fopen("jit_salidas.txt", "w"); std::fprintf(f, "salidas %llu\n", (unsigned long long)k);
                            for (std::size_t q = 0; q < v.size() && q < 40; ++q) { std::uint32_t w = 0; std::memcpy(&w, ram + (v[q].second & 0x1ffffcU), 4); std::fprintf(f, "%08x %08x %llu sp %08x\n", v[q].second, w, (unsigned long long)v[q].first, state_.gpr[29]); }
                            std::fclose(f);
                        }
                    }
                    if (ctx.inval == 1) { if (std::getenv("SF3N_JIT_STATS")) { static FILE* f = std::fopen("jit_inval.txt", "w"); static int k = 0; if (k++ < 2000) { std::fprintf(f, "%08x\n", state_.pc); std::fflush(f); } } }
                    if (ctx.inval == 1) { JitBlock& bad = g_jit.blocks[(state_.pc & physical_address_mask) >> 2]; bad.code = nullptr; bad.hits = 0; }
                    pc = state_.pc; npc = state_.next_pc; bpc = state_.branch_pc; bds = state_.branch_delay_slot;
                    ld = state_.load_delay; nld = state_.next_load_delay;
                    if (static const bool jr = std::getenv("SF3N_JIT_STATS") != nullptr; jr) {
                        static std::uint64_t rc[8]; static std::uint64_t kr = 0;
                        int c;
                        const std::uint32_t np = state_.pc, ph = np & physical_address_mask;
                        if (ctx.inval == 2) c = 0; else if (ctx.inval == 1) c = 1;
                        else if (state_.load_delay.valid) c = 2;
                        else if (np < ctx.lastpc && ctx.lastpc - np < 256) c = 3;
                        else if (ph + 4U > ram_size || np < 0x80000000U) c = 4;
                        else { const JitBlock& t = g_jit.blocks[ph >> 2]; c = (t.code && t.gen == g_jit.gen) ? (ctx.remaining < t.len ? 5 : 6) : (t.code && (t.gen & 0x80ffffffU) == (0x80000000U | g_jit.gen)) ? 7 : 6; }
                        ++rc[c];
                        if ((++kr & 0xfffff) == 0) { static FILE* f = std::fopen("jit_vueltas.txt", "w"); std::rewind(f); std::fprintf(f, "salida %llu cambiado %llu carga %llu bucle %llu fuera %llu presupuesto %llu sinbloque %llu mitad %llu\n", (unsigned long long)rc[0], (unsigned long long)rc[1], (unsigned long long)rc[2], (unsigned long long)rc[3], (unsigned long long)rc[4], (unsigned long long)rc[5], (unsigned long long)rc[6], (unsigned long long)rc[7]); std::fflush(f); }
                    }
                    if (static const bool jv = std::getenv("SF3N_JIT_VOLCADO") != nullptr; jv) {
                        static std::uint64_t kv = 0;
                        if ((++kv & 0x3fffff) == 0) {
                            FILE* f = std::fopen("jit_code.bin", "wb"); std::fwrite(g_jit.mem, 1, g_jit.used, f); std::fclose(f);
                            f = std::fopen("jit_base.txt", "w"); std::fprintf(f, "%llx %u\n", (unsigned long long)reinterpret_cast<std::uintptr_t>(g_jit.mem), g_jit.gen); std::fclose(f);
                        }
                    }
                    if (static const bool js = std::getenv("SF3N_JIT_STATS") != nullptr; js) {
                        static std::uint64_t calls = 0, ins = 0;
                        ++calls; ins += r;
                        if ((calls & 0xfffff) == 0) { static FILE* jf = std::fopen("jit_stats.txt", "w"); std::fprintf(jf, "llamadas %llu media %.1f usado %zu gen %u\n", (unsigned long long)calls, double(ins) / double(calls), g_jit.used, g_jit.gen); std::fflush(jf); }
                    }
                    if (r > 0) { n += r; prev = ctx.lastpc; idleLast = prev; continue; }
                }
            } else if (atHead && !(blk.hits == 0xffffU && blk.gen == g_jit.gen) && (isMid || ++blk.hits >= 4)) {
                blk.hits = 0;
                if (!jitCompile(ipc, run)) { blk.code = nullptr; blk.hits = 0xffffU; blk.gen = g_jit.gen; }
            }
        }
        if (static const bool jsx = std::getenv("SF3N_JIT_STATS") != nullptr; jsx) {
            static std::uint64_t cnt[8]; static std::uint64_t tot = 0;
            int c = !atHead ? 0 : bds ? 1 : (ld.valid || nld.valid) ? 2 : 3;
            if (c == 3 && fphys + 4U <= ram_size) { const JitBlock& bk = g_jit.blocks[fphys >> 2]; c = (bk.hits == 0xffffU && bk.gen == g_jit.gen) ? 4 : (bk.code && bk.gen == g_jit.gen) ? 5 : 3; }
            ++cnt[c];
            if (c == 0) {
                static std::unordered_map<std::uint32_t, std::uint64_t> hh; static std::uint64_t kk = 0; ++hh[ipc];
                if ((++kk & 0x3fffff) == 0) {
                    std::vector<std::pair<std::uint64_t, std::uint32_t>> v; for (auto& [pp, cc] : hh) v.push_back({cc, pp});
                    std::sort(v.rbegin(), v.rend());
                    FILE* f = std::fopen("jit_nocab.txt", "w");
                    for (std::size_t q = 0; q < v.size() && q < 60; ++q) { std::uint32_t w = 0; std::memcpy(&w, ram + (v[q].second & 0x1ffffcU), 4); std::fprintf(f, "%08x %08x %llu\n", v[q].second, w, (unsigned long long)v[q].first); }
                    std::fclose(f);
                }
            }
            if ((++tot & 0xffffff) == 0) { static FILE* f = std::fopen("jit_interp.txt", "w"); std::fprintf(f, "nocabeza %llu hueco %llu carga %llu frio %llu nocompilable %llu presupuesto %llu\n", (unsigned long long)cnt[0], (unsigned long long)cnt[1], (unsigned long long)cnt[2], (unsigned long long)cnt[3], (unsigned long long)cnt[4], (unsigned long long)cnt[5]); std::fflush(f); }
        }
#endif
        const std::uint32_t ridx = ramIndex(fphys);
        const std::uint32_t instruction = rd32(ram + ridx);
        PureEntry& e = cache[ridx >> 2];
        if (e.raw != instruction || !e.valid) { e.raw = instruction; e.op = pureDecode(instruction); e.valid = 1; }

        const std::uint32_t rs = (instruction >> 21U) & 31U;
        const std::uint32_t rt = (instruction >> 16U) & 31U;
        const std::uint32_t rdr = (instruction >> 11U) & 31U;
        const std::uint32_t immediate = instruction & 0xffffU;
        const std::uint32_t simm = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(immediate)));
        const std::uint32_t left = gpr[rs];
        const std::uint32_t right = gpr[rt];
        std::byte* mem = nullptr;

#define PURE_BEGIN() do { idleLast = ipc; prev = ipc; ++n; atHead = bds; bds = false; pc = npc; npc += 4U; } while (0)
#define PURE_BRANCH(taken) do { bpc = ipc; bds = true; if (taken) npc = ipc + 4U + (simm << 2U); } while (0)
        switch (e.op) {
        case P_STOP: goto done;
        case P_SLL: PURE_BEGIN(); writeReg(rdr, right << ((instruction >> 6U) & 31U)); break;
        case P_SRL: PURE_BEGIN(); writeReg(rdr, right >> ((instruction >> 6U) & 31U)); break;
        case P_SRA: PURE_BEGIN(); writeReg(rdr, arithmeticShiftRight(right, (instruction >> 6U) & 31U)); break;
        case P_SLLV: PURE_BEGIN(); writeReg(rdr, right << (left & 31U)); break;
        case P_SRLV: PURE_BEGIN(); writeReg(rdr, right >> (left & 31U)); break;
        case P_SRAV: PURE_BEGIN(); writeReg(rdr, arithmeticShiftRight(right, left)); break;
        case P_JR: PURE_BEGIN(); bpc = ipc; bds = true; npc = left; break;
        case P_JALR: { PURE_BEGIN(); const auto target = left; writeReg(rdr, ipc + 8U); bpc = ipc; bds = true; npc = target; break; }
        case P_MFHI: PURE_BEGIN(); writeReg(rdr, state_.hi); break;
        case P_MTHI: PURE_BEGIN(); state_.hi = left; break;
        case P_MFLO: PURE_BEGIN(); writeReg(rdr, state_.lo); break;
        case P_MTLO: PURE_BEGIN(); state_.lo = left; break;
        case P_MULT: { PURE_BEGIN(); const auto bits = static_cast<std::uint64_t>(static_cast<std::int64_t>(asSigned(left)) * static_cast<std::int64_t>(asSigned(right)));
            state_.lo = static_cast<std::uint32_t>(bits); state_.hi = static_cast<std::uint32_t>(bits >> 32U); break; }
        case P_MULTU: { PURE_BEGIN(); const auto product = static_cast<std::uint64_t>(left) * right;
            state_.lo = static_cast<std::uint32_t>(product); state_.hi = static_cast<std::uint32_t>(product >> 32U); break; }
        case P_DIV: {
            PURE_BEGIN();
            const auto numerator = asSigned(left), denominator = asSigned(right);
            if (denominator == 0) { state_.lo = numerator >= 0 ? 0xffffffffU : 1U; state_.hi = left; }
            else if (left == 0x80000000U && denominator == -1) { state_.lo = 0x80000000U; state_.hi = 0U; }
            else { state_.lo = static_cast<std::uint32_t>(numerator / denominator); state_.hi = static_cast<std::uint32_t>(numerator % denominator); }
            break; }
        case P_DIVU:
            PURE_BEGIN();
            if (right == 0U) { state_.lo = 0xffffffffU; state_.hi = left; }
            else { state_.lo = left / right; state_.hi = left % right; }
            break;
        case P_ADD: { std::uint32_t v; if (addOverflows(left, right, v)) goto done; PURE_BEGIN(); writeReg(rdr, v); break; }
        case P_ADDU: PURE_BEGIN(); writeReg(rdr, left + right); break;
        case P_SUB: { std::uint32_t v; if (subtractOverflows(left, right, v)) goto done; PURE_BEGIN(); writeReg(rdr, v); break; }
        case P_SUBU: PURE_BEGIN(); writeReg(rdr, left - right); break;
        case P_AND: PURE_BEGIN(); writeReg(rdr, left & right); break;
        case P_OR: PURE_BEGIN(); writeReg(rdr, left | right); break;
        case P_XOR: PURE_BEGIN(); writeReg(rdr, left ^ right); break;
        case P_NOR: PURE_BEGIN(); writeReg(rdr, ~(left | right)); break;
        case P_SLT: PURE_BEGIN(); writeReg(rdr, asSigned(left) < asSigned(right) ? 1U : 0U); break;
        case P_SLTU: PURE_BEGIN(); writeReg(rdr, left < right ? 1U : 0U); break;
        case P_BCOND: {
            PURE_BEGIN();
            const bool ge = (rt & 1U) != 0U, link = (rt & 0x1eU) == 0x10U;
            if (link) writeReg(31U, ipc + 8U);
            PURE_BRANCH((asSigned(left) < 0) != ge);
            break; }
        case P_J: PURE_BEGIN(); bpc = ipc; bds = true; npc = (pc & 0xf0000000U) | ((instruction & 0x03ffffffU) << 2U); break;
        case P_JAL: PURE_BEGIN(); writeReg(31U, ipc + 8U); bpc = ipc; bds = true; npc = (pc & 0xf0000000U) | ((instruction & 0x03ffffffU) << 2U); break;
        case P_BEQ: PURE_BEGIN(); PURE_BRANCH(left == right); break;
        case P_BNE: PURE_BEGIN(); PURE_BRANCH(left != right); break;
        case P_BLEZ: PURE_BEGIN(); PURE_BRANCH(asSigned(left) <= 0); break;
        case P_BGTZ: PURE_BEGIN(); PURE_BRANCH(asSigned(left) > 0); break;
        case P_ADDI: { std::uint32_t v; if (addOverflows(left, simm, v)) goto done; PURE_BEGIN(); writeReg(rt, v); break; }
        case P_ADDIU: PURE_BEGIN(); writeReg(rt, left + simm); break;
        case P_SLTI: PURE_BEGIN(); writeReg(rt, asSigned(left) < asSigned(simm) ? 1U : 0U); break;
        case P_SLTIU: PURE_BEGIN(); writeReg(rt, left < simm ? 1U : 0U); break;
        case P_ANDI: PURE_BEGIN(); writeReg(rt, left & immediate); break;
        case P_ORI: PURE_BEGIN(); writeReg(rt, left | immediate); break;
        case P_XORI: PURE_BEGIN(); writeReg(rt, left ^ immediate); break;
        case P_LUI: PURE_BEGIN(); writeReg(rt, immediate << 16U); break;
        case P_MFC0: {
            PURE_BEGIN();
            const std::uint32_t value = rdr == 8U ? state_.cop0_bad_vaddr : rdr == 12U ? state_.cop0_status : rdr == 13U ? state_.cop0_cause : state_.cop0_epc;
            schedule(rt, value);
            break; }
        case P_MFC2: PURE_BEGIN(); schedule(rt, GteRuntime::readData(state_.gte, rdr)); break;
        case P_CFC2: PURE_BEGIN(); schedule(rt, GteRuntime::readControl(state_.gte, rdr)); break;
        case P_MTC2: PURE_BEGIN(); GteRuntime::writeData(state_.gte, rdr, right); break;
        case P_CTC2: PURE_BEGIN(); GteRuntime::writeControl(state_.gte, rdr, right); break;
        case P_GTE: PURE_BEGIN(); static_cast<void>(GteRuntime::executeCommand(state_.gte, instruction)); break;
        case P_LB: if (!(mem = dataPtr(left + simm, 1))) goto done; PURE_BEGIN();
            schedule(rt, static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(std::to_integer<std::uint8_t>(*mem))))); break;
        case P_LBU: if (!(mem = dataPtr(left + simm, 1))) goto done; PURE_BEGIN(); schedule(rt, std::to_integer<std::uint8_t>(*mem)); break;
        case P_LH: if (((left + simm) & 1U) != 0U || !(mem = dataPtr(left + simm, 2))) goto done; PURE_BEGIN();
            schedule(rt, static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(rd16(mem))))); break;
        case P_LHU: if (((left + simm) & 1U) != 0U || !(mem = dataPtr(left + simm, 2))) goto done; PURE_BEGIN(); schedule(rt, rd16(mem)); break;
        case P_LW: if (((left + simm) & 3U) != 0U || !(mem = dataPtr(left + simm, 4))) goto done; PURE_BEGIN(); schedule(rt, rd32(mem)); break;
        case P_LWL: case P_LWR: {
            const auto address = left + simm;
            if (!(mem = dataPtr(address & ~3U, 4))) goto done;
            PURE_BEGIN();
            const auto aligned_value = rd32(mem);
            const auto existing = ld.valid && ld.reg == rt ? ld.value : right;
            const auto amount = (address & 3U) * 8U;
            std::uint32_t value;
            if (e.op == P_LWL) value = (existing & (0x00ffffffU >> amount)) | (aligned_value << (24U - amount));
            else value = (existing & (0xffffff00U << (24U - amount))) | (aligned_value >> amount);
            schedule(rt, value);
            break; }
        case P_SB: if (!(mem = dataPtr(left + simm, 1))) goto done; PURE_BEGIN(); *mem = static_cast<std::byte>(right); break;
        case P_SH: {
            const auto address = left + simm;
            if ((address & 1U) != 0U || !(mem = dataPtr(address, 2))) goto done;
            PURE_BEGIN();
            std::uint32_t physical = address;
            if (address >= 0x80000000U && address < 0xc0000000U) physical &= physical_address_mask;
            if (physical < ram_mirror_end) { state_.pc = pc; watchWrite(state_, physical, right & 0xffffU, 2); }
            wr16(mem, static_cast<std::uint16_t>(right));
            break; }
        case P_SW: if (((left + simm) & 3U) != 0U || !(mem = dataPtr(left + simm, 4))) goto done; PURE_BEGIN();
            if (g_watch32) { std::uint32_t ph = left + simm; if (ph >= 0x80000000U && ph < 0xc0000000U) ph &= physical_address_mask; if (ph < ram_mirror_end) { state_.pc = pc; watchWrite(state_, ph, right, 4); } }
            wr32(mem, right); break;
        case P_SWL: case P_SWR: {
            const auto address = left + simm;
            if (!(mem = dataPtr(address & ~3U, 4))) goto done;
            PURE_BEGIN();
            const auto memory_value = rd32(mem);
            const auto amount = (address & 3U) * 8U;
            std::uint32_t value;
            if (e.op == P_SWL) value = (memory_value & (0xffffff00U << amount)) | (right >> (24U - amount));
            else value = (memory_value & (0x00ffffffU >> (24U - amount))) | (right << amount);
            wr32(mem, value);
            break; }
        case P_LWC2: if (((left + simm) & 3U) != 0U || !(mem = dataPtr(left + simm, 4))) goto done; PURE_BEGIN(); GteRuntime::writeData(state_.gte, rt, rd32(mem)); break;
        case P_SWC2: if (((left + simm) & 3U) != 0U || !(mem = dataPtr(left + simm, 4))) goto done; PURE_BEGIN(); wr32(mem, GteRuntime::readData(state_.gte, rt)); break;
        default: goto done;
        }
#undef PURE_BEGIN
#undef PURE_BRANCH

        if (!nld.valid) {
            if (ld.valid) { if (ld.reg != 0U) gpr[ld.reg] = ld.value; ld = {}; }
            else if (ld.reg != 0U || ld.value != 0U) ld = {};
        } else {
            if (ld.valid && ld.reg != 0U) gpr[ld.reg] = ld.value;
            ld = nld; nld = {};
        }
        gpr[0] = 0U;
    }
done:
    state_.pc = pc; state_.next_pc = npc; state_.branch_pc = bpc; state_.branch_delay_slot = bds;
    state_.load_delay = ld; state_.next_load_delay = nld;
    run.idle_last_pc = idleLast; run.prev_pc = prev; run.executed = n;
}

R3000RunResult R3000Runtime::call(
    std::uint32_t address,
    std::span<const std::uint32_t> arguments,
    std::uint64_t instruction_budget) noexcept {
    if (!beginCall(address, arguments)) {
        return {R3000StopReason::memory_fault, 0U, address, 0U};
    }

    for (std::uint64_t count = 0; count < instruction_budget; ++count) {
        if (atReturnSentinel()) {
            settleLoadDelay();
            return {R3000StopReason::returned, count, state_.pc, 0U};
        }
        auto result = step();
        if (result.reason != R3000StopReason::running) {
            result.instructions = count;
            return result;
        }
    }
    if (atReturnSentinel()) {
        settleLoadDelay();
        return {
            R3000StopReason::returned,
            instruction_budget,
            state_.pc,
            0U,
        };
    }
    return {R3000StopReason::instruction_budget, instruction_budget, state_.pc, 0U};
}

}
