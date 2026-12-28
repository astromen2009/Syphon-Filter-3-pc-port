#pragma once
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <map>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace nat {

constexpr std::uint32_t kGirId = 0x47495244u;

constexpr double kGirPaso = 1.0 / 19.98;

struct GirNivel {
  double paso, corre;
  int tirada, descanso;
  int espera;
  double giro, rampa;
  int fija;
  double castigo, adelanta;
  int planta;
  std::size_t fuegos;
  int extiende, generaciones;
  int fuegoVida;
  std::size_t hijos;
  int rastro;
};

constexpr int kGirFases = 4;
constexpr std::size_t kGirFuegosMax = 22;
inline const GirNivel& girNivel(bool insane, int fase) {
  static const GirNivel t[2][kGirFases] = {
    {{6.5, 17.0, 70, 80, 45, 6.0, 0.6, 9, 0.8, 0.5, 20, 9, 0, 0, 0, 0, 160}, {7.0, 18.5, 100, 60, 30, 9.0, 1.2, 18, 0.35, 0.85, 13, 12, 0, 0, 0, 0, 100}, {7.5, 20.0, 160, 40, 18, 11.0, 1.6, 24, 0.2, 1.0, 10, 12, 34, 2, 200, 9, 60}, {8.0, 21.5, 400, 20, 8, 13.5, 2.2, 34, 0.0, 1.0, 7, 12, 26, 3, 240, 10, 24}},
    {{7.0, 19.0, 110, 50, 25, 11.0, 1.6, 24, 0.25, 1.0, 10, 11, 34, 3, 240, 10, 100}, {7.5, 20.0, 150, 40, 18, 12.5, 1.9, 30, 0.1, 1.0, 8, 11, 30, 3, 240, 11, 70}, {8.0, 21.5, 240, 25, 10, 14.0, 2.3, 38, 0.0, 1.0, 6, 11, 26, 3, 260, 11, 36}, {8.0, 23.0, 600, 12, 4, 16.0, 3.0, 50, 0.0, 1.0, 4, 11, 20, 4, 300, 11, 16}}};
  return t[insane ? 1 : 0][std::clamp(fase, 0, kGirFases - 1)];
}
inline int girFase(bool insane, int pasos, int eliminados) {
  const int f = (pasos + eliminados * 300) / (insane ? 600 : 900); return std::clamp(f, 0, kGirFases - 1); }

constexpr double kGirCentro[2] = {45.0, -300.0}, kGirZonaIni = 1770.0, kGirZonaFin = 680.0;
constexpr int kGirEnfado = 200;
constexpr int kGirSufre = 59;
constexpr std::uint16_t kGirTiroMochila = 0xffff;

struct GirFuego { std::int16_t x, y, z; std::uint8_t fuerza; std::uint8_t id; };
struct GirEsl { std::int16_t x, y, z; std::uint8_t i, choco; };
struct GirMuni { std::int16_t x, z; std::uint16_t id; std::uint8_t resto, gas; std::uint32_t quien; };
struct GirEstado {
  enum : std::uint8_t { kPatrulla, kBusca, kAlerta, kQuema, kSufre };
  float x = 0, y = 0, z = 0, rumbo = 0, arma = 0, cabeceo = 0, vel = 0;
  std::uint8_t modo = kPatrulla, insane = 0, peligro = 0, frase = 0, nfrase = 0, sonido = 0, fase = 0; std::uint16_t cuenta = 0;
  std::uint32_t blanco = 0; std::uint16_t zona = 0;
  std::vector<GirEsl> chorro; std::vector<GirFuego> fuegos; std::vector<GirMuni> munis;
};

class GirMapa {
 public:
  static constexpr double kC = 80.0; static constexpr double kRadio = 62.0;
  using Tri = std::array<float, 9>;
  bool hecho() const { return n_ > 0; }
  void borra() { n_ = 0; tris_.clear(); }

  void haz(const std::vector<Tri>& t, double sx, double sy, double sz) {
    tris_ = t; float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
    for (const auto& T : t) for (int k = 0; k < 9; ++k) { mn[k % 3] = std::min(mn[k % 3], T[std::size_t(k)]); mx[k % 3] = std::max(mx[k % 3], T[std::size_t(k)]); }
    x0_ = mn[0]; z0_ = mn[2]; nx_ = std::clamp(int((mx[0] - mn[0]) / kC) + 1, 1, 200); nz_ = std::clamp(int((mx[2] - mn[2]) / kC) + 1, 1, 200); n_ = nx_ * nz_;
    indexa();
    suelo_ = baja(sx, sy - 40.0, sz); libre_.assign(std::size_t(n_), 0); cerca_.assign(std::size_t(n_), 0);
    for (int i = 0; i < n_; ++i) {
      const double cx = xDe(i), cz = zDe(i); const double s = baja(cx, suelo_ - 150.0, cz);
      if (std::fabs(s - suelo_) > 26.0) continue;
      bool ok = true;
      for (int a = 0; a < 8 && ok; ++a) { const double g = a * 0.785398163; for (const double h : {30.0, 90.0}) if (rayo(cx, suelo_ - h, cz, std::sin(g), 0, std::cos(g), kRadio) < kRadio) { ok = false; break; } }
      libre_[std::size_t(i)] = ok ? 1 : 0; }

    std::vector<int> d; rio(celdaCerca(sx, sz), d); for (int i = 0; i < n_; ++i) if (d[std::size_t(i)] < 0) libre_[std::size_t(i)] = 0;
    for (int i = 0; i < n_; ++i) if (libre_[std::size_t(i)]) for (int k = 0; k < 8; ++k) { const int j = vecina(i, k); if (j < 0 || !libre_[std::size_t(j)]) { cerca_[std::size_t(i)] = 1; break; } }
    libres_ = int(std::count(libre_.begin(), libre_.end(), std::uint8_t(1)));
  }
  int libres() const { return libres_; }
  double suelo() const { return suelo_; }
  int celdas() const { return n_; }
  bool libre(int i) const { return i >= 0 && i < n_ && libre_[std::size_t(i)]; }
  double xDe(int i) const { return x0_ + (i % nx_ + 0.5) * kC; }
  double zDe(int i) const { return z0_ + (i / nx_ + 0.5) * kC; }
  int celda(double x, double z) const { const int a = int(std::floor((x - x0_) / kC)), b = int(std::floor((z - z0_) / kC)); return a < 0 || b < 0 || a >= nx_ || b >= nz_ ? -1 : b * nx_ + a; }
  int celdaCerca(double x, double z) const {
    const int c = celda(x, z); if (libre(c)) return c; int m = -1; double md = 1e18;
    for (int i = 0; i < n_; ++i) if (libre_[std::size_t(i)]) { const double d = std::hypot(xDe(i) - x, zDe(i) - z); if (d < md) { md = d; m = i; } }
    return m; }

  void rio(int destino, std::vector<int>& d) const {
    d.assign(std::size_t(n_), -1); if (destino < 0) return;
    std::vector<std::vector<int>> cubos(64); std::size_t pend = 1; int cost = 0; d[std::size_t(destino)] = 0; cubos[0].push_back(destino);
    std::vector<std::uint8_t> ya(std::size_t(n_), 0);
    while (pend) { auto& q = cubos[std::size_t(cost % 64)];
      while (!q.empty()) { const int i = q.back(); q.pop_back(); --pend; if (ya[std::size_t(i)] || d[std::size_t(i)] != cost) continue; ya[std::size_t(i)] = 1;
        for (int k = 0; k < 8; ++k) { const int j = vecina(i, k); if (j < 0 || !libre_[std::size_t(j)] || ya[std::size_t(j)]) continue;
          if (k >= 4) { const int a = vecina(i, k - 4), b = vecina(i, k == 7 ? 0 : k - 3); if (a < 0 || b < 0 || !libre_[std::size_t(a)] || !libre_[std::size_t(b)]) continue; }
          const int c = cost + (k < 4 ? 10 : 14) + (cerca_[std::size_t(j)] ? 5 : 0);
          if (d[std::size_t(j)] < 0 || c < d[std::size_t(j)]) { d[std::size_t(j)] = c; cubos[std::size_t(c % 64)].push_back(j); ++pend; } } }
      ++cost; } }

  int vecina(int i, int k) const { static const int dx[8] = {-1, 0, 1, 0, -1, 1, 1, -1}, dz[8] = {0, -1, 0, 1, -1, -1, 1, 1}; const int a = i % nx_ + dx[k], b = i / nx_ + dz[k]; return a < 0 || b < 0 || a >= nx_ || b >= nz_ ? -1 : b * nx_ + a; }

  double rayo(double ox, double oy, double oz, double dx, double dy, double dz, double tmax, double* nor = nullptr) const {
    double best = tmax; const double o[3] = {ox, oy, oz}, d[3] = {dx, dy, dz};
    for (const auto& s : secs_) {
      double t0 = 0, t1 = best; bool fuera = false;
      for (int c = 0; c < 3 && !fuera; ++c) { const double mn = s.mn[c] - 1.0, mx = s.mx[c] + 1.0; if (std::fabs(d[c]) < 1e-9) { if (o[c] < mn || o[c] > mx) fuera = true; continue; }
        double a = (mn - o[c]) / d[c], b = (mx - o[c]) / d[c]; if (a > b) std::swap(a, b); t0 = std::max(t0, a); t1 = std::min(t1, b); if (t0 > t1) fuera = true; }
      if (fuera) continue;
      for (const int q : s.t) { const auto& T = tris_[std::size_t(q)];
        const double e1[3] = {T[3] - T[0], T[4] - T[1], T[5] - T[2]}, e2[3] = {T[6] - T[0], T[7] - T[1], T[8] - T[2]};
        const double p[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]}, det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
        if (std::fabs(det) < 1e-9) continue; const double inv = 1.0 / det, r[3] = {o[0] - T[0], o[1] - T[1], o[2] - T[2]}, u = (r[0] * p[0] + r[1] * p[1] + r[2] * p[2]) * inv; if (u < 0 || u > 1) continue;
        const double w[3] = {r[1] * e1[2] - r[2] * e1[1], r[2] * e1[0] - r[0] * e1[2], r[0] * e1[1] - r[1] * e1[0]}, v = (d[0] * w[0] + d[1] * w[1] + d[2] * w[2]) * inv; if (v < 0 || u + v > 1) continue;
        const double t = (e2[0] * w[0] + e2[1] * w[1] + e2[2] * w[2]) * inv; if (t > 0.5 && t < best) { best = t; if (nor) { nor[0] = e1[1] * e2[2] - e1[2] * e2[1]; nor[1] = e1[2] * e2[0] - e1[0] * e2[2]; nor[2] = e1[0] * e2[1] - e1[1] * e2[0]; const double L = std::sqrt(nor[0] * nor[0] + nor[1] * nor[1] + nor[2] * nor[2]); for (int c = 0; c < 3; ++c) nor[c] /= L > 0 ? L : 1.0; } } } }
    return best; }
  double baja(double x, double y, double z) const { return y + rayo(x, y, z, 0, 1, 0, 3000.0); }
  bool ve(const double* a, const double* b, double holgura = 0.0) const { const double d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, n = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); return n < 1.0 || rayo(a[0], a[1], a[2], d[0] / n, d[1] / n, d[2] / n, n) >= n - 1.0 - holgura; }
  bool recto(double ax, double az, double bx, double bz) const {
    const double n = std::hypot(bx - ax, bz - az); const int k = std::max(1, int(n / (kC * 0.4))); for (int i = 0; i <= k; ++i) if (!libre(celda(ax + (bx - ax) * i / k, az + (bz - az) * i / k))) return false; return true; }

 private:
  struct Sec { float mn[3], mx[3]; std::vector<int> t; };
  void indexa() {
    secs_.clear(); const int a = std::max(1, int(nx_ * kC / 400.0) + 1), b = std::max(1, int(nz_ * kC / 400.0) + 1); secs_.resize(std::size_t(a * b));
    for (auto& s : secs_) for (int c = 0; c < 3; ++c) { s.mn[c] = 1e30f; s.mx[c] = -1e30f; }
    for (std::size_t q = 0; q < tris_.size(); ++q) { const auto& T = tris_[q]; const double cx = (T[0] + T[3] + T[6]) / 3.0, cz = (T[2] + T[5] + T[8]) / 3.0;
      auto& s = secs_[std::size_t(std::clamp(int((cz - z0_) / 400.0), 0, b - 1) * a + std::clamp(int((cx - x0_) / 400.0), 0, a - 1))]; s.t.push_back(int(q));
      for (int k = 0; k < 9; ++k) { s.mn[k % 3] = std::min(s.mn[k % 3], T[std::size_t(k)]); s.mx[k % 3] = std::max(s.mx[k % 3], T[std::size_t(k)]); } }
    std::erase_if(secs_, [](const Sec& s) { return s.t.empty(); }); }
  std::vector<Tri> tris_; std::vector<Sec> secs_; std::vector<std::uint8_t> libre_, cerca_;
  double x0_ = 0, z0_ = 0, suelo_ = 0; int nx_ = 0, nz_ = 0, n_ = 0, libres_ = 0;
};

class GirCerebro {
 public:
  struct Jug { std::uint32_t id; double x, y, z; };
  struct Nodo { double x, y, z; int tipo; int en[3]; };

  static const std::array<Nodo, 42>& ruta() { static const std::array<Nodo, 42> r{{
    {-269,127,-589,0,{39,13,-1}}, {53,127,56,8,{-1,34,3}}, {-273,127,-247,8,{-1,32,15}}, {53,261,73,1,{18,-1,-1}},
    {383,261,-259,1,{20,-1,-1}}, {51,261,-608,1,{22,-1,-1}}, {-272,127,53,0,{-1,33,14}}, {362,127,54,0,{-1,11,35}},
    {362,127,-259,8,{4,36,-1}}, {363,127,-591,0,{-1,12,37}}, {50,127,-588,8,{-1,5,38}}, {381,261,72,0,{19,-1,-1}},
    {379,261,-608,0,{21,-1,-1}}, {-299,261,-614,0,{23,-1,-1}}, {-293,261,72,0,{17,-1,-1}}, {-294,261,-245,8,{16,-1,-1}},
    {-376,261,-249,0,{17,24,23}}, {-384,261,151,0,{18,25,16}}, {56,261,169,0,{19,17,26}}, {469,261,148,0,{20,18,27}},
    {472,261,-281,0,{21,19,28}}, {467,261,-715,0,{22,29,20}}, {47,261,-718,0,{23,30,21}}, {-389,261,-715,0,{16,31,22}},
    {-1154,261,125,0,{25,16,31}}, {-754,261,704,0,{26,24,17}}, {134,261,920,0,{27,25,18}}, {919,261,715,0,{28,26,19}},
    {1290,261,-615,0,{29,27,20}}, {903,261,-1162,0,{30,28,21}}, {150,261,-1555,0,{31,29,22}}, {-984,261,-1133,0,{24,30,23}},
    {-207,127,-248,0,{33,2,39}}, {-186,127,-22,0,{34,32,6}}, {65,127,-16,0,{35,33,1}}, {264,127,-49,0,{36,34,7}},
    {279,127,-251,0,{37,35,8}}, {276,127,-484,0,{38,9,36}}, {56,127,-487,0,{39,37,10}}, {-180,127,-490,0,{32,38,0}},
    {1916,-141,-695,0,{1,-1,-1}}, {1694,-141,-1479,0,{-1,0,-1}}}}; return r; }
  GirMapa mapa; GirEstado e; double boca[3] = {0, 0, 0}; bool boca_ok = false;
  std::array<std::uint8_t, 256> dura{};
  void empieza(bool insane, std::uint32_t azar) {
    e = GirEstado{}; e.insane = insane; rng_ = azar | 1u; f_.clear(); m_.clear(); pide_.clear(); for (auto& s : esl_) s = Esl{}; ind_ = 0; T_ = 0; tMuni_ = 160; tGas_ = 360; idF_ = 0; idM_ = 0; nodo_ = 33; ant_ = 32; alerta_ = 0; c34_ = 100; planta_ = rafaga_ = pausa_ = 0; anda_ = 0; cae_ = -1;
    fija_ = 0; fijaT_ = 0; ve_ = false; vista_.clear(); corre_ = 0; ladoV_ = 0; apunta_ = 0; giro_ = 0; dice_ = 0; callado_ = 0; listas_ = {}; sinVer_ = 0; hablando_ = 0;
    blanco_ = 0; tEl_ = ultV_ = -99;     caidos_ = 0; sprint_ = 0; paso_ = 0; sufre_ = 0; huyendo_ = false; huye_.clear(); mochT_ = 0; enfado_ = 0; plantes = 0; e.x = -207; e.z = -194; e.y = 127; ux_ = mx_ = 728; uy_ = 156; uz_ = mz_ = 511; vx_ = vz_ = 0; }
  void pideMuni(std::uint16_t id, std::uint32_t quien) { pide_.push_back({id, quien}); }
  int nodo() const { return nodo_; }
  int modo() const { return alerta_; }
  int apunta() const { return apunta_; }
  int rafaga() const { return rafaga_; }
  void quemado() { dice(2); }
  void matado() { ++caidos_; dice(3); }

  bool mochila() { if (sufre_ > 0 || huyendo_ || cae_ >= 0 || T_ < mochT_) return false; sufre_ = kGirSufre; rafaga_ = planta_ = pausa_ = 0; fija_ = 0; fijaT_ = T_; viendo_ = ve_ = false; apunta_ = 0; sprint_ = 0; return true; }
  bool sufriendo() const { return sufre_ > 0; }
  bool huyendo() const { return huyendo_; }

  bool ciego = false;
  int plantes = 0;
  void paso(const std::vector<Jug>& js) {
    ++T_; ++e.cuenta; int fase = girFase(e.insane != 0, T_, caidos_); if (static const char* q = std::getenv("SF3O_GIR_FASE"); q) fase = std::clamp(std::atoi(q), 0, kGirFases - 1);
    if (fase > e.fase) { e.fase = std::uint8_t(fase); hablando_ = 0; listas_[5].sig = 0; dice(5); } const auto& N = girNivel(e.insane != 0, e.fase);
    { static const char* pz = std::getenv("SF3O_GIR_ZONA"); const int t0 = pz ? int(std::atof(pz) * 20.0) : e.insane ? 1800 : 2700, n = e.insane ? 1200 : 1800;
      e.zona = T_ < t0 ? 0 : std::uint16_t(kGirZonaIni - (kGirZonaIni - kGirZonaFin) * std::min(1.0, double(T_ - t0) / n)); }

    if (huyendo_ && cae_ < 0 && paso_ > N.paso + 1.0 && !ciego) { const Jug* q = nullptr; double md = 3269.0;
      for (const auto& j : js) { const double dd = metrica(e.x - j.x, (e.y - 105) - j.y, e.z - j.z); if (dd < md && std::fabs(norma(std::atan2(j.x - e.x, j.z - e.z) - double(e.rumbo))) < 80.0 * kGrad && linea(j)) { md = dd; q = &j; } }
      if (q) { finHuida(); blanco_ = q->id; ultV_ = T_; fija_ = 0; fijaT_ = T_; viendo_ = false; vista_.clear(); corre_ = 0; ladoV_ = 0; sprint_ = 0; pausa_ = 0; anda_ = std::min(anda_, 1); ux_ = mx_ = q->x; uy_ = q->y; uz_ = mz_ = q->z; enfado_ = T_ + kGirEnfado; ++plantes; } }
    const Jug* b = elige(js); const bool mal = sufre_ > 0 || huyendo_;

    ve_ = false; double d = 1e9;
    if (b) { d = metrica(e.x - b->x, (e.y - 105) - b->y, e.z - b->z); ve_ = !mal && d < 3269.0 && enCono(*b) && linea(*b); }
    punteria(b, d, N);
    if (ve_) { ux_ = b->x; uy_ = b->y; uz_ = b->z; c34_ = N.rastro; if (alerta_ != 2) { alerta_ = 2; pausa_ = 0; }
      if (planta_ == 0) planta_ = N.planta;
      double ax = vx_ * N.adelanta * std::min(24.0, d / 48.2), az = vz_ * N.adelanta * std::min(24.0, d / 48.2); if (const double l = std::hypot(ax, az); l > 450.0) { ax *= 450.0 / l; az *= 450.0 / l; } mx_ = ux_ + ax; mz_ = uz_ + az; }
    else if (!mal && --c34_ <= 0) {
      c34_ = N.rastro; alerta_ = alerta_ == 2 ? 1 : 2; if (b) { ux_ = b->x; uy_ = b->y; uz_ = b->z; } pausa_ = 0; }

    e.sonido = 0; const bool antes = rafaga_ > 0;
    if (rafaga_ == 0 && ve_ && apunta_ > 100) { rafaga_ = 6 + int(rnd() & 15u); e.sonido = 1; }
    const bool quema = rafaga_ > 0; if (quema && !ve_) --rafaga_;

    const bool plantado = planta_ > 0 || quema; if (planta_ > 0) --planta_;

    if (plantado || pausa_ > 0 || !alerta_) { if (sprint_ < 0) ++sprint_; else sprint_ = 0; } else if (sprint_ < 0) ++sprint_; else if (++sprint_ > N.tirada) sprint_ = -N.descanso;
    const double quiere = huyendo_ ? N.corre + 2.0 : sprint_ > 0 ? N.corre : N.paso; paso_ = paso_ < quiere ? std::min(quiere, paso_ + 2.2) : std::max(quiere, paso_ - 3.2);
    double v = 0; if (!ve_) { mx_ += (ux_ - mx_) * 0.2; mz_ += (uz_ - mz_) * 0.2; } const double sx = mx_ - e.x, sz = mz_ - e.z, blanco = std::atan2(sx, sz);
    if (cae_ >= 0) { cae(); v = std::min(12.0, paso_ * 0.6); mueve(v, N); }
    else if (sufre_ > 0) { sprint_ = 0; paso_ = 0; giro_ = 0; anda_ = 0; if (--sufre_ == 0) huir(); }
    else if (plantado) { if (anda_ > 0) { --anda_; v = std::min(paso_, N.paso); mueve(v, N); } gira(blanco, N); }
    else if (pausa_ > 0) { --pausa_; anda_ = 0; giro_ = 0; paso_ = std::min(paso_, 3.0); if (pausa_ == 0) siguiente(); }
    else { if (anda_ < 4) { if (anda_ == 0 && alerta_ && !huyendo_) vuelve(); ++anda_; } const auto& n = ruta()[std::size_t(nodo_)]; const double r = std::atan2(n.x - e.x, n.z - e.z), dr = norma(r - e.rumbo); e.rumbo = float(norma(e.rumbo + std::clamp(dr * (paso_ > 11 ? 0.42 : 0.3), -(paso_ > 11 ? 20.0 : 11.0) * kGrad, (paso_ > 11 ? 20.0 : 11.0) * kGrad))); giro_ = 0; if (anda_ >= 3 || !alerta_) { v = paso_ * (std::fabs(dr) > 1.2 ? 0.55 : 1.0); mueve(v, N); } }
    e.vel = float(v / kGirPaso);

    { const double bx = boca_ok ? boca[0] : e.x, by = boca_ok ? boca[1] : e.y - 125, bz = boca_ok ? boca[2] : e.z; const bool mira = plantado && alerta_ == 2; const double r = mira ? std::atan2(sx, sz) : e.rumbo, c = mira ? std::atan2(uy_ - by, std::max(60.0, std::hypot(mx_ - bx, mz_ - bz))) : 0.0;
      e.arma = float(norma(e.arma + norma(r - e.arma) * (quema ? 0.55 : 0.3))); { const double q = norma(e.arma - e.rumbo); e.arma = float(norma(e.rumbo + std::clamp(q, -9.0 * kGrad, 9.0 * kGrad)));     } e.cabeceo += float((std::clamp(c, -0.5, 0.5) - e.cabeceo) * 0.4); }
    if (huyendo_ && ++huyeN_ > 260) finHuida();
    e.modo = sufre_ > 0 && cae_ < 0 ? GirEstado::kSufre : quema ? GirEstado::kQuema : (v > 0 ? (alerta_ ? GirEstado::kBusca : GirEstado::kPatrulla) : (alerta_ ? GirEstado::kAlerta : GirEstado::kPatrulla));
    if (quema) emite(b); else if (antes) e.sonido = 2;
    llamas(N); fuegos(N); municion(js);

    if (hablando_ > 0) --hablando_;
    if (quema) { if (callado_ != 2) { hablando_ = 0; if (dice(0)) listas_[1].sig = T_ + listas_[1].espera; } else dice(1); callado_ = 2; }
    else if (b) { if (!ve_) { if (++sinVer_ >= 101) { sinVer_ = 0; dice(4); } callado_ = 0; } else { sinVer_ = 0; dice(1); callado_ = 1; } }
    e.peligro = std::uint8_t(std::clamp(apunta_, 0, 100)); e.blanco = b ? b->id : 0; saca(N); }

 private:
  static constexpr double kGrad = 0.017453292519943295; static constexpr int kSeVa = 13;
  struct Esl { bool vivo = false, choco = false, hayN = false; double p[3]{}, v[3]{}, w[3]{}, n[3]{}, suelo = 0; };
  struct F { double x, y, z; int t0, fin, gen, sig; std::uint8_t id; };
  struct Mu { double x, z; int t0; std::uint16_t id; std::uint8_t gas = 0; std::uint32_t quien = 0; int tq = 0; };
  struct Lista { std::uint32_t usadas = 0; int sig = 0, espera = 0; };
  static double norma(double a) { while (a > 3.14159265358979) a -= 6.28318530717959; while (a < -3.14159265358979) a += 6.28318530717959; return a; }
  static double metrica(double x, double y, double z) { double a[3] = {std::fabs(x), std::fabs(y), std::fabs(z)}; std::sort(a, a + 3); return a[2] + (a[0] + a[1]) * 0.25; }
  std::uint32_t rnd() { rng_ = rng_ * 1664525u + 1013904223u; return rng_ >> 12; }
  double azar() { return double(rnd() & 0xffffu) / 65535.0; }

  bool enCono(const Jug& j) const { const double c = (alerta_ ? 110.0 : 80.0) * kGrad, a = std::atan2(j.x - e.x, j.z - e.z); return std::fabs(norma(a - double(e.rumbo))) < c || (alerta_ == 2 && std::fabs(norma(a - std::atan2(ux_ - e.x, uz_ - e.z))) < c); }
  bool linea(const Jug& j) const { const double a[3] = {e.x, e.y - 150.0, e.z}, b[3] = {j.x, j.y - 45.0, j.z}, c[3] = {j.x, j.y, j.z}; if (!mapa.ve(a, b, 12.0) && !mapa.ve(a, c, 12.0)) return false;

    const double dx = j.x - e.x, dz = j.z - e.z, l = std::hypot(dx, dz); if (l < 90.0) return true; const double u = dx / l, w = dz / l;
    if (const double sube = (e.y - 122.0) - j.y; sube > 60.0) { const double n = std::hypot(l, sube); for (const double q : {0.0, 30.0}) if (mapa.rayo(e.x + w * q, e.y - 122.0, e.z - u * q, dx / n, -sube / n, dz / n, n) < n - 60.0) return false; return true; }
    for (const double q : {0.0, 30.0}) if (mapa.rayo(e.x + w * q, e.y - 122.0, e.z - u * q, u, 0, w, l) < l - 60.0) return false; return true; }

  const Jug* elige(const std::vector<Jug>& js) {
    if (js.empty() || ciego) { blanco_ = 0; return nullptr; }
    const Jug* act = nullptr; for (const auto& j : js) if (j.id == blanco_) act = &j;
    if (ve_ && act) ultV_ = T_;

    if (act && (T_ - ultV_ < 8 || rafaga_ > 0)) return act;
    if (act && T_ - tEl_ < 5) return act; tEl_ = T_;
    std::vector<int> q(js.size()); bool delante = false; for (std::size_t i = 0; i < js.size(); ++i) { const auto& j = js[i]; q[i] = !linea(j) ? 2 : enCono(j) && metrica(j.x - e.x, j.y - (e.y - 105), j.z - e.z) < 3269.0 ? 0 : 1; delante |= q[i] == 0; }
    if (act && T_ - ultV_ < 40 && !delante) return act;
    const Jug* m = nullptr; double md = 1e18; for (std::size_t i = 0; i < js.size(); ++i) { const auto& j = js[i]; double d = metrica(j.x - e.x, j.y - (e.y - 105), j.z - e.z) + 20000.0 * q[i]; if (&j == act) d *= 0.8; if (d < md) { md = d; m = &j; } }
    if (m->id != blanco_) { blanco_ = m->id; ultV_ = -99; fija_ = 0; fijaT_ = T_; viendo_ = false; vista_.clear(); corre_ = 0; ladoV_ = 0; }
    return m; }

  void punteria(const Jug* b, double d, const GirNivel& N) {
    if (!b) { apunta_ = 0; fija_ = 0; viendo_ = false; return; }
    vista_.push_back({b->x, b->z}); if (vista_.size() > 5) vista_.erase(vista_.begin());
    double vx = 0, vz = 0; if (vista_.size() > 1) { const double n = double(vista_.size() - 1); vx = (vista_.back()[0] - vista_.front()[0]) / n; vz = (vista_.back()[1] - vista_.front()[1]) / n; }
    vx_ = vx; vz_ = vz; const double vel = std::hypot(vx, vz) / kGirPaso; const bool corre = vel > 190.0;
    if (corre) corre_ = T_ + 40;
    const int cor = corre_ > T_ ? -50 + 5 * ((40 - (corre_ - T_)) >> 2) : 0;
    int lado = 0; if (corre) { double a = std::fabs(norma(std::atan2(vx, vz) - std::atan2(b->x - e.x, b->z - e.z))) / 3.14159265358979 * 2048.0; if (a > 1024) a = 2048 - a; lado = -int(a * 120.0 / 2048.0); }
    if (ve_) { if (!viendo_) { const int f = T_ - fijaT_; fijaT_ = f < 40 && fija_ > 0 ? T_ - fija_ * 4 * (40 - f) / 40 : T_; viendo_ = true; }
      fija_ = std::min(128, (T_ - fijaT_) >> 2); apunta_ = std::max(0, int((2560.0 - d) / 32.0) + std::min(200, (T_ < enfado_ ? 2 * N.fija : N.fija) * fija_) + int((cor + lado) * N.castigo)); }
    else { if (viendo_) { viendo_ = false; fijaT_ = T_; } apunta_ = 0; } }

  void gira(double r, const GirNivel& N) {
    const double dr = norma(r - e.rumbo) / kGrad, q = std::clamp(dr * 0.35, -N.giro, N.giro); giro_ += std::clamp(q - giro_, -N.rampa, N.rampa); if (std::fabs(q) < std::fabs(giro_)) giro_ = q; e.rumbo = float(norma(e.rumbo + giro_ * kGrad)); }
  void mueve(double v, const GirNivel& N) {
    const auto& n = ruta()[std::size_t(nodo_)]; const double dx = n.x - e.x, dz = n.z - e.z, d = std::hypot(dx, dz);
    if (cae_ < 0 && n.y - e.y > 40 && d < 34) cae_ = 0;
    if (d > v) { e.x += float(dx / d * v); e.z += float(dz / d * v); return; }
    e.x = float(n.x); e.z = float(n.z); if (cae_ >= 0) return;
    if (planta_ > 0 || rafaga_ > 0) { pausa_ = 1; return; }
    if (alerta_ == 1) { if (pausa_ == 0) pausa_ = N.espera; return; } siguiente();
    if (pausa_ == 0 && cae_ < 0 && v - d > 0.5) { const auto& m = ruta()[std::size_t(nodo_)]; const double ax = m.x - e.x, az = m.z - e.z, l = std::hypot(ax, az), q = std::min(v - d, l * 0.5); if (l > 1) { e.x += float(ax / l * q); e.z += float(az / l * q); } } }

  void cae() { const double s = ruta()[std::size_t(nodo_)].y; ++cae_; e.y = float(std::min(s, e.y + 5.5 * (cae_ - 0.5))); if (e.y >= s - 0.5) { e.y = float(s); cae_ = -1; const auto& n = ruta()[std::size_t(nodo_)]; if (std::hypot(n.x - e.x, n.z - e.z) < 6) siguiente(); } }
  bool vale(int i, int a, int b) const { if (i < 0 || i == a || i == b) return false; const auto& n = ruta()[std::size_t(i)]; return n.tipo != 1 && n.tipo != 7 && (!e.zona || std::hypot(n.x - kGirCentro[0], n.z - kGirCentro[1]) < e.zona - 25.0); }
  void huir() {
    huye_.clear(); huyendo_ = true; huyeN_ = 0; alerta_ = 2; std::array<int, 42> de; de.fill(-2); std::vector<int> q{nodo_}, l, cerca; std::array<int, 42> h{}; de[std::size_t(nodo_)] = -1;
    for (std::size_t k = 0; k < q.size(); ++k) for (const int i : ruta()[std::size_t(q[k])].en) { if (!vale(i, q[k], -1) || de[std::size_t(i)] != -2) continue; de[std::size_t(i)] = q[k]; h[std::size_t(i)] = h[std::size_t(q[k])] + 1; q.push_back(i); if (ruta()[std::size_t(i)].y > 200) (h[std::size_t(i)] >= 3 ? l : cerca).push_back(i); }
    if (l.empty()) l = cerca; if (l.empty()) { finHuida(); return; } for (int i = l[rnd() % l.size()]; i != nodo_ && i >= 0; i = de[std::size_t(i)]) huye_.insert(huye_.begin(), i); }
  void finHuida() { huyendo_ = false; huye_.clear(); mochT_ = T_ + 240 + 60 * e.fase; alerta_ = 2; c34_ = 25; }
  int cualquiera(int c, int a) { const int k = int(rnd() & 3u); for (int i = 0; i < 3; ++i) { const int j = ruta()[std::size_t(c)].en[(k + i) % 3]; if (vale(j, c, a)) return j; } return c; }
  int busca(int c) {
    const auto& R = ruta(); const double s = alerta_ == 1 ? 32.0 : 320.0;
    auto lejos = [&](int i) { const auto& n = R[std::size_t(i)]; return std::fabs(metrica(n.x - ux_, n.y - uy_, n.z - uz_) - s); };
    int m = c; double md = lejos(c);
    for (const int i : R[std::size_t(c)].en) { if (!vale(i, c, -1)) continue; double q = lejos(i); for (const int k : R[std::size_t(i)].en) if (vale(k, c, i)) q = std::min(q, lejos(k)); if (q < md) { md = q; m = i; } }
    if (m == c || m == ant_) { if (alerta_ == 1) return cualquiera(c, -1);
      if (!ve_) for (const int i : R[std::size_t(c)].en) { if (!vale(i, c, -1)) continue; const auto& n = R[std::size_t(i)]; if ((ux_ - n.x) * (ux_ - e.x) + (uz_ - n.z) * (uz_ - e.z) < 0) return i; } }
    return m; }
  void siguiente() { if (huyendo_) { if (!huye_.empty()) { ant_ = nodo_; nodo_ = huye_.front(); huye_.erase(huye_.begin()); return; } finHuida(); } const int c = nodo_; int n = c; if (alerta_ == 0) { n = ruta()[std::size_t(c)].en[0]; if (!vale(n, c, -1)) n = cualquiera(c, ant_); } else n = busca(c);
    if (n == c) { pausa_ = 32; return; } ant_ = c; nodo_ = n; }
  void vuelve() { if (busca(nodo_) == ant_ && ruta()[std::size_t(ant_)].y == ruta()[std::size_t(nodo_)].y) std::swap(ant_, nodo_); }

  void emite(const Jug* b) {
    auto& s = esl_[std::size_t(ind_)]; ind_ = (ind_ + 1) % 72; s = Esl{}; s.vivo = true;
    const double o[3] = {boca_ok ? boca[0] : e.x, boca_ok ? boca[1] : e.y - 125.0, boca_ok ? boca[2] : e.z}, dx = std::sin(e.arma), dz = std::cos(e.arma), l = std::hypot(mx_ - o[0], mz_ - o[2]); const int n = int(l / 48.0);
    for (int i = 0; i < 3; ++i) s.p[i] = o[i]; s.v[0] = dx * 48.2; s.v[2] = dz * 48.2; s.v[1] = (uy_ - o[1]) / (n + 1) - n;
    double nn[3]{}; double t = 6400.0; bool alto = o[1] - uy_ > 60.0;
    if (alto && l > 1.0) { const double sy = (uy_ - o[1]) / l, k = std::sqrt(1.0 + sy * sy); const double c = mapa.rayo(o[0], o[1], o[2], dx / k, sy / k, dz / k, l * k, nn) / k; t = c < l - 1.0 && std::fabs(nn[1]) < 0.7 ? c : l + mapa.rayo(o[0] + dx * l, uy_, o[2] + dz * l, dx, 0, dz, 6400.0, nn); }
    else t = mapa.rayo(o[0], o[1], o[2], dx, 0, dz, 6400.0, nn);
    s.w[0] = o[0] + dx * t; s.w[2] = o[2] + dz * t; s.hayN = t < 6399.0; s.choco = !s.hayN; for (int i = 0; i < 3; ++i) s.n[i] = nn[i];
    s.suelo = b ? mapa.baja(b->x, b->y - 20.0, b->z) : 261.0; if (std::fabs(s.suelo - 127.0) > 200.0) s.suelo = 261.0; }
  void llamas(const GirNivel& N) {
    for (int i = 0; i < 72; ++i) { auto& s = esl_[std::size_t(i)]; if (!s.vivo) continue; s.v[1] += 2.0;
      if (s.suelo < 200.0 && s.v[1] > 0 && s.p[1] > s.suelo - 40.0) { const double r = mapa.baja(s.p[0], s.suelo - 40.0, s.p[2]); if (r > s.suelo + 30.0) s.suelo = 261.0; }
      if ((s.v[1] > 0 && std::fabs(s.p[1] - s.suelo) < std::fabs(s.v[1] / 2)) || s.p[1] > s.suelo + 60.0) { if ((i & 7) == 0) prende(s.p[0], s.suelo, s.p[2], N, 0); s.vivo = false; continue; }
      if (s.hayN && (std::fabs(s.p[0] - s.w[0]) < std::fabs(s.v[0] / 2) || std::fabs(s.p[2] - s.w[2]) < std::fabs(s.v[2] / 2)) && std::hypot(s.p[0] - s.w[0], s.p[2] - s.w[2]) < 90.0) {
        const double q = 2.0 * (s.v[0] * s.n[0] + s.v[1] * s.n[1] + s.v[2] * s.n[2]); s.v[0] = (s.v[0] - q * s.n[0]) / 4; s.v[2] = (s.v[2] - q * s.n[2]) / 4; s.hayN = false; s.choco = true; }
      for (int c = 0; c < 3; ++c) s.p[c] += s.v[c]; } }
  void prende(double x, double y, double z, const GirNivel& N, int gen) {
    if (!gen) for (const auto& f : f_) if (!f.gen && f.fin - T_ > kSeVa && std::hypot(f.x - x, f.z - z) < 105.0 && std::fabs(f.y - y) < 20) return;
    std::size_t n = 0; F* viejo = nullptr; for (auto& f : f_) { if (gen && std::hypot(f.x - x, f.z - z) < 60.0 && std::fabs(f.y - y) < 20) return; if ((f.gen > 0) == (gen > 0) && f.fin - T_ > kSeVa) { ++n; if (!viejo) viejo = &f; } }
    if (gen && n >= N.hijos) return; if (!gen && n >= N.fuegos && viejo) viejo->fin = T_ + 3 + int(rnd() % 11u);
    if (f_.size() >= kGirFuegosMax) { if (gen) return; auto m = std::min_element(f_.begin(), f_.end(), [](const F& a, const F& b) { return a.fin < b.fin; }); f_.erase(m); }
    f_.push_back({x, y, z, T_, gen ? T_ + int(N.fuegoVida * (0.85 + 0.3 * azar())) : 1 << 28, gen, T_ + int(N.extiende * (0.7 + 0.6 * azar())), ++idF_}); }
  void fuegos(const GirNivel& N) {
    std::erase_if(f_, [&](const F& f) { return T_ >= f.fin; }); if (!N.extiende) return;
    for (std::size_t i = 0; i < f_.size(); ++i) { if (T_ < f_[i].sig || f_[i].gen >= N.generaciones) continue; auto& f = f_[i]; f.sig = T_ + int(N.extiende * (0.7 + 0.6 * azar()));
      const double a = azar() * 6.2832, x = f.x + std::sin(a) * 82.0, z = f.z + std::cos(a) * 82.0, y = f.y, l = mapa.rayo(f.x, y - 30, f.z, std::sin(a), 0, std::cos(a), 100.0); const int g = f.gen + 1; if (l < 95.0 || std::fabs(mapa.baja(x, y - 60.0, z) - y) > 15.0) continue; prende(x, y, z, N, g); } }

  bool dice(int k) {
    static const std::array<std::vector<std::uint8_t>, 6> L{{{0xc8, 0xcd, 0xcc}, {0xc9, 0xcd, 0xc6}, {0xc7, 0xc6}, {0xc6, 0xc7}, {0xca, 0xcb, 0xcc}, {0xc7, 0xc8, 0xc6}}}; static const int espera[6] = {200, 200, 200, 0, 300, 0};
    auto& l = listas_[std::size_t(k)]; l.espera = espera[k]; if (hablando_ > 0 || T_ < l.sig) return false; const auto& v = L[std::size_t(k)]; std::vector<int> q; for (int i = 0; i < int(v.size()); ++i) if (!(l.usadas >> i & 1u)) q.push_back(i);
    if (q.empty()) { l.usadas = 0; for (int i = 0; i < int(v.size()); ++i) q.push_back(i); } const int i = q[rnd() % q.size()]; l.usadas |= 1u << i; l.sig = T_ + l.espera; e.frase = v[std::size_t(i)]; ++e.nfrase; hablando_ = dura[e.frase] ? dura[e.frase] : 60; return true; }

  void municion(const std::vector<Jug>& js) {
    constexpr int kVida = 280; --tMuni_; --tGas_;
    for (const auto& [id, quien] : pide_) for (auto& m : m_) if (m.id == id && !m.quien) { m.quien = quien; m.tq = T_; }
    pide_.clear(); std::erase_if(m_, [&](const Mu& m) { return m.quien ? T_ - m.tq > 30 : T_ - m.t0 > kVida || (e.zona && std::hypot(m.x - kGirCentro[0], m.z - kGirCentro[1]) > e.zona); });
    if (tMuni_ <= 0) { tMuni_ = (150 + int(90 * azar())) * (10 - 2 * e.fase) / 10; int n = 0; for (const auto& m : m_) n += !m.quien && !m.gas; if (n < 3) flota(js, 0, std::getenv("SF3O_GIR_MUNI")); }

    static const char* pg = std::getenv("SF3O_GIR_GAS");
    if (pg && T_ == 80) tGas_ = 0;
    if (tGas_ <= 0) { tGas_ = 500 + int(300 * azar()); bool hay = false; for (const auto& m : m_) hay |= !m.quien && m.gas; if (!hay) flota(js, 1, pg); } }
  void flota(const std::vector<Jug>& js, std::uint8_t gas, const char* en) {
    if (js.empty()) return;
    int mejor = -1; double mq = -1;
    for (int k = 0; k < 24; ++k) { const int c = int(azar() * (mapa.celdas() - 1)); if (!mapa.libre(c) || (e.zona && std::hypot(mapa.xDe(c) - kGirCentro[0], mapa.zDe(c) - kGirCentro[1]) > e.zona - 160.0)) continue; double d = std::hypot(mapa.xDe(c) - e.x, mapa.zDe(c) - e.z) * 1.5; for (const auto& j : js) d = std::min(d, std::hypot(mapa.xDe(c) - j.x, mapa.zDe(c) - j.z)); for (const auto& m : m_) d = std::min(d, std::hypot(mapa.xDe(c) - m.x, mapa.zDe(c) - m.z)); if (d > mq) { mq = d; mejor = c; } }
    if (mejor < 0) return; Mu m{mapa.xDe(mejor), mapa.zDe(mejor), T_, ++idM_, gas};
    if (en) { double x = 0, z = 0; if (std::sscanf(en, "%lf,%lf", &x, &z) == 2) { m.x = js[0].x + x; m.z = js[0].z + z; } }
    m_.push_back(m); }
  void saca(const GirNivel&) {
    e.chorro.clear(); for (int i = 0; i < 72; ++i) if (const auto& s = esl_[std::size_t(i)]; s.vivo) e.chorro.push_back({std::int16_t(s.p[0]), std::int16_t(s.p[1]), std::int16_t(s.p[2]), std::uint8_t(i), std::uint8_t(s.choco)});
    e.fuegos.clear(); for (const auto& f : f_) e.fuegos.push_back({std::int16_t(f.x), std::int16_t(f.y), std::int16_t(f.z), std::uint8_t(std::min(f.fin - T_, kSeVa) * 255 / kSeVa), f.id});
    e.munis.clear(); for (const auto& m : m_) e.munis.push_back({std::int16_t(m.x), std::int16_t(m.z), m.id, std::uint8_t(std::clamp((280 - (T_ - m.t0)) / 2, 0, 250)), m.gas, m.quien}); }

  std::array<Esl, 72> esl_{}; int ind_ = 0; std::vector<F> f_; std::vector<Mu> m_; std::vector<std::pair<std::uint16_t, std::uint32_t>> pide_; std::array<Lista, 6> listas_{};
  int T_ = 0, nodo_ = 33, ant_ = 32, alerta_ = 0, c34_ = 100, planta_ = 0, rafaga_ = 0, pausa_ = 0, anda_ = 0, cae_ = -1, fija_ = 0, fijaT_ = 0, corre_ = 0, ladoV_ = 0, apunta_ = 0, tMuni_ = 160, tGas_ = 360, tEl_ = -99, ultV_ = -99, callado_ = 0, sinVer_ = 0, hablando_ = 0, dice_ = 0;
  bool ve_ = false, viendo_ = false; std::vector<std::array<double, 2>> vista_; double ux_ = 0, uy_ = 0, uz_ = 0, giro_ = 0, mx_ = 0, mz_ = 0, vx_ = 0, vz_ = 0;
  int sprint_ = 0; double paso_ = 0;
  int caidos_ = 0;
  int enfado_ = 0;
  int sufre_ = 0, mochT_ = 0, huyeN_ = 0; bool huyendo_ = false; std::vector<int> huye_;
  std::uint32_t rng_ = 1, blanco_ = 0; std::uint8_t idF_ = 0; std::uint16_t idM_ = 0;
};

class GirSonidos {
 public:
  struct Son { int hz = 0, bucle = -1; std::vector<std::int16_t> v; };
  std::map<int, Son> son; std::array<std::uint8_t, 256> dura{};
  bool carga(std::span<const std::byte> d) {
    son.clear(); auto u = [&](std::size_t o) { std::uint32_t v = 0; if (o + 4 <= d.size()) std::memcpy(&v, d.data() + o, 4); return v; };
    if (d.size() < 16 || std::memcmp(d.data() + d.size() - 4, "GANM", 4) != 0) return false; std::size_t o = u(d.size() - 12); if (o + 8 > d.size() || std::memcmp(d.data() + o, "GSON", 4) != 0) return false; const std::uint32_t n = u(o + 4); o += 8;
    for (std::uint32_t i = 0; i < n && i < 64; ++i) { const std::uint32_t id = u(o) & 0xffu, hz = u(o + 4), k = u(o + 8); Son s; s.hz = int(hz); s.bucle = int(u(o + 12)); o += 16; if (hz < 4000 || hz > 48000 || o + std::size_t(k) * 2 > d.size()) return false; s.v.resize(k); std::memcpy(s.v.data(), d.data() + o, std::size_t(k) * 2); o += (std::size_t(k) * 2 + 3) & ~std::size_t(3); dura[id] = std::uint8_t(std::min(250.0, double(k) / hz / kGirPaso + 4)); son[int(id)] = std::move(s); }
    return !son.empty(); }
  void pon(int id, int canal) { auto it = son.find(id); if (it == son.end()) return; c_[std::size_t(canal)] = {&it->second, 0.0, 1.0, false, id == 0x11 ? 0.71 : id == 0x12 ? 0.94 : id == 0x13 ? 0.51 : 1.0}; }
  void quita(int canal) { c_[std::size_t(canal)].fuera = true; }
  void calla() { for (auto& c : c_) c = Canal{}; }
  void lugar(double fuego, double voz, double lado) { qf_ = fuego; qv_ = voz; ql_ = lado; }
  bool activo() const { return c_[0].s || c_[1].s || c_[2].s; }
  void mezcla(std::int16_t* lr, std::size_t n, double vol) {
    for (std::size_t i = 0; i < n; ++i) { f_ += (qf_ - f_) * 0.0008; z_ += (qv_ - z_) * 0.0008; l_ += (ql_ - l_) * 0.0008; double L = 0, R = 0;
      for (int k = 0; k < 3; ++k) { auto& c = c_[std::size_t(k)]; if (!c.s) continue; const auto& v = c.s->v; std::size_t p = std::size_t(c.p); if (p + 1 >= v.size()) { if (c.s->bucle >= 0 && !c.fuera) { c.p -= double(v.size() - 1 - std::size_t(c.s->bucle)); p = std::size_t(std::max(0.0, c.p)); } else { c.s = nullptr; continue; } }
        const double t = c.p - double(p), x = (v[p] * (1 - t) + v[p + 1] * t) * c.q * c.vol * (k ? f_ : z_); L += x * std::min(1.0, 1.0 - l_); R += x * std::min(1.0, 1.0 + l_); c.p += c.s->hz / 44100.0; if (c.fuera && (c.q -= 1.0 / 6600.0) <= 0) c.s = nullptr; }
      lr[2 * i] = std::int16_t(std::clamp(lr[2 * i] + L * vol, -32768.0, 32767.0)); lr[2 * i + 1] = std::int16_t(std::clamp(lr[2 * i + 1] + R * vol, -32768.0, 32767.0)); } }
 private:
  struct Canal { const Son* s = nullptr; double p = 0, q = 1; bool fuera = false; double vol = 1; }; std::array<Canal, 3> c_{}; double qf_ = 0, qv_ = 0, ql_ = 0, f_ = 0, z_ = 0, l_ = 0;
};

class GirAnim {
 public:
  struct Clip { std::string nombre; int n = 0; float dur = 1, vel = 0; std::vector<float> v; };
  static constexpr int kP = 16;
  std::vector<Clip> clips;
  bool carga(std::span<const std::byte> d) {
    clips.clear(); if (d.size() < 16) return false; auto u = [&](std::size_t o) { std::uint32_t v = 0; if (o + 4 <= d.size()) std::memcpy(&v, d.data() + o, 4); return v; };
    if (std::memcmp(d.data() + d.size() - 4, "GANM", 4) != 0) return false; std::size_t o = u(d.size() - 8); const std::uint32_t n = u(o); o += 4; if (n > 16) return false;
    for (std::uint32_t i = 0; i < n; ++i) { Clip c; if (o + 20 > d.size()) return false; char nm[9]{}; std::memcpy(nm, d.data() + o, 8); c.nombre = nm; c.n = int(u(o + 8)); std::memcpy(&c.dur, d.data() + o + 12, 4); std::memcpy(&c.vel, d.data() + o + 16, 4); o += 20;
      const std::size_t k = std::size_t(c.n) * kP * 12; if (c.n < 1 || c.n > 400 || o + k * 2 > d.size()) return false; c.v.resize(k);
      for (std::size_t q = 0; q < k; ++q) { std::int16_t s = 0; std::memcpy(&s, d.data() + o + q * 2, 2); c.v[q] = float(s) / (q % 12 < 9 ? 16384.0f : 64.0f); } o += k * 2; clips.push_back(std::move(c)); }
    return !clips.empty(); }
  const Clip* busca(const char* n) const { for (const auto& c : clips) if (c.nombre == n) return &c; return nullptr; }
  static void postura(const Clip& c, double fase, std::array<float, kP * 12>& o) {
    fase -= std::floor(fase); const double p = fase * c.n; const int a = int(p) % c.n, b = (a + 1) % c.n; const float t = float(p - std::floor(p));
    for (std::size_t q = 0; q < o.size(); ++q) { const float x = c.v[std::size_t(a) * kP * 12 + q], y = c.v[std::size_t(b) * kP * 12 + q]; o[q] = x + (y - x) * t; } }
};

}
