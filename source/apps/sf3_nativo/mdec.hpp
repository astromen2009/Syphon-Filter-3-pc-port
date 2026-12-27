#pragma once

#include "sf/psx/machine.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <array>
#include <cstdint>
#include <deque>
#include <vector>

class SoftMdec final : public sf::psx::GpuMmio {
 public:
  class InPort final : public sf::psx::DmaPort {
   public:
    explicit InPort(SoftMdec& m) : m_(m) {}
    bool dmaRequest() const noexcept override { return true; }
    bool readDmaWord(std::uint32_t&) noexcept override { return false; }
    bool writeDmaWord(std::uint32_t v) noexcept override { m_.writeData(v); return true; }
   private:
    SoftMdec& m_;
  };
  class OutPort final : public sf::psx::DmaPort {
   public:
    explicit OutPort(SoftMdec& m) : m_(m) {}
    bool dmaRequest() const noexcept override { return !m_.outEmpty(); }
    bool readDmaWord(std::uint32_t& v) noexcept override {
      if (m_.outEmpty()) { v = 0; return true; }
      v = m_.outPop(); return true;
    }
    bool writeDmaWord(std::uint32_t) noexcept override { return false; }
   private:
    SoftMdec& m_;
  };

  InPort in{*this};
  OutPort out{*this};
  std::uint64_t frames = 0, blocks = 0;

  std::uint32_t readGpu(std::uint32_t offset) noexcept override {
    if (offset == 0) {
      if (outEmpty()) return 0;
      return outPop();
    }
    std::uint32_t s = 0;
    if (outEmpty()) s |= 1u << 31;
    if (remaining_ > 0 || !outEmpty()) s |= 1u << 29;
    if (enable_in_ && remaining_ > 0) s |= 1u << 28;
    if (enable_out_ && !outEmpty()) s |= 1u << 27;
    s |= (depth_ & 3u) << 25;
    if (signed_) s |= 1u << 24;
    if (bit15_) s |= 1u << 23;
    s |= remaining_ ? ((remaining_ - 1) & 0xffffu) : 0xffffu;
    return s;
  }

  void writeGpu(std::uint32_t offset, std::uint32_t value) noexcept override {
    if (offset == 0) { writeData(value); return; }
    if (value & (1u << 31)) {
      remaining_ = 0; cmd_ = 0; params_.clear(); out_.clear(); out_head_ = 0;
    }
    enable_in_ = (value >> 30) & 1u;
    enable_out_ = (value >> 29) & 1u;
  }

 private:
  bool outEmpty() const noexcept { return out_head_ >= out_.size(); }
  std::uint32_t outPop() noexcept { const std::uint32_t v = out_[out_head_++]; if (out_head_ >= out_.size()) { out_.clear(); out_head_ = 0; } return v; }
  void writeData(std::uint32_t w) {
    if (remaining_ == 0) {
      cmd_ = w >> 29;
      depth_ = (w >> 27) & 3u;
      signed_ = (w >> 26) & 1u;
      bit15_ = (w >> 25) & 1u;
      params_.clear();
      switch (cmd_) {
        case 1: remaining_ = w & 0xffffu; break;
        case 2: color_quant_ = w & 1u; remaining_ = color_quant_ ? 32 : 16; break;
        case 3: remaining_ = 32; break;
        default: remaining_ = 0; break;
      }
      if (remaining_ == 0 && cmd_ == 1) finish();
      return;
    }
    params_.push_back(w);
    if (--remaining_ == 0) finish();
  }

  void finish() {
    if (cmd_ == 2) {
      for (int i = 0; i < 64; ++i) qt_y_[i] = std::uint8_t(params_[i / 4] >> ((i & 3) * 8));
      if (color_quant_)
        for (int i = 0; i < 64; ++i) qt_c_[i] = std::uint8_t(params_[16 + i / 4] >> ((i & 3) * 8));
    } else if (cmd_ == 3) {
      for (int i = 0; i < 64; ++i) scale_[i] = std::int16_t(params_[i / 2] >> ((i & 1) * 16));
    } else if (cmd_ == 1) {
      decodeSelect();
      ++frames;
    }
    params_.clear();
  }

  static int signed10(int v) { return (v & 0x200) ? v - 0x400 : v; }

  bool decodeBlock(std::array<int, 64>& blk, const std::uint8_t* qt) {
    blk.fill(0);
    std::uint16_t n;
    do {
      if (pos_ >= half_.size()) return false;
      n = half_[pos_++];
    } while (n == 0xfe00);
    int k = 0;
    const int q = (n >> 10) & 0x3f;
    int val = signed10(n & 0x3ff) * qt[0];
    for (;;) {
      if (q == 0) val = signed10(n & 0x3ff) * 2;
      val = std::clamp(val, -0x400, 0x3ff);
      if (q > 0) blk[zagzig()[k]] = val; else blk[k] = val;
      if (pos_ >= half_.size()) break;
      n = half_[pos_++];
      k += ((n >> 10) & 0x3f) + 1;
      if (k > 63) break;
      val = (signed10(n & 0x3ff) * qt[k] * q + 4) / 8;
    }
    idct(blk);
    return true;
  }

  void idct(std::array<int, 64>& blk) const {
    std::array<std::int64_t, 64> tmp{};
    for (int x = 0; x < 8; ++x)
      for (int y = 0; y < 8; ++y) {
        std::int64_t sum = 0;
        for (int z = 0; z < 8; ++z) sum += std::int64_t(blk[y + z * 8]) * scale_[x + z * 8];
        tmp[x + y * 8] = (sum + 0x8000) >> 16;
      }
    for (int x = 0; x < 8; ++x)
      for (int y = 0; y < 8; ++y) {
        std::int64_t sum = 0;
        for (int z = 0; z < 8; ++z) sum += tmp[y + z * 8] * scale_[x + z * 8];
        blk[x + y * 8] = int((sum + 0x8000) >> 16);
      }
  }

  static const std::array<int, 64>& zagzig() {
    static const std::array<int, 64> t = [] {
      static const int zz[64] = {0,  1,  5,  6,  14, 15, 27, 28, 2,  4,  7,  13, 16, 26, 29, 42,
                                 3,  8,  12, 17, 25, 30, 41, 43, 9,  11, 18, 24, 31, 40, 44, 53,
                                 10, 19, 23, 32, 39, 45, 52, 54, 20, 22, 33, 38, 46, 51, 55, 60,
                                 21, 34, 37, 47, 50, 56, 59, 61, 35, 36, 48, 49, 57, 58, 62, 63};
      std::array<int, 64> r{};
      for (int i = 0; i < 64; ++i) r[zz[i]] = i;
      return r;
    }();
    return t;
  }

  void decodeStream() {
    half_.clear();
    for (auto w : params_) { half_.push_back(std::uint16_t(w)); half_.push_back(std::uint16_t(w >> 16)); }
    pos_ = 0;
    const bool color = depth_ >= 2;
    std::array<int, 64> cr{}, cb{}, y{};
    std::vector<std::uint8_t> bytes;
    while (pos_ < half_.size()) {
      if (color) {
        std::array<int, 16 * 16 * 3> rgb{};
        if (!decodeBlock(cr, qt_c_.data()) || !decodeBlock(cb, qt_c_.data())) break;
        bool ok = true;
        for (int b = 0; b < 4 && ok; ++b) {
          if (!decodeBlock(y, qt_y_.data())) { ok = false; break; }
          const int xx = (b & 1) * 8, yy = (b >> 1) * 8;
          for (int py = 0; py < 8; ++py)
            for (int px = 0; px < 8; ++px) {
              double R0, B0;
              if (smooth_chroma_) {

                const double fx = (px + xx) * 0.5 - 0.25, fy = (py + yy) * 0.5 - 0.25;
                const int ix = std::clamp(int(std::floor(fx)), 0, 7), iy = std::clamp(int(std::floor(fy)), 0, 7);
                const int jx = std::min(ix + 1, 7), jy = std::min(iy + 1, 7);
                const double ax = std::clamp(fx - ix, 0.0, 1.0), ay = std::clamp(fy - iy, 0.0, 1.0);
                auto lerp2 = [&](const std::array<int, 64>& c) {
                  const double t = c[ix + iy * 8] * (1 - ax) + c[jx + iy * 8] * ax;
                  const double b2 = c[ix + jy * 8] * (1 - ax) + c[jx + jy * 8] * ax;
                  return t * (1 - ay) + b2 * ay;
                };
                R0 = lerp2(cr); B0 = lerp2(cb);
              } else {
                const int ci = ((px + xx) >> 1) + ((py + yy) >> 1) * 8;
                R0 = cr[ci]; B0 = cb[ci];
              }
              const int G = int(std::lround(-0.3437 * B0 - 0.7143 * R0)), R = int(std::lround(1.402 * R0)), B = int(std::lround(1.772 * B0));
              const int Y = y[px + py * 8];
              auto c = [&](int v) { v = std::clamp(v, -128, 127); return signed_ ? v & 0xff : (v + 128) & 0xff; };
              const int o = ((px + xx) + (py + yy) * 16) * 3;
              rgb[o] = c(Y + R); rgb[o + 1] = c(Y + G); rgb[o + 2] = c(Y + B);
            }
        }
        if (!ok) break;
        ++blocks;
        if (depth_ == 2) {
          for (int i = 0; i < 16 * 16 * 3; ++i) bytes.push_back(std::uint8_t(rgb[i]));
        } else {
          for (int i = 0; i < 256; ++i) {
            const std::uint16_t p = std::uint16_t((rgb[i * 3] >> 3) | ((rgb[i * 3 + 1] >> 3) << 5) |
                                                  ((rgb[i * 3 + 2] >> 3) << 10) | (bit15_ ? 0x8000 : 0));
            bytes.push_back(std::uint8_t(p)); bytes.push_back(std::uint8_t(p >> 8));
          }
        }
      } else {
        if (!decodeBlock(y, qt_y_.data())) break;
        ++blocks;
        auto c = [&](int v) { v = std::clamp(v, -128, 127); return signed_ ? v & 0xff : (v + 128) & 0xff; };
        if (depth_ == 1) for (int i = 0; i < 64; ++i) bytes.push_back(std::uint8_t(c(y[i])));
        else for (int i = 0; i < 64; i += 2) bytes.push_back(std::uint8_t((c(y[i]) >> 4) | ((c(y[i + 1]) >> 4) << 4)));
      }
    }
    while (bytes.size() % 4) bytes.push_back(0);
    for (std::size_t i = 0; i < bytes.size(); i += 4)
      out_.push_back(std::uint32_t(bytes[i]) | std::uint32_t(bytes[i + 1]) << 8 | std::uint32_t(bytes[i + 2]) << 16 |
                     std::uint32_t(bytes[i + 3]) << 24);
  }

 public:
  double last_ms = 0, sum_ms = 0, max_ms = 0; std::uint64_t timed = 0, check_ok = 0, check_bad = 0; std::FILE* log = nullptr;
 private:
  void decodeSelect() {
    static const int modo = [] { if (const char* e = std::getenv("SF3N_MDEC_VIEJO"); e && std::atoi(e)) return 1;
                                 if (const char* e = std::getenv("SF3N_MDEC_COMPROBAR"); e && std::atoi(e)) return 2; return 0; }();
    const auto t0 = std::chrono::steady_clock::now();
    if (modo == 1) decodeStream();
    else if (modo == 0) decodeFast();
    else {
      const std::size_t base = out_.size();
      decodeFast();
      std::vector<std::uint32_t> rapido(out_.begin() + std::ptrdiff_t(base), out_.end());
      out_.resize(base);
      decodeStream();
      const bool igual = rapido.size() == out_.size() - base && std::equal(rapido.begin(), rapido.end(), out_.begin() + std::ptrdiff_t(base));
      ++(igual ? check_ok : check_bad);
      if (!igual || (check_ok % 100) == 1) std::fprintf(log ? log : stderr, "port mdec: comprobar: %llu iguales, %llu distintos\n", (unsigned long long)check_ok, (unsigned long long)check_bad);
    }
    last_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); sum_ms += last_ms; max_ms = std::max(max_ms, last_ms); ++timed;
    if (log && (timed % 200) == 0) { std::fprintf(log, "port mdec: %llu cuadros, media %.2f ms, peor %.2f ms por cuadro (%s)\n", (unsigned long long)timed, sum_ms / 200.0, max_ms, modo == 1 ? "viejo" : modo == 2 ? "comprobar" : "rapido"); sum_ms = 0; max_ms = 0; }
  }

  static int roundAway(double v) {
    const long long t = (long long)v;
    const double fr = v - double(t);
    if (fr >= 0.5) return int(t + 1);
    if (fr <= -0.5) return int(t - 1);
    return int(t);
  }

  struct ChromaTap { int a, b, c, d; double ax, ax1, ay, ay1; };
  static const std::array<ChromaTap, 256>& chromaTaps() {
    static const std::array<ChromaTap, 256> t = [] {
      std::array<ChromaTap, 256> r{};
      for (int py = 0; py < 16; ++py)
        for (int px = 0; px < 16; ++px) {
          const double fx = px * 0.5 - 0.25, fy = py * 0.5 - 0.25;
          const int ix = std::clamp(int(std::floor(fx)), 0, 7), iy = std::clamp(int(std::floor(fy)), 0, 7);
          const int jx = std::min(ix + 1, 7), jy = std::min(iy + 1, 7);
          const double ax = std::clamp(fx - ix, 0.0, 1.0), ay = std::clamp(fy - iy, 0.0, 1.0);
          r[std::size_t(px + py * 16)] = {ix + iy * 8, jx + iy * 8, ix + jy * 8, jx + jy * 8, ax, 1 - ax, ay, 1 - ay};
        }
      return r;
    }();
    return t;
  }

  struct Coefs { std::uint8_t nz; std::uint8_t pos[64]; std::int16_t val[64]; };

  bool parseBlock(Coefs& b, const std::uint8_t* qt) {
    int nz = 0;
    std::uint16_t n;
    do {
      if (pos_ >= half_.size()) return false;
      n = half_[pos_++];
    } while (n == 0xfe00);
    int k = 0;
    const int q = (n >> 10) & 0x3f;
    int v = signed10(n & 0x3ff) * qt[0];
    const auto& zz = zagzig();
    for (;;) {
      if (q == 0) v = signed10(n & 0x3ff) * 2;
      v = std::clamp(v, -0x400, 0x3ff);
      const int p = q > 0 ? zz[std::size_t(k)] : k;
      if (v != 0) { b.pos[nz] = std::uint8_t(p); b.val[nz] = std::int16_t(v); ++nz; }
      if (pos_ >= half_.size()) break;
      n = half_[pos_++];
      k += ((n >> 10) & 0x3f) + 1;
      if (k > 63) break;
      v = (signed10(n & 0x3ff) * qt[k] * q + 4) / 8;
    }
    b.nz = std::uint8_t(nz);
    return true;
  }

  void transform(const Coefs& b, int* blk) const {
    std::int64_t acc[64] = {};
    for (int i = 0; i < b.nz; ++i) {
      const int y = b.pos[i] & 7, z = b.pos[i] >> 3; const std::int64_t bv = b.val[i];
      const std::int16_t* sc = &scale_[std::size_t(z * 8)];
      std::int64_t* a = &acc[y * 8];
      for (int x = 0; x < 8; ++x) a[x] += bv * sc[x];
    }
    std::int64_t tmp[64]; bool fila[8] = {};
    for (int i = 0; i < 64; ++i) { tmp[i] = (acc[i] + 0x8000) >> 16; if (tmp[i]) fila[i >> 3] = true; }
    std::int64_t acc2[64] = {};
    for (int z = 0; z < 8; ++z) {
      if (!fila[z]) continue;
      const std::int16_t* sc = &scale_[std::size_t(z * 8)];
      for (int y = 0; y < 8; ++y) {
        const std::int64_t tv = tmp[y + z * 8];
        if (!tv) continue;
        std::int64_t* a = &acc2[y * 8];
        for (int x = 0; x < 8; ++x) a[x] += tv * sc[x];
      }
    }
    for (int i = 0; i < 64; ++i) blk[i] = int((acc2[i] + 0x8000) >> 16);
  }

  void buildMacro(const Coefs* bl, std::uint32_t* dst) const {
    auto c = [&](int v) { v = std::clamp(v, -128, 127); return signed_ ? v & 0xff : (v + 128) & 0xff; };
    alignas(16) std::uint8_t bytes[16 * 16 * 3];
    auto emit = [&](std::size_t nbytes) {
      for (std::size_t i = 0; i < nbytes; i += 4)
        *dst++ = std::uint32_t(bytes[i]) | std::uint32_t(bytes[i + 1]) << 8 | std::uint32_t(bytes[i + 2]) << 16 | std::uint32_t(bytes[i + 3]) << 24;
    };
    int y[64];
    if (depth_ >= 2) {
      int cr[64], cb[64];
      transform(bl[0], cr); transform(bl[1], cb);
      const auto& taps = chromaTaps();
      int Gc[256], Rc[256], Bc[256];
      for (int i = 0; i < 256; ++i) {
        double R0, B0;
        if (smooth_chroma_) {
          const ChromaTap& tp = taps[std::size_t(i)];
          const double t1 = cr[tp.a] * tp.ax1 + cr[tp.b] * tp.ax;
          const double b1 = cr[tp.c] * tp.ax1 + cr[tp.d] * tp.ax;
          R0 = t1 * tp.ay1 + b1 * tp.ay;
          const double t2 = cb[tp.a] * tp.ax1 + cb[tp.b] * tp.ax;
          const double b2 = cb[tp.c] * tp.ax1 + cb[tp.d] * tp.ax;
          B0 = t2 * tp.ay1 + b2 * tp.ay;
        } else {
          const int ci = ((i & 15) >> 1) + ((i >> 4) >> 1) * 8;
          R0 = cr[ci]; B0 = cb[ci];
        }
        Gc[i] = roundAway(-0.3437 * B0 - 0.7143 * R0); Rc[i] = roundAway(1.402 * R0); Bc[i] = roundAway(1.772 * B0);
      }
      std::uint8_t rgb[256 * 3];
      for (int b = 0; b < 4; ++b) {
        transform(bl[2 + b], y);
        const int xx = (b & 1) * 8, yy = (b >> 1) * 8;
        for (int py = 0; py < 8; ++py)
          for (int px = 0; px < 8; ++px) {
            const int i = (px + xx) + (py + yy) * 16;
            const int Y = y[px + py * 8];
            rgb[i * 3] = std::uint8_t(c(Y + Rc[i])); rgb[i * 3 + 1] = std::uint8_t(c(Y + Gc[i])); rgb[i * 3 + 2] = std::uint8_t(c(Y + Bc[i]));
          }
      }
      if (depth_ == 2) { std::memcpy(bytes, rgb, sizeof rgb); emit(768); }
      else {
        for (int i = 0; i < 256; ++i) {
          const std::uint16_t p = std::uint16_t((rgb[i * 3] >> 3) | ((rgb[i * 3 + 1] >> 3) << 5) | ((rgb[i * 3 + 2] >> 3) << 10) | (bit15_ ? 0x8000 : 0));
          bytes[2 * i] = std::uint8_t(p); bytes[2 * i + 1] = std::uint8_t(p >> 8);
        }
        emit(512);
      }
    } else {
      transform(bl[0], y);
      if (depth_ == 1) { for (int i = 0; i < 64; ++i) bytes[i] = std::uint8_t(c(y[i])); emit(64); }
      else { for (int i = 0; i < 64; i += 2) bytes[i / 2] = std::uint8_t((c(y[i]) >> 4) | ((c(y[i + 1]) >> 4) << 4)); emit(32); }
    }
  }

  struct Pool {
    std::vector<std::thread> th; std::mutex mu; std::condition_variable cv, done;
    std::function<void(int, int)> job; std::uint64_t gen = 0; int pending = 0, parts = 0; bool quit = false;
    explicit Pool(int n) {
      for (int t = 0; t < n; ++t) th.emplace_back([this, t] {
        std::uint64_t seen = 0;
        for (;;) {
          std::unique_lock<std::mutex> lk(mu);
          cv.wait(lk, [&] { return quit || gen != seen; });
          if (quit) return;
          seen = gen; auto j = job; const int p = parts; lk.unlock();
          j(t + 1, p);
          lk.lock(); if (--pending == 0) done.notify_one();
        }
      });
    }
    ~Pool() { { std::lock_guard<std::mutex> lk(mu); quit = true; } cv.notify_all(); for (auto& t : th) t.join(); }
    void run(int nparts, const std::function<void(int, int)>& f) {
      { std::lock_guard<std::mutex> lk(mu); job = f; parts = nparts; pending = int(th.size()); ++gen; }
      cv.notify_all();
      f(0, nparts);
      std::unique_lock<std::mutex> lk(mu); done.wait(lk, [&] { return pending == 0; });
    }
  };
  static int helperThreads() {
    static const int n = [] {
      if (const char* e = std::getenv("SF3N_MDEC_HILOS")) return std::clamp(std::atoi(e), 0, 7);
      const int hw = int(std::thread::hardware_concurrency());
      return std::clamp(hw / 2 - 1, 0, 3);
    }();
    return n;
  }

  std::vector<Coefs> coefs_;
  std::unique_ptr<Pool> pool_;

  void decodeFast() {
    half_.resize(params_.size() * 2);
    for (std::size_t i = 0; i < params_.size(); ++i) { half_[2 * i] = std::uint16_t(params_[i]); half_[2 * i + 1] = std::uint16_t(params_[i] >> 16); }
    pos_ = 0;
    const bool color = depth_ >= 2;
    const int per = color ? 6 : 1;

    std::size_t nmb = 0;
    coefs_.resize(std::max<std::size_t>(coefs_.size(), 64));
    while (pos_ < half_.size()) {
      if (coefs_.size() < (nmb + 1) * per) coefs_.resize((nmb + 1) * per * 2);
      Coefs* b = &coefs_[nmb * per];
      bool ok = true;
      for (int i = 0; i < per && ok; ++i) ok = parseBlock(b[i], i < 2 && color ? qt_c_.data() : qt_y_.data());
      if (!ok) break;
      ++nmb;
    }
    blocks += nmb;

    const std::size_t words = depth_ == 2 ? 192 : depth_ == 3 ? 128 : depth_ == 1 ? 16 : 8;
    const std::size_t base = out_.size();
    out_.resize(base + nmb * words);
    std::uint32_t* o = out_.data() + base;
    const int hilos = helperThreads();
    if (hilos > 0 && nmb >= 96) {
      if (!pool_) pool_ = std::make_unique<Pool>(hilos);
      const Coefs* cb = coefs_.data();
      pool_->run(hilos + 1, [&, cb, o, nmb, per, words](int part, int parts) {
        const std::size_t a = nmb * std::size_t(part) / std::size_t(parts), z = nmb * std::size_t(part + 1) / std::size_t(parts);
        for (std::size_t m = a; m < z; ++m) buildMacro(cb + m * per, o + m * words);
      });
    } else {
      for (std::size_t m = 0; m < nmb; ++m) buildMacro(coefs_.data() + m * per, o + m * words);
    }
  }

  bool smooth_chroma_ = [] { const char* e = std::getenv("SF3N_MDEC_PS1"); return !(e && std::atoi(e) != 0); }();
  std::uint32_t cmd_ = 0, depth_ = 0, remaining_ = 0;
  bool signed_ = false, bit15_ = false, color_quant_ = false, enable_in_ = false, enable_out_ = false;
  std::vector<std::uint32_t> params_;
  std::vector<std::uint16_t> half_;
  std::size_t pos_ = 0;
  std::vector<std::uint32_t> out_; std::size_t out_head_ = 0;
  std::array<std::uint8_t, 64> qt_y_{}, qt_c_{};
  std::array<std::int16_t, 64> scale_{};
};
