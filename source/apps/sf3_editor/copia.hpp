#pragma once

#include <chrono>
#include <thread>

#include "mapa.hpp"
#include "registro.hpp"
#include "salidas_iniciales.hpp"
#include "zonas.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace editor {

constexpr int kAlturaPie = 95;

struct Salida {
  std::int32_t p[3]{};
  int rumbo = -1;
};

struct Copia {
  bool abierta = false;
  std::string codigo;
  std::string base;
  fs::path carpeta;
  std::vector<Salida> salidas;
  bool binPropio = false;
  bool cambios = false;
};

inline std::uint32_t rd32(const std::vector<std::uint8_t>& b, std::size_t o) {
  if (o + 4 > b.size()) return 0;
  return std::uint32_t(b[o]) | std::uint32_t(b[o + 1]) << 8 | std::uint32_t(b[o + 2]) << 16 | std::uint32_t(b[o + 3]) << 24;
}
inline void wr32(std::vector<std::uint8_t>& b, std::size_t o, std::uint32_t v) {
  if (o + 4 > b.size()) b.resize(o + 4, 0);
  b[o] = std::uint8_t(v); b[o + 1] = std::uint8_t(v >> 8); b[o + 2] = std::uint8_t(v >> 16); b[o + 3] = std::uint8_t(v >> 24);
}

inline bool binReescribible(const std::vector<std::uint8_t>& b, std::string& motivo) {
  auto no = [&](const char* m) { motivo = m; return false; };
  if (b.size() < 0x40 || rd32(b, 0) != 0x00990318u) return no("no es un .BIN de SF3");
  const std::uint32_t nsal = rd32(b, 4), nobj = rd32(b, 8), ncl = rd32(b, 0xc), cnt = rd32(b, 0x10), defs = rd32(b, 0x1c), objs = rd32(b, 0x20),
                      salas = rd32(b, 0x24), ta = rd32(b, 0x28), tb = rd32(b, 0x2c);
  if (nsal > 4096 || nobj > 65536 || ncl > 4096 || cnt > 4096 || tb > b.size()) return no("cuentas fuera de lo normal");
  if (defs < 0x38 || defs + ncl * 20 != objs) return no("las clases no van seguidas de los objetos");
  for (std::uint32_t c = 0; c < ncl; ++c)
    for (const std::uint32_t k : {4u, 12u}) { const std::uint32_t p = rd32(b, defs + c * 20 + k); if (p && p >= defs) return no("nombre de modelo detras de las clases"); }
  std::uint32_t pos = objs + nobj * 76;
  for (std::uint32_t i = 0; i < nobj; ++i) {
    const std::uint32_t r = rd32(b, objs + i * 76 + 0x2c);
    if (r && r >= defs) return no("ruta de objeto (+0x2c) detras de las clases");
  }
  for (std::uint32_t r = 0; r < nsal; ++r) {
    const std::uint32_t n = rd32(b, salas + r * 8), o = rd32(b, salas + r * 8 + 4);
    if (n && o != pos) return no("las listas por sala no van seguidas");
    pos += n * 4;
  }
  if (pos != salas) return no("la tabla de salas no sigue a las listas");
  const std::uint32_t x = salas + nsal * 8;
  if (ta < x || (ta - x) % 4) return no("+0x28 no esta donde se espera");
  for (std::uint32_t o = x; o < ta; o += 4) {
    const std::uint32_t v = rd32(b, o);
    if ((v >> 8) != 0xcacacau && !(v >= 0x30 && v < defs)) return no("grupo de X con algo que no es un puntero al guion");
  }
  const std::uint32_t bl = ta + cnt * 16;
  if (tb < bl || tb % 4) return no("+0x2c no esta donde se espera");
  for (std::uint32_t i = 0; i < cnt; ++i) {
    const std::uint32_t p1 = rd32(b, ta + i * 16 + 8), p2 = rd32(b, ta + i * 16 + 12);
    if (!(x <= p1 && p1 <= p2 && p2 < ta)) return no("registro de +0x28 que no apunta a X");
  }
  for (std::uint32_t r = 0; r < nsal; ++r) {
    const std::uint32_t n = rd32(b, tb + r * 8), o = rd32(b, tb + r * 8 + 4);
    if (o < bl || o + n > tb) return no("entrada de +0x2c fuera de su lista");
  }
  for (std::size_t k = std::size_t(tb) + nsal * 8; k < b.size(); ++k)
    if (b[k] != 0xcd) return no("hay datos despues de las tablas");
  return true;
}

inline std::size_t finUtilBin(const std::vector<std::uint8_t>& b) {
  return std::size_t(rd32(b, 0x2c)) + 8u * rd32(b, 4);
}

inline std::size_t binLibre(const std::vector<std::uint8_t>& b) {
  const std::size_t fin = finUtilBin(b);
  return fin < b.size() ? b.size() - fin : 0;
}

inline bool plantillaObjeto(const Mapa& m, std::uint32_t claseId, std::uint32_t out[19]) {
  const auto& b = m.bin;
  const std::uint32_t nobj = rd32(b, 8), ncl = rd32(b, 0xc), defs = rd32(b, 0x1c), objs = rd32(b, 0x20);
  for (std::uint32_t i = 0; i < nobj; ++i) {
    const std::uint32_t c = rd32(b, objs + i * 76);
    if (c < ncl && (rd32(b, defs + c * 20) & 0xffff) == claseId) {
      for (int k = 0; k < 19; ++k) out[k] = rd32(b, objs + i * 76 + std::size_t(k) * 4);
      return true;
    }
  }

  const std::uint32_t base[19] = {0, 0x1000, 0, 0x1000, 0, 0xcaca1000, 0, 0, 0, 0, 0, 0, 0xffffffffu, 0,
                                  claseId == 0x48 ? 0x00020001u : 0u, 0x0001ffff, 0xffff0001u, 0, 0x0000ffff};
  std::memcpy(out, base, sizeof base);
  return false;
}

inline int asegurarClase(Mapa& m, std::uint32_t claseId, const char* modelo, const char* modelo2) {
  for (std::size_t i = 0; i < m.clases.size(); ++i) if (m.clases[i].claseId == claseId) return int(i);
  std::string motivo;
  if (!binReescribible(m.bin, motivo)) return -1;
  m.clases.push_back({claseId, 0, modelo, modelo2 ? modelo2 : "", 0});
  return int(m.clases.size() - 1);
}

inline bool esEnlace(const Objeto& o) {
  switch (o.claseId) {
    case 0x09: case 0x1c: case 0x1e: case 0x20: case 0x4c: case 0x4d: case 0x5b: case 0x60: return true;
    default: return false;
  }
}

inline void renumerar(Mapa& m, std::vector<Objeto>&& nuevos, std::vector<Trozo>&& trozos, const std::vector<int>& nuevoDe) {
  for (auto& o : nuevos) {
    if (!esEnlace(o) || o.nuevo) continue;
    const std::uint32_t l = o.palabras[0x30 / 4];
    if (l < nuevoDe.size()) o.palabras[0x30 / 4] = nuevoDe[l] >= 0 ? std::uint32_t(nuevoDe[l]) : 0xffffffffu;
  }
  for (auto& o : nuevos) o.nuevo = false;
  if (m.jugador >= 0 && std::size_t(m.jugador) < nuevoDe.size()) m.jugador = nuevoDe[std::size_t(m.jugador)];
  m.objetos = std::move(nuevos);
  m.trozosObj = std::move(trozos);
  for (std::size_t i = 0; i < m.objetos.size(); ++i) m.objetos[i].indice = int(i);
  for (auto& c : m.clases) c.usos = 0;
  for (const auto& o : m.objetos) if (o.tipo < m.clases.size()) ++m.clases[o.tipo].usos;
  juntar(m);
}

inline int quitarObjetos(Mapa& m, const std::vector<bool>& fuera) {
  std::vector<int> nuevoDe(m.objetos.size(), -1);
  std::vector<Objeto> nuevos;
  std::vector<Trozo> trozos;
  int n = 0;
  for (std::size_t i = 0; i < m.objetos.size(); ++i) {
    if (i < fuera.size() && fuera[i] && int(i) != m.jugador) { ++n; continue; }
    nuevoDe[i] = int(nuevos.size());
    nuevos.push_back(m.objetos[i]);
    trozos.push_back(i < m.trozosObj.size() ? m.trozosObj[i] : Trozo{});
  }
  if (n) renumerar(m, std::move(nuevos), std::move(trozos), nuevoDe);
  return n;
}

inline int insertarObjeto(Mapa& m, Objeto o, std::size_t donde) {
  donde = std::min(donde, m.objetos.size());
  std::vector<int> nuevoDe(m.objetos.size());
  for (std::size_t i = 0; i < m.objetos.size(); ++i) nuevoDe[i] = int(i < donde ? i : i + 1);
  std::vector<Objeto> nuevos = m.objetos;
  std::vector<Trozo> trozos = m.trozosObj;
  trozos.resize(nuevos.size());
  ponerRegistro(o);
  o.nuevo = true;
  Trozo tz;
  geometriaObjeto(m, o, tz);
  nuevos.insert(nuevos.begin() + std::ptrdiff_t(donde), o);
  trozos.insert(trozos.begin() + std::ptrdiff_t(donde), std::move(tz));
  renumerar(m, std::move(nuevos), std::move(trozos), nuevoDe);
  return int(donde);
}

inline std::vector<Objeto> objetosDisco(const Mapa& m) {
  Mapa t;
  t.tipo = m.tipo;
  t.salas.resize(m.salas.size());
  leerObjetos(t, m.bin);
  std::vector<Objeto> r;
  for (auto& o : t.objetos) if (!esCajaOArma(o)) r.push_back(std::move(o));
  return r;
}

inline void marcarQuitados(Mapa& m, const std::vector<Objeto>& disco) {
  std::size_t k = 0;
  for (auto& o : m.objetos) {
    if (esCajaOArma(o)) continue;
    if (k >= disco.size()) return;
    const auto& d = disco[k++];
    o.quitado = esDecorado(o) && o.salas.empty() && !d.salas.empty();
  }
}

inline std::size_t sitioNuevo(const Mapa& m) {
  std::size_t ultima = std::size_t(-1), hueco = m.objetos.size();
  for (std::size_t i = 0; i < m.objetos.size(); ++i) {
    const auto c = m.objetos[i].cat;
    if (c == Categoria::CajaArmas || c == Categoria::ArmaSuelta) ultima = i;
    if (m.objetos[i].claseId == 0x05 && hueco == m.objetos.size()) hueco = i;
  }
  return ultima != std::size_t(-1) ? ultima + 1 : hueco;
}

inline std::vector<std::uint8_t> escribirBin(const Mapa& m, std::string& error) {
  const auto& b = m.bin;
  if (!binReescribible(b, error)) return {};
  const PlanZonas zonas = planificarZonas(m);
  if (zonas.faltan) { error = zonas.error; return {}; }
  const std::uint32_t nsal = rd32(b, 4), ncl0 = rd32(b, 0xc), defs = rd32(b, 0x1c);
  std::vector<std::uint8_t> out(b.begin(), b.begin() + defs);
  std::vector<std::uint8_t> clases(b.begin() + defs, b.begin() + defs + ncl0 * 20);
  if (m.clases.size() > ncl0) {

    std::size_t fin = out.size();
    while (fin > 0x34 && out[fin - 1] == 0xca) --fin;
    out.resize(fin);
    auto cadena = [&](const std::string& s) { const std::uint32_t o = std::uint32_t(out.size()); out.insert(out.end(), s.begin(), s.end()); out.push_back(0); return o; };
    for (std::size_t c = ncl0; c < m.clases.size(); ++c) {
      const auto& cl = m.clases[c];
      const std::uint32_t om = cadena(cl.modelo), om2 = cadena(cl.modelo2);
      const std::size_t k = clases.size();
      clases.resize(k + 20, 0);
      wr32(clases, k, (cl.claseId & 0xffff) | (cl.flags << 16));
      wr32(clases, k + 4, om);
      wr32(clases, k + 12, om2);
    }
    while (out.size() % 4) out.push_back(0xca);
  }
  const std::uint32_t nuevasDefs = std::uint32_t(out.size());
  out.insert(out.end(), clases.begin(), clases.end());
  const std::uint32_t objs = std::uint32_t(out.size());
  for (const auto& o : m.objetos) {
    const std::size_t k = out.size();
    out.resize(k + 76);
    std::memcpy(out.data() + k, o.palabras, 76);
  }
  std::vector<std::vector<std::uint32_t>> listas(nsal);
  for (const auto& o : m.objetos)
    for (auto r : o.salas) if (r < nsal) listas[r].push_back(std::uint32_t(o.indice));
  std::vector<std::uint32_t> inicio(nsal);
  for (std::uint32_t r = 0; r < nsal; ++r) {
    std::sort(listas[r].begin(), listas[r].end());

    const bool vaciaCero = listas[r].empty() && rd32(b, rd32(b, 0x24) + r * 8) == 0 && rd32(b, rd32(b, 0x24) + r * 8 + 4) == 0;
    inicio[r] = vaciaCero ? 0 : std::uint32_t(out.size());
    for (auto i : listas[r]) wr32(out, out.size(), i);
  }
  const std::uint32_t salas = std::uint32_t(out.size());
  for (std::uint32_t r = 0; r < nsal; ++r) { wr32(out, out.size(), std::uint32_t(listas[r].size())); wr32(out, out.size(), inicio[r]); }

  const std::uint32_t xViejo = rd32(b, 0x24) + nsal * 8, taViejo = rd32(b, 0x28), tbViejo = rd32(b, 0x2c), cnt = rd32(b, 0x10);
  const std::uint32_t delta = std::uint32_t(out.size()) - xViejo;
  out.insert(out.end(), b.begin() + xViejo, b.begin() + tbViejo);
  const std::uint32_t ta = taViejo + delta, tb = tbViejo + delta;
  for (std::uint32_t i = 0; i < cnt; ++i) { wr32(out, ta + i * 16 + 8, rd32(b, taViejo + i * 16 + 8) + delta); wr32(out, ta + i * 16 + 12, rd32(b, taViejo + i * 16 + 12) + delta); }
  for (std::uint32_t r = 0; r < nsal; ++r) { wr32(out, out.size(), rd32(b, tbViejo + r * 8)); wr32(out, out.size(), rd32(b, tbViejo + r * 8 + 4) + delta); }
  while (out.size() % 2048) out.push_back(0xcd);
  wr32(out, 8, std::uint32_t(m.objetos.size()));
  wr32(out, 0xc, std::uint32_t(m.clases.size()));
  wr32(out, 0x14, zonas.total);
  for (std::uint32_t k = 0; k < zonas.total; ++k) out[0x30 + k / 8] |= std::uint8_t(1u << (k % 8));
  wr32(out, 0x18, std::uint32_t(m.jugador));
  wr32(out, 0x1c, nuevasDefs);
  wr32(out, 0x20, objs);
  wr32(out, 0x24, salas);
  wr32(out, 0x28, ta);
  wr32(out, 0x2c, tb);
  return out;
}

inline bool dlfCoherente(const std::vector<std::uint8_t>& d, std::string& motivo) {
  if (d.size() < 0x70) { motivo = "DLF.RFF demasiado corto"; return false; }
  const std::uint32_t w0 = rd32(d, 0), w1 = rd32(d, 4), w2 = rd32(d, 8), w3 = rd32(d, 0xc), fin = rd32(d, 0x2c);
  if (!(0x70 <= w3 && w3 < w0 && w0 < w1 && w1 < w2 && w2 < fin && fin <= d.size())) { motivo = "cabecera de DLF.RFF distinta de la medida"; return false; }
  if (rd32(d, w3) != 0x00990318u) { motivo = "DLF.RFF no lleva el .BIN donde dice +0xc"; return false; }
  for (const std::size_t k : {std::size_t(0x68), std::size_t(0x6c)})
    if (rd32(d, k) < w0 || rd32(d, k) > w1) { motivo = "palabra +0x68/+0x6c de DLF.RFF fuera de S0"; return false; }
  for (std::size_t i = fin; i < d.size(); ++i)
    if (d[i] != 0xcd) { motivo = "datos detras del fin de DLF.RFF"; return false; }
  return true;
}

inline std::vector<std::uint8_t> escribirDlf(const std::vector<std::uint8_t>& d, const std::vector<std::uint8_t>& bin, std::string& error) {
  if (!dlfCoherente(d, error)) return {};
  const std::uint32_t w0 = rd32(d, 0), w3 = rd32(d, 0xc), fin = rd32(d, 0x2c);
  const std::size_t util = finUtilBin(bin);
  if (util > bin.size() || util % 4) { error = "el .BIN nuevo no tiene la forma sencilla"; return {}; }
  std::vector<std::uint8_t> out(d.begin(), d.begin() + w3);
  out.insert(out.end(), bin.begin(), bin.begin() + std::ptrdiff_t(util));
  out.insert(out.end(), d.begin() + w0, d.begin() + fin);
  const std::int64_t delta = std::int64_t(util) - std::int64_t(w0 - w3);
  for (const std::size_t k : {std::size_t(0), std::size_t(4), std::size_t(8), std::size_t(0x2c), std::size_t(0x68), std::size_t(0x6c)})
    wr32(out, k, std::uint32_t(std::int64_t(rd32(d, k)) + delta));
  while (out.size() % 2048) out.push_back(0xcd);
  return out;
}

inline std::vector<std::uint8_t> escribirDlfCopia(const Mapa& m, const std::vector<std::uint8_t>& bin, std::string& error) {
  if (!dlfCoherente(m.dlf, error)) return {};
  return escribirDlf(dlfConZonas(m, planificarZonas(m)), bin, error);
}

inline std::vector<Salida> leerSalidas(const fs::path& p, const std::string& codigo) {
  std::vector<Salida> v;
  std::ifstream f(p);
  std::string ln;
  while (std::getline(f, ln)) {
    if (ln.empty() || ln[0] == '#') continue;
    char nm[32] = {}, tp[8] = {};
    Salida s;
    if (std::sscanf(ln.c_str(), "%31s %7s %d %d %d %d", nm, tp, &s.p[0], &s.p[1], &s.p[2], &s.rumbo) >= 5 && codigo == nm && (tp[0] == 'J' || tp[0] == 'j')) {
      s.rumbo = s.rumbo < 0 ? -1 : (s.rumbo & 4095);
      v.push_back(s);
    }
  }
  return v;
}

template <class F> inline bool insistir(const fs::path& p, F f) {
  std::error_code ec;
  for (int i = 0; i < 40; ++i) {
    ec.clear();
    f(ec);
    if (!ec) { if (i) logf("%s estaba ocupado: hecho al intento %d\n", p.filename().string().c_str(), i + 1); return true; }
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  logf("%s: %s\n", p.string().c_str(), ec.message().c_str());
  return false;
}
inline bool ponerEnSuSitio(const fs::path& tmp, const fs::path& p) { return insistir(p, [&](std::error_code& ec) { fs::rename(tmp, p, ec); }); }
inline bool borrarArchivo(const fs::path& p) { return insistir(p, [&](std::error_code& ec) { fs::remove(p, ec); }); }
inline bool escribirTexto(const fs::path& p, const std::string& t) {
  const fs::path tmp = p.string() + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary);
    if (!f) return false;
    f << t;
    if (!f) return false;
  }
  return ponerEnSuSitio(tmp, p);
}
inline bool escribirBytes(const fs::path& p, const std::vector<std::uint8_t>& d) {
  const fs::path tmp = p.string() + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
    if (!f) return false;
  }
  return ponerEnSuSitio(tmp, p);
}

inline std::string textoSalidas(const Copia& c) {
  std::ostringstream s;
  s << "# Salidas de jugador de la copia multijugador de " << c.codigo << " (sf3_editor). Mismo formato que puntos_salida.txt:\r\n"
    << "# MAPA J x y z rumbo   (juego, y arriba = de pie = suelo + 95; rumbo 0..4095 mirando a (sen, cos) en x, z; -1 = automatico)\r\n";
  for (const auto& p : c.salidas) s << c.codigo << " J " << p.p[0] << ' ' << p.p[1] << ' ' << p.p[2] << ' ' << p.rumbo << "\r\n";
  return s.str();
}

inline std::string textoMapa(const Copia& c, const Mapa& m) {
  std::ostringstream s;
  s << "# Copia multijugador de un mapa, hecha con sf3_editor \r\n"
    << "formato 1\r\n"
    << "base " << c.base << "\r\n"
    << "bin " << (c.binPropio ? c.codigo + ".BIN" : std::string("original")) << "\r\n"
    << "dlf " << (c.binPropio ? std::string("DLF.RFF") : std::string("original")) << "\r\n"
    << "wld " << (c.binPropio ? std::string("WLDEMD.HOG") : std::string("original")) << "\r\n"
    << "salidas salidas.txt\r\n"
    << "# resumen: " << c.salidas.size() << " salidas, " << m.contar(Categoria::CajaArmas) << " cajas, " << m.contar(Categoria::ArmaSuelta)
    << " armas o chalecos sueltos, " << m.objetos.size() << " objetos, " << m.geo.caras.size() << " caras cambiadas, " << m.geo.muros.size() << " muros\r\n";
  return s.str();
}

inline bool leerMapaTxt(const fs::path& carpeta, std::string& base, bool& binPropio) {
  std::ifstream f(carpeta / "mapa.txt");
  if (!f) return false;
  std::string ln;
  bool formato = false;
  base.clear(); binPropio = false;
  while (std::getline(f, ln)) {
    if (!ln.empty() && ln.back() == '\r') ln.pop_back();
    if (ln.rfind("formato ", 0) == 0) formato = ln.substr(8) == "1";
    else if (ln.rfind("base ", 0) == 0) base = ln.substr(5);
    else if (ln.rfind("bin ", 0) == 0) binPropio = ln.substr(4) != "original";
  }
  return formato && !base.empty();
}

inline std::vector<std::string> listarCopias(const fs::path& dir) {
  std::vector<std::string> v;
  std::error_code ec;
  for (const auto& e : fs::directory_iterator(dir, ec)) {
    if (!e.is_directory()) continue;
    std::string base;
    bool bp = false;
    if (leerMapaTxt(e.path(), base, bp)) v.push_back(e.path().filename().string());
  }
  std::sort(v.begin(), v.end());
  return v;
}

inline std::vector<Salida> salidasRepartidas(const std::string& codigo, const std::int32_t inicio[3], std::size_t n = 12) {
  std::vector<Salida> out;
  const auto* t = salidasComprobadas(codigo);
  if (!t || t->empty()) return out;
  std::vector<bool> usada(t->size(), false);
  auto d2 = [](const std::array<std::int32_t, 3>& a, const std::int32_t* b) {
    const double dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return dx * dx + dy * dy * 4 + dz * dz;
  };
  std::size_t mejor = 0;
  for (std::size_t i = 1; i < t->size(); ++i) if (d2((*t)[i], inicio) < d2((*t)[mejor], inicio)) mejor = i;
  while (out.size() < n && out.size() < t->size()) {
    usada[mejor] = true;
    Salida s;
    for (int k = 0; k < 3; ++k) s.p[k] = (*t)[mejor][std::size_t(k)];
    out.push_back(s);
    double lejos = -1;
    for (std::size_t i = 0; i < t->size(); ++i) {
      if (usada[i]) continue;
      double dm = 1e300;
      for (const auto& q : out) dm = std::min(dm, d2((*t)[i], q.p));
      if (dm > lejos) { lejos = dm; mejor = i; }
    }
    if (lejos < 0) break;
  }
  return out;
}

}
