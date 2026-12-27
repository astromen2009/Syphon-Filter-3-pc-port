#pragma once

#include "mapa.hpp"
#include "texturas.hpp"

#include <fstream>
#include <set>
#include <sstream>

namespace editor {

constexpr int kCasillaMuro = 240;
constexpr int kFundidoMax = 2000;
constexpr int kMaxSecciones = 30;
constexpr int kMaxVerticesSec = 128;

inline const char* nombreEstado(EstadoCara e) {
  switch (e) {
    case EstadoCara::Normal: return "Como en el juego";
    case EstadoCara::Atravesable: return "Atravesable";
    case EstadoCara::Invisible: return "Invisible";
    case EstadoCara::Solida: return "Sólida";
    case EstadoCara::Quitada: return "Quitada";
    default: return "?";
  }
}

inline constexpr std::array<std::uint8_t, 3> kColorNegro{70, 70, 78};
inline constexpr std::array<std::uint8_t, 3> kColorTextura{205, 150, 90};
inline std::array<std::uint8_t, 3> colorEstado(EstadoCara e) {
  switch (e) {
    case EstadoCara::Atravesable: return {60, 220, 120};
    case EstadoCara::Invisible: return {190, 110, 255};
    case EstadoCara::Solida: return {255, 170, 60};
    case EstadoCara::Quitada: return {255, 80, 70};
    default: return {150, 178, 255};
  }
}

enum class Alcance { Cara, Superficie, Pieza, Sala };

inline void normalCara(const Cara& c, double n[3]) {
  double e1[3], e2[3];
  for (int k = 0; k < 3; ++k) { e1[k] = c.v[1][k] - c.v[0][k]; e2[k] = c.v[2][k] - c.v[0][k]; }

  n[0] = -(e1[1] * e2[2] - e1[2] * e2[1]); n[1] = -(e1[2] * e2[0] - e1[0] * e2[2]); n[2] = -(e1[0] * e2[1] - e1[1] * e2[0]);
  const double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
  for (int k = 0; k < 3; ++k) n[k] = l > 1e-9 ? n[k] / l : 0;
}

inline std::uint32_t palabraNormal(const double n[3]) {
  std::uint32_t w = 0;
  for (int k = 0; k < 3; ++k) w |= std::uint32_t(std::uint8_t(std::int8_t(std::lround(64 * n[k])))) << (8 * k);
  return w;
}

inline std::vector<std::int32_t> expandir(const Mapa& m, std::int32_t cara, Alcance hasta) {
  std::vector<std::int32_t> out;
  if (cara < 0 || cara >= std::int32_t(m.caras.size())) return out;
  const Cara& c0 = m.caras[std::size_t(cara)];
  const std::int32_t ini = m.primeraCara[std::size_t(c0.sala)], fin = m.primeraCara[std::size_t(c0.sala) + 1];
  if (hasta == Alcance::Sala) { for (std::int32_t i = ini; i < fin; ++i) out.push_back(i); return out; }
  using P = std::array<int, 3>;
  auto punto = [](const float* v) { return P{int(v[0]), int(v[1]), int(v[2])}; };
  auto puntos = [&](const Cara& c) { std::set<P> s; for (int k = 0; k < c.n; ++k) s.insert(punto(c.v[k])); return s; };
  std::vector<bool> dentro(std::size_t(fin - ini), false);
  std::vector<std::int32_t> cola{cara};
  dentro[std::size_t(cara - ini)] = true;
  if (hasta == Alcance::Superficie || hasta == Alcance::Pieza) {
    std::map<P, std::vector<std::int32_t>> en;
    for (std::int32_t i = ini; i < fin; ++i) for (const auto& p : puntos(m.caras[std::size_t(i)])) en[p].push_back(i);
    double n0[3];
    normalCara(c0, n0);
    auto mismoPlano = [&](const Cara& c) {
      double n[3];
      normalCara(c, n);
      if (std::fabs(n[0] * n0[0] + n[1] * n0[1] + n[2] * n0[2]) < 0.985) return false;
      for (int k = 0; k < c.n; ++k) {
        double d = 0;
        for (int e = 0; e < 3; ++e) d += (c.v[k][e] - c0.v[0][e]) * n0[e];
        if (std::fabs(d) > 12) return false;
      }
      return true;
    };
    for (std::size_t q = 0; q < cola.size(); ++q)
      for (const auto& p : puntos(m.caras[std::size_t(cola[q])]))
        for (const auto i : en[p]) {
          if (dentro[std::size_t(i - ini)] || (hasta == Alcance::Superficie && !mismoPlano(m.caras[std::size_t(i)]))) continue;
          dentro[std::size_t(i - ini)] = true;
          cola.push_back(i);
        }
  }

  std::set<std::set<P>> sitios;
  float caja[6]{1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f};
  for (const auto i : cola) { sitios.insert(puntos(m.caras[std::size_t(i)])); for (int k = 0; k < m.caras[std::size_t(i)].n; ++k) ampliar(caja, m.caras[std::size_t(i)].v[k][0], m.caras[std::size_t(i)].v[k][1], m.caras[std::size_t(i)].v[k][2]); }
  const bool adorno = hasta == Alcance::Pieza && caja[3] - caja[0] < 1200 && caja[4] - caja[1] < 1200 && caja[5] - caja[2] < 1200;
  for (std::int32_t i = ini; i < fin; ++i) {
    const Cara& c = m.caras[std::size_t(i)];
    if (dentro[std::size_t(i - ini)]) continue;
    bool va = sitios.count(puntos(c)) != 0;
    if (!va && adorno && !c.material && c.choca) {
      va = true;
      for (int k = 0; k < c.n && va; ++k) for (int e = 0; e < 3; ++e) va = va && c.v[k][e] >= caja[e] - 40 && c.v[k][e] <= caja[3 + e] + 40;
    }
    if (va) { dentro[std::size_t(i - ini)] = true; cola.push_back(i); }
  }
  std::sort(cola.begin(), cola.end());
  return cola;
}

inline EstadoCara estadoUtil(const Cara& c, EstadoCara e) {
  if (e == EstadoCara::Atravesable) return !c.choca ? EstadoCara::Normal : c.material ? e : EstadoCara::Quitada;
  if (e == EstadoCara::Invisible) return !c.material ? EstadoCara::Normal : c.choca ? e : EstadoCara::Quitada;
  if (e == EstadoCara::Solida) return c.choca || !c.material ? EstadoCara::Normal : e;
  if (e == EstadoCara::Quitada) return c.material || c.choca ? e : EstadoCara::Normal;
  return EstadoCara::Normal;
}
inline void ponerEstadoCaras(Mapa& m, const std::vector<std::int32_t>& caras, EstadoCara e) {
  for (const auto i : caras) {
    const Cara& c = m.caras[std::size_t(i)];
    const EstadoCara u = estadoUtil(c, e);
    if (u == EstadoCara::Normal) m.geo.caras.erase(c.clave()); else m.geo.caras[c.clave()] = u;
  }
}

inline void rehacerSalas(Mapa& m) {
  for (std::size_t i = 0; i < m.salas.size(); ++i) geometriaSala(m, i);
  juntar(m);
}

struct CaraMuro {
  std::int16_t v[4][3];
  double n[3];
  int nv = 4;
  bool detras = false;
  std::uint8_t uv[4][2]{};
  std::uint32_t modoUv = 0;
};

struct Corte { double f0, f1; int p0, p1; };
inline std::vector<Corte> cortar(int px, double largo, double tope, std::initializer_list<int> tamanos) {
  std::vector<Corte> v;
  if (tamanos.size() == 0) {
    const int n = std::max(1, int(std::ceil(largo / tope - 1e-6)));
    for (int i = 0; i < n; ++i) {
      const int a = int(std::lround(double(px) * i / n)), b = int(std::lround(double(px) * (i + 1) / n));
      v.push_back({double(i) / n, double(i + 1) / n, std::min(a, px - 1), std::clamp(b, std::min(a, px - 1) + 1, px)});
    }
    return v;
  }
  for (int p = 0; p < px;) {
    int t = 0;
    for (const int x : tamanos) if (!t && x <= px - p && largo * x / px <= tope + 1e-6) t = x;
    if (!t) return {};
    v.push_back({double(p) / px, double(p + t) / px, p, p + t});
    p += t;
  }
  return v;
}

inline void rejillaPiel(std::vector<CaraMuro>& out, const Piel& p, const double o[3], const double d[3], const double b[3], const double n[3], int nx, int ny, double tope, bool detras) {
  const double ld = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) / nx, lb = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]) / ny;
  const bool tumbado = p.orient & 1;
  const int pd = tumbado ? p.h : p.w, pb = tumbado ? p.w : p.h;
  const std::initializer_list<int> enU{32, 16}, enV{64, 32}, nada{};
  auto cd = cortar(pd, ld, tope, tumbado ? enV : enU), cb = cortar(pb, lb, tope, tumbado ? enU : enV);
  const auto td = cortar(pd, ld, tope, nada), tb = cortar(pb, lb, tope, nada);
  auto cuesta = [&](std::size_t x, std::size_t y, int cara) { x *= std::size_t(nx); y *= std::size_t(ny); return x * y * std::size_t(cara) + (x + 1) * (y + 1) * 8; };
  const bool cuadrados = !cd.empty() && !cb.empty() && cuesta(cd.size(), cb.size(), 16) <= cuesta(td.size(), tb.size(), 32);
  if (!cuadrados) { cd = td; cb = tb; }
  for (int j = 0; j < ny; ++j)
    for (const auto& y : cb)
      for (int i = 0; i < nx; ++i)
        for (const auto& x : cd) {

          double e[4][3];
          std::uint8_t uv[4][2];
          int lado[4];
          for (int q = 0; q < 4; ++q) {
            const double fx = (i + (q & 1 ? x.f1 : x.f0)) / nx, fy = (j + (q & 2 ? y.f1 : y.f0)) / ny;
            for (int k = 0; k < 3; ++k) e[q][k] = o[k] + d[k] * fx + b[k] * fy;

            const Corte &cu = tumbado ? y : x, &cv = tumbado ? x : y;
            const bool finU = bool(tumbado ? q & 2 : q & 1) != bool(p.orient & 2), finV = bool(tumbado ? q & 1 : q & 2) != bool(p.orient & 4);
            const int u0 = p.orient & 2 ? p.w - cu.p1 : cu.p0, v0 = p.orient & 4 ? p.h - cv.p1 : cv.p0;
            uv[q][0] = std::uint8_t(p.u + (finU ? u0 + cu.p1 - cu.p0 - 1 : u0));
            uv[q][1] = std::uint8_t(p.v + (finV ? v0 + cv.p1 - cv.p0 - 1 : v0));
            lado[q] = int(finU) | int(finV) << 1;
          }
          auto cara = [&](const int* orden, int nv, std::uint32_t modo) {
            CaraMuro c{};
            c.nv = nv; c.detras = detras; c.modoUv = modo;
            for (int q = 0; q < nv; ++q) { for (int k = 0; k < 3; ++k) c.v[q][k] = std::int16_t(std::lround(e[orden[q]][k])); std::memcpy(c.uv[q], uv[orden[q]], 2); }
            std::memcpy(c.n, n, sizeof c.n);
            double e1[3], e2[3];
            for (int k = 0; k < 3; ++k) { e1[k] = c.v[1][k] - c.v[0][k]; e2[k] = c.v[2][k] - c.v[0][k]; }
            const double cr = (e1[1] * e2[2] - e1[2] * e2[1]) * n[0] + (e1[2] * e2[0] - e1[0] * e2[2]) * n[1] + (e1[0] * e2[1] - e1[1] * e2[0]) * n[2];
            if (cr >= 0) return false;
            out.push_back(c);
            return true;
          };
          if (cuadrados) {
            const int du = (tumbado ? y : x).p1 - (tumbado ? y : x).p0, dv = (tumbado ? x : y).p1 - (tumbado ? x : y).p0;
            for (const int alReves : {0, 1}) {
              int orden[4]{};
              for (int q = 0; q < 4; ++q) for (int k = 0; k < 4; ++k) if (lado[k] == (q ^ alReves)) orden[q] = k;
              if (cara(orden, 4, (du == 16 ? 0x800u : 0u) | (dv == 32 ? 0x100u : 0u) | (alReves ? 0x200u : 0u))) break;
            }
          } else {
            static const int tr[2][2][3] = {{{0, 1, 2}, {0, 2, 1}}, {{1, 3, 2}, {1, 2, 3}}};
            for (const auto& t : tr) if (!cara(t[0], 3, 0)) cara(t[1], 3, 0);
          }
        }
}

inline std::vector<CaraMuro> carasMuro(const Muro& w) {
  std::vector<CaraMuro> out;
  for (int k = 0; k < 3; ++k) if (std::abs(w.a[k]) > 32000 || std::abs(w.b[k]) > 32000) return out;
  if (w.alto < 20 || w.alto > 4000) return out;
  const double arriba = -double(std::max(w.a[1], w.b[1]) + w.alto), abajo = -double(std::min(w.a[1], w.b[1]) - 20);
  const double casilla = w.seVe() && !w.choca ? 1e9 : kCasillaMuro;
  if (w.textura) {
    const Piel& p = w.piel;
    if (p.w < 1 || p.h < 1 || p.u < 0 || p.v < 0 || p.u + p.w > 256 || p.v + p.h > 256 || p.pag < 0 || p.pag > 31 || p.fila < 0 || p.fila > 31 || p.orient < 0 || p.orient > 7 ||
        p.nx < 1 || p.ny < 1 || p.nx > kMaxVeces || p.ny > kMaxVeces) return out;
    const double alto[3] = {0, abajo - 16 - arriba, 0};

    auto lado = [&](double x0, double z0, double x1, double z1, int nx, bool detras) {
      const double l = std::hypot(x1 - x0, z1 - z0), o[3] = {x0, arriba, z0}, d[3] = {x1 - x0, 0, z1 - z0}, n[3] = {(z1 - z0) / l, 0, -(x1 - x0) / l};
      rejillaPiel(out, p, o, d, alto, n, nx, p.ny, casilla, detras);
    };
    if (!w.caja) {
      if (std::hypot(double(w.b[0] - w.a[0]), double(w.b[2] - w.a[2])) < 20) return out;
      lado(w.a[0], w.a[2], w.b[0], w.b[2], p.nx, false);
      if (w.choca || !p.agujeros) lado(w.b[0], w.b[2], w.a[0], w.a[2], p.nx, true);
      return out;
    }
    const double lx = std::abs(w.b[0] - w.a[0]), lz = std::abs(w.b[2] - w.a[2]), cx = (w.a[0] + w.b[0]) / 2.0, cz = (w.a[2] + w.b[2]) / 2.0;
    if (lx < 20 || lz < 20) return out;
    const double r = (w.giro & 4095) * 2.0 * 3.14159265358979 / 4096.0, co = std::cos(r), se = std::sin(r);
    double e[4][2] = {{-lx / 2, -lz / 2}, {lx / 2, -lz / 2}, {lx / 2, lz / 2}, {-lx / 2, lz / 2}};
    for (auto& q : e) {
      const double x = cx + co * q[0] + se * q[1], z = cz - se * q[0] + co * q[1];
      q[0] = x; q[1] = z;
      if (std::fabs(x) > 32700 || std::fabs(z) > 32700) return {};
    }
    const int nz = std::clamp(int(std::lround(p.nx * lz / lx)), 1, kMaxVeces);
    for (int q = 0; q < 4; ++q) lado(e[q][0], e[q][1], e[(q + 1) & 3][0], e[(q + 1) & 3][1], q & 1 ? nz : p.nx, false);
    const double o[3] = {e[3][0], arriba, e[3][1]}, d[3] = {e[2][0] - e[3][0], 0, e[2][1] - e[3][1]}, b[3] = {e[0][0] - e[3][0], 0, e[0][1] - e[3][1]}, n[3] = {0, -1, 0};
    rejillaPiel(out, p, o, d, b, n, p.nx, nz, casilla, false);
    return out;
  }

  auto rejilla = [&](const double o[3], const double u[3], const double v[3], const double n[3]) {
    const int nu = std::max(1, int(std::ceil(std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]) / casilla - 1e-6)));
    const int nv = std::max(1, int(std::ceil(std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) / casilla - 1e-6)));
    for (int j = 0; j < nv; ++j)
      for (int i = 0; i < nu; ++i) {
        CaraMuro c{};
        for (int q = 0; q < 4; ++q)
          for (int k = 0; k < 3; ++k) c.v[q][k] = std::int16_t(std::lround(o[k] + u[k] * (i + (q & 1)) / nu + v[k] * (j + (q >> 1)) / nv));
        double e1[3], e2[3];
        for (int k = 0; k < 3; ++k) { e1[k] = c.v[1][k] - c.v[0][k]; e2[k] = c.v[2][k] - c.v[0][k]; }
        const double cr = (e1[1] * e2[2] - e1[2] * e2[1]) * n[0] + (e1[2] * e2[0] - e1[0] * e2[2]) * n[1] + (e1[0] * e2[1] - e1[1] * e2[0]) * n[2];
        if (cr > 0) { std::swap(c.v[0], c.v[1]); std::swap(c.v[2], c.v[3]); }
        std::memcpy(c.n, n, sizeof c.n);
        out.push_back(c);
      }
  };
  const double H[3] = {0, abajo - arriba, 0};
  auto pared = [&](double x0, double z0, double x1, double z1, bool dosLados) {
    const double l = std::hypot(x1 - x0, z1 - z0);
    const double o[3] = {x0, arriba, z0}, u[3] = {x1 - x0, 0, z1 - z0}, n[3] = {(z1 - z0) / l, 0, -(x1 - x0) / l}, r[3] = {-n[0], 0, -n[2]};
    rejilla(o, u, H, n);
    if (dosLados) rejilla(o, u, H, r);
  };
  if (!w.caja) {
    if (std::hypot(double(w.b[0] - w.a[0]), double(w.b[2] - w.a[2])) < 20) return out;
    pared(w.a[0], w.a[2], w.b[0], w.b[2], true);
    for (std::size_t i = out.size() / 2; i < out.size(); ++i) out[i].detras = true;
    return out;
  }
  const double x0 = std::min(w.a[0], w.b[0]), x1 = std::max(w.a[0], w.b[0]), z0 = std::min(w.a[2], w.b[2]), z1 = std::max(w.a[2], w.b[2]);
  if (x1 - x0 < 20 || z1 - z0 < 20) return out;

  const double cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, r = (w.giro & 4095) * 2.0 * 3.14159265358979 / 4096.0, co = std::cos(r), se = std::sin(r);
  double e[4][2] = {{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}};
  for (auto& q : e) {
    const double dx = q[0] - cx, dz = q[1] - cz;
    q[0] = cx + co * dx + se * dz; q[1] = cz - se * dx + co * dz;
    if (std::fabs(q[0]) > 32700 || std::fabs(q[1]) > 32700) return {};
  }
  for (int q = 0; q < 4; ++q) pared(e[q][0], e[q][1], e[(q + 1) & 3][0], e[(q + 1) & 3][1], false);
  const double o[3] = {e[0][0], arriba, e[0][1]}, u[3] = {e[1][0] - e[0][0], 0, e[1][1] - e[0][1]}, v[3] = {e[3][0] - e[0][0], 0, e[3][1] - e[0][1]}, n[3] = {0, -1, 0};
  rejilla(o, u, v, n);
  return out;
}

struct MaterialNegro { std::uint32_t w0 = 0, w1 = 0, w2 = 0; std::uint16_t pagina = 0, clut = 0; std::uint8_t uv[4][2]{}; };
inline std::optional<MaterialNegro> materialNegro(const Mapa& m, std::size_t sala) {
  if (sala >= m.escenas.size() || !m.escenas[sala] || m.wld.size() < 20) return {};
  const auto& vram = m.vram[m.salas[sala].banco];
  const std::size_t tabla = zr32(&m.wld[8]) + 4 * sala;
  if (vram.size() != 1024 * 512 || tabla + 4 > m.wld.size()) return {};
  const std::size_t ini = zr32(&m.wld[16]) + zr32(&m.wld[tabla]);
  std::optional<MaterialNegro> mejor;
  double menos = 1e30;
  std::set<std::array<std::uint32_t, 3>> vistos;
  for (std::size_t k = 0; k < m.escenas[sala]->sections().size(); ++k) {
    const std::size_t s = ini + zr32(&m.wld[ini + 4 + 4 * k]), np = m.wld[s + 4] | m.wld[s + 5] << 8;
    for (std::size_t j = 0; j < np; ++j) {
      const std::uint8_t* q = &m.wld[s + 0x2c + 16 * j];
      const std::uint32_t w0 = zr32(q), w1 = zr32(q + 4), w2 = zr32(q + 8);
      if (!(w0 >> 31) || !(w0 & 0x7fffffffu) || !(w1 >> 16 & 0x80)) continue;
      if (!vistos.insert({w0, w1 & 0xffffffu, w2 & 0xff00u}).second) continue;
      MaterialNegro x;
      x.w0 = w0 & ~0x200000u; x.w1 = w1 & 0xffffffu; x.w2 = w2 & 0xff00u;
      x.pagina = paginaReal(std::uint16_t(w1 >> 16 & 0xff), m.escenas[sala]->texturePageMask(), m.mascaraVlf);
      x.clut = std::uint16_t((w0 >> 16 & 0x7c0u) | 0x7830u);
      const int u = int(w0 & 255), v = int(w0 >> 8 & 255), du = w2 & 0x800u ? 15 : 31, dv = w2 & 0x100u ? 31 : 63;
      if (u + du > 255 || v + dv > 255) continue;
      for (int c = 0; c < 4; ++c) { x.uv[c][0] = std::uint8_t(u + ((c & 1) != ((w2 >> 9) & 1) ? du : 0)); x.uv[c][1] = std::uint8_t(v + (c >> 1 ? dv : 0)); }
      const int px = (x.pagina & 15) * 64, py = (x.pagina >> 4 & 1) * 256, cx = (x.clut & 63) * 16, cy = x.clut >> 6 & 511;
      double suma = 0;
      bool entero = true;
      for (int a = v; a <= v + dv && entero; ++a)
        for (int b = u; b <= u + du && entero; ++b) {
          const std::uint16_t t = vram[std::size_t((py + a) * 1024 + px + b / 2)], c = vram[std::size_t(cy * 1024 + cx + (b & 1 ? t >> 8 : t & 255))];
          entero = c != 0;
          suma += (c & 31) + (c >> 5 & 31) + (c >> 10 & 31);
        }
      suma /= (du + 1) * (dv + 1);
      if (entero && suma < menos) { menos = suma; mejor = x; }
    }
  }
  return mejor;
}

struct MaterialPiel { std::uint32_t w0 = 0; int pagina = 0; };
inline std::optional<MaterialPiel> materialPiel(const Mapa& m, const Muro& w) {
  const auto pag = w.textura && w.sala >= 0 ? paginaEnSala(m, std::size_t(w.sala), w.piel.pag) : std::nullopt;
  if (!pag) return {};
  const Imagen* x = imagenDe(m, w.piel);
  MaterialPiel r;
  r.pagina = *pag;
  r.w0 = (x ? x->material : 0) | std::uint32_t(w.piel.fila) << 22 | (w.piel.agujeros ? 0x200000u : 0u);
  if (!(r.w0 & ~0x200000u)) r.w0 |= 0x0b0000;
  return r;
}

inline void dibujarMuros(const Mapa& m, std::size_t sala, Trozo& tz) {
  std::optional<MaterialNegro> mat;
  for (const auto& w : m.geo.muros) {
    if (!w.seVe() || w.sala != int(sala)) continue;
    if (w.textura) {
      const auto piel = materialPiel(m, w);
      if (!piel) continue;
      const std::uint16_t pag = std::uint16_t(w.piel.pag | 0x80), clut = std::uint16_t((480 + w.piel.fila) << 6 | 48);
      for (const auto& c : carasMuro(w)) {
        if (c.detras && w.piel.agujeros) continue;
        Vert v[4];
        for (int k = 0; k < c.nv; ++k) {
          const std::uint16_t col = luzDeSala(m, sala, c.v[k][0], c.v[k][1], c.v[k][2], w.piel.luz);
          const double fuera = w.caja || w.piel.agujeros ? 0 : 2;
          v[k] = Vert{float(c.v[k][0] + c.n[0] * fuera), float(c.v[k][1]), float(c.v[k][2] + c.n[2] * fuera), float(c.uv[k][0]), float(c.uv[k][1]),
                      std::uint8_t((col & 31) << 3), std::uint8_t((col >> 5 & 31) << 3), std::uint8_t((col >> 10 & 31) << 3), std::uint8_t(m.salas[sala].banco), pag, clut};
        }
        for (const int k : {0, 1, 2}) tz.op.push_back(v[k]);
        tz.caraOp.push_back(-1);
        if (c.nv == 4) { for (const int k : {1, 3, 2}) tz.op.push_back(v[k]); tz.caraOp.push_back(-1); }
      }
      continue;
    }
    if (!mat && !(mat = materialNegro(m, sala))) continue;
    for (const auto& c : carasMuro(w)) {
      for (const int k : {0, 1, 2, 1, 3, 2})
        tz.op.push_back(Vert{float(c.v[k][0]), float(c.v[k][1]), float(c.v[k][2]), float(mat->uv[k][0]), float(mat->uv[k][1]), 0, 0, 0, std::uint8_t(m.salas[sala].banco), mat->pagina, mat->clut});
      tz.caraOp.push_back(-1); tz.caraOp.push_back(-1);
    }
  }
}

inline std::vector<std::vector<std::uint8_t>> seccionesMuros(const std::vector<Muro>& muros, int sala, const Mapa* m = nullptr) {
  std::vector<std::vector<std::uint8_t>> out;
  std::optional<MaterialNegro> mat;
  constexpr int kConLuz = 0x8000;
  std::map<std::array<std::int16_t, 4>, int> idx;
  std::vector<std::array<std::int16_t, 4>> vs;
  std::vector<std::uint8_t> pol;
  auto cerrar = [&] {
    if (pol.empty()) return;
    const std::size_t np = pol.size() / 16, vo = 0x2c + pol.size(), tam = vo + vs.size() * 8;
    std::vector<std::uint8_t> s(0x2c, 0);
    auto p16 = [&](std::size_t o, int v) { s[o] = std::uint8_t(v); s[o + 1] = std::uint8_t(v >> 8); };
    int mn[3] = {32767, 32767, 32767}, mx[3] = {-32768, -32768, -32768};
    for (const auto& v : vs) for (int k = 0; k < 3; ++k) { mn[k] = std::min<int>(mn[k], v[std::size_t(k)]); mx[k] = std::max<int>(mx[k], v[std::size_t(k)]); }

    p16(4, int(np)); p16(6, int(vs.size()));
    p16(8, mn[0]); p16(0xa, mn[2]); p16(0xc, mx[0]); p16(0xe, mx[2]); p16(0x10, mn[1]); p16(0x12, mx[1]);
    std::uint32_t cuadrados = 0;
    for (std::size_t k = 0; k < np; ++k) cuadrados += pol[16 * k + 3] >> 7;
    zw32(&s[0x14], cuadrados);
    zw32(&s[0x24], std::uint32_t(vo)); zw32(&s[0x28], std::uint32_t(tam));
    s.insert(s.end(), pol.begin(), pol.end());
    for (auto v : vs) {
      if (v[3] & kConLuz) v[3] = m ? std::int16_t(luzDeSala(*m, std::size_t(sala), v[0], v[1], v[2], v[3] & 0x7fff)) : std::int16_t(0);
      for (const auto n : v) { s.push_back(std::uint8_t(n)); s.push_back(std::uint8_t(n >> 8)); }
    }
    out.push_back(std::move(s));
    idx.clear(); vs.clear(); pol.clear();
  };
  for (const auto& w : muros) {
    if (w.sala != sala) continue;
    const std::int16_t color = std::int16_t(w.textura ? kConLuz | w.piel.luz : w.negro ? 0 : 0x4210);
    const auto piel = m && w.textura ? materialPiel(*m, w) : std::nullopt;
    if (m && w.negro && !mat) mat = materialNegro(*m, std::size_t(sala));
    for (const auto& c : carasMuro(w)) {
      int nuevos = 0;
      for (int k = 0; k < c.nv; ++k) nuevos += !idx.count({c.v[k][0], c.v[k][1], c.v[k][2], color});
      if (int(vs.size()) + nuevos > kMaxVerticesSec) cerrar();
      std::uint32_t q[4]{};
      for (int k = 0; k < c.nv; ++k) {
        const std::array<std::int16_t, 4> p{c.v[k][0], c.v[k][1], c.v[k][2], color};
        const auto [it, nuevo] = idx.emplace(p, int(vs.size()));
        if (nuevo) vs.push_back(p);
        q[k] = std::uint32_t(it->second) * 2;
      }
      MaterialNegro t{c.nv == 4 ? 0x80000000u : 0u};
      if (w.negro && mat) t = *mat;
      if (piel && !(c.detras && w.piel.agujeros)) {
        auto uv = [&](int k) { return std::uint32_t(c.uv[k][0] | c.uv[k][1] << 8); };
        t.w1 = std::uint32_t(piel->pagina | 0x80) << 16;
        if (c.nv == 4) {
          t.w0 |= piel->w0 | std::min({c.uv[0][0], c.uv[1][0], c.uv[2][0]}) | std::uint32_t(std::min({c.uv[0][1], c.uv[1][1], c.uv[2][1]})) << 8;
          t.w2 = c.modoUv;
        } else { t.w0 |= piel->w0 | uv(0); t.w1 |= uv(1); t.w2 = uv(2); }
      }
      const std::uint32_t w4[4] = {t.w0, q[0] << 24 | t.w1, q[2] << 24 | q[1] << 16 | q[3] | t.w2, w.seVe() && !w.choca ? 0u : palabraNormal(c.n)};
      for (const auto x : w4) { std::uint8_t b[4]; zw32(b, x); pol.insert(pol.end(), b, b + 4); }
    }
  }
  cerrar();
  return out;
}

struct SitioMuros { std::size_t bytes = 0; std::vector<std::size_t> secciones; };
inline SitioMuros sitioMuros(const std::vector<Muro>& muros, int sala) {
  SitioMuros r;
  for (const auto& s : seccionesMuros(muros, sala)) { r.bytes += s.size(); r.secciones.push_back(s.size()); }
  return r;
}

inline std::size_t bytesMuro(const std::vector<Muro>& muros, std::size_t i) {
  auto sin = muros;
  sin.erase(sin.begin() + std::ptrdiff_t(i));
  return sitioMuros(muros, muros[i].sala).bytes - sitioMuros(sin, muros[i].sala).bytes;
}
inline int seccionesEmd(const std::uint8_t* e) {
  int n = 0;
  while (n < 31 && zr32(e + 4 + 4 * n) != 0xffffffffu) ++n;
  return n;
}

inline void escribirCaras(const Mapa& m, int sala, std::vector<std::uint8_t>& e) {
  for (auto it = m.geo.caras.lower_bound(std::uint32_t(sala) << 16); it != m.geo.caras.end() && int(it->first >> 16) == sala; ++it) {
    const std::size_t p = zr32(&e[4 + 4 * ((it->first >> 8) & 0xff)]) + 0x2c + 16 * (it->first & 0xff);
    if (p + 16 > e.size()) continue;
    const auto est = it->second;
    if (est == EstadoCara::Invisible || est == EstadoCara::Quitada) zw32(&e[p], zr32(&e[p]) & 0x80000000u);
    if (est == EstadoCara::Atravesable || est == EstadoCara::Quitada) zw32(&e[p + 12], 0);
    if (est == EstadoCara::Solida) {
      const auto c = m.indiceCara.find(it->first);
      if (c == m.indiceCara.end()) continue;
      double n[3];
      normalCara(m.caras[std::size_t(c->second)], n);
      zw32(&e[p + 12], palabraNormal(n));
    }
  }
}

struct Lampara { std::size_t ini, fin; bool animada; };
inline std::vector<Lampara> lamparas(const std::vector<std::uint8_t>& e) {
  std::vector<Lampara> v;
  const std::size_t p = zr32(&e[0x80]);
  for (std::size_t k = 0; k < 16 && p + 4 * k + 4 <= e.size() && zr32(&e[p + 4 * k]) != 0xffffffffu; ++k) {
    const std::uint32_t w = zr32(&e[p + 4 * k]);
    const std::size_t ini = std::min(p + (w >> 16), e.size());
    if (!v.empty()) v.back().fin = ini;
    v.push_back({ini, e.size() & ~std::size_t(3), (w & 0x8000u) != 0});
  }
  for (auto& l : v)
    if (!l.animada) for (std::size_t q = l.ini; q + 4 <= l.fin; q += 4) if (zr32(&e[q]) == 0xff0000ffu) { l.fin = q + 4; break; }
  return v;
}

template <class F>
inline void porCadaLuz(const std::vector<std::uint8_t>& e, F f) {
  for (const auto& l : lamparas(e)) {
    int sec = -1;
    for (std::size_t q = l.ini + (l.animada ? 16 : 0); q + 4 <= l.fin; q += 4) {
      const std::uint32_t w = zr32(&e[q]);
      if (w >> 31) sec = (w & 0xff00u) || (w & 0xffu) == 0xffu ? -1 : int(w & 0xffu);
      else if (sec >= 0) f(q, sec, int(w >> 24));
    }
  }
}

inline void fundirSala(const Mapa& m, std::vector<std::uint8_t>& e) {
  if (!hayFundido(m.geo)) return;
  const int n = seccionesEmd(e.data());
  auto s16 = [&](std::size_t o) { return double(std::int16_t(e[o] | e[o + 1] << 8)); };
  std::vector<std::vector<double>> luz(static_cast<std::size_t>(n));
  for (int k = 0; k < n; ++k) {
    const std::size_t s = zr32(&e[4 + 4 * std::size_t(k)]), nv = e[s + 6] | e[s + 7] << 8, vo = s + zr32(&e[s + 0x24]);
    for (std::size_t i = 0; i < nv && vo + 8 * i + 8 <= e.size(); ++i) {
      const std::size_t v = vo + 8 * i;
      const double l = luzQueQueda(m.geo, s16(v), s16(v + 2), s16(v + 4));
      luz[std::size_t(k)].push_back(l);
      const std::uint16_t c = oscurecer(std::uint16_t(e[v + 6] | e[v + 7] << 8), l);
      e[v + 6] = std::uint8_t(c); e[v + 7] = std::uint8_t(c >> 8);
    }
  }
  std::vector<std::pair<std::size_t, double>> luces;
  porCadaLuz(e, [&](std::size_t q, int sec, int v) { if (sec < n && std::size_t(v) < luz[std::size_t(sec)].size()) luces.push_back({q, luz[std::size_t(sec)][std::size_t(v)]}); });
  for (const auto& [q, l] : luces) for (std::size_t k = 0; k < 3; ++k) e[q + k] = std::uint8_t(std::lround(e[q + k] * l));
}

inline const char* claveEstado(EstadoCara e) {
  return e == EstadoCara::Atravesable ? "atravesable" : e == EstadoCara::Invisible ? "invisible" : e == EstadoCara::Solida ? "solida" : "quitada";
}
inline std::string textoGeometria(const Geo& g) {
  std::ostringstream s;
  s << "# Cambios en las salas de la copia (sf3_editor). El juego lee WLDEMD.HOG y DLF.RFF; esto es para volver a editarla.\r\n"
    << "# cara <sala> <seccion> <desde>-<hasta> atravesable|invisible|solida|quitada\r\n"
    << "# muro <sala> pared|caja <x y z> <x y z> <alto> [giro [negro <fundido> [sinchoque]]]   (juego, y arriba; giro de la caja, 0..4095)\r\n"
    << "#   ... <giro> textura <pagina> <paleta> <u> <v> <ancho> <alto> <orientacion> <veces x> <veces y> <brillo> [sinchoque]\r\nformato 1\r\n";
  for (auto it = g.caras.begin(); it != g.caras.end();) {
    auto fin = it, sig = std::next(it);
    while (sig != g.caras.end() && sig->first == fin->first + 1 && sig->second == it->second && sig->first >> 8 == it->first >> 8) fin = sig++;
    s << "cara " << (it->first >> 16) << ' ' << ((it->first >> 8) & 0xff) << ' ' << (it->first & 0xff) << '-' << (fin->first & 0xff) << ' ' << claveEstado(it->second) << "\r\n";
    it = sig;
  }
  for (const auto& w : g.muros) {
    s << "muro " << w.sala << (w.caja ? " caja " : " pared ") << w.a[0] << ' ' << w.a[1] << ' ' << w.a[2] << ' ' << w.b[0] << ' ' << w.b[1] << ' ' << w.b[2] << ' ' << w.alto;
    if (w.giro || w.seVe()) s << ' ' << w.giro;
    if (w.negro) s << " negro " << w.fundido;
    const Piel& p = w.piel;
    if (w.textura) s << " textura " << p.pag << ' ' << p.fila << ' ' << p.u << ' ' << p.v << ' ' << p.w << ' ' << p.h << ' ' << p.orient << ' ' << p.nx << ' ' << p.ny << ' ' << p.luz;
    if (w.seVe() && !w.choca) s << " sinchoque";
    s << "\r\n";
  }
  return s.str();
}

inline Geo leerGeometria(const fs::path& p, const Mapa& m, int& malas) {
  Geo g;
  malas = 0;
  std::ifstream f(p);
  std::string ln;
  while (std::getline(f, ln)) {
    if (!ln.empty() && ln.back() == '\r') ln.pop_back();
    if (ln.empty() || ln[0] == '#' || ln.rfind("formato", 0) == 0) continue;
    int sala = 0, sec = 0, d = 0, h = 0;
    char t[24] = {}, color[24] = {}, paso[24] = {};
    int fundido = 0;
    Muro w;
    bool bien = false;
    if (std::sscanf(ln.c_str(), "cara %d %d %d-%d %23s", &sala, &sec, &d, &h, t) == 5) {
      for (const auto e : {EstadoCara::Atravesable, EstadoCara::Invisible, EstadoCara::Solida, EstadoCara::Quitada}) {
        if (std::string(t) != claveEstado(e) || sala < 0 || sec < 0 || sec > 255 || d < 0 || h > 255 || d > h) continue;
        bien = true;
        for (int k = d; k <= h; ++k) {
          const std::uint32_t c = std::uint32_t(sala) << 16 | std::uint32_t(sec) << 8 | std::uint32_t(k);
          if (m.indiceCara.count(c)) g.caras[c] = e; else bien = false;
        }
      }
    } else if (std::sscanf(ln.c_str(), "muro %d %23s %d %d %d %d %d %d %d %d %23s %d %23s", &w.sala, t, &w.a[0], &w.a[1], &w.a[2], &w.b[0], &w.b[1], &w.b[2], &w.alto, &w.giro, color, &fundido, paso) >= 9) {
      if (std::string(color) == "negro") { w.negro = true; w.fundido = std::clamp(fundido, 0, kFundidoMax); w.choca = std::string(paso) != "sinchoque"; }
      w.caja = std::string(t) == "caja";
      w.giro = w.caja ? w.giro & 4095 : 0;
      bool conPiel = true;
      if (std::string(color) == "textura") {
        Piel& p = w.piel;
        char paso2[24] = {};
        w.textura = true;
        conPiel = std::sscanf(ln.c_str() + ln.find("textura") + 7, "%d %d %d %d %d %d %d %d %d %d %23s", &p.pag, &p.fila, &p.u, &p.v, &p.w, &p.h, &p.orient, &p.nx, &p.ny, &p.luz, paso2) >= 10;
        p.luz = std::clamp(p.luz, 0, 200);
        if (const Imagen* x = imagenDe(m, p)) p.agujeros = x->agujeros;
        w.choca = std::string(paso2) != "sinchoque";
        conPiel = conPiel && w.sala >= 0 && w.sala < int(m.salas.size()) && materialPiel(m, w).has_value();
      }
      bien = conPiel && (w.caja || std::string(t) == "pared") && w.sala >= 0 && w.sala < int(m.salas.size()) && !carasMuro(w).empty();
      if (bien) g.muros.push_back(w);
    }
    if (!bien) ++malas;
  }
  return g;
}

}
