#pragma once

#include "geometria.hpp"

#include <optional>

namespace editor {

using Bytes = std::vector<std::uint8_t>;
constexpr std::size_t kCabeceraSala = 0xa0;

inline std::size_t zr16(const std::uint8_t* b) { return std::size_t(b[0] | b[1] << 8); }
inline void zw16(std::uint8_t* b, std::size_t v) { b[0] = std::uint8_t(v); b[1] = std::uint8_t(v >> 8); }

struct VerticesPol { int n; std::size_t v[4]; };
inline VerticesPol verticesPol(const std::uint8_t* q) {
  return {q[3] >> 7 ? 4 : 3, {std::size_t(q[7] / 2), std::size_t(q[10] / 2), std::size_t(q[11] / 2), std::size_t(q[8] / 2)}};
}
inline void ponerVerticesPol(std::uint8_t* q, const VerticesPol& p) {
  q[7] = std::uint8_t(p.v[0] * 2); q[10] = std::uint8_t(p.v[1] * 2); q[11] = std::uint8_t(p.v[2] * 2);
  if (p.n == 4) q[8] = std::uint8_t(p.v[3] * 2);
}

struct SalaSuelta { std::vector<Bytes> secciones; Bytes luces; };

inline SalaSuelta soltarSala(const Mapa& m, int sala, const Bytes& e) {
  SalaSuelta r;
  constexpr std::size_t kFuera = std::size_t(-1);
  std::vector<std::vector<std::size_t>> nuevo;
  const int n = seccionesEmd(e.data());
  for (int k = 0; k < n; ++k) {
    const std::uint8_t* s = &e[zr32(&e[4 + 4 * std::size_t(k)])];
    const std::size_t np = zr16(s + 4), nv = zr16(s + 6);
    const std::uint8_t *pol = s + 0x2c, *ver = s + zr32(s + 0x24);
    std::vector<std::size_t> quedan;
    for (std::size_t j = 0; j < np; ++j) {
      const auto it = m.geo.caras.find(std::uint32_t(sala) << 16 | std::uint32_t(k) << 8 | std::uint32_t(j));
      if (j > 255 || it == m.geo.caras.end() || it->second != EstadoCara::Quitada) quedan.push_back(j);
    }
    if (quedan.empty() && np) quedan.push_back(0);
    const bool todas = quedan.size() == np;
    std::vector<std::size_t> num(nv, todas ? 0 : kFuera);
    if (!todas) for (const auto j : quedan) { const auto p = verticesPol(pol + 16 * j); for (int i = 0; i < p.n; ++i) if (p.v[i] < nv) num[p.v[i]] = 0; }
    std::size_t cuantos = 0;
    for (auto& x : num) if (x != kFuera) x = cuantos++;
    Bytes o(s, s + 0x2c);
    std::uint32_t cuadrados = 0;
    for (const auto j : quedan) {
      std::uint8_t q[16];
      std::memcpy(q, pol + 16 * j, 16);
      auto p = verticesPol(q);
      for (int i = 0; i < p.n; ++i) if (p.v[i] < nv) p.v[i] = num[p.v[i]];
      ponerVerticesPol(q, p);
      cuadrados += q[3] >> 7;
      o.insert(o.end(), q, q + 16);
    }
    zw32(&o[0x24], std::uint32_t(o.size()));
    for (std::size_t i = 0; i < nv; ++i) if (num[i] != kFuera) o.insert(o.end(), ver + 8 * i, ver + 8 * i + 8);
    zw16(&o[4], quedan.size()); zw16(&o[6], cuantos);
    if (!todas) zw32(&o[0x14], cuadrados);
    zw32(&o[0x28], std::uint32_t(o.size()));
    r.secciones.push_back(std::move(o));
    nuevo.push_back(std::move(num));
  }

  const std::size_t p = zr32(&e[0x80]);
  r.luces.assign(e.begin() + std::ptrdiff_t(p), e.begin() + std::ptrdiff_t(p + 64));
  std::size_t k = 0;
  for (const auto& l : lamparas(e)) {
    zw16(&r.luces[4 * k++ + 2], r.luces.size());
    auto copiar = [&](std::size_t q) { r.luces.insert(r.luces.end(), e.begin() + std::ptrdiff_t(q), e.begin() + std::ptrdiff_t(q + 4)); };
    std::size_t q = l.ini;
    if (l.animada) for (; q < l.ini + 16; q += 4) copiar(q);
    int sec = -1, tenia = 0, tiene = 0;
    auto acabarSeccion = [&] { if (sec >= 0 && tenia && !tiene) r.luces.resize(r.luces.size() - 4); sec = -1; tenia = tiene = 0; };
    for (; q < l.fin; q += 4) {
      const std::uint32_t w = zr32(&e[q]);
      if (w >> 31) {
        acabarSeccion();
        copiar(q);
        if (!(w & 0xff00u) && (w & 0xffu) != 0xffu) sec = int(w & 0xffu);
        continue;
      }
      ++tenia;
      const std::size_t v = w >> 24;
      if (sec < 0 || sec >= n || v >= nuevo[std::size_t(sec)].size() || nuevo[std::size_t(sec)][v] == kFuera) continue;
      copiar(q);
      r.luces.back() = std::uint8_t(nuevo[std::size_t(sec)][v]);
      ++tiene;
    }
    acabarSeccion();
  }
  return r;
}

struct Reparto { std::vector<std::size_t> secciones; std::size_t luces = 0, zonas = 0, tam = 0; };
inline std::optional<Reparto> repartir(const std::vector<std::size_t>& secciones, std::size_t luces, std::size_t zonas, std::size_t tam, std::size_t bloque) {
  if (!bloque) bloque = tam;
  const std::size_t n = (tam + bloque - 1) / bloque;
  auto cabida = [&](std::size_t b) { return std::min(bloque, tam - b * bloque); };
  for (std::size_t z = n; z-- > 0;)
    for (std::size_t l = n; l-- > 0;) {
      std::vector<std::size_t> uso(n, 0), tope(n);
      uso[0] = kCabeceraSala;
      bool cabe = true;
      for (std::size_t b = 0; b < n && cabe; ++b) {
        const std::size_t aparte = (b == z ? zonas : 0) + (b == l ? luces : 0);
        cabe = uso[b] + aparte <= cabida(b);
        tope[b] = cabida(b) - aparte;
      }
      Reparto r;
      std::size_t b = 0;
      for (std::size_t i = 0; i < secciones.size() && cabe; ++i) {
        while (b < n && uso[b] + secciones[i] > tope[b]) ++b;
        if (!(cabe = b < n)) break;
        r.secciones.push_back(b * bloque + uso[b]);
        uso[b] += secciones[i];
      }
      if (!cabe) continue;
      r.luces = l * bloque + uso[l];
      r.zonas = z * bloque + uso[z] + (l == z ? luces : 0);
      r.tam = tam;
      return r;
    }
  return std::nullopt;
}

}
