#pragma once

#include "sf/assets/emd_scene.hpp"
#include "sf/assets/fog_archive.hpp"
#include "sf/assets/gmd_model.hpp"
#include "sf/assets/hog_archive.hpp"
#include "sf/assets/mission_objects.hpp"
#include "sf/disc/iso9660.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "../sf3_nativo/mapas_sf2.hpp"
#include "nombres.hpp"
#include "registro.hpp"

namespace editor {

namespace fs = std::filesystem;
using namespace sf::assets;

struct Vert {
  float x, y, z;
  float u, v;
  std::uint8_t r, g, b, a;
  std::uint16_t tpage, clut;
};

struct Rango {
  std::int32_t primero = 0;
  std::int32_t cuantos = 0;
};

enum class Categoria : int {
  Salida = 0,
  Reaparicion,
  CajaArmas,
  ArmaSuelta,
  Personaje,
  Puerta,
  Objeto,
  Logico,
  Cuantas
};

inline const char* nombreCategoria(Categoria c) {
  switch (c) {
    case Categoria::Salida: return "Inicio de jugador";
    case Categoria::Reaparicion: return "Punto de reaparición";
    case Categoria::CajaArmas: return "Caja de armas";
    case Categoria::ArmaSuelta: return "Arma o chaleco suelto";
    case Categoria::Personaje: return "Personaje";
    case Categoria::Puerta: return "Puerta";
    case Categoria::Objeto: return "Objeto";
    case Categoria::Logico: return "Objeto lógico";
    default: return "?";
  }
}

inline std::array<std::uint8_t, 3> colorCategoria(Categoria c) {
  switch (c) {
    case Categoria::Salida: return {90, 230, 120};
    case Categoria::Reaparicion: return {80, 200, 210};
    case Categoria::CajaArmas: return {255, 208, 32};
    case Categoria::ArmaSuelta: return {255, 72, 60};
    case Categoria::Personaje: return {225, 120, 190};
    case Categoria::Puerta: return {170, 120, 230};
    case Categoria::Objeto: return {150, 178, 255};
    case Categoria::Logico: return {130, 130, 150};
    default: return {255, 255, 255};
  }
}

inline std::array<std::uint8_t, 3> colorChaleco() { return {60, 255, 90}; }
inline std::array<std::uint8_t, 3> colorSalidaLinea() { return {48, 160, 255}; }

struct Sala {
  std::string nombre;
  int indice = 0;
  std::uint32_t flags = 0;
  int banco = 0;
  int secciones = 0, poligonos = 0, vertices = 0, triangulos = 0;
  int sinDibujar = 0;
  std::size_t bytes = 0;
  float caja[6]{1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f};
  Rango opaco, semi;
  std::vector<std::uint16_t> objetos;
};

struct Objeto {
  int indice = 0;
  bool nuevo = false;
  bool quitado = false;
  std::uint32_t tipo = 0;
  std::uint32_t claseId = 0;
  std::uint32_t claseFlags = 0;
  std::string modelo, modelo2;
  std::string fuenteModelo;
  Categoria cat = Categoria::Objeto;
  std::int32_t pos[3]{};
  std::int16_t giro[9]{};
  double rumbo = 0;
  std::uint32_t palabras[19]{};
  std::vector<std::uint16_t> salas;
  Rango opaco, semi;
  float caja[6]{1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f};
  bool conModelo = false;

  float mx() const { return float(pos[0]); }
  float my() const { return float(-pos[1]); }
  float mz() const { return float(pos[2]); }
};

inline bool esEspecial(const Objeto& o) { return (o.claseId == 0x48 || o.claseId == 0x47) && contenidoEspecial(o.palabras[9]); }
inline bool esMunicion(const Objeto& o) { return contenidoMunicion(o.palabras[9], o.claseId == 0x48); }
inline std::array<std::uint8_t, 3> colorEspecial() { return {255, 90, 255}; }
inline std::array<std::uint8_t, 3> colorMunicion() { return {255, 130, 20}; }
inline std::array<std::uint8_t, 3> colorCaja(std::uint32_t contenido) {
  return contenidoEspecial(contenido) ? colorEspecial() : contenidoMunicion(contenido, true) ? colorMunicion() : colorCategoria(Categoria::CajaArmas);
}

inline std::array<std::uint8_t, 3> colorObjeto(const Objeto& o) {
  if (o.claseId == 0x48) return colorCaja(o.palabras[9]);
  if (esEspecial(o)) return colorEspecial();
  if (o.cat == Categoria::ArmaSuelta && (o.palabras[9] & 0x4000)) return colorChaleco();
  return colorCategoria(o.cat);
}

struct Clase {
  std::uint32_t claseId = 0, flags = 0;
  std::string modelo, modelo2;
  int usos = 0;
};

struct EntradaFog {
  std::string nombre;
  std::size_t bytes = 0;
  std::uint32_t sector = 0, sectores = 0;
};

enum class EstadoCara : std::uint8_t {
  Normal,
  Atravesable,
  Invisible,
  Solida,
  Quitada,
  Cuantos
};
struct Cara {
  int sala = 0, sec = 0, pol = 0;
  int n = 3;
  float v[4][3]{};
  bool seVe = false;
  bool material = false;
  bool choca = false;
  std::uint32_t clave() const { return std::uint32_t(sala) << 16 | std::uint32_t(sec) << 8 | std::uint32_t(pol); }
};

constexpr int kMaxVeces = 16;
struct Piel {
  std::int32_t pag = 0, fila = 0;
  std::int32_t u = 0, v = 0, w = 0, h = 0;
  std::int32_t orient = 0;
  std::int32_t nx = 1, ny = 1;
  std::int32_t luz = 100;
  bool agujeros = false;
  bool operator==(const Piel&) const = default;
};

struct Muro {
  bool caja = false;
  std::int32_t a[3]{}, b[3]{};
  std::int32_t alto = 400;
  std::int32_t sala = 0;
  std::int32_t giro = 0;
  bool negro = false;
  std::int32_t fundido = 500;
  bool choca = true;
  bool textura = false;
  Piel piel;
  bool seVe() const { return negro || textura; }
  bool operator==(const Muro&) const = default;
};
struct Geo {
  std::map<std::uint32_t, EstadoCara> caras;
  std::vector<Muro> muros;
  bool operator==(const Geo&) const = default;
  bool vacia() const { return caras.empty() && muros.empty(); }
};

struct TriSel {
  float a[3], b[3], c[3];
  std::int32_t dueno;
  std::int32_t cara = -1;
  bool dibujado = true;
  bool suelo = true;
};

enum class TipoMapa { Minijuego, DosJugadores, UnJugador, Otro };

struct Trozo {
  std::vector<Vert> op, se;
  std::vector<std::int32_t> caraOp, caraSe;
  std::vector<std::int32_t> ocultas;
};

struct Mapa {
  std::string ruta;
  std::string codigo;
  TipoMapa tipo = TipoMapa::Otro;
  int datModo = -1;
  std::vector<std::uint8_t> dat;
  std::vector<EntradaFog> archivos;
  std::vector<std::uint16_t> vram[2];
  std::uint32_t mascaraVlf = 0;
  std::vector<Vert> opaco, semi;
  std::vector<Sala> salas;
  std::vector<Objeto> objetos;
  std::vector<Clase> clases;
  std::vector<TriSel> triSel;
  std::size_t binBytes = 0;
  std::uint32_t binCabecera[12]{};
  int jugador = -1;
  std::string errorObjetos;
  float mn[3]{1e9f, 1e9f, 1e9f}, mx[3]{-1e9f, -1e9f, -1e9f};
  int triangulosSalas = 0, triangulosObjetos = 0;

  std::vector<std::uint8_t> bin;
  std::vector<std::uint8_t> dlf;
  std::vector<std::uint8_t> wld;
  std::vector<Trozo> trozosSalas, trozosObj;
  std::map<std::string, std::vector<std::byte>> modelos;

  std::vector<std::optional<EmdScene>> escenas;
  std::vector<Cara> caras;
  std::vector<std::int32_t> primeraCara;
  std::map<std::uint32_t, std::int32_t> indiceCara;
  Geo geo;
  EstadoCara estado(const Cara& c) const { const auto it = geo.caras.find(c.clave()); return it == geo.caras.end() ? EstadoCara::Normal : it->second; }
  int clasesOriginales = 0;

  int contar(Categoria c) const {
    int n = 0;
    for (const auto& o : objetos) n += o.cat == c ? 1 : 0;
    return n;
  }
};

inline std::vector<std::byte> copia(std::span<const std::byte> s) { return {s.begin(), s.end()}; }
inline std::uint32_t le32(std::span<const std::byte> b, std::size_t o) {
  if (o + 4 > b.size()) return 0;
  return std::to_integer<std::uint32_t>(b[o]) | std::to_integer<std::uint32_t>(b[o + 1]) << 8 |
         std::to_integer<std::uint32_t>(b[o + 2]) << 16 | std::to_integer<std::uint32_t>(b[o + 3]) << 24;
}
inline std::uint32_t zr32(const std::uint8_t* b) { return std::uint32_t(b[0]) | std::uint32_t(b[1]) << 8 | std::uint32_t(b[2]) << 16 | std::uint32_t(b[3]) << 24; }
inline void zw32(std::uint8_t* b, std::uint32_t v) { for (int k = 0; k < 4; ++k) b[k] = std::uint8_t(v >> (8 * k)); }
inline std::int16_t le16s(std::span<const std::byte> b, std::size_t o) {
  if (o + 2 > b.size()) return 0;
  return std::int16_t(std::to_integer<std::uint16_t>(b[o]) | std::to_integer<std::uint16_t>(b[o + 1]) << 8);
}

inline void cargarVram(const FogArchive& fog, const char* hog, std::vector<std::uint16_t>& vram) {
  vram.assign(1024 * 512, 0);
  std::span<const std::byte> bytes;
  try { bytes = fog.file(hog); } catch (const std::exception&) { return; }
  if (bytes.size() < 32) return;
  auto h = HogArchive::parse(copia(bytes));
  for (const auto& e : h.entries()) {
    const auto d = h.file(e.name);
    auto rd = [&](std::size_t o) { return std::uint16_t(std::to_integer<std::uint16_t>(d[o]) | (std::to_integer<std::uint16_t>(d[o + 1]) << 8)); };
    if (e.name.rfind("TP", 0) == 0 && d.size() == 32768) {

      const int p = std::stoi(e.name.substr(2, 2));
      const int x0 = (p & 15) * 64, y0 = (p >> 4) * 256;
      for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 64; ++x) vram[std::size_t((y0 + y) * 1024 + x0 + x)] = rd(std::size_t((y * 64 + x) * 2));
    } else if (e.name == "ZCLUT.BIN") {
      for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 256; ++x) {
          const std::size_t o = std::size_t((y * 256 + x) * 2);
          if (o + 1 >= d.size()) break;
          vram[std::size_t((480 + y) * 1024 + 768 + x)] = rd(o);
        }
    }
  }
}

struct DibujoComun { int x, y, w, h; std::vector<std::uint16_t> pix; };
inline std::vector<DibujoComun> leerDibujosComunes(std::span<const std::byte> exe) {
  std::vector<DibujoComun> r;
  auto bloque = [&](std::size_t o, DibujoComun& d) -> std::size_t {
    if (o + 12 > exe.size()) return 0;
    const std::uint32_t n = le32(exe, o), xy = le32(exe, o + 4), wh = le32(exe, o + 8);
    d.x = int(xy & 0xffff); d.y = int(xy >> 16); d.w = int(wh & 0xffff); d.h = int(wh >> 16);
    if (d.w == 0 || d.h == 0 || d.x + d.w > 1024 || d.y + d.h > 512 || n != 12u + 2u * unsigned(d.w) * unsigned(d.h) || o + n > exe.size()) return 0;
    return n;
  };
  for (std::size_t o = 0; o + 20 <= exe.size(); o += 4) {
    const std::uint32_t tipo = le32(exe, o + 4);
    if (le32(exe, o) != 0x10 || (tipo != 0x84000009u && tipo != 0x84000002u)) continue;
    DibujoComun pal, im;
    const std::size_t a = (tipo & 8) ? bloque(o + 8, pal) : 0;
    if ((tipo & 8) && !a) continue;
    const std::size_t n = bloque(o + 8 + a, im);
    if (!n) continue;
    const int pag = (im.y >> 8) * 16 + im.x / 64;
    if (pag != 12 && pag != 13 && pag != 28 && pag != 31) continue;
    im.pix.resize(std::size_t(im.w) * std::size_t(im.h));
    for (std::size_t k = 0; k < im.pix.size(); ++k) im.pix[k] = std::uint16_t(le16s(exe, o + 8 + a + 12 + 2 * k));
    r.push_back(std::move(im));
  }
  return r;
}
inline void ponerDibujosComunes(sf::disc::Iso9660Image& disco, std::vector<std::uint16_t>& vram) {
  static const std::vector<DibujoComun> comunes = [&] {
    std::vector<DibujoComun> v;
    try { const auto e = disco.readFile("SCUS_946.40"); v = leerDibujosComunes(std::as_bytes(std::span(e))); } catch (const std::exception& ex) { logf("dibujos comunes: %s\n", ex.what()); }
    logf("dibujos comunes del juego: %zu\n", v.size());
    return v;
  }();
  if (vram.size() != 1024 * 512) return;
  for (const auto& d : comunes)
    for (int y = 0; y < d.h; ++y) std::memcpy(&vram[std::size_t((d.y + y) * 1024 + d.x)], &d.pix[std::size_t(y * d.w)], std::size_t(d.w) * 2);
}

inline std::uint16_t paginaReal(std::uint16_t pagina, std::uint32_t mascaraSala, std::uint32_t mascaraMapa) {
  const auto p = sf::assets::resolveEmdTexturePageSource(pagina, mascaraSala, mascaraMapa);
  return p ? std::uint16_t((pagina & ~0x1fu) | *p) : pagina;
}

struct Hmd {
  struct Pieza { float tr[3]{}; int padre = -1; };
  struct V { int pieza; float x, y, z; };
  struct Tri { std::uint16_t idx[3]; std::uint8_t uv[3][2]; std::uint16_t clut, tpage; };
  std::vector<Pieza> piezas;
  std::vector<V> verts;
  std::vector<Tri> tris;
};

inline bool leerHmd(std::span<const std::byte> h, Hmd& out) {
  if (h.size() < 0x24) return false;
  const std::uint32_t piezas = le32(h, 4), tw = le32(h, 8);
  if (piezas == 0 || piezas > 64) return false;
  std::size_t cur = 0x24 + std::size_t(tw) * 4;
  for (std::uint32_t i = 0; i < piezas; ++i) {
    if (cur + 0x44 > h.size()) return false;
    const std::uint32_t sz = le32(h, cur);
    Hmd::Pieza p;
    p.tr[0] = le16s(h, cur + 0x22); p.tr[1] = -le16s(h, cur + 0x24); p.tr[2] = le16s(h, cur + 0x26);
    const unsigned dv = std::uint16_t(le16s(h, cur + 0x34));
    p.padre = le16s(h, cur + 0x38);
    for (unsigned k = 0; k < dv && cur + 0x44 + k * 8 + 6 <= h.size(); ++k)
      out.verts.push_back({int(i), float(le16s(h, cur + 0x44 + k * 8)), float(le16s(h, cur + 0x46 + k * 8)), float(le16s(h, cur + 0x48 + k * 8))});
    out.piezas.push_back(p);
    if (sz == 0) return false;
    cur += sz;
  }
  for (std::uint32_t t = 0; t < tw / 4; ++t) {
    const std::size_t o = 0x24 + std::size_t(t) * 16;
    const std::uint32_t w0 = le32(h, o), w1 = le32(h, o + 4), w2 = le32(h, o + 8), w3 = le32(h, o + 12);
    Hmd::Tri tr{};
    tr.idx[0] = std::uint16_t((w2 >> 16) / 8); tr.idx[1] = std::uint16_t((w3 & 0xffff) / 8); tr.idx[2] = std::uint16_t((w3 >> 16) / 8);
    const std::uint32_t w[3] = {w0, w1, w2};
    for (int k = 0; k < 3; ++k) { tr.uv[k][0] = std::uint8_t(w[k]); tr.uv[k][1] = std::uint8_t(w[k] >> 8); }
    tr.clut = std::uint16_t(w0 >> 16); tr.tpage = std::uint16_t(w1 >> 16);
    if (tr.idx[0] < out.verts.size() && tr.idx[1] < out.verts.size() && tr.idx[2] < out.verts.size()) out.tris.push_back(tr);
  }
  return !out.tris.empty();
}

inline void ampliar(float* caja, float x, float y, float z) {
  caja[0] = std::min(caja[0], x); caja[1] = std::min(caja[1], y); caja[2] = std::min(caja[2], z);
  caja[3] = std::max(caja[3], x); caja[4] = std::max(caja[4], y); caja[5] = std::max(caja[5], z);
}

inline TipoMapa tipoPorNombre(const std::string& ruta, const std::string& codigo, int datModo) {
  if (codigo.rfind("ARENA", 0) == 0 && codigo.size() == 7) {
    const int n = std::atoi(codigo.c_str() + 5);
    if (n > 20) return TipoMapa::DosJugadores;
    if (datModo == 3 || (datModo < 0 && n >= 1 && n <= 10)) return TipoMapa::Minijuego;
    if (datModo == 5 || (datModo < 0 && n >= 11 && n <= 20)) return TipoMapa::DosJugadores;
    return n <= 10 ? TipoMapa::Minijuego : TipoMapa::DosJugadores;
  }
  if (ruta.rfind("FOG/", 0) == 0) return TipoMapa::UnJugador;
  return TipoMapa::Otro;
}

inline void categorizar(const Mapa& m, Objeto& o) {
  const bool esArena = m.tipo == TipoMapa::Minijuego || m.tipo == TipoMapa::DosJugadores;
  const std::uint32_t tipo38 = o.palabras[0x38 / 4] >> 16, w24 = o.palabras[0x24 / 4];
  auto modeloEs = [&](const char* n) { return o.modelo.rfind(n, 0) == 0; };
  if (o.indice == m.jugador || (esArena && o.claseId == 0x00 && tipo38 == 1)) o.cat = Categoria::Salida;
  else if (esArena && o.claseId == 0x5b) o.cat = Categoria::Reaparicion;
  else if (o.claseId == 0x48 || modeloEs("WEPCRATE")) o.cat = Categoria::CajaArmas;
  else if (esArena && (o.claseId == 0x47 || (tipo38 == 0 && w24 != 0 && !o.modelo.empty()))) o.cat = Categoria::ArmaSuelta;
  else if (tipo38 == 1 && !o.modelo.empty()) o.cat = Categoria::Personaje;
  else if (o.claseId == 0x0e || o.claseId == 0x10) o.cat = Categoria::Puerta;
  else if (o.modelo.empty() || o.modelo.rfind("INVIS", 0) == 0) o.cat = Categoria::Logico;
  else o.cat = Categoria::Objeto;
}

inline bool esCajaOArma(const Objeto& o) { return o.cat == Categoria::CajaArmas || o.cat == Categoria::ArmaSuelta; }

inline bool esDecorado(const Objeto& o) {
  if ((o.cat != Categoria::Puerta && o.cat != Categoria::Objeto) || o.modelo.empty()) return false;
  return o.claseId != 0x0a && o.claseId != 0x31 && o.claseId != 0x46 && o.claseId != 0x7a;
}

inline bool fueraMultijugador(const Mapa& m, const Objeto& o) {
  if (o.cat == Categoria::Salida || o.cat == Categoria::Reaparicion || o.cat == Categoria::Personaje || o.cat == Categoria::Logico) return true;
  return m.tipo == TipoMapa::Minijuego && (o.claseId == 0x0a || o.claseId == 0x31 || o.claseId == 0x46);
}

inline bool esLuz(const Objeto& o) {
  switch (o.claseId) { case 0x09: case 0x32: case 0x37: case 0x38: case 0x39: case 0x3a: case 0x3c: case 0x3f: case 0x62: return true; default: return false; }
}

inline void ponerRegistro(Objeto& o) {
  std::uint8_t b[76];
  std::memcpy(b, o.palabras, 76);
  std::memcpy(b + 4, o.giro, 18);
  std::memcpy(b + 0x18, o.pos, 12);
  std::memcpy(o.palabras, b, 76);
}

inline bool vaTumbada(const Objeto& o) { return o.claseId == 0x48; }
inline bool cajaMalPuesta(const Objeto& o) { return vaTumbada(o) && std::abs(int(o.giro[4])) > 2896; }

inline double rumboDe(const std::int16_t (&g)[9]) {
  if (std::abs(int(g[2])) + std::abs(int(g[8])) > 64) return std::atan2(double(g[2]), double(g[8]));
  return std::atan2(-double(g[6]), double(g[0]));
}

inline void ponerRumbo(Objeto& o, int a) {
  const double r = (a & 4095) * 2.0 * 3.14159265358979 / 4096.0;
  const std::int16_t c = std::int16_t(std::lround(std::cos(r) * 4096)), s = std::int16_t(std::lround(std::sin(r) * 4096));
  const std::int16_t liso[9] = {c, 0, s, 0, 4096, 0, std::int16_t(-s), 0, c}, caja[9] = {0, c, s, -4096, 0, 0, 0, std::int16_t(-s), c};
  std::memcpy(o.giro, vaTumbada(o) ? caja : liso, sizeof liso);
  o.rumbo = std::atan2(double(s), double(c));
}

inline void girarEnY(Objeto& o, int paso) {
  const double r = (paso & 4095) * 2.0 * 3.14159265358979 / 4096.0, c = std::cos(r), s = std::sin(r);
  std::int16_t g[9];
  for (int k = 0; k < 3; ++k) {
    g[k] = std::int16_t(std::lround(c * o.giro[k] + s * o.giro[6 + k]));
    g[3 + k] = o.giro[3 + k];
    g[6 + k] = std::int16_t(std::lround(-s * o.giro[k] + c * o.giro[6 + k]));
  }
  std::memcpy(o.giro, g, sizeof g);
}

inline int anguloJuego(double rumbo) { return int(std::lround(std::fmod(rumbo / (2 * 3.14159265358979) * 4096.0 + 8192.0, 4096.0))) & 4095; }

inline void geometriaObjeto(const Mapa& m, Objeto& o, Trozo& tz) {
  tz = {};
  double R[9];
  for (int k = 0; k < 9; ++k) R[k] = o.giro[k] / 4096.0;
  R[1] = -R[1]; R[3] = -R[3]; R[5] = -R[5]; R[7] = -R[7];
  o.rumbo = rumboDe(o.giro);
  const std::uint32_t mascaraSala = o.salas.empty() || o.salas[0] >= m.escenas.size() || !m.escenas[o.salas[0]] ? 0 : m.escenas[o.salas[0]]->texturePageMask();
  auto buscar = [&](const std::string& nombre, const char* ext, std::string& fuente) -> const std::vector<std::byte>* {
    const std::string n = nombre.substr(0, nombre.find('.')) + ext;
    auto it = m.modelos.find(n);
    if (it == m.modelos.end()) return nullptr;
    fuente = n;
    return &it->second;
  };
  const double P[3] = {double(o.pos[0]), -double(o.pos[1]), double(o.pos[2])};
  auto xf = [&](double x, double y, double z, float w[3]) {
    for (int k = 0; k < 3; ++k) w[k] = float(R[k * 3] * x + R[k * 3 + 1] * y + R[k * 3 + 2] * z + P[k]);
  };
  std::string fuente;
  o.fuenteModelo.clear();
  if (o.cat != Categoria::Salida && o.cat != Categoria::Reaparicion && !o.modelo.empty() && o.modelo.rfind("INVIS", 0) != 0) {
    if (const auto* h = buscar(o.modelo, ".HMD", fuente)) {

      Hmd hm;
      if (leerHmd(*h, hm)) {
        if (o.cat == Categoria::Objeto || o.cat == Categoria::Logico) o.cat = Categoria::Personaje;
        std::vector<std::array<float, 3>> T(hm.piezas.size(), {0, 0, 0});
        std::function<std::array<float, 3>(int, int)> sum = [&](int i, int depth) -> std::array<float, 3> {
          if (i < 0 || std::size_t(i) >= hm.piezas.size() || depth > 64) return {0, 0, 0};
          auto p = sum(hm.piezas[std::size_t(i)].padre, depth + 1);
          for (int k = 0; k < 3; ++k) p[std::size_t(k)] += hm.piezas[std::size_t(i)].tr[k];
          return p;
        };
        for (std::size_t i = 0; i < hm.piezas.size(); ++i) T[i] = sum(int(i), 0);

        const double ch = std::cos(o.rumbo + 3.14159265358979), sh = std::sin(o.rumbo + 3.14159265358979);
        for (const auto& t : hm.tris)
          for (int c = 0; c < 3; ++c) {
            const auto& v = hm.verts[t.idx[c]];
            const auto& tt = T[std::size_t(v.pieza)];
            const double wx = v.x + tt[0], wy = v.y + tt[1], wz = v.z + tt[2];
            const double x = wx * ch + wz * sh, z = -wx * sh + wz * ch;
            tz.op.push_back(Vert{float(P[0] + x), float(P[1] + wy), float(P[2] + z), float(t.uv[c][0]), float(t.uv[c][1]), 120, 120, 120, 0, t.tpage, t.clut});
          }
        o.fuenteModelo = fuente;
      }
    } else if (const auto* g = buscar(o.modelo, ".GMD", fuente)) {
      GmdModel gm = GmdModel::parse(*g);
      const auto& vs = gm.vertices();
      for (const auto& t : gm.triangles()) {
        if (t.degenerate) continue;
        if (t.vertex_indices[0] >= vs.size() || t.vertex_indices[1] >= vs.size() || t.vertex_indices[2] >= vs.size()) continue;
        if (t.texture_page == 0 && t.clut == 0) continue;
        auto& out = t.semi_transparent ? tz.se : tz.op;
        float w[3][3];
        for (int c = 0; c < 3; ++c) {
          const auto& v = vs[t.vertex_indices[std::size_t(c)]];
          xf(v.x, v.y, v.z, w[c]);
        }

        const double e1[3] = {w[1][0] - w[0][0], w[1][1] - w[0][1], w[1][2] - w[0][2]}, e2[3] = {w[2][0] - w[0][0], w[2][1] - w[0][1], w[2][2] - w[0][2]};
        double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const double ln = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        double luz = 1.0;
        if (ln > 1e-9) {
          static const double L[3] = {0.35, -0.85, 0.40};
          const double d = std::fabs((n[0] * L[0] + n[1] * L[1] + n[2] * L[2]) / ln);
          luz = 0.58 + 0.42 * d;
        }
        const std::uint8_t g = std::uint8_t(std::lround(128 * luz));
        const std::uint16_t pag = paginaReal(t.texture_page, mascaraSala, m.mascaraVlf);
        for (int c = 0; c < 3; ++c)
          out.push_back(Vert{w[c][0], w[c][1], w[c][2], float(t.uv[std::size_t(c)].u), float(t.uv[std::size_t(c)].v), g, g, g, 0, pag, t.clut});
      }
      o.fuenteModelo = fuente;
    } else if (const auto* e = buscar(o.modelo, ".EMD", fuente)) {
      EmdScene es = EmdScene::parse(*e);
      for (const auto& sec : es.sections())
        for (const auto& p : sec.polygons) {
          if (!p.renderable || p.degenerate || p.duplicate) continue;
          auto& out = (p.texture_page & 0x80) ? tz.op : tz.se;
          const std::uint16_t pag = paginaReal(p.texture_page, es.texturePageMask() ? es.texturePageMask() : mascaraSala, m.mascaraVlf) | 0x80;
          auto put = [&](unsigned c) {
            const auto& v = sec.vertices[p.vertex_indices[c]];
            float w[3]; xf(v.x, v.y, v.z, w);
            out.push_back(Vert{w[0], w[1], w[2], float(p.uv[c].u), float(p.uv[c].v), std::uint8_t((v.color & 31) << 3), std::uint8_t(((v.color >> 5) & 31) << 3), std::uint8_t(((v.color >> 10) & 31) << 3), 0, pag, p.clut});
          };
          put(0); put(1); put(2);
          if (p.quad) { put(1); put(3); put(2); }
        }
      o.fuenteModelo = fuente;
    }
  }
  o.conModelo = !tz.op.empty() || !tz.se.empty();
  for (float& c : o.caja) c = 0;
  o.caja[0] = o.caja[1] = o.caja[2] = 1e9f; o.caja[3] = o.caja[4] = o.caja[5] = -1e9f;
  for (const auto* lista : {&tz.op, &tz.se})
    for (const auto& v : *lista) ampliar(o.caja, v.x, v.y, v.z);
  if (!o.conModelo) {
    ampliar(o.caja, o.mx() - 40, o.my() - 40, o.mz() - 40);
    ampliar(o.caja, o.mx() + 40, o.my() + 40, o.mz() + 40);
  }
}

inline void ponerClase(Mapa& m, Objeto& o) {
  o.tipo = o.palabras[0];
  o.claseId = 0; o.claseFlags = 0; o.modelo.clear(); o.modelo2.clear();
  if (o.tipo < m.clases.size()) {
    const auto& c = m.clases[o.tipo];
    o.claseId = c.claseId; o.claseFlags = c.flags; o.modelo = c.modelo; o.modelo2 = c.modelo2;
  }
}

inline void leerObjetos(Mapa& m, const std::vector<std::uint8_t>& binBytes) {
  const auto bin = std::as_bytes(std::span(binBytes));
  m.objetos.clear(); m.clases.clear(); m.trozosObj.clear();
  for (auto& s : m.salas) s.objetos.clear();
  m.binBytes = bin.size();
  for (int k = 0; k < 12; ++k) m.binCabecera[k] = le32(bin, std::size_t(k) * 4);
  auto mo = MissionObjects::parse(bin);
  m.jugador = int(mo.playerIndex());
  const std::size_t tabla = le32(bin, 0x20);
  for (const auto& d : mo.definitions()) m.clases.push_back({d.class_id, d.class_flags, d.primary_model, d.secondary_model, 0});
  m.clasesOriginales = int(m.clases.size());
  for (std::size_t oi = 0; oi < mo.objects().size(); ++oi) {
    const auto& src = mo.objects()[oi];
    Objeto o;
    o.indice = int(oi);
    for (int k = 0; k < 19; ++k) o.palabras[k] = le32(bin, tabla + oi * 0x4c + std::size_t(k) * 4);
    ponerClase(m, o);
    if (o.tipo < m.clases.size()) ++m.clases[o.tipo].usos;
    for (int k = 0; k < 9; ++k) o.giro[k] = src.transform.rotation[std::size_t(k)];
    o.pos[0] = src.transform.x; o.pos[1] = src.transform.y; o.pos[2] = src.transform.z;
    const auto rs = mo.roomsContainingObject(oi);
    o.salas.assign(rs.begin(), rs.end());
    categorizar(m, o);
    Trozo tz;
    geometriaObjeto(m, o, tz);
    m.objetos.push_back(std::move(o));
    m.trozosObj.push_back(std::move(tz));
  }
}

inline void juntar(Mapa& m) {
  m.opaco.clear(); m.semi.clear(); m.triSel.clear();
  m.triangulosObjetos = 0;

  auto esSuelo = [&](std::int32_t c) {
    if (c < 0) return true;
    const auto e = m.estado(m.caras[std::size_t(c)]);
    return e != EstadoCara::Quitada && e != EstadoCara::Atravesable;
  };
  auto meter = [&](const Trozo& tz, Rango& op, Rango& se, std::int32_t dueno) {
    op = {std::int32_t(m.opaco.size()), std::int32_t(tz.op.size())};
    se = {std::int32_t(m.semi.size()), std::int32_t(tz.se.size())};
    for (const auto* lista : {&tz.op, &tz.se}) {
      const auto& deCara = lista == &tz.op ? tz.caraOp : tz.caraSe;
      for (std::size_t i = 0; i + 2 < lista->size(); i += 3) {
        const Vert &A = (*lista)[i], &B = (*lista)[i + 1], &C = (*lista)[i + 2];
        const std::int32_t c = i / 3 < deCara.size() ? deCara[i / 3] : -1;
        if (dueno >= 0 && c < 0) continue;
        m.triSel.push_back(TriSel{{A.x, A.y, A.z}, {B.x, B.y, B.z}, {C.x, C.y, C.z}, dueno, c, true, esSuelo(c)});
      }
    }
    for (const auto c : tz.ocultas) {
      const auto& q = m.caras[std::size_t(c)];
      const bool suelo = q.seVe && esSuelo(c);
      static const int tr[2][3] = {{0, 1, 2}, {1, 3, 2}};
      for (int k = 0; k < q.n - 2; ++k) {
        TriSel t{};
        std::memcpy(t.a, q.v[tr[k][0]], 12); std::memcpy(t.b, q.v[tr[k][1]], 12); std::memcpy(t.c, q.v[tr[k][2]], 12);
        t.dueno = dueno; t.cara = c; t.dibujado = false; t.suelo = suelo;
        m.triSel.push_back(t);
      }
    }
    m.opaco.insert(m.opaco.end(), tz.op.begin(), tz.op.end());
    m.semi.insert(m.semi.end(), tz.se.begin(), tz.se.end());
  };
  for (int k = 0; k < 3; ++k) { m.mn[k] = 1e9f; m.mx[k] = -1e9f; }
  for (std::size_t i = 0; i < m.salas.size() && i < m.trozosSalas.size(); ++i) {
    meter(m.trozosSalas[i], m.salas[i].opaco, m.salas[i].semi, std::int32_t(i));
    const float* c = m.salas[i].caja;
    if (c[0] <= c[3])
      for (int k = 0; k < 3; ++k) { m.mn[k] = std::min(m.mn[k], c[k]); m.mx[k] = std::max(m.mx[k], c[3 + k]); }
  }

  for (int k = 0; k < 3; ++k) if (m.mn[k] > m.mx[k]) { m.mn[k] = 0; m.mx[k] = 0; }
  for (auto& s : m.salas) s.objetos.clear();
  for (std::size_t i = 0; i < m.objetos.size() && i < m.trozosObj.size(); ++i) {
    auto& o = m.objetos[i];
    o.indice = int(i);
    meter(o.quitado ? Trozo{} : m.trozosObj[i], o.opaco, o.semi, -1 - std::int32_t(i));
    m.triangulosObjetos += (o.opaco.cuantos + o.semi.cuantos) / 3;
    for (auto r : o.salas) if (r < m.salas.size()) m.salas[r].objetos.push_back(std::uint16_t(i));
  }
}

constexpr double kNegroPegado = 24;
inline bool hayFundido(const Geo& g) { return std::any_of(g.muros.begin(), g.muros.end(), [](const Muro& w) { return w.negro && w.fundido > 0; }); }
inline double luzQueQueda(const Geo& g, double x, double y, double z) {
  double luz = 1;
  for (const auto& w : g.muros) {
    if (!w.negro || w.fundido <= 0) continue;
    const double dy = std::max({-double(std::max(w.a[1], w.b[1]) + w.alto) - y, y + double(std::min(w.a[1], w.b[1])), 0.0});
    double dx = 0, dz = 0;
    if (w.caja) {
      const double r = w.giro * 2.0 * 3.14159265358979 / 4096.0, c = std::cos(r), s = std::sin(r), px = x - (w.a[0] + w.b[0]) / 2.0, pz = z - (w.a[2] + w.b[2]) / 2.0;
      dx = std::max(std::fabs(c * px - s * pz) - std::abs(w.b[0] - w.a[0]) / 2.0, 0.0);
      dz = std::max(std::fabs(s * px + c * pz) - std::abs(w.b[2] - w.a[2]) / 2.0, 0.0);
    } else {
      const double ux = w.b[0] - w.a[0], uz = w.b[2] - w.a[2], l2 = ux * ux + uz * uz;
      const double t = l2 > 0 ? std::clamp(((x - w.a[0]) * ux + (z - w.a[2]) * uz) / l2, 0.0, 1.0) : 0;
      dx = x - (w.a[0] + ux * t); dz = z - (w.a[2] + uz * t);
    }
    const double d = std::sqrt(dx * dx + dy * dy + dz * dz);
    luz = std::min(luz, std::clamp((d - kNegroPegado) / std::max(1.0, w.fundido - kNegroPegado), 0.0, 1.0));
  }
  return luz;
}

inline std::uint16_t oscurecer(std::uint16_t c, double luz) {
  std::uint16_t r = c & 0x8000;
  for (int k = 0; k < 15; k += 5) r = std::uint16_t(r | std::uint16_t(std::lround(((c >> k) & 31) * luz)) << k);
  return r;
}
void dibujarMuros(const Mapa& m, std::size_t sala, Trozo& tz);

inline void geometriaSala(Mapa& m, std::size_t i) {
  if (i >= m.escenas.size() || i >= m.trozosSalas.size() || !m.escenas[i]) return;
  Trozo& tz = m.trozosSalas[i];
  tz = {};
  std::int32_t c = m.primeraCara[i];
  const bool fundido = hayFundido(m.geo);
  for (const auto& sec : m.escenas[i]->sections())
    for (const auto& p : sec.polygons) {
      const std::int32_t cara = c++;
      const auto e = m.estado(m.caras[std::size_t(cara)]);
      if (!m.caras[std::size_t(cara)].seVe || e == EstadoCara::Quitada || e == EstadoCara::Invisible) { tz.ocultas.push_back(cara); continue; }

      const bool opaco = (p.texture_page & 0x80) != 0;
      const std::uint16_t pag = paginaReal(p.texture_page, m.escenas[i]->texturePageMask(), m.mascaraVlf) | 0x80;
      auto& out = opaco ? tz.op : tz.se;
      auto put = [&](unsigned k) {
        const auto& v = sec.vertices[p.vertex_indices[k]];
        const std::uint16_t col = fundido ? oscurecer(v.color, luzQueQueda(m.geo, v.x, v.y, v.z)) : v.color;
        out.push_back(Vert{float(v.x), float(v.y), float(v.z), float(p.uv[k].u), float(p.uv[k].v),
                           std::uint8_t((col & 31) << 3), std::uint8_t(((col >> 5) & 31) << 3), std::uint8_t(((col >> 10) & 31) << 3),
                           std::uint8_t(m.salas[i].banco), pag, p.clut});
      };
      put(0); put(1); put(2);
      (opaco ? tz.caraOp : tz.caraSe).push_back(cara);
      if (p.quad) { put(1); put(3); put(2); (opaco ? tz.caraOp : tz.caraSe).push_back(cara); }
    }
  dibujarMuros(m, i, tz);
}

inline void rehacerObjeto(Mapa& m, std::size_t i) {
  if (i >= m.objetos.size()) return;
  if (m.trozosObj.size() < m.objetos.size()) m.trozosObj.resize(m.objetos.size());
  ponerRegistro(m.objetos[i]);
  geometriaObjeto(m, m.objetos[i], m.trozosObj[i]);
  juntar(m);
}

inline double rayoTri(const double o[3], const double d[3], const float* A, const float* B, const float* C) {
  const double e1[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, e2[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]};
  const double pv[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
  const double det = e1[0] * pv[0] + e1[1] * pv[1] + e1[2] * pv[2];
  if (std::fabs(det) < 1e-9) return -1;
  const double tv[3] = {o[0] - A[0], o[1] - A[1], o[2] - A[2]};
  const double u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) / det;
  if (u < 0 || u > 1) return -1;
  const double qv[3] = {tv[1] * e1[2] - tv[2] * e1[1], tv[2] * e1[0] - tv[0] * e1[2], tv[0] * e1[1] - tv[1] * e1[0]};
  const double v = (d[0] * qv[0] + d[1] * qv[1] + d[2] * qv[2]) / det;
  if (v < 0 || u + v > 1) return -1;
  const double t = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) / det;
  return t > 0 ? t : -1;
}

inline bool sueloBajo(const Mapa& m, double x, double yJuego, double z, double& ySuelo, int& sala, double margen = 80) {
  const double o[3] = {x, -yJuego - margen, z}, d[3] = {0, 1, 0};
  double mejor = 1e30;
  for (const auto& t : m.triSel) {
    if (t.dueno < 0 || !t.suelo) continue;
    const double h = rayoTri(o, d, t.a, t.b, t.c);
    if (h > 0 && h < mejor) { mejor = h; sala = t.dueno; }
  }
  if (mejor > 1e29) return false;
  ySuelo = -(o[1] + mejor);
  return true;
}

inline std::vector<std::byte> leerFog(sf::disc::Iso9660Image& disco, const std::string& ruta) {
  int k = 0;
  if (std::sscanf(ruta.c_str(), "FOG2/ARENA%d", &k) == 1 && k > 20) {
    auto v = mapaExtraFog(k, fs::path(ruta).stem().string().c_str());
    if (v.empty()) throw std::runtime_error("falta data.pak");
    return v;
  }
  auto b = disco.readFile(ruta);
  return std::vector<std::byte>(b.begin(), b.end());
}

inline bool cargarMapa(sf::disc::Iso9660Image& disco, const std::string& ruta, Mapa& m, std::string& error) {
  try {
    auto fog = FogArchive::parse(leerFog(disco, ruta));
    m = Mapa{};
    m.ruta = ruta;
    m.codigo = fs::path(ruta).stem().string();
    for (const auto& e : fog.entries()) m.archivos.push_back({e.name, e.size, e.start_sector, e.sector_count});
    try {
      const auto d = fog.file(m.codigo + ".DAT");
      m.dat.resize(d.size());
      std::memcpy(m.dat.data(), d.data(), d.size());
      if (m.dat.size() > 11) m.datModo = m.dat[11];
    } catch (const std::exception&) {}
    m.tipo = tipoPorNombre(ruta, m.codigo, m.datModo);
    cargarVram(fog, "VRAM.HOG", m.vram[0]);
    cargarVram(fog, "VRAM1.HOG", m.vram[1]);
    for (auto& v : m.vram) ponerDibujosComunes(disco, v);
    try { m.mascaraVlf = le32(fog.file("VLF.RFF"), 0); } catch (const std::exception&) {}

    const auto wld = fog.file("WLDEMD.HOG");
    m.wld.resize(wld.size());
    std::memcpy(m.wld.data(), wld.data(), wld.size());
    auto wh = HogArchive::parse(copia(wld));
    for (const auto& e : wh.entries()) {
      Sala s;
      s.nombre = e.name;
      s.indice = int(m.salas.size());
      s.bytes = e.size;
      std::optional<EmdScene> leida;
      m.primeraCara.push_back(std::int32_t(m.caras.size()));
      try {
        const auto emd = wh.file(e.name);
        EmdScene esc = EmdScene::parse(emd);
        s.flags = esc.flags();
        s.banco = std::min<int>(esc.textureBank(), 1);
        s.secciones = int(esc.sections().size());
        for (std::size_t k = 0; k < esc.sections().size(); ++k) {
          const auto& sec = esc.sections()[k];
          s.vertices += int(sec.vertices.size());
          for (const auto& v : sec.vertices) ampliar(s.caja, v.x, v.y, v.z);
          for (std::size_t j = 0; j < sec.polygons.size(); ++j) {
            const auto& p = sec.polygons[j];
            ++s.poligonos;
            Cara c;
            c.sala = s.indice; c.sec = int(k); c.pol = int(j); c.n = p.quad ? 4 : 3;
            for (int q = 0; q < c.n; ++q) { const auto& v = sec.vertices[p.vertex_indices[std::size_t(q)]]; c.v[q][0] = v.x; c.v[q][1] = v.y; c.v[q][2] = v.z; }
            c.material = p.renderable || p.duplicate;
            c.seVe = p.renderable && !p.degenerate && !p.duplicate;
            c.choca = le32(emd, le32(emd, 4 + 4 * k) + 0x2c + 16 * j + 12) != 0;
            m.indiceCara.emplace(c.clave(), std::int32_t(m.caras.size()));
            m.caras.push_back(c);
            if (c.seVe) s.triangulos += c.n - 2; else ++s.sinDibujar;
          }
        }
        leida = std::move(esc);
      } catch (const std::exception& ex) {
        logf("sala %s: %s\n", e.name.c_str(), ex.what());
        m.caras.resize(std::size_t(m.primeraCara.back()));
      }
      m.salas.push_back(s);
      m.escenas.push_back(std::move(leida));
    }
    m.primeraCara.push_back(std::int32_t(m.caras.size()));
    m.trozosSalas.resize(m.salas.size());
    for (std::size_t i = 0; i < m.salas.size(); ++i) geometriaSala(m, i);

    try {
      const auto dlf = fog.file("DLF.RFF");
      m.dlf.resize(dlf.size());
      std::memcpy(m.dlf.data(), dlf.data(), dlf.size());
      const auto a = le32(dlf, 0), b = le32(dlf, 4);
      if (a < b && b <= dlf.size()) {
        auto h = HogArchive::parse(copia(dlf.subspan(a, b - a)));
        for (const auto& e : h.entries()) m.modelos[e.name] = copia(h.file(e.name));
      }
    } catch (const std::exception&) {}
    try {
      auto npc = HogArchive::parse(copia(fog.file("NPC.HOG")));
      for (const auto& e : npc.entries()) {
        try {
          auto in = HogArchive::parse(copia(npc.file(e.name)));
          for (const auto& ie : in.entries()) if (!m.modelos.count(ie.name)) m.modelos[ie.name] = copia(in.file(ie.name));
        } catch (const std::exception&) {}
      }
    } catch (const std::exception&) {}

    try {
      const auto bin = fog.file(m.codigo + ".BIN");
      m.bin.resize(bin.size());
      std::memcpy(m.bin.data(), bin.data(), bin.size());
      leerObjetos(m, m.bin);
    } catch (const std::exception& ex) {
      m.errorObjetos = ex.what();
      logf("objetos de %s: %s\n", ruta.c_str(), ex.what());
    }
    juntar(m);
    for (const auto& s : m.salas) m.triangulosSalas += s.triangulos;
    logf("mapa %s: %zu salas (%d triangulos), %zu objetos (%d triangulos), %zu clases, .DAT modo %d\n", ruta.c_str(), m.salas.size(),
         m.triangulosSalas, m.objetos.size(), m.triangulosObjetos, m.clases.size(), m.datModo);
    return true;
  } catch (const std::exception& ex) {
    error = ex.what();
    logf("mapa %s: no se pudo cargar: %s\n", ruta.c_str(), ex.what());
    return false;
  }
}

inline std::vector<std::string> listarMapas(sf::disc::Iso9660Image& disco) {
  std::vector<std::string> out;
  for (const char* dir : {"FOG", "FOG2"}) {
    try {
      for (const auto& e : disco.list(dir)) {
        if (e.is_directory) continue;
        auto n = e.name.substr(0, e.name.find(';'));
        if (n.size() > 4 && n.substr(n.size() - 4) == ".FOG") out.push_back(std::string(dir) + "/" + n);
      }
    } catch (const std::exception&) {}
  }
  if (mapasSf2().ok()) for (int k = 21; k <= 20 + MapasSf2::kN; ++k) out.push_back("FOG2/ARENA" + std::to_string(k) + ".FOG");
  if (mapasSf1b().ok()) out.push_back("FOG2/ARENA43.FOG");
  std::sort(out.begin(), out.end());
  return out;
}

inline std::string buscarDisco(const fs::path& desde) {
  fs::path dir = desde;
  for (int up = 0; up <= 3; ++up) {
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
      if (!e.is_regular_file()) continue;
      auto ext = e.path().extension().string();
      std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
      if (ext != ".cue") continue;
      try {
        auto img = sf::disc::Iso9660Image::open(e.path());
        (void)img.find("SCUS_946.40");
        return e.path().string();
      } catch (const std::exception&) {}
    }
    if (!dir.has_parent_path() || dir.parent_path() == dir) break;
    dir = dir.parent_path();
  }
  return {};
}

}
