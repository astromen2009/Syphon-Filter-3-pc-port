#pragma once

#include "geometria.hpp"
#include "mapa.hpp"
#include "sala.hpp"

#include <array>
#include <deque>
#include <memory>

namespace editor {

constexpr std::size_t kTamZona = 0x48;
using RegZona = std::array<std::uint8_t, kTamZona>;

inline int tipoZona(const RegZona& r) { return r[0]; }
inline int numZona(const RegZona& r) { return (r[2] | r[3] << 8) / 16; }
inline std::uint32_t objetoZona(const RegZona& r) { return zr32(r.data() + 0x44); }

struct SalaZonas {
  std::size_t ini = 0, tam = 0;
  std::size_t tabla = 0;
  std::uint32_t n = 0;
  std::size_t cola = 0;
  bool bien = false;
};
inline std::vector<SalaZonas> salasDeWld(const std::vector<std::uint8_t>& w) {
  std::vector<SalaZonas> v;
  if (w.size() < 0x14) return v;
  const std::uint32_t n = zr32(&w[4]), datos = zr32(&w[16]);
  if (n > 4096 || 20 + std::size_t(n) * 4 > w.size() || datos > w.size()) return v;
  for (std::uint32_t i = 0; i < n; ++i) {
    SalaZonas s;
    s.ini = std::size_t(datos) + zr32(&w[20 + i * 4]);
    const std::size_t fin = i + 1 < n ? std::size_t(datos) + zr32(&w[24 + i * 4]) : w.size();
    if (s.ini <= fin && fin <= w.size() && fin - s.ini >= 0x90) {
      s.tam = fin - s.ini;
      const std::uint8_t* e = &w[s.ini];
      s.tabla = zr32(e + 0x84);
      if (s.tabla >= 0x90 && s.tabla % 4 == 0 && s.tabla + 4 <= s.tam) {
        s.n = zr32(e + s.tabla);
        if (s.n <= (s.tam - s.tabla - 4) / kTamZona) {
          const std::size_t f = s.tabla + 4 + s.n * kTamZona;
          std::size_t u = s.tam;
          while (u > f && e[u - 1] == 0) --u;
          s.cola = (u - f + 3) & ~std::size_t(3);
          s.bien = true;
        }
      }
    }
    v.push_back(s);
  }
  return v;
}

inline RegZona zonaNueva(const Objeto& o, int num, std::uint32_t indice) {
  const bool caja = o.claseId == 0x48;
  const std::int32_t dim[3] = {caja ? 208 : 189, caja ? 241 : 233, caja ? 208 : 189};
  const std::int32_t c[3] = {o.pos[0], o.pos[1] + (caja ? 89 : 56), o.pos[2]};
  RegZona r{};
  r[0] = 1;
  r[1] = 1;
  r[2] = std::uint8_t(num * 16); r[3] = std::uint8_t((num * 16) >> 8);
  for (int k = 0; k < 3; ++k) {
    zw32(&r[std::size_t(0x04 + 4 * k)], std::uint32_t(c[k]));
    zw32(&r[std::size_t(0x28 + 4 * k)], std::uint32_t(dim[k] / 2 - c[k]));
    zw32(&r[std::size_t(0x34 + 4 * k)], std::uint32_t(dim[k]));
    r[std::size_t(0x14 + 8 * k) + 1] = 0x10;
  }
  zw32(&r[0x10], 0xcacacacau);
  r[0x26] = r[0x27] = 0xca;
  zw32(&r[0x40], 0xcacacacau);
  zw32(&r[0x44], indice);
  return r;
}

inline const std::vector<int>& salasBajoZona(const Mapa& m, const Objeto& o) {
  static std::map<std::array<std::int32_t, 3>, std::vector<int>> hecho;
  static std::string deMapa;
  static std::map<std::uint32_t, EstadoCara> conCaras;
  if (deMapa != m.ruta || conCaras != m.geo.caras || hecho.size() > 4096) { hecho.clear(); deMapa = m.ruta; conCaras = m.geo.caras; }
  const std::array<std::int32_t, 3> clave{o.pos[0], o.pos[1], o.pos[2]};
  const auto it = hecho.find(clave);
  if (it != hecho.end()) return it->second;
  std::vector<int> v;
  for (const int dx : {-1, 0, 1})
    for (const int dz : {-1, 0, 1}) {
      double ys = 0; int sala = -1;
      if (sueloBajo(m, o.pos[0] + dx * 100, o.pos[1], o.pos[2] + dz * 100, ys, sala, 80) && std::fabs(o.pos[1] - ys) < 200 && std::find(v.begin(), v.end(), sala) == v.end())
        v.push_back(sala);
    }
  return hecho.emplace(clave, std::move(v)).first->second;
}

struct PiezasSala { std::vector<std::size_t> tam; std::size_t luces = 0; bool quitada = false; };
inline std::shared_ptr<const std::vector<PiezasSala>> piezasSalas(const Mapa& m, const std::vector<SalaZonas>& salas) {
  static std::shared_ptr<const std::vector<PiezasSala>> hecho;
  static std::string deMapa;
  static std::map<std::uint32_t, EstadoCara> conCaras;
  if (hecho && deMapa == m.ruta && conCaras == m.geo.caras) return hecho;
  auto v = std::make_shared<std::vector<PiezasSala>>(salas.size());
  for (std::size_t s = 0; s < salas.size(); ++s) {
    const auto& z = salas[s];
    if (!z.bien) continue;
    auto& p = (*v)[s];
    const auto r = soltarSala(m, int(s), Bytes(m.wld.begin() + std::ptrdiff_t(z.ini), m.wld.begin() + std::ptrdiff_t(z.ini + z.tabla)));
    for (const auto& q : r.secciones) p.tam.push_back(q.size());
    p.luces = r.luces.size();
    for (auto c = m.geo.caras.lower_bound(std::uint32_t(s) << 16); c != m.geo.caras.end() && c->first >> 16 == s; ++c) p.quitada = p.quitada || c->second == EstadoCara::Quitada;
  }
  deMapa = m.ruta; conCaras = m.geo.caras;
  return hecho = std::move(v);
}

struct PlanZonas {
  std::vector<SalaZonas> salas;
  std::vector<std::vector<RegZona>> regs;
  std::vector<std::vector<std::size_t>> muros;
  std::shared_ptr<const std::vector<PiezasSala>> piezas;
  std::size_t bloque = 0;
  std::uint32_t total = 0;
  std::uint32_t tope = 0;
  std::uint32_t usadas = 0;
  int faltan = 0;
  std::string error;
  bool vale(int s) const { return s >= 0 && s < int(salas.size()) && salas[std::size_t(s)].bien; }
  std::size_t tamZonas(int s) const { return 4 + regs[std::size_t(s)].size() * kTamZona + salas[std::size_t(s)].cola; }

  std::size_t tamTope(int s) const { const auto t = salas[std::size_t(s)].tam; return bloque ? (t + bloque - 1) / bloque * bloque : t; }

  bool comoEnDisco(int s, std::size_t masZonas = 0) const {
    const auto& z = salas[std::size_t(s)];
    const std::size_t fin = z.tabla + tamZonas(s) + masZonas;
    return !(*piezas)[std::size_t(s)].quitada && muros[std::size_t(s)].empty() && fin <= z.tam && (!bloque || z.tabla / bloque == (fin - 1) / bloque);
  }

  std::optional<Reparto> reparto(int s, std::size_t masZonas = 0, std::size_t otraPieza = 0) const {
    const auto &z = salas[std::size_t(s)];
    auto v = (*piezas)[std::size_t(s)].tam;
    v.insert(v.end(), muros[std::size_t(s)].begin(), muros[std::size_t(s)].end());
    if (otraPieza) v.push_back(otraPieza);
    if (v.size() > std::size_t(kMaxSecciones)) return std::nullopt;
    for (std::size_t t = z.tam; t <= tamTope(s); t += 2048) if (auto r = repartir(v, (*piezas)[std::size_t(s)].luces, tamZonas(s) + masZonas, t, bloque)) return r;
    return std::nullopt;
  }
  bool cabe(int s, std::size_t masZonas = 0) const { return vale(s) && (comoEnDisco(s, masZonas) || reparto(s, masZonas)); }

  std::ptrdiff_t hueco(int s) const {
    if (!vale(s)) return 0;
    std::size_t a = 0, b = (bloque ? bloque : salas[std::size_t(s)].tam) / 4;
    while (a < b) { const std::size_t c = (a + b + 1) / 2; if (reparto(s, 0, 4 * c)) a = c; else b = c - 1; }
    return std::ptrdiff_t(4 * a);
  }

  int libres(int s) const {
    int a = 0, b = vale(s) ? std::max(0, int(tope) - int(usadas)) : 0;
    while (a < b) { const int c = (a + b + 1) / 2; if (cabe(s, std::size_t(c) * kTamZona)) a = c; else b = c - 1; }
    return a;
  }
};

inline PlanZonas planificarZonas(const Mapa& m) {
  PlanZonas p;
  auto falla = [&](const std::string& s) { if (p.error.empty()) p.error = s; ++p.faltan; };
  p.salas = salasDeWld(m.wld);
  p.regs.resize(p.salas.size());
  p.muros.resize(p.salas.size());
  p.bloque = m.dat.size() > 11 ? std::size_t(m.dat[11]) * 2048 : 0;
  p.piezas = piezasSalas(m, p.salas);
  if (m.bin.size() < 0x38 || p.salas.empty()) { falla("no se pudieron leer las salas de WLDEMD.HOG"); return p; }
  const std::uint32_t n0 = zr32(&m.bin[0x14]);
  p.tope = std::max(1u, (n0 + 31) / 32) * 32;
  p.total = n0;

  auto clave = [](std::uint32_t clase, const void* palabras) {
    std::string k(reinterpret_cast<const char*>(palabras) + 4, 0x20);
    k.append(reinterpret_cast<const char*>(&clase), 4);
    return k;
  };
  std::map<std::string, std::deque<int>> ahora;
  for (const auto& o : m.objetos) ahora[clave(o.claseId, o.palabras)].push_back(o.indice);
  const std::uint32_t nobj = zr32(&m.bin[8]), ncl = zr32(&m.bin[0xc]), defs = zr32(&m.bin[0x1c]), objs = zr32(&m.bin[0x20]);
  std::vector<int> nuevoDe(nobj, -1);
  for (std::uint32_t i = 0; i < nobj && objs + (i + 1) * 76u <= m.bin.size(); ++i) {
    const std::uint32_t c = zr32(&m.bin[objs + i * 76]);
    if (c >= ncl) continue;
    const auto it = ahora.find(clave(zr32(&m.bin[defs + c * 20]) & 0xffff, &m.bin[objs + i * 76]));
    if (it == ahora.end() || it->second.empty()) continue;
    nuevoDe[i] = it->second.front();
    it->second.pop_front();
  }

  std::vector<bool> usado(p.tope, false), conZona(m.objetos.size(), false);
  for (std::size_t s = 0; s < p.salas.size(); ++s) {
    const auto& z = p.salas[s];
    if (!z.bien) continue;
    for (std::uint32_t k = 0; k < z.n; ++k) {
      RegZona r;
      std::memcpy(r.data(), &m.wld[z.ini + z.tabla + 4 + k * kTamZona], kTamZona);
      if (tipoZona(r) == 1) {
        const std::uint32_t q = objetoZona(r);
        if (q >= nobj || nuevoDe[q] < 0) continue;
        zw32(&r[0x44], std::uint32_t(nuevoDe[q]));
        conZona[std::size_t(nuevoDe[q])] = true;
      }
      if (std::uint32_t(numZona(r)) >= n0) { falla("una zona del mapa tiene un número mayor que el total"); return p; }
      usado[std::size_t(numZona(r))] = true;
      p.regs[s].push_back(r);
    }
  }
  p.usadas = std::uint32_t(std::count(usado.begin(), usado.end(), true));

  for (const auto& w : m.geo.muros) {
    if (w.sala < 0 || w.sala >= int(p.salas.size()) || !p.salas[std::size_t(w.sala)].bien) { falla("hay un muro fuera de las salas del mapa"); continue; }
    if (!p.muros[std::size_t(w.sala)].empty()) continue;
    p.muros[std::size_t(w.sala)] = sitioMuros(m.geo.muros, w.sala).secciones;
    if (!p.muros[std::size_t(w.sala)].empty() && !p.cabe(w.sala)) falla("en la sala " + std::to_string(w.sala) + " no caben esos muros");
  }

  std::vector<std::pair<int, RegZona>> vecinas;
  for (const auto& o : m.objetos) {
    if ((o.claseId != 0x48 && o.claseId != 0x47) || conZona[std::size_t(o.indice)]) continue;
    const std::vector<int> bajo = salasBajoZona(m, o);
    const int sala = !o.salas.empty() ? int(o.salas[0]) : !bajo.empty() ? bajo[0] : -1;
    if (sala < 0 || sala >= int(p.salas.size())) { falla("hay una caja o un arma fuera de las salas del mapa"); continue; }
    const auto libre = std::find(usado.begin(), usado.end(), false);
    if (libre == usado.end()) { falla("este mapa no admite más de " + std::to_string(p.tope) + " zonas de contacto"); continue; }
    if (!p.cabe(sala, kTamZona)) { falla("en la sala " + std::to_string(sala) + " no caben más cajas ni armas"); continue; }
    const int num = int(libre - usado.begin());
    const RegZona r = zonaNueva(o, num, std::uint32_t(o.indice));
    p.regs[std::size_t(sala)].push_back(r);
    for (const int s : bajo) if (s != sala) vecinas.push_back({s, r});
    *libre = true;
    ++p.usadas;
    p.total = std::max(p.total, std::uint32_t(num + 1));
  }
  for (const auto& [s, r] : vecinas) if (p.cabe(s, kTamZona)) p.regs[std::size_t(s)].push_back(r);
  for (auto& v : p.regs) std::stable_sort(v.begin(), v.end(), [](const RegZona& a, const RegZona& b) { return numZona(a) < numZona(b); });
  return p;
}

inline std::vector<std::uint8_t> salaConZonas(const Mapa& m, const PlanZonas& p, std::size_t s) {
  const auto& z = p.salas[s];
  const std::vector<std::uint8_t> e(m.wld.begin() + std::ptrdiff_t(z.ini), m.wld.begin() + std::ptrdiff_t(z.ini + z.tam));
  if (!z.bien) return e;
  std::vector<std::uint8_t> out(e.begin(), e.begin() + std::ptrdiff_t(z.tabla));
  escribirCaras(m, int(s), out);
  fundirSala(m, out);
  std::size_t tam = z.tam;
  if (!p.comoEnDisco(int(s))) {
    const auto r = p.reparto(int(s));
    if (!r) return e;
    auto sala = soltarSala(m, int(s), out);
    const std::size_t n0 = sala.secciones.size();
    for (auto& q : seccionesMuros(m.geo.muros, int(s), &m)) sala.secciones.push_back(std::move(q));
    out.resize(kCabeceraSala);
    std::fill(out.begin() + 4, out.begin() + 0x80, std::uint8_t(0xff));
    out.resize(r->tam, 0);
    for (std::size_t k = 0; k < sala.secciones.size(); ++k) {
      auto& q = sala.secciones[k];
      if (k >= n0) zw32(&q[0], std::uint32_t(k) << 16 | 1);
      std::copy(q.begin(), q.end(), out.begin() + std::ptrdiff_t(r->secciones[k]));
      zw32(&out[4 + 4 * k], std::uint32_t(r->secciones[k]));
    }
    std::copy(sala.luces.begin(), sala.luces.end(), out.begin() + std::ptrdiff_t(r->luces));
    zw32(&out[0x80], std::uint32_t(r->luces));
    zw32(&out[0x84], std::uint32_t(r->zonas));
    tam = r->tam;
  }
  out.resize(tam, 0);
  const std::size_t t1 = zr32(&out[0x84]), f0 = z.tabla + 4 + z.n * kTamZona, f1 = t1 + 4 + p.regs[s].size() * kTamZona;
  zw32(&out[t1], std::uint32_t(p.regs[s].size()));
  std::size_t x = t1 + 4;
  for (RegZona r : p.regs[s]) {
    if (tipoZona(r) == 2) {
      std::size_t k = 0;
      while (k < z.n && std::memcmp(r.data(), &e[z.tabla + 4 + k * kTamZona], 0x44) != 0) ++k;
      const std::int64_t destino = std::int64_t(z.tabla + 4 + k * kTamZona + 0x44) + std::int32_t(objetoZona(r));
      zw32(&r[0x44], std::uint32_t(destino + std::int64_t(f1) - std::int64_t(f0) - std::int64_t(x + 0x44)));
    }
    std::copy(r.begin(), r.end(), out.begin() + std::ptrdiff_t(x));
    x += kTamZona;
  }
  std::copy(e.begin() + std::ptrdiff_t(f0), e.begin() + std::ptrdiff_t(f0 + z.cola), out.begin() + std::ptrdiff_t(x));
  return out;
}

inline std::vector<std::uint8_t> escribirWld(const Mapa& m, const PlanZonas& p) {
  if (p.salas.empty() || !std::all_of(p.salas.begin(), p.salas.end(), [](const SalaZonas& z) { return z.tam > 0; })) return m.wld;
  const std::size_t datos = zr32(&m.wld[16]);
  std::vector<std::uint8_t> w(m.wld.begin(), m.wld.begin() + std::ptrdiff_t(datos));
  for (std::size_t s = 0; s < p.salas.size(); ++s) {
    zw32(&w[20 + 4 * s], std::uint32_t(w.size() - datos));
    const auto e = salaConZonas(m, p, s);
    w.insert(w.end(), e.begin(), e.end());
  }
  return w;
}

inline std::vector<std::size_t> copiasEnDlf(const std::vector<std::uint8_t>& d, const PlanZonas& p, int s) {
  std::vector<std::size_t> v;
  if (d.size() < 0x70 || !p.bloque || !p.vale(s)) return v;
  const std::size_t n = std::min<std::size_t>(zr32(&d[0x34]), 0x30), s2 = zr32(&d[8]), fin = std::min<std::size_t>(zr32(&d[0x2c]), d.size()), son = p.tamTope(s) / p.bloque;
  for (std::size_t k = 0; k + son <= n;) {
    if (d[0x38 + k] != s) { ++k; continue; }
    if (s2 + (k + son) * p.bloque <= fin) v.push_back(s2 + k * p.bloque);
    k += son;
  }
  return v;
}

inline std::vector<std::uint8_t> dlfConZonas(const Mapa& m, const PlanZonas& p) {
  auto d = m.dlf;
  for (std::size_t s = 0; s < p.salas.size(); ++s) {
    const auto& z = p.salas[s];
    if (!z.bien) continue;
    const auto e = salaConZonas(m, p, s);
    if (e.size() == z.tam && std::equal(e.begin(), e.end(), m.wld.begin() + std::ptrdiff_t(z.ini))) continue;
    for (const std::size_t x : copiasEnDlf(m.dlf, p, int(s))) std::copy(e.begin() + 4, e.end(), d.begin() + std::ptrdiff_t(x + 4));
  }
  return d;
}

}
