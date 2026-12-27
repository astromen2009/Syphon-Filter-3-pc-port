#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace nat {

class GirMusica {
 public:
  bool carga(const std::vector<std::byte>& d) {
    lista_ = false; if (d.size() < 20 || std::memcmp(d.data(), "GMUS", 4) != 0) return false;
    std::uint32_t t[4]; std::memcpy(t, d.data() + 4, 16); std::size_t o = 20; std::vector<std::uint8_t> q[4];
    for (int i = 0; i < 4; ++i) { if (t[i] > d.size() - o) return false; q[i].resize(t[i]); std::memcpy(q[i].data(), d.data() + o, t[i]); o += t[i]; }
    if (!banco(q[0], q[1]) || !lee(q[2], ev_[0], fin_[0]) || !lee(q[3], ev_[1], fin_[1])) return false; lista_ = true; return true; }
  bool activo() const { return suena_; }
  void toca() { if (!lista_ || (suena_ && !fuera_)) return; for (auto& v : voz_) v = Voz{}; for (int c = 0; c < 16; ++c) { prog_[std::size_t(c)] = 0; dobla_[std::size_t(c)] = 0; } parte_ = 0; i_ = 0; t_ = 0; nivel_ = 1; ritmo_ = quiere_ = 1; fuera_ = false; suena_ = true; std::fill(eco_.begin(), eco_.end(), 0.f); }
  void quita() { fuera_ = true; }
  void calla() { suena_ = false; }
  void ritmo(double r) { quiere_ = std::clamp(r, 0.5, 2.0); }
  void mezcla(std::int16_t* lr, std::size_t n, double vol) {
    if (!suena_) return;
    for (std::size_t k = 0; k < n; ++k) {
      ritmo_ += (quiere_ - ritmo_) * 0.00003; t_ += ritmo_ / porTic_; pasa();
      double L = 0, R = 0, eL = 0, eR = 0;
      for (auto& v : voz_) { if (!v.m) continue; const auto& x = v.m->x; std::size_t p = std::size_t(v.p);
        if (p + 1 >= x.size()) { if (v.m->bucle < 0) { v.m = nullptr; continue; } v.p -= double(x.size() - 1 - std::size_t(v.m->bucle)); p = std::size_t(std::max(0.0, v.p)); if (p + 1 >= x.size()) { v.m = nullptr; continue; } }
        const double f = v.p - double(p), s = (x[p] * (1 - f) + x[p + 1] * f) * v.env, a = s * v.l, b = s * v.r; L += a; R += b; if (v.eco) { eL += a; eR += b; }
        v.p += v.paso; if (v.suelta && (v.env -= v.baja) <= 0) v.m = nullptr; }
      if ((par_ = !par_)) { ecoL_ = eL; ecoR_ = eR; } else reverb((eL + ecoL_) * 0.5, (eR + ecoR_) * 0.5);
      if (fuera_ && (nivel_ -= 1.0 / 88200.0) <= 0) { suena_ = false; return; }
      const double g = kNivel * nivel_ * vol; lr[2 * k] = corta(lr[2 * k] + (L + salL_ * kEco) * g); lr[2 * k + 1] = corta(lr[2 * k + 1] + (R + salR_ * kEco) * g); } }

 private:
  static constexpr double kNivel = 0.30, kEco = 0.25; static constexpr int kVoces = 24;
  struct Mues { std::vector<std::int16_t> x; int bucle = -1; };
  struct Tono { int modo, vol, pan, centro, fino, mn, mx, suelta; std::size_t vag; };
  struct Prog { int vol = 0, pan = 64; std::vector<Tono> t; };
  struct Ev { std::uint32_t t; std::uint8_t q, c, a, b; };
  struct Voz { const Mues* m = nullptr; double p = 0, paso = 1, l = 0, r = 0, env = 1, baja = 0; bool suelta = false, eco = false; int canal = 0, nota = 0; std::uint32_t orden = 0; };
  static std::int16_t corta(double v) { return std::int16_t(std::clamp(v, -32768.0, 32767.0)); }

  bool banco(const std::vector<std::uint8_t>& h, const std::vector<std::uint8_t>& b) {
    if (h.size() < 32 + 2048 + 512) return false; auto u16 = [&](std::size_t o) { return int(h[o] | h[o + 1] << 8); }; const int np = u16(18), nv = u16(22); if (np < 1 || nv < 1 || nv > 254 || h.size() < std::size_t(32 + 2048 + 512 * np + 512)) return false;
    mues_.assign(std::size_t(nv) + 1, Mues{}); std::size_t o = 0; for (int i = 1; i <= nv; ++i) { const std::size_t k = std::size_t(u16(std::size_t(32 + 2048 + 512 * np + 2 * i))) * 8; if (o + k > b.size()) return false; adpcm(b.data() + o, k, mues_[std::size_t(i)]); o += k; }
    progs_.assign(128, Prog{}); int q = 0;
    for (int p = 0; p < 128 && q < np; ++p) { const std::uint8_t* c = &h[std::size_t(32 + 16 * p)]; if (!c[0] || c[0] > 16) continue; Prog& P = progs_[std::size_t(p)]; P.vol = c[1]; P.pan = c[4];
      for (int t = 0; t < c[0]; ++t) { const std::size_t w = std::size_t(32 + 2048 + 512 * q + 32 * t); const int v = u16(w + 22); if (v < 1 || v > nv) continue; P.t.push_back({h[w + 1], h[w + 2], h[w + 3], h[w + 4], h[w + 5], h[w + 6], h[w + 7], u16(w + 18) & 31, std::size_t(v)}); }
      ++q; }
    return true; }
  static void adpcm(const std::uint8_t* d, std::size_t n, Mues& m) {
    static constexpr int A[5] = {0, 60, 115, 98, 122}, B[5] = {0, 0, -52, -55, -60}; int h1 = 0, h2 = 0;
    for (std::size_t o = 0; o + 16 <= n; o += 16) { const int s = d[o] & 15, f = std::min(4, d[o] >> 4); const std::uint8_t fl = d[o + 1]; if (fl & 4) m.bucle = int(m.x.size());
      for (int i = 0; i < 28; ++i) { int v = d[o + 2 + std::size_t(i / 2)]; v = i & 1 ? v >> 4 : v & 15; if (v > 7) v -= 16; v = ((v << 12) >> (s > 12 ? 9 : s)) + ((h1 * A[f] + h2 * B[f] + 32) >> 6); v = std::clamp(v, -32768, 32767); m.x.push_back(std::int16_t(v)); h2 = h1; h1 = v; }
      if (fl & 1) { if (!(fl & 2)) m.bucle = -1; break; } } }

  bool lee(const std::vector<std::uint8_t>& s, std::vector<Ev>& ev, std::uint32_t& fin) {
    ev.clear(); if (s.size() < 12) return false; const int res = s[0] << 8 | s[1], us = s[2] << 16 | s[3] << 8 | s[4]; if (!res || !us) return false; porTic_ = us * 1e-6 * 44100.0 / res;
    std::size_t o = 11; std::uint32_t t = 0; int st = 0; auto b = [&] { return o < s.size() ? int(s[o++]) : 0; };
    while (o < s.size()) { std::uint32_t d = 0; int x; do { x = b(); d = d << 7 | std::uint32_t(x & 127); } while (x & 128 && o < s.size()); t += d; if (o < s.size() && s[o] & 128) st = b();
      if (st == 0xff) { const int k = b(); if (k == 0x51) { o += 3; continue; } break; }
      const int q = st >> 4, a = b(), c = q == 12 || q == 13 ? 0 : b(); if (q == 8) ev.push_back({t, 9, std::uint8_t(st & 15), std::uint8_t(a), 0}); else if (q == 9 || q == 12 || q == 14) ev.push_back({t, std::uint8_t(q), std::uint8_t(st & 15), std::uint8_t(a), std::uint8_t(c)}); }
    fin = t; return fin > 0 && !ev.empty(); }
  void pasa() {
    for (;;) { const auto& E = ev_[std::size_t(parte_)]; while (i_ < E.size() && E[i_].t <= t_) haz(E[i_++]); if (t_ < fin_[std::size_t(parte_)]) return; t_ -= fin_[std::size_t(parte_)]; parte_ = 1; i_ = 0; } }
  void haz(const Ev& e) {
    const auto c = std::size_t(e.c); if (e.q == 12) { prog_[c] = e.a; return; }
    if (e.q == 14) { dobla_[c] = (e.a | e.b << 7) - 8192; return; }
    if (!e.b) { for (auto& v : voz_) if (v.m && !v.suelta && v.canal == e.c && v.nota == e.a) v.suelta = true; return; }
    const Prog& P = progs_[std::size_t(prog_[c] & 127)];
    for (const auto& t : P.t) { if (e.a < t.mn || e.a > t.mx) continue;
      Voz* m = &voz_[0]; for (auto& v : voz_) { if (!v.m) { m = &v; break; } if ((v.suelta && !m->suelta) || (v.suelta == m->suelta && v.orden < m->orden)) m = &v; }
      double l = 16383.0 * e.b / 127.0 * P.vol / 127.0 * t.vol / 127.0, r = l; auto pan = [&](int p) { if (p < 64) r = r * p / 63.0; else l = l * (127 - p) / 63.0; }; pan(t.pan); pan(P.pan);
      l = l * l / 16383.0; r = r * r / 16383.0;
      const int s = t.suelta; *m = Voz{&mues_[t.vag], 0.0, std::pow(2.0, (e.a - t.centro + t.fino / 128.0) / 12.0), l / 16384.0, r / 16384.0, 1.0, s <= 11 ? 8.0 * double(1 << (11 - s)) / 32768.0 : 8.0 / 32768.0 / double(1u << (s - 11)), false, (t.modo & 4) != 0, e.c, e.a, ++orden_}; } }

  void reverb(double inL, double inR) {
    static constexpr int kT = 0xade0 / 2; static constexpr double V = 1.0 / 32768.0;
    if (eco_.size() != std::size_t(kT)) eco_.assign(std::size_t(kT), 0.f); auto ix = [&](int a) { int q = (pos_ + a) % kT; return std::size_t(q < 0 ? q + kT : q); };
    auto M = [&](int a) { return double(eco_[ix(a)]); }; auto W = [&](int a, double v) { eco_[ix(a)] = float(std::clamp(v, -32768.0, 32767.0)); };
    constexpr double iir = 0x6000 * V, c1 = 0x5000 * V, c2 = 0x4c00 * V, c3 = (0xb800 - 65536) * V, c4 = (0xbc00 - 65536) * V, wall = (0xc000 - 65536) * V, a1 = 0x6000 * V, a2 = 0x5c00 * V;
    constexpr int d1 = 0x1a5 * 4, d2 = 0x139 * 4;
    auto muro = [&](int m, int d, double in) { const double q = M(m * 4 - 1); W(m * 4, (in + M(d * 4) * wall - q) * iir + q); }; inL = -inL; inR = -inR;
    muro(0x15ba, 0x11c0, inL); muro(0x11bb, 0x0dc3, inR); muro(0x0dc0, 0x05c1, inL); muro(0x09c1, 0x09c2, inR);
    double l = c1 * M(0x14c2 * 4) + c2 * M(0x11bc * 4) + c3 * M(0x0bc4 * 4) + c4 * M(0x0a00 * 4), r = c1 * M(0x10bd * 4) + c2 * M(0x0dc1 * 4) + c3 * M(0x07c1 * 4) + c4 * M(0x06cd * 4);
    auto paso = [&](double x, int m, int d, double a) { const double q = M(m * 4 - d); x -= a * q; W(m * 4, x); return x * a + q; };
    l = paso(paso(l, 0x05c0, d1, a1), 0x0274, d2, a2); r = paso(paso(r, 0x041a, d1, a1), 0x013a, d2, a2); salL_ = l; salR_ = r; pos_ = (pos_ + 1) % kT; }

  std::vector<Mues> mues_; std::vector<Prog> progs_; std::array<std::vector<Ev>, 2> ev_; std::array<std::uint32_t, 2> fin_{1, 1}; std::array<Voz, kVoces> voz_{}; std::array<int, 16> prog_{}, dobla_{};
  std::vector<float> eco_; double porTic_ = 35.0, t_ = 0, nivel_ = 1, ritmo_ = 1, quiere_ = 1, ecoL_ = 0, ecoR_ = 0, salL_ = 0, salR_ = 0; std::size_t i_ = 0; std::uint32_t orden_ = 0; int parte_ = 0, pos_ = 0; bool lista_ = false, suena_ = false, fuera_ = false, par_ = false;
};

}
