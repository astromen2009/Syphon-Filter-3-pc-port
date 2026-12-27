#pragma once

#include "geometria.hpp"
#include "mapa.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace editor {

constexpr double kVistaMax = 3000;
constexpr double kParedCerca = 250;
constexpr double kSitioJugador = 160;
constexpr double kAlturasVista[2] = {115, 160};
constexpr double kAlturasCuerpo[2] = {60, 110};

inline bool esCaja(const Objeto& o) { return o.claseId == 0x48; }
inline int miraDe(const Objeto& o) { return (anguloJuego(o.rumbo) + (esCaja(o) ? 2048 : 0)) & 4095; }
inline double radianes(int a) { return a * 2.0 * 3.14159265358979 / 4096.0; }

struct Obstaculos {
  double p[3]{};
  std::vector<std::array<float, 9>> t;
};
inline Obstaculos obstaculos(const Mapa& m, const std::int32_t suelo[3], double radio, int menosObjeto = -1) {
  Obstaculos r;
  for (int k = 0; k < 3; ++k) r.p[k] = suelo[k];
  const double arriba = -(r.p[1] + 165), abajo = -(r.p[1] + 55);
  auto poner = [&](const float* a, const float* b, const float* c) {
    if (std::min({a[1], b[1], c[1]}) > abajo || std::max({a[1], b[1], c[1]}) < arriba) return;
    if (std::min({a[0], b[0], c[0]}) > r.p[0] + radio || std::max({a[0], b[0], c[0]}) < r.p[0] - radio) return;
    if (std::min({a[2], b[2], c[2]}) > r.p[2] + radio || std::max({a[2], b[2], c[2]}) < r.p[2] - radio) return;
    const double e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    const double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l < 1e-6 || std::fabs(n[1]) > 0.6 * l) return;
    r.t.push_back({a[0], a[1], a[2], b[0], b[1], b[2], c[0], c[1], c[2]});
  };
  for (const auto& t : m.triSel) {
    if (t.dueno >= 0) { if (!t.suelo) continue; }
    else {
      const int i = -1 - t.dueno;
      const auto& o = m.objetos[std::size_t(i)];
      if (i == menosObjeto || o.quitado || !(esCaja(o) || (esDecorado(o) && !esLuz(o)))) continue;
    }
    poner(t.a, t.b, t.c);
  }
  for (const auto& w : m.geo.muros)
    for (const auto& c : carasMuro(w)) {
      float v[4][3];
      for (int q = 0; q < 4; ++q) for (int k = 0; k < 3; ++k) v[q][k] = c.v[q][k];
      poner(v[0], v[1], v[2]); poner(v[1], v[3], v[2]);
    }
  return r;
}

inline double libre(const Obstaculos& ob, int mira, const double (&alturas)[2], double* normal = nullptr) {
  const double d[3] = {std::sin(radianes(mira)), 0, std::cos(radianes(mira))};
  double mejor = kVistaMax;
  for (const double h : alturas) {
    const double o[3] = {ob.p[0], -(ob.p[1] + h), ob.p[2]};
    for (const auto& t : ob.t) {
      const double k = rayoTri(o, d, &t[0], &t[3], &t[6]);
      if (k <= 0 || k >= mejor) continue;
      mejor = k;
      if (!normal) continue;
      const double e1[3] = {t[3] - t[0], t[4] - t[1], t[5] - t[2]}, e2[3] = {t[6] - t[0], t[7] - t[1], t[8] - t[2]};
      normal[0] = e1[1] * e2[2] - e1[2] * e2[1]; normal[1] = e1[0] * e2[1] - e1[1] * e2[0];
      if (normal[0] * d[0] + normal[1] * d[2] > 0) { normal[0] = -normal[0]; normal[1] = -normal[1]; }
    }
  }
  return mejor;
}

inline double paredDelante(const Mapa& m, const std::int32_t suelo[3], int mira) {
  const auto ob = obstaculos(m, suelo, kParedCerca + 50);
  return std::min({libre(ob, mira, kAlturasVista), libre(ob, mira + 64, kAlturasVista), libre(ob, mira - 64, kAlturasVista)});
}

inline int miraDespejada(const Mapa& m, const std::int32_t suelo[3], bool caja, int menosObjeto = -1) {
  constexpr int N = 32;
  const auto ob = obstaculos(m, suelo, kVistaMax, menosObjeto);
  std::array<double, N> d;
  int recta = -1;
  double mejorRecta = kSitioJugador + 90;
  for (int i = 0; i < N; ++i) {
    double n[2]{};
    d[std::size_t(i)] = libre(ob, i * 4096 / N, caja ? kAlturasCuerpo : kAlturasVista, n);
    if (!caja || d[std::size_t(i)] > kSitioJugador) continue;
    const int a = anguloJuego(std::atan2(n[0], n[1]));
    const double l = libre(ob, a, kAlturasCuerpo);
    if (l > mejorRecta) { mejorRecta = l; recta = a; }
  }
  if (recta >= 0) return recta;
  int mejor = 0;
  double mv = -1;
  for (int i = 0; i < N; ++i) {
    double v = 1e9, media = 0;
    for (int k = -4; k <= 4; ++k) {
      const double x = d[std::size_t((i + k + N) % N)];
      if (k >= -1 && k <= 1) v = std::min(v, x);
      media += x / 9;
    }
    v += media * 0.25;
    if (v > mv + 1e-6) { mv = v; mejor = i; }
  }
  return mejor * 4096 / N;
}

inline std::array<bool, 4> ladosLibres(const Mapa& m, const std::int32_t suelo[3], int mira, int menosObjeto = -1) {
  std::array<bool, 4> r{};
  const auto ob = obstaculos(m, suelo, kSitioJugador + 50, menosObjeto);
  for (int q = 0; q < 4; ++q) {
    const int a = mira + 1024 * q;
    double ys = 0;
    int sala = -1;
    r[std::size_t(q)] = libre(ob, a, kAlturasCuerpo) >= kSitioJugador &&
                        sueloBajo(m, suelo[0] + 110 * std::sin(radianes(a)), suelo[1], suelo[2] + 110 * std::cos(radianes(a)), ys, sala) && std::fabs(ys - suelo[1]) < 75;
  }
  return r;
}

}
