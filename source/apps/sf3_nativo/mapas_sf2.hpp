#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include "pakfs.hpp"

struct MapaSf2Nombre { const char *es, *en, *ru; };
inline const MapaSf2Nombre& mapaSf2Nombre(int n) {
  static const MapaSf2Nombre t[20] = {
    {"Rocosas de Colorado", "Colorado Rockies", "СКАЛИСТЫЕ ГОРЫ"},
    {"Banco abandonado", "Abandoned Bank", "ЗАБРОШЕННЫЙ БАНК"},
    {"Almacenes de Kazajstán", "Kazakhstan Warehouses", "СКЛАДЫ КАЗАХСТАНА"},
    {"Laberinto de setos", "Park Hedge Maze", "ПАРК: ЛАБИРИНТ"},
    {"Parque infantil", "Park Jungle Gym", "ДЕТСКАЯ ПЛОЩАДКА"},
    {"Parque de D.C.", "D.C. City Park", "ГОРОДСКОЙ ПАРК"},
    {"Catacumbas", "Catacombs", "КАТАКОМБЫ"},
    {"Surreal", "Surreal", "СЮРРЕАЛ"},
    {"Azoteas", "Rooftops", "КРЫШИ"},
    {"Búnker de Rhoemer", "Rhoemer's Bunker", "БУНКЕР РЕМЕРА"},
    {"Laboratorio de incubación", "Pharcom Incubator Lab", "ИНКУБАТОР ФАРКОМ"},
    {"Laboratorio informático", "Agency Computer Lab", "КОМПЬЮТЕРНЫЙ ЦЕНТР"},
    {"Pueblo pequeño", "Small Village", "ДЕРЕВНЯ"},
    {"Garaje de Nueva York", "New York Garage", "ГАРАЖ НЬЮ-ЙОРКА"},
    {"Prisión de Aljir", "Aljir Prison", "ТЮРЬМА АЛЖИР"},
    {"Exposición de Pharcom", "Pharcom Expo Center", "ВЫСТАВКА ФАРКОМ"},
    {"Sótano de la discoteca", "Disco Basement", "ПОДВАЛ ДИСКОТЕКИ"},
    {"Cuevas", "Caves", "ПЕЩЕРЫ"},
    {"Barrios bajos de Nueva York 2", "New York Slums 2", "ТРУЩОБЫ НЬЮ-ЙОРКА"},
    {"Templo de la selva", "Jungle Temple", "ХРАМ В ДЖУНГЛЯХ"}};
  return t[n < 1 ? 0 : n > 20 ? 19 : n - 1];
}

class MapasSf2 {
 public:
  static constexpr int kN = 20;
  explicit MapasSf2(int n = kN) : n_(n) {}
  bool ok() const { return ok_; }
  std::span<const std::byte> datos() const { return d_; }

  bool carga(const std::string& ruta, std::vector<std::byte> base, FILE* log) {
    ok_ = false;
    if (!pakfs::read(ruta, d_)) { if (log) std::fprintf(log, "mapas de SF2: no esta %s\n", ruta.c_str()); return false; }
    std::uint32_t h = 2166136261u; for (const auto b : base) h = (h ^ std::to_integer<std::uint32_t>(b)) * 16777619u;
    if (d_.size() < 32 + 28 * std::size_t(n_) || std::memcmp(d_.data(), "SF2MAPA1", 8) != 0 || u32(8) != 1 || int(u32(12)) != n_ || u32(16) != base.size() || u32(20) != h) {
      if (log) std::fprintf(log, "mapas de SF2: %s no vale para este disco o esta incompleto\n", ruta.c_str()); d_.clear(); return false; }
    base_ = std::move(base); ok_ = true;
    if (log) std::fprintf(log, "%s: %d mapas (%zu bytes)\n", n_ == kN ? "mapas de SF2" : "mapas de SF1", n_, d_.size());
    return true;
  }
  std::uint32_t tamano(int n) const { return ok_ && n >= 1 && n <= n_ ? u32(fila(n) + 16) : 0; }

  std::vector<std::byte> fog(int n, const char* raiz) const {
    std::vector<std::byte> o; if (!ok_ || n < 1 || n > n_) return o;
    const std::size_t f = fila(n); const std::uint32_t oc = u32(f), nc = u32(f + 4), od = u32(f + 8), nd = u32(f + 12), total = u32(f + 16);
    if (std::size_t(oc) + std::size_t(nc) * 8u > d_.size() || std::size_t(od) + nd > d_.size() || total > (8u << 20)) return o;
    o.resize(total); std::size_t w = 0;
    for (std::uint32_t i = 0; i < nc; ++i) {
      const std::uint32_t a = u32(oc + i * 8u), k = u32(oc + i * 8u + 4u), q = a & 0x3fffffffu;
      if (std::size_t(k) > total - w) return {};
      if (a & 0x80000000u) { if (std::size_t(q) + k > nd) return {}; std::memcpy(o.data() + w, d_.data() + od + q, k); }
      else if (a & 0x40000000u) { if (std::size_t(q) + k > w) return {}; std::memcpy(o.data() + w, o.data() + q, k); }
      else { if (std::size_t(q) + k > base_.size()) return {}; std::memcpy(o.data() + w, base_.data() + q, k); }
      w += k; }
    if (w != total || total < 4096) return {};
    if (raiz && std::strlen(raiz) == 7) for (std::size_t e = 16; e + 28 <= 2048; e += 28) if (std::memcmp(o.data() + e, "ARENA01.", 8) == 0) std::memcpy(o.data() + e, raiz, 7);
    return o;
  }

  struct Mini { std::vector<std::uint16_t> px, pal; bool ok() const { return px.size() == 53u * 56u && pal.size() == 256u; } };
  static Mini tim(std::span<const std::byte> t) {
    Mini m; auto g32 = [&](std::size_t o) { std::uint32_t v = 0; if (o + 4 <= t.size()) std::memcpy(&v, t.data() + o, 4); return v; };
    if (t.size() < 20 || g32(0) != 0x10u || (g32(4) & 0xfu) != 9u) return m;

    const std::size_t o = 8u + g32(8); if (o + 12u + 53u * 56u * 2u > t.size() || g32(o + 8) != (53u | 56u << 16)) return m;
    m.pal.resize(256); std::memcpy(m.pal.data(), t.data() + 20, 512); m.px.resize(53u * 56u); std::memcpy(m.px.data(), t.data() + o + 12, 53u * 56u * 2u); return m;
  }
  Mini mini(int n) const { if (!ok_ || n < 1 || n > n_) return {}; const std::size_t f = fila(n); const std::uint32_t a = u32(f + 20), k = u32(f + 24);
    if (std::size_t(a) + k > d_.size()) return {}; return tim(std::span<const std::byte>(d_.data() + a, k)); }
  std::vector<unsigned char> miniRgba(int n) const {
    std::vector<unsigned char> o; const Mini m = mini(n); if (!m.ok()) return o; o.reserve(106u * 56u * 4u);
    for (std::size_t i = 0; i < 106u * 56u; ++i) { const std::uint16_t w = m.px[i / 2], c = m.pal[i & 1 ? w >> 8 : w & 255];
      for (int s = 0; s < 15; s += 5) { const int v = c >> s & 31; o.push_back((unsigned char)(v << 3 | v >> 2)); } o.push_back(255); }
    return o;
  }

  template <class F> void textos(F&& pon) const {
    if (!ok_) return; std::size_t o = u32(24); const std::uint32_t n = u32(28);
    for (std::uint32_t i = 0; i < n; ++i) { std::string s[3];
      for (auto& q : s) { if (o + 2 > d_.size()) return; std::uint16_t k = 0; std::memcpy(&k, d_.data() + o, 2); o += 2; if (o + k > d_.size()) return; q.assign(reinterpret_cast<const char*>(d_.data()) + o, k); o += k; }
      pon(s[0], s[1], s[2]); }
  }
  static std::string latin1(const std::string& s) {
    std::string o; for (std::size_t i = 0; i < s.size(); ++i) { const auto c = (unsigned char)s[i]; if (c >= 0xc2 && c <= 0xc3 && i + 1 < s.size()) { o += char((c & 3) << 6 | ((unsigned char)s[++i] & 0x3f)); } else o += char(c); } return o; }

 private:
  std::size_t fila(int n) const { return 32u + 28u * std::size_t(n - 1); }
  std::uint32_t u32(std::size_t o) const { std::uint32_t v = 0; if (o + 4 <= d_.size()) std::memcpy(&v, d_.data() + o, 4); return v; }
  std::vector<std::byte> d_, base_;
  bool ok_ = false; int n_;
};
inline MapasSf2& mapasSf2() { static MapasSf2 m; return m; }

inline MapasSf2& mapasSf1() { static MapasSf2 m(2); return m; }
inline const MapaSf2Nombre& mapaSf1Nombre(int n) {
  static const MapaSf2Nombre t[2] = {{"Freedom Memorial", "Freedom Memorial", "МЕМОРИАЛ СВОБОДЫ"}, {"Freedom Memorial (Insane)", "Freedom Memorial (Insane)", "МЕМОРИАЛ СВОБОДЫ (БЕЗУМИЕ)"}};
  return t[n >= 2 ? 1 : 0]; }

inline MapasSf2& mapasSf1b() { static MapasSf2 m(1); return m; }
inline const MapaSf2Nombre& mapaGeorgia() { static const MapaSf2Nombre n{"Georgia Street", "Georgia Street", "ДЖОРДЖИЯ-СТРИТ"}; return n; }

inline std::vector<std::byte> mapaExtraFog(int k, const char* raiz) { return k == 43 ? mapasSf1b().fog(1, raiz) : k > 40 ? mapasSf1().fog(k - 40, raiz) : mapasSf2().fog(k - 20, raiz); }

class MapasVersus {
 public:
  static constexpr std::uint32_t kMapa = 0x8012d734u, kModo = 0x80122374u, kLee = 0x8015b434u, kPuesto = 0x8015b4bcu;
  static constexpr std::uint32_t kTablaNombres = 0x8015c770u, kTexto = 0x80004a00u;
  static constexpr int kPropios = 10, kTotal = kPropios + MapasSf2::kN, kX = 640, kY = 0, kPalX = 768, kPalY = 501;
  int v = 0;
  MapasSf2::Mini orig;
  int sf2() const { return v >= kPropios ? v - kPropios + 1 : 0; }
  template <class Cpu> static bool residente(Cpu& cpu) { return r32(cpu, kLee) == 0x90e30000u && r32(cpu, 0x8015b718u) == 0x3c0b8016u && r8(cpu, kModo) == 1; }
  template <class Cpu> bool onPc(Cpu& cpu, std::uint32_t pc) {
    if (pc != kLee && pc != kPuesto) return false;
    if (!mapasSf2().ok() || !residente(cpu)) { dir_ = 0; return false; }
    if (pc == kLee) { sincroniza(cpu); dir_ = std::int32_t(cpu.state().gpr[4]) > 0 ? 1 : -1; return true; }
    if (dir_ == 0) return false;
    v = (v + dir_ + kTotal) % kTotal; dir_ = 0;
    (void)cpu.write8(kMapa, std::uint8_t(v < kPropios ? v : 0)); nombre(cpu); return true;
  }
  template <class Cpu> void perField(Cpu& cpu, std::vector<std::uint16_t>& vram) {
    if (!mapasSf2().ok() || !residente(cpu)) return;
    sincroniza(cpu); nombre(cpu);
    if (!orig.ok() || vram.size() < 1024u * 512u) return;

    const MapasSf2::Mini* q = &orig; if (sf2()) { if (cual_ != sf2()) { mia_ = mapasSf2().mini(sf2()); cual_ = sf2(); } if (mia_.ok()) q = &mia_; }
    if (igual(vram, *q) || !(igual(vram, orig) || (puesta_.ok() && igual(vram, puesta_)))) return;
    for (int y = 0; y < 56; ++y) std::memcpy(&vram[std::size_t(kY + y) * 1024u + kX], &q->px[std::size_t(y) * 53u], 53u * 2u);
    std::memcpy(&vram[std::size_t(kPalY) * 1024u + kPalX], q->pal.data(), 512); puesta_ = *q;
  }

 private:
  int dir_ = 0, cual_ = 0; MapasSf2::Mini mia_, puesta_; std::uint32_t orig_nombre_ = 0;
  static bool igual(const std::vector<std::uint16_t>& vram, const MapasSf2::Mini& m) {
    for (int y = 0; y < 56; ++y) if (std::memcmp(&vram[std::size_t(kY + y) * 1024u + kX], &m.px[std::size_t(y) * 53u], 53u * 2u) != 0) return false; return true; }
  template <class Cpu> void sincroniza(Cpu& cpu) { const int b = r8(cpu, kMapa); if (b != (v < kPropios ? v : 0)) v = b < kPropios ? b : 0; }
  template <class Cpu> void nombre(Cpu& cpu) {
    const std::uint32_t t = r32(cpu, kTablaNombres); if ((t & 0xffe00000u) != 0x80000000u) return;
    const std::uint32_t a = r32(cpu, t); if (a != kTexto) orig_nombre_ = a;
    if (sf2()) { const char* n = mapaSf2Nombre(sf2()).en; std::uint32_t i = 0; do { if (r8(cpu, kTexto + i) != std::uint8_t(n[i])) (void)cpu.write8(kTexto + i, std::uint8_t(n[i])); } while (n[i++] && i < 63); if (a != kTexto) (void)cpu.write32(t, kTexto); }
    else if (a == kTexto && orig_nombre_) (void)cpu.write32(t, orig_nombre_);
  }
  template <class Cpu> static std::uint32_t r32(Cpu& cpu, std::uint32_t a) { std::uint32_t x = 0; (void)cpu.read32(a, x); return x; }
  template <class Cpu> static std::uint8_t r8(Cpu& cpu, std::uint32_t a) { std::uint8_t x = 0; (void)cpu.read8(a, x); return x; }
};
inline MapasVersus& mapasVersus() { static MapasVersus m; return m; }
