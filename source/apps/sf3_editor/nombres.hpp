#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../sf3_nativo/mapas_sf2.hpp"

namespace editor {

inline std::string nombreMapa(const std::string& codigo) {
  static const char* arenas[20] = {
      "Barrios bajos de Nueva York", "Bosques susurrantes", "Muestra de China", "Metro de Washington",
      "Parque de Washington", "Base militar", "Almacén de Phagan", "Puente de Colorado",
      "Feria de Mesa Verde", "Fortaleza de Rhoemer 1",
      "Base aérea de McKenzie", "Simulador de entrenamiento", "Complejo del Consorcio", "Paradise Ridge",
      "Fortaleza de Rhoemer 2", "Centro informático de Rhoemer", "Laboratorios de Rhoemer", "Shirpur, Afganistán",
      "S.S. Lorelei", "Parque Izmailovo"};
  if (codigo.rfind("ARENA", 0) == 0 && codigo.size() == 7) {
    const int n = std::atoi(codigo.c_str() + 5);
    if (n >= 1 && n <= 20) return arenas[n - 1];
    if (n > 20 && n <= 40) return mapaSf2Nombre(n - 20).es;
    if (n == 43) return mapaGeorgia().es;
  }
  struct P { const char* c; const char* n; };
  static const P misiones[] = {
      {"TOKYO", "Tokio"}, {"JUNGLE", "Selva"}, {"JUNGLE2", "Selva 2"}, {"JUNGLE3", "Selva 3"},
      {"AFRICA1", "África 1"}, {"AFRICA2", "África 2"}, {"AFGHAN1", "Afganistán 1"}, {"AFGHAN2", "Afganistán 2"},
      {"AFGHAN3", "Afganistán 3"}, {"LONDON1", "Londres 1"}, {"LONDON2", "Londres 2"}, {"LONDON3", "Londres 3"},
      {"TRIAGE1", "Triage 1"}, {"TRIAGE2", "Triage 2"}, {"SNOWCAMP", "Campamento nevado"}, {"RIDGE", "Ridge"},
      {"MCAVES", "Cuevas"}, {"SENATE", "Senado"}, {"SENATE2", "Senado 2"}};
  for (const auto& m : misiones)
    if (codigo == m.c) return m.n;
  return {};
}

inline const char* nombreArma(std::uint32_t n) {
  static const char* const v[] = {nullptr, "9 MM", "9 MM SILENCIADOR", ".45", "FALCON", "G-18", "HK-5", "HK-5 SILENCIADOR", "PK-102", "M-16", "BIZ-2",
      "H11", "AU300", "MARS", "SPYDER", "K3G4", "ESCOPETA", "UAS-12", "MIL15", "MAKS", "RIFLE DE PRECISIÓN", "RIFLE PRECISIÓN SILENCIADOR",
      "RIFLE VISIÓN NOCTURNA", "TÁSER DE AIRE", "M-79", "LANZALLAMAS", "AMETRALLADORA", "LANZADOR GAS LACRIMÓGENO", "BALLESTA", "TÁSER DE MANO",
      "CUCHILLO", "GRANADA", "GRANADA DE GAS"};
  if (n == 37) return "ESCOPETA DE COMBATE";
  if (n == 36) return "JYG REVOLVER .357";
  if (n == 35) return "SUPER-G SF1";
  return n < sizeof v / sizeof v[0] ? v[n] : nullptr;
}

inline bool armaFueraDeLinea(std::uint32_t n) { return n == 23 || n == 26 || n == 29; }

inline bool armaRetirada(std::uint32_t n) { return n == 12 || n == 15 || n == 25 || n == 28; }

constexpr std::uint32_t kBitChaleco = 0x4000, kBitEspecial = 0x2000, kMascaraArma = 0x3f, kEspecial = kBitEspecial | 18, kCajaMunicion = kBitEspecial | 1;
inline bool contenidoMunicion(std::uint32_t v, bool caja) { return caja && (v & kBitEspecial) && (v & kMascaraArma) == 1; }
inline bool contenidoEspecial(std::uint32_t v) { return (v & kBitEspecial) && (v & kMascaraArma) != 1; }

inline bool cajaDeArmaNormal(std::uint32_t v) { return (v & ~kMascaraArma) == 0 && (v & kMascaraArma); }
inline bool contenidoRetirado(std::uint32_t v, bool caja) {
  return (v & ~(kMascaraArma | kBitChaleco)) == 0 && armaRetirada(v & kMascaraArma);
}
inline std::string nombreContenido(std::uint32_t v, bool caja) {
  if (contenidoEspecial(v)) return "ESPECIAL (al azar)";
  if (contenidoMunicion(v, caja)) return "MUNICIÓN";
  char b[48];
  if (v & ~(kMascaraArma | kBitChaleco)) { std::snprintf(b, sizeof b, "Valor %#x", v); return b; }
  const std::uint32_t n = v & kMascaraArma;
  if (!n) return v ? "Chaleco" : "Vacía";
  const char* const cola = v & kBitChaleco ? " (con dato de chaleco)" : "";
  if (const char* a = nombreArma(n)) return std::string(a) + cola;
  std::snprintf(b, sizeof b, "Objeto %u", n);
  return std::string(b) + cola;
}

inline const char* ayudaContenido(std::uint32_t v, bool caja) {
  if (contenidoEspecial(v) && !caja) return "Una de las armas especiales de la sala, al azar.\nEn el suelo se ve cuál ha tocado; al reaparecer sale otra.\nSi la sala no tiene especiales, sale un chaleco.";
  if (contenidoEspecial(v)) return "Dentro hay una de las armas especiales de la sala.\nEl jugador solo ve Especial hasta abrirla.";
  if (contenidoMunicion(v, caja)) return "Da munición a todas las armas que lleva el jugador:\n3 cargadores a las normales y 1 a las especiales.\nAl acercarse lee Munición. Vuelve al rato, como las demás.";
  if (armaFueraDeLinea(v)) return "La sala multijugador no deja elegir esta arma.\nPuesta en una caja o suelta está sin probar.";
  return nullptr;
}

inline std::vector<std::uint32_t> contenidosOfrecidos(bool caja, bool chaleco) {
  std::vector<std::uint32_t> r;
  r.push_back(kEspecial);
  if (caja) r.push_back(kCajaMunicion);
  if (chaleco) r.push_back(kBitChaleco);
  for (std::uint32_t k = 1; k <= 39; ++k) if (nombreArma(k) && !armaRetirada(k)) r.push_back(k);
  return r;
}

inline const char* nombreClase(std::uint32_t id) {
  switch (id) {
    case 0x01: return "personaje (actor)";
    case 0x08: case 0x09: return "cámara de guion";
    case 0x0e: case 0x10: return "puerta";
    case 0x35: return "actor con ruta";
    case 0x73: return "cambio de zona (portal)";
    default: return nullptr;
  }
}

}
