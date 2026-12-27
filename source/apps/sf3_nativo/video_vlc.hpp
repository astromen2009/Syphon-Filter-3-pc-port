#pragma once
#include <bit>
#include <cstdint>
#include <vector>

struct PortVlc {

  std::uint32_t at = 0, v1 = 0, a0 = 0, a1 = 0, a2 = 0, a3 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, t8 = 0, t9 = 0;
  bool gte_used = false; std::uint32_t gte30 = 0;
  std::uint32_t out_addr = 0;
  std::vector<std::uint16_t> out;
  const char* why = "";

  template <class Rd32>
  bool run(std::uint32_t a0_in, std::uint32_t a1_in, Rd32&& rd32, const std::uint8_t* spad, std::size_t spadN) {
    out.clear(); gte_used = false;
    auto lw = [&](std::uint32_t a, std::uint32_t& v) { return rd32(a, v); };
    auto rot = [](std::uint32_t x) { return (x << 16) | (x >> 16); };
    auto lh = [&](std::uint32_t addr, std::uint32_t& v) {
      const std::uint32_t off = addr - 0x1f800000u;
      if (off + 2 > spadN || (off & 1u)) return false;
      v = std::uint32_t(std::int32_t(std::int16_t(std::uint16_t(spad[off] | (spad[off + 1] << 8)))));
      return true;
    };
    std::uint32_t v0 = 0;
    a0 = a0_in; a1 = a1_in;
    if (a0 == 0) { why = "continuacion (a0 = 0)"; return false; }
    t6 = 0x80119d14u;
    if (!lw(t6, t4)) { why = "lectura"; return false; }
    a3 = 0x1f800000u;
    t4 <<= 1;
    t4 += a1;
    if (!lw(a0, t0) || !lw(a0 + 4, t3) || !lw(a0 + 8, v0) || !lw(a0 + 12, v1) || !lw(a0 + 16, a2)) { why = "lectura"; return false; }
    t2 = t7 = t8 = t9 = 0;
    v0 = rot(v0); v1 = rot(v1);
    out_addr = a1;
    out.push_back(std::uint16_t(t0)); out.push_back(std::uint16_t(t0 >> 16));
    a1 += 4; a0 += 0x14;
    t0 &= 0xffffu; t0 <<= 2; t5 = a1 + t0;
    at = (t3 >> 16) ^ 3u;
    t3 &= 0x3fu; t3 <<= 10;
    if (at == 0) { why = "version 3"; return false; }
    t0 = (v0 >> 22) | t3;
    t1 = 10;
    const std::size_t kMax = 0x20000;
    for (;;) {

    emit:
      if (out.size() >= kMax) { why = "salida enorme"; return false; }
      out.push_back(std::uint16_t(t0)); a1 += 2;
      v0 = v0 << (t1 & 31u);
      at = v1 >> ((0u - t1) & 31u);
      v0 |= at;
      t2 += t1;
      at = t2 - 32u;
      v1 = v1 << (t1 & 31u);
      if (std::int32_t(at) >= 0) {
        t2 -= 32u;
        at = 0u - t2;
        t0 = a2 << 16; a2 = a2 >> 16; a2 |= t0;
        const bool nz = at != 0;
        at = a2 >> (at & 31u);
        if (!nz) at = 0;
        v1 = a2 << (t2 & 31u);
        if (!lw(a0, a2)) { why = "lectura"; return false; }
        v0 |= at;
        a0 += 4;
      }

      at = v0 << 1;
      if (std::int32_t(v0) < 0) {
        const std::uint32_t c = at; at = v0 << 2;
        if (std::int32_t(c) < 0) {
          t1 = 3; t0 = 1;
          if (std::int32_t(at) >= 0) goto emit;
          t0 = 0x3ff; goto emit;
        }

        t0 = 0xfe00u;
        if (out.size() >= kMax) { why = "salida enorme"; return false; }
        out.push_back(std::uint16_t(t0)); a1 += 2;
        t0 = v0 << 2;

        t0 >>= 22;
        at = t0 ^ 0x1ffu;
        {
          const bool fin = at == 0;
          at = a1 - t4;
          if (fin) break;
          const bool lleno = std::int32_t(at) >= 0;
          t0 |= t3;
          if (lleno) { why = "bufer lleno (continuacion)"; return false; }
          t1 = 12; goto emit;
        }
      }
      {
        const std::uint32_t c = at; at = v0 << 2;
        if (std::int32_t(c) < 0) {
          const std::uint32_t c2 = at; at = v0 << 3;
          if (std::int32_t(c2) < 0) {
            t1 = 4; t0 = 0x401;
            if (std::int32_t(at) >= 0) goto emit;
            t0 = 0x7ff; goto emit;
          }

          t1 = 5;
          const std::uint32_t c3 = at; at = v0 << 4;
          if (std::int32_t(c3) < 0) {
            t0 = 0x801;
            if (std::int32_t(at) >= 0) goto emit;
            t0 = 0xbff; goto emit;
          }
          t0 = 2;
          if (std::int32_t(at) >= 0) goto emit;
          t0 = 0x3fe; goto emit;
        }

        const std::uint32_t c2 = at; at = v0 << 3;
        if (std::int32_t(c2) < 0) {
          at >>= 30;
          const bool z = at == 0;
          at = v0 >> 25;
          if (z) {
            at = v0 >> 22; at &= 0x1eu; at += a3;
            if (!lh(at + 0x180u, t0)) { why = "tabla"; return false; }
            t1 = 9; goto emit;
          }
          at &= 0xeu; at += a3;
          if (!lh(at + 0x19cu, t0)) { why = "tabla"; return false; }
          t1 = 6; goto emit;
        }

        gte_used = true; gte30 = v0;
        const std::uint32_t lzc = std::uint32_t(std::countl_zero(v0 ^ ((v0 & 0x80000000u) ? 0xffffffffu : 0u)));
        at = v0 >> 26; at -= 1u;
        const bool esc = at == 0;
        t1 = lzc;
        if (esc) {
          t0 = v0 >> 10; t0 &= 0xffffu; t1 = 22; goto emit;
        }
        const bool neg = std::int32_t(at) < 0;
        at = v0 << (t1 & 31u);
        if (!neg) {
          at >>= 27; at &= 0xeu; t0 = t1 - 3u; t0 <<= 4; at += t0; at += a3;
          if (!lh(at, t0)) { why = "tabla"; return false; }
          t1 += 4; goto emit;
        }

        t0 = t1 - 6u;
        const bool le = std::int32_t(t0) <= 0;
        t0 <<= 6;
        if (le) {
          at >>= 26; at &= 0x1eu; at += a3;
          if (!lh(at + 0x20u, t0)) { why = "tabla"; return false; }
          t1 = 11; goto emit;
        }
        at >>= 25; at &= 0x3eu; at += t0; at += a3;
        if (!lh(at, t0)) { why = "tabla"; return false; }
        t1 += 6; goto emit;
      }
    }

    t0 = 0xfe00u;
    for (;;) {
      at = a1 - t5;
      if (std::int32_t(at) >= 0) break;
      if (out.size() >= kMax) { why = "salida enorme"; return false; }
      out.push_back(std::uint16_t(t0)); a1 += 2;
    }
    return true;
  }
};
