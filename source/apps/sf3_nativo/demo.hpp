#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

constexpr int kDemoMax = 6;

struct DemoMem {
  volatile long activo;
  volatile long escena;
  volatile long serie;
  volatile long pide;
  volatile long salir;
  volatile long vivo[kDemoMax];
  volatile long long hwnd[kDemoMax];
};

struct DemoJug { const char* pj; int arma; int estilo; };
enum { kDemoNormal, kDemoAgresivo, kDemoPaciente, kDemoTraidor };
enum { kDemoRepartidos, kDemoJuntos, kDemoParejas };
struct DemoEscena { const char* nombre; int arena, modo, segs, vidas, puntos, salida; const char* armas; DemoJug j[4]; };

inline const std::vector<DemoEscena>& demoEscenas() {
  if (static const char* e = std::getenv("SF3O_DEMO_MAPAS"); e) {
    static const std::vector<DemoEscena> p = [] { std::vector<DemoEscena> q; const int s = std::getenv("SF3O_DEMO_SEGS") ? std::atoi(std::getenv("SF3O_DEMO_SEGS")) : 12; for (const char* c = e; c && *c; c = std::strchr(c, ',') ? std::strchr(c, ',') + 1 : nullptr) q.push_back({"prueba", std::atoi(c), 0, s, 0, 20, kDemoRepartidos, "COLT45,M16,MP5,BERELLI", {{"Gabe (Clasico)", 9, kDemoNormal}, {"Lian", 6, kDemoNormal}, {"Lawrence Mujari", 16, kDemoAgresivo}, {"Teresa Lipan", 3, kDemoNormal}}}); return q; }(); return p; }
  static const std::vector<DemoEscena> v = {

    {"Freedom Memorial 1: los cuatro contra Girdeux", 40, 2, 170, 1, 0, kDemoRepartidos, "", {{"Gabe (Clasico)", 36, kDemoNormal}, {"Lian", 36, kDemoPaciente}, {"Lawrence Mujari", 36, kDemoAgresivo}, {"Teresa Lipan", 36, kDemoNormal}}},
    {"Freedom Memorial 2: a por la mochila", 40, 2, 170, 1, 0, kDemoRepartidos, "", {{"Gabe (Ninja)", 36, kDemoPaciente}, {"Lian (selva)", 36, kDemoPaciente}, {"Teresa (ATF)", 36, kDemoPaciente}, {"Gabe (Selva)", 36, kDemoAgresivo}}},
    {"Freedom Memorial 3: todos se empujan al fuego", 40, 2, 170, 1, 0, kDemoRepartidos, "", {{"Gabe (Tokio)", 36, kDemoTraidor}, {"Lawrence (gala)", 36, kDemoTraidor}, {"Lian (gala)", 36, kDemoTraidor}, {"Teresa (SF2)", 36, kDemoNormal}}},

    {"Banco abandonado 1: pistolas", 21, 0, 90, 0, 8, kDemoRepartidos, "COLT45,GLOCK17,FALCON,GLOCK18,MAKS", {{"Gabe (Clasico)", 3, kDemoNormal}, {"Lian", 1, kDemoNormal}, {"Lawrence Mujari", 4, kDemoAgresivo}, {"Teresa Lipan", 5, kDemoAgresivo}}},
    {"Banco abandonado 2: escopetas de cerca", 21, 0, 90, 0, 8, kDemoJuntos, "BERELLI,COMBATSG,COLT45,MP5", {{"Gabe (Londres)", 16, kDemoAgresivo}, {"Lian (Club)", 37, kDemoAgresivo}, {"Lawrence (gala)", 16, kDemoAgresivo}, {"Teresa (ATF)", 37, kDemoNormal}}},
    {"Banco abandonado 3: fusiles y granadas", 21, 0, 90, 0, 8, kDemoParejas, "M16,AK102,H11,GRENADE,COLT45", {{"Gabe (Selva)", 9, kDemoNormal}, {"Lian (selva)", 8, kDemoNormal}, {"Lawrence Mujari", 11, kDemoAgresivo}, {"Teresa (SF2)", 9, kDemoNormal}}},

    {"Freedom Memorial Insane 1: supervivencia", 41, 2, 150, 1, 0, kDemoRepartidos, "", {{"Gabe (desierto)", 36, kDemoNormal}, {"Lian (Traje de Buceo)", 36, kDemoNormal}, {"Lawrence Mujari", 36, kDemoPaciente}, {"Teresa (ATF)", 36, kDemoNormal}}},
    {"Freedom Memorial Insane 2: la mochila bajo presion", 41, 2, 150, 1, 0, kDemoRepartidos, "", {{"Gabe (Clasico)", 36, kDemoAgresivo}, {"Lian", 36, kDemoPaciente}, {"Teresa Lipan", 36, kDemoAgresivo}, {"Lawrence (gala)", 36, kDemoPaciente}}},
    {"Freedom Memorial Insane 3: sin amigos", 41, 2, 150, 1, 0, kDemoRepartidos, "", {{"Gabe (Ninja)", 36, kDemoTraidor}, {"Lian (Club)", 36, kDemoTraidor}, {"Teresa (SF2)", 36, kDemoTraidor}, {"Gabe (Tokio)", 36, kDemoTraidor}}},

    {"Parque Izmailovo 1: subfusiles", 19, 0, 90, 0, 8, kDemoJuntos, "MP5,BIZON2,SPYDER,MARS,COLT45", {{"Gabe (Tokio)", 6, kDemoAgresivo}, {"Lian (gala)", 14, kDemoNormal}, {"Lawrence Mujari", 13, kDemoNormal}, {"Teresa Lipan", 10, kDemoAgresivo}}},
    {"Parque Izmailovo 2: francotiradores", 19, 0, 90, 0, 8, kDemoRepartidos, "SUPERG,DRAGSVD,COLT45", {{"Gabe (Selva)", 20, kDemoPaciente}, {"Lian (selva)", 22, kDemoPaciente}, {"Lawrence (gala)", 3, kDemoAgresivo}, {"Teresa (ATF)", 20, kDemoPaciente}}},
    {"Parque Izmailovo 3: todas las armas", 19, 0, 90, 0, 8, kDemoParejas, "M16,BERELLI,MP5,AK102,GRENADE,COLT45", {{"Gabe (Clasico)", 9, kDemoNormal}, {"Lian", 6, kDemoAgresivo}, {"Lawrence Mujari", 16, kDemoAgresivo}, {"Teresa (SF2)", 8, kDemoNormal}}},

    {"Garaje de Nueva York 1: todas las armas", 33, 0, 90, 0, 8, kDemoRepartidos, "M16,BERELLI,MP5,AK102,GRENADE,COLT45", {{"Gabe (Londres)", 9, kDemoAgresivo}, {"Lian (Club)", 6, kDemoNormal}, {"Teresa (ATF)", 8, kDemoNormal}, {"Lawrence Mujari", 16, kDemoAgresivo}}},
    {"Garaje de Nueva York 2: subfusiles y escopetas", 33, 0, 90, 0, 8, kDemoParejas, "MP5,BIZON2,SPYDER,BERELLI,COLT45", {{"Gabe (Ninja)", 6, kDemoAgresivo}, {"Lian", 14, kDemoAgresivo}, {"Teresa Lipan", 16, kDemoAgresivo}, {"Lawrence (gala)", 13, kDemoNormal}}},
    {"Garaje de Nueva York 3: pistolas", 33, 0, 90, 0, 8, kDemoJuntos, "COLT45,GLOCK17,FALCON,GLOCK18,MAKS", {{"Gabe (Tokio)", 4, kDemoNormal}, {"Lian (gala)", 5, kDemoAgresivo}, {"Teresa (SF2)", 1, kDemoNormal}, {"Gabe (Clasico)", 3, kDemoAgresivo}}},
  };
  return v;
}

class DemoNav {
 public:
  static constexpr double kC = 60.0, kG = 200.0;
  using Tri = std::array<float, 9>;
  struct Nodo { float x, y, z; int v[8]; bool cerca; float castigo = 0; double hasta = 0; };
  std::vector<Nodo> n;
  bool hecho() const { return !n.empty(); }
  void borra() { n.clear(); casilla_.clear(); }
  void haz(const std::vector<Tri>& t, const std::vector<std::array<double, 3>>& semillas) {
    borra(); tris_ = &t; if (t.empty()) return; float mn[2] = {1e30f, 1e30f}, mx[2] = {-1e30f, -1e30f};
    for (const auto& T : t) for (int k = 0; k < 9; k += 3) { mn[0] = std::min(mn[0], T[std::size_t(k)]); mx[0] = std::max(mx[0], T[std::size_t(k)]); mn[1] = std::min(mn[1], T[std::size_t(k + 2)]); mx[1] = std::max(mx[1], T[std::size_t(k + 2)]); }
    x0_ = mn[0]; z0_ = mn[1]; nx_ = std::clamp(int((mx[0] - mn[0]) / kG) + 1, 1, 600); nz_ = std::clamp(int((mx[1] - mn[1]) / kG) + 1, 1, 600);
    celdas_.assign(std::size_t(nx_ * nz_), {}); marca_.assign(t.size(), 0); vuelta_ = 0;
    for (std::size_t q = 0; q < t.size(); ++q) { const auto& T = t[q]; const int a0 = cx(std::min({T[0], T[3], T[6]}) - 1), a1 = cx(std::max({T[0], T[3], T[6]}) + 1), b0 = cz(std::min({T[2], T[5], T[8]}) - 1), b1 = cz(std::max({T[2], T[5], T[8]}) + 1);
      for (int b = b0; b <= b1; ++b) for (int a = a0; a <= a1; ++a) celdas_[std::size_t(b * nx_ + a)].push_back(int(q)); }
    std::vector<int> cola;
    for (const auto& s : semillas) { double y; const double x = (std::floor(s[0] / kC) + 0.5) * kC, z = (std::floor(s[2] / kC) + 0.5) * kC; if (suelo(x, s[1] - 60.0, z, 260.0, y)) if (const int i = pon(x, y, z); i >= 0) cola.push_back(i); }
    for (std::size_t c = 0; c < cola.size() && n.size() < 24000; ++c) { const int i = cola[c]; const std::size_t antes = n.size();
      for (int k = 0; k < 8; ++k) { const double x = n[std::size_t(i)].x + kDx[k] * kC, z = n[std::size_t(i)].z + kDz[k] * kC, ya = n[std::size_t(i)].y; double y; if (!suelo(x, ya - 52.0, z, 110.0, y)) continue;
        if (y < ya - 50.0 || y > ya + 56.0 || !paso(n[std::size_t(i)].x, ya, n[std::size_t(i)].z, x, y, z)) continue;
        const int j = pon(x, y, z); if (j < 0) continue; n[std::size_t(i)].v[k] = j; if (std::size_t(j) >= antes && j == int(n.size()) - 1 && (cola.empty() || !en_cola_[std::size_t(j)])) { en_cola_[std::size_t(j)] = 1; cola.push_back(j); } } }
    for (auto& q : n) { int hay = 0; for (int k = 0; k < 8; ++k) hay += q.v[k] >= 0; q.cerca = hay < 8; }
  }

  bool suelo(double x, double y0, double z, double baja, double& y) const {
    const int a = cx(x), b = cz(z); double m = 1e18;
    for (const int q : celdas_[std::size_t(b * nx_ + a)]) { const auto& T = (*tris_)[std::size_t(q)]; const double e1x = T[3] - T[0], e1y = T[4] - T[1], e1z = T[5] - T[2], e2x = T[6] - T[0], e2y = T[7] - T[1], e2z = T[8] - T[2];
      const double d = e1x * e2z - e1z * e2x; if (std::fabs(d) < 1e-6) continue; const double px = x - T[0], pz = z - T[2], u = (px * e2z - pz * e2x) / d, v = (e1x * pz - e1z * px) / d; if (u < -1e-4 || v < -1e-4 || u + v > 1.0001) continue;
      const double yy = T[1] + u * e1y + v * e2y; if (yy < y0 || yy > y0 + baja || yy >= m) continue;
      const double nx = e1y * e2z - e1z * e2y, nz = e1x * e2y - e1y * e2x, L = std::sqrt(nx * nx + d * d + nz * nz); if (std::fabs(d) / L < 0.62) { m = yy; blando_ = false; continue; } m = yy; blando_ = true; }
    if (m > 1e17 || !blando_) return false; y = m; return true; }

  double rayo(const double a[3], const double b[3]) const {
    const double d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}; double mejor = 1.0; ++vuelta_;
    int ix = cx(a[0]), iz = cz(a[2]); const int fx = cx(b[0]), fz = cz(b[2]), sx = d[0] > 0 ? 1 : -1, sz = d[2] > 0 ? 1 : -1;
    auto borde = [&](double o, double dd, int i, double o0) { return std::fabs(dd) < 1e-9 ? 1e18 : ((o0 + (i + (dd > 0 ? 1 : 0)) * kG) - o) / dd; };
    for (int guarda = 0; guarda < 400; ++guarda) {
      for (const int q : celdas_[std::size_t(iz * nx_ + ix)]) { if (marca_[std::size_t(q)] == vuelta_) continue; marca_[std::size_t(q)] = vuelta_; const auto& T = (*tris_)[std::size_t(q)];
        const double e1[3] = {T[3] - T[0], T[4] - T[1], T[5] - T[2]}, e2[3] = {T[6] - T[0], T[7] - T[1], T[8] - T[2]}, p[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
        const double det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2]; if (std::fabs(det) < 1e-9) continue; const double inv = 1.0 / det, r[3] = {a[0] - T[0], a[1] - T[1], a[2] - T[2]}, u = (r[0] * p[0] + r[1] * p[1] + r[2] * p[2]) * inv; if (u < 0 || u > 1) continue;
        const double w[3] = {r[1] * e1[2] - r[2] * e1[1], r[2] * e1[0] - r[0] * e1[2], r[0] * e1[1] - r[1] * e1[0]}, v = (d[0] * w[0] + d[1] * w[1] + d[2] * w[2]) * inv; if (v < 0 || u + v > 1) continue;
        const double t = (e2[0] * w[0] + e2[1] * w[1] + e2[2] * w[2]) * inv; if (t > 1e-4 && t < mejor) mejor = t; }
      if (ix == fx && iz == fz) break;
      const double tx = borde(a[0], d[0], ix, x0_), tz = borde(a[2], d[2], iz, z0_); if (std::min(tx, tz) >= mejor) break;
      if (tx < tz) ix += sx; else iz += sz; if (ix < 0 || iz < 0 || ix >= nx_ || iz >= nz_) break; }
    return mejor; }
  bool ve(double ax, double ay, double az, double bx, double by, double bz) const { const double a[3] = {ax, ay, az}, b[3] = {bx, by, bz}; return rayo(a, b) >= 0.999; }
  bool paso(double ax, double ay, double az, double bx, double by, double bz) const { return ve(ax, ay - 58, az, bx, by - 58, bz) && ve(ax, ay - 120, az, bx, by - 120, bz); }

  int en(double x, double y, double z, int lejos = 4) const {
    const int a = int(std::floor(x / kC)), b = int(std::floor(z / kC)); int m = -1; double md = 1e18;
    for (int r = 0; r <= lejos; ++r) { for (int j = -r; j <= r; ++j) for (int i = -r; i <= r; ++i) { if (std::max(std::abs(i), std::abs(j)) != r) continue; const auto it = casilla_.find(clave(a + i, b + j)); if (it == casilla_.end()) continue;
        for (const int q : it->second) { const auto& N = n[std::size_t(q)]; if (std::fabs(N.y - y) > 90.0) continue; const double d = std::hypot(N.x - x, N.z - z) + std::fabs(N.y - y); if (d < md) { md = d; m = q; } } }
      if (m >= 0) return m; }
    return m; }

  std::vector<float> d; std::vector<int> de;
  void desde(int s, const std::vector<float>& extra, double ahora) {
    d.assign(n.size(), 1e18f); de.assign(n.size(), -1); if (s < 0 || s >= int(n.size())) return;
    using P = std::pair<float, int>; std::priority_queue<P, std::vector<P>, std::greater<P>> q; d[std::size_t(s)] = 0; q.push({0.f, s});
    while (!q.empty()) { const auto [c, i] = q.top(); q.pop(); if (c > d[std::size_t(i)]) continue; const auto& N = n[std::size_t(i)];
      for (int k = 0; k < 8; ++k) { const int j = N.v[k]; if (j < 0) continue; if (k >= 4 && (N.v[k - 4] < 0 || N.v[k == 7 ? 0 : k - 3] < 0)) continue;
        const auto& M = n[std::size_t(j)]; const float cc = c + float(k < 4 ? kC : kC * 1.414) * (M.cerca ? 1.6f : 1.0f) + (M.hasta > ahora ? M.castigo : 0.f) + (extra.empty() ? 0.f : extra[std::size_t(j)]); if (cc < d[std::size_t(j)]) { d[std::size_t(j)] = cc; de[std::size_t(j)] = i; q.push({cc, j}); } } } }
  std::vector<int> camino(int a) const { std::vector<int> v; if (a < 0 || a >= int(de.size()) || d[std::size_t(a)] > 1e17f) return v; for (int i = a; i >= 0 && v.size() < 4000; i = de[std::size_t(i)]) v.push_back(i); std::reverse(v.begin(), v.end()); return v; }

  bool recto(double x, double y, double z, double bx, double bz, bool holgado = true) const {
    const double L = std::hypot(bx - x, bz - z); int act = en(x, y, z, 1); if (act < 0) return false; double yy = n[std::size_t(act)].y; const int k = std::max(1, int(L / (kC * 0.5)));
    for (int i = 1; i <= k; ++i) { const double px = x + (bx - x) * i / k, pz = z + (bz - z) * i / k; const auto it = casilla_.find(clave(int(std::floor(px / kC)), int(std::floor(pz / kC)))); if (it == casilla_.end()) return false; int m = -1; double md = 58.0;
      for (const int q : it->second) if (const double dd = std::fabs(n[std::size_t(q)].y - yy); dd < md) { md = dd; m = q; } if (m < 0 || (holgado && n[std::size_t(m)].cerca && i > 2 && i < k - 1)) return false; yy = n[std::size_t(m)].y; }
    return true; }
  void castiga(double x, double y, double z, float c, double hasta) { for (auto& q : n) if (std::hypot(q.x - x, q.z - z) < 75.0 && std::fabs(q.y - y) < 80.0) { q.castigo = c; q.hasta = hasta; } }

 private:
  static constexpr int kDx[8] = {-1, 0, 1, 0, -1, 1, 1, -1}, kDz[8] = {0, -1, 0, 1, -1, -1, 1, 1};
  static long long clave(int a, int b) { return (static_cast<long long>(a) << 32) ^ static_cast<unsigned>(b); }
  int cx(double x) const { return std::clamp(int(std::floor((x - x0_) / kG)), 0, nx_ - 1); } int cz(double z) const { return std::clamp(int(std::floor((z - z0_) / kG)), 0, nz_ - 1); }
  int pon(double x, double y, double z) {
    auto& c = casilla_[clave(int(std::floor(x / kC)), int(std::floor(z / kC)))]; for (const int q : c) if (std::fabs(n[std::size_t(q)].y - y) < 30.0) return q;
    for (int a = 0; a < 8; ++a) { const double g = a * 0.785398163, r = 42.0; for (const double h : {58.0, 120.0}) if (!ve(x, y - h, z, x + std::sin(g) * r, y - h, z + std::cos(g) * r)) return -1; }
    Nodo N{}; N.x = float(x); N.y = float(y); N.z = float(z); for (int& k : N.v) k = -1; n.push_back(N); en_cola_.resize(n.size(), 0); en_cola_.back() = 0; c.push_back(int(n.size()) - 1); return int(n.size()) - 1; }
  const std::vector<Tri>* tris_ = nullptr; std::vector<std::vector<int>> celdas_; mutable std::vector<std::uint32_t> marca_; mutable std::uint32_t vuelta_ = 0; mutable bool blando_ = false;
  std::unordered_map<long long, std::vector<int>> casilla_; std::vector<std::uint8_t> en_cola_; double x0_ = 0, z0_ = 0; int nx_ = 1, nz_ = 1;
};

#ifdef _WIN32

inline int demoLanza(int copias) {
  copias = std::clamp(copias, 2, 4); char exe[1024]{}; GetModuleFileNameA(nullptr, exe, sizeof exe); const std::string nom = "Local\\SF3Demo" + std::to_string(GetCurrentProcessId());
  const HANDLE map = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(DemoMem), nom.c_str()); auto* m = map ? static_cast<DemoMem*>(MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(DemoMem))) : nullptr; if (!m) return 1;
  for (int k = 0; k < kDemoMax; ++k) m->vivo[k] = 1;
  if (const char* e = std::getenv("SF3O_DEMO_ESCENA")) m->escena = std::clamp(std::atoi(e), 0, int(demoEscenas().size()) - 1);
  const HANDLE job = CreateJobObjectA(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{}; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
  std::vector<HANDLE> hs; std::string base; const int puerto = 28460 + int(GetCurrentProcessId() % 40u) * 6;
  for (int k = 0; k < copias; ++k) {
    SetEnvironmentVariableA("SF3O_DEMO", (std::to_string(k) + "," + std::to_string(copias) + "," + nom).c_str());
    SetEnvironmentVariableA("SF3O_PUERTO", std::to_string(puerto + k).c_str()); SetEnvironmentVariableA("SF3O_SALA", k ? ("127.0.0.1:" + std::to_string(puerto)).c_str() : "crear");
    if (const char* fo = std::getenv("SF3N_SHOTS")) { if (!k) base = fo; const std::string dir = base + "\\jug" + std::to_string(k + 1); CreateDirectoryA(dir.c_str(), nullptr); SetEnvironmentVariableA("SF3N_SHOTS", dir.c_str()); }
    STARTUPINFOA si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{}; std::string cmd = std::string("\"") + exe + "\"";
    if (!CreateProcessA(exe, cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) { m->salir = 1; break; }
    AssignProcessToJobObject(job, pi.hProcess); AllowSetForegroundWindow(ASFW_ANY); ResumeThread(pi.hThread); CloseHandle(pi.hThread); hs.push_back(pi.hProcess);
    for (int q = 0; q < 35 && !m->salir; ++q) Sleep(100);
  }
  if (!hs.empty()) { while (!m->salir && WaitForMultipleObjects(DWORD(hs.size()), hs.data(), FALSE, 300) == WAIT_TIMEOUT) {} m->salir = 1; WaitForMultipleObjects(DWORD(hs.size()), hs.data(), TRUE, 6000); }
  CloseHandle(job); return 0;
}
#endif
