#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace nat {

using LanzaV3 = std::array<double, 3>;

inline LanzaV3 lanzaTiro(const LanzaV3& de, const LanzaV3& a) {
  const double dx = a[0] - de[0], dy = a[1] - de[1], dz = a[2] - de[2]; double dist = std::hypot(dx, dz); const double h = dist;
  const double e = double(0x019a1000) - dy * double(0x5100); double disc = e - 4.0 * dist * dist, raiz = 0.0;
  if (disc >= 0.0) raiz = std::sqrt(disc); else dist = std::sqrt(std::max(0.0, e / 4.0));
  const double ang = std::atan2(double(0x1440) - raiz, std::max(1.0, 2.0 * dist)), c = std::cos(ang) * 72.0, s = std::sin(ang) * 72.0;
  if (h < 1.0) return {0.0, dy > 0 ? 72.0 : -72.0, 0.0};
  return {dx / h * c, s, dz / h * c};
}

class LanzaFuego {
 public:
  static constexpr int kN = 72, kSuelo = 9;
  struct Eslabon { bool vivo = false, ancho = false; LanzaV3 p{}, v{}, blanco{}, normal{}; };
  struct Fuego { std::uint32_t id = 0; LanzaV3 p{}; };
  struct Juego {
    std::function<bool(std::uint32_t, const LanzaV3&)> prendeSuelo;
    std::function<void(std::uint32_t)> quitaSuelo, apagaSuelo;
    std::function<void(const LanzaV3&)> toca;
  };
  std::array<Eslabon, kN> esl{}; std::array<Fuego, kSuelo> suelo{};
  bool quema = false; int ind = 0; std::uint32_t paso_n = 0;

  bool activo() const { if (quema) return true; for (const auto& e : esl) if (e.vivo) return true; for (const auto& f : suelo) if (f.id) return true; return false; }
  void fuera() { *this = LanzaFuego{}; }
  void enciende() { quema = true; }
  void apaga(const Juego& J) { quema = false; for (auto& f : suelo) if (f.id) { J.apagaSuelo(f.id); f = Fuego{}; } }

  void paso(const LanzaV3& boca, const LanzaV3& blanco, const LanzaV3& normal, double piso, const Juego& J) {
    ++paso_n;
    if (quema) { auto& n = esl[std::size_t(ind)]; n = Eslabon{true, false, boca, lanzaTiro(boca, blanco), blanco, normal}; ind = (ind + 1) % kN; }
    for (int i = 0; i < kN; ++i) { auto& e = esl[std::size_t(i)]; if (!e.vivo) continue;
      e.v[1] -= 2.0; const double abajo = std::min(piso, e.blanco[1]);
      if (e.v[1] < 0.0 && e.p[1] < abajo + (e.ancho && e.blanco[1] < piso ? 1.0 : 0.0)) { cae(i, abajo, J); continue; }
      const double hv = std::hypot(e.v[0], e.v[2]) * 0.5, hd = std::hypot(e.p[0] - e.blanco[0], e.p[2] - e.blanco[2]), dy = std::fabs(e.p[1] - e.blanco[1]);
      if (hd <= std::max(hv, 1.0) && dy < std::max(48.0, std::fabs(e.v[1]))) {
        const auto& n = e.normal; const double nn = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
        if (nn > 0.01) { const double d = 2.0 * (e.v[0] * n[0] + e.v[1] * n[1] + e.v[2] * n[2]) / nn; if (d < 0) for (int c = 0; c < 3; ++c) e.v[std::size_t(c)] -= d * n[std::size_t(c)]; }
        e.normal = {}; e.ancho = true; for (double& x : e.v) x *= 0.25; }
      for (int c = 0; c < 3; ++c) e.p[std::size_t(c)] += e.v[std::size_t(c)];
      J.toca({e.p[0] + e.v[0] * 0.5, e.p[1] + e.v[1] * 0.5, e.p[2] + e.v[2] * 0.5}); }
  }

 private:
  void cae(int i, double piso, const Juego& J) {
    auto& e = esl[std::size_t(i)]; e.vivo = false; if (!quema || (i & 7)) return; auto& f = suelo[std::size_t(i >> 3)];
    if (f.id) J.quitaSuelo(f.id);
    f = Fuego{0x6000u | std::uint32_t(i >> 3) | ((paso_n & 0x7fu) << 4), {e.p[0], piso, e.p[2]}}; if (!J.prendeSuelo(f.id, f.p)) f = Fuego{}; }
};

class LanzaSonidos {
 public:
  bool carga(const std::string& dir) {
    if (leido_) return ok_; leido_ = true; ok_ = lee(dir + "/LANZA_PRENDE.wav", s_[0]) && lee(dir + "/LANZA_ARDE.wav", s_[1]) && lee(dir + "/LANZA_APAGA.wav", s_[2]); return ok_; }
  void enciende() { if (!ok_) return; c_[0] = Canal{&s_[0], 0.0, 0.5, 0.5, false}; c_[1] = Canal{&s_[1], 0.0, 0.0, 0.67, false}; }
  void apaga() { if (!ok_) return; c_[0].fuera = c_[1].fuera = true; c_[2] = Canal{&s_[2], 0.0, 0.34, 0.34, false}; }
  void calla() { for (auto& c : c_) c = Canal{}; }
  bool activo() const { return c_[0].s || c_[1].s || c_[2].s; }
  void mezcla(std::int16_t* lr, std::size_t n, double vol) {
    for (std::size_t i = 0; i < n; ++i) { double x = 0;
      for (int k = 0; k < 3; ++k) { auto& c = c_[std::size_t(k)]; if (!c.s) continue; const auto& v = c.s->v; std::size_t p = std::size_t(c.p);
        if (p + 1 >= v.size()) { if (k != 1) { c.s = nullptr; continue; } c.p = double(kBucle) + (c.p - double(v.size() - 1)); p = std::size_t(c.p); }
        const double t = c.p - double(p); x += (v[p] * (1.0 - t) + v[p + 1] * t) * c.q; c.p += c.s->hz / 44100.0;
        if (c.fuera) { if ((c.q -= c.tope / 1800.0) <= 0) c.s = nullptr; } else if (c.q < c.tope) c.q = std::min(c.tope, c.q + c.tope / 16000.0); }
      for (int m = 0; m < 2; ++m) lr[2 * i + std::size_t(m)] = std::int16_t(std::clamp(lr[2 * i + std::size_t(m)] + x * vol, -32768.0, 32767.0)); } }

 private:
  static constexpr std::size_t kBucle = 6608;
  struct Son { double hz = 0; std::vector<std::int16_t> v; }; struct Canal { const Son* s = nullptr; double p = 0, q = 0, tope = 0; bool fuera = false; };
  static bool lee(const std::string& f, Son& s) {
    std::FILE* h = std::fopen(f.c_str(), "rb"); if (!h) return false; std::vector<unsigned char> d; unsigned char b[4096]; for (std::size_t n; (n = std::fread(b, 1, sizeof b, h)) > 0 && d.size() < (8u << 20);) d.insert(d.end(), b, b + n); std::fclose(h);
    auto u = [&](std::size_t o) { std::uint32_t v = 0; if (o + 4 <= d.size()) std::memcpy(&v, d.data() + o, 4); return v; };
    if (d.size() < 44 || std::memcmp(d.data(), "RIFF", 4) != 0) return false; bool fmt = false;
    for (std::size_t o = 12; o + 8 <= d.size();) { const std::size_t n = u(o + 4);
      if (!std::memcmp(d.data() + o, "fmt ", 4)) { fmt = (u(o + 8) >> 16) == 1u && (u(o + 20) >> 16) == 16u; s.hz = double(u(o + 12)); }
      else if (!std::memcmp(d.data() + o, "data", 4)) { const std::size_t k = std::min(n, d.size() - o - 8) / 2; s.v.resize(k); if (k) std::memcpy(s.v.data(), d.data() + o + 8, k * 2); }
      o += 8 + n + (n & 1u); }
    return fmt && s.hz > 1000 && s.v.size() > kBucle + 100; }
  std::array<Son, 3> s_{}; std::array<Canal, 3> c_{}; bool leido_ = false, ok_ = false;
};

}
