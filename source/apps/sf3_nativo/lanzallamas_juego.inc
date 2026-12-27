  static constexpr std::uint16_t kFuegoTp = 0x00bc, kFuegoCl = 0x7ff0;
  static constexpr double kLanzaBoca[3] = {0, 95, -17};
  std::uint32_t fuego_rng_ = 0x2468ace1u;
  double flameRand() { fuego_rng_ = fuego_rng_ * 1664525u + 1013904223u; return double((fuego_rng_ >> 8) & 0xffff) / 65535.0; }

  std::mutex lanza_mtx_;
  struct LanzaVista { std::array<LanzaFuego::Eslabon, LanzaFuego::kN> esl{}; std::array<LanzaFuego::Fuego, LanzaFuego::kSuelo> suelo{}; bool hay = false, quema = false; std::uint32_t n = 0; double paso = 0; } lanza_v_;
  struct FuegoLuz { double p[3], r; double c[3]; }; std::vector<FuegoLuz> fuego_luz_; std::array<FuegoLuz, 5> lanza_luz_{};
  LanzaSonidos lanza_son_; bool lanza_quema_ = false;
  std::array<double, 3> lanza_boca_{}, lanza_eje_{}; double lanza_boca_t_ = -10;
  std::array<double, 3> gir_boca_{}, gir_eje_{}; double gir_boca_t_ = -10;

 public:
  void lanzaPon(const LanzaFuego& f) {
    { std::lock_guard<std::mutex> g(sfx_mtx_); lanza_son_.carga(pakfs::dataPath("armas") + "/sonidos"); if (f.quema && !lanza_quema_) lanza_son_.enciende(); if (!f.quema && lanza_quema_) lanza_son_.apaga(); lanza_quema_ = f.quema; }
    std::lock_guard<std::mutex> g(lanza_mtx_); auto& v = lanza_v_; v.esl = f.esl; v.suelo = f.suelo; v.quema = f.quema; v.n = f.paso_n; v.hay = f.activo(); v.paso = nowSeconds();
    if (f.quema) { auto& l = lanza_luz_[std::size_t(((f.ind + LanzaFuego::kN - 1) % LanzaFuego::kN) / 16)]; std::uint32_t h = f.paso_n * 2654435761u; fuegoColor(h, l.c); l.r = 256 + double((h >> 7) & 0xffu); } }
  void lanzaFuera() { { std::lock_guard<std::mutex> g(sfx_mtx_); lanza_son_.calla(); lanza_quema_ = false; } std::lock_guard<std::mutex> g(lanza_mtx_); lanza_v_ = LanzaVista{}; }
 private:

  struct FuegoTex { std::uint16_t tp, cl; double u0, v0; };
  void fuegoTira(const ViewSetup& view, const double* A, const double* B, double medio, const FuegoTex& x, double r, double g, double b, double afila = 1.0, bool suSitio = false) {
    double az[3], bz[3]; for (int i = 0; i < 3; ++i) { az[i] = A[i] - view.eye[std::size_t(i)]; bz[i] = B[i] - view.eye[std::size_t(i)]; }
    auto en = [&](const double* d, const auto& e) { return d[0] * e[0] + d[1] * e[1] + d[2] * e[2]; }; const double ad = en(az, view.forward), bd = en(bz, view.forward); if (ad < 24.0 && bd < 24.0) return;
    const double am = std::max(ad, 24.0), bm = std::max(bd, 24.0), px = -(en(bz, view.down) / bm - en(az, view.down) / am) * medio, py = (en(bz, view.right) / bm - en(az, view.right) / am) * medio;
    const double u1 = x.u0 + 31, v1 = x.v0 + 31, z = std::max(20.0, std::min(ad, bd));
    auto mk = [&](const double* P, double pr, double s, double u, double v) { double q[3]; for (std::size_t i = 0; i < 3; ++i) q[i] = P[i] + (view.right[i] * px + view.down[i] * py) * pr * s; return CV{q[0], q[1], q[2], u, v, r, g, b, suSitio ? pr : z}; };
    const CV a = mk(A, am, 1, x.u0, x.v0), c = mk(A, am, -1, u1, x.v0), d = mk(B, bm, afila, x.u0, v1), e = mk(B, bm, -afila, u1, v1);
    emitClippedTriangle({a, c, d}, x.tp, x.cl, true, false, true); emitClippedTriangle({c, e, d}, x.tp, x.cl, true, false, true); }

  struct LlamaPiloto { double punta[3]{}, t = -10; };
  void llamaPiloto(const ViewSetup& view, LlamaPiloto& L, const double* boca0, const double* eje, double tam, const FuegoTex& fuego, const FuegoTex* azul) {
    const double T = fx_clock_, dt = T - L.t, alto = tam * (1.75 + 0.22 * std::sin(T * 23.0) + 0.16 * std::sin(T * 37.0 + 1.3) + 0.1 * std::sin(T * 61.0));

    const double baja = std::clamp(eje[1] * 1.6, 0.0, 1.0), eh = std::max(0.25, std::hypot(eje[0], eje[2])), hx = eje[0] / eh, hz = eje[2] / eh, sale = tam * (0.55 + 0.45 * baja), sube = alto * (0.90 - 0.10 * baja);
    const double pie[3] = {boca0[0] + hx * 5.0 * baja, boca0[1] - 2.0 * baja, boca0[2] + hz * 5.0 * baja}, *boca = pie;
    const double q[3] = {boca[0] + hx * sale + tam * 0.16 * std::sin(T * 13.0), boca[1] + std::min(0.0, eje[1]) * sale - sube, boca[2] + hz * sale + tam * 0.16 * std::sin(T * 11.0 + 2.0)};
    if (dt < 0 || dt > 0.25) for (int i = 0; i < 3; ++i) L.punta[i] = q[i]; else { const double k = 1.0 - std::exp(-dt * 16.0); for (int i = 0; i < 3; ++i) L.punta[i] += (q[i] - L.punta[i]) * k; }
    L.t = T; double d[3], l = 0; for (int i = 0; i < 3; ++i) { d[i] = L.punta[i] - boca[i]; l += d[i] * d[i]; } l = std::sqrt(l); if (l > tam * 2.4) for (int i = 0; i < 3; ++i) { d[i] *= tam * 2.4 / l; L.punta[i] = boca[i] + d[i]; }
    auto pt = [&](double f, double* o) { for (int i = 0; i < 3; ++i) o[i] = boca[i] + d[i] * f; }; double a[3], b[3];
    const bool tira = no_glow_pull_; no_glow_pull_ = true;
    { FuegoTex base = fuego; base.tp = std::uint16_t(base.tp & ~0x60u); pt(-0.04, a); pt(1.0, b); fuegoTira(view, a, b, 0.40, base, 230, 150, 80, 0.22, true); }
    pt(-0.04, a); pt(1.0, b); fuegoTira(view, a, b, 0.40, fuego, 200, 160, 115, 0.22, true);
    pt(-0.02, a); pt(0.62, b); fuegoTira(view, a, b, 0.42, fuego, 220, 200, 160, 0.30, true);
    if (azul) { pt(-0.02, a); pt(0.42, b); fuegoTira(view, a, b, 0.62, *azul, 22, 60, 190, 0.45, true); }
    no_glow_pull_ = tira; }
  LlamaPiloto lanza_piloto_[2];

  void lanzaDibuja(const ViewSetup& view) {
    if (static const bool sin = envC("SF3N_SIN_PILOTO") != nullptr; !sin && nowSeconds() - lanza_boca_t_ < 0.1) {
      const FuegoTex f{kFuegoTp, kFuegoCl, 0, 0}, a{kFuegoTp, kFuegoCl, 32, 32}; llamaPiloto(view, lanza_piloto_[0], lanza_boca_.data(), lanza_eje_.data(), 10.0, f, &a); }
    std::lock_guard<std::mutex> g(lanza_mtx_); const double now = nowSeconds(); const auto& V = lanza_v_; if (!V.hay) return;
    const double k = std::clamp((now - V.paso) / kGirPaso, 0.0, 1.15);
    auto en = [](const LanzaV3& p, const LanzaV3& v, double f, double* o) { o[0] = p[0] + v[0] * f; o[1] = -(p[1] + v[1] * f); o[2] = p[2] + v[2] * f; };
    for (int i = 0; i < LanzaFuego::kN; ++i) { const auto& e = V.esl[std::size_t(i)]; if (!e.vivo) continue; double A[3], B[3], P[3]; en(e.p, e.v, k - 1.0, P); en(e.p, e.v, k - 0.5, B); en(e.p, e.v, k - 2.0, A);
      const auto& n = V.esl[std::size_t((i + 1) % LanzaFuego::kN)];
      if (n.vivo) { double N[3], d[3]; en(n.p, n.v, k - 1.0, N); bool lejos = false; for (int c = 0; c < 3; ++c) { d[c] = N[c] - P[c]; lejos |= std::fabs(d[c]) > 8.0 * std::max(2.0, std::fabs(e.v[std::size_t(c)])); } for (int c = 0; c < 3; ++c) A[c] = P[c] + (lejos ? d[c] / 4.0 : d[c]); }
      else if (V.quema && now - lanza_boca_t_ < 0.1) for (int c = 0; c < 3; ++c) A[c] = lanza_boca_[std::size_t(c)];
      std::uint32_t h = (V.n * 131u + std::uint32_t(i)) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
      const double r = 128 + double(h & 0x7fu), gr = 0x30 + double((h >> 8) & 0xcfu), b = double((h >> 16) & 0xffu);
      fuegoTira(view, A, B, e.ancho ? 0.5 : 0.25, FuegoTex{kFuegoTp, kFuegoCl, (i & 1) ? 32.0 : 0.0, 0.0}, r, gr, b); } }

  static void fuegoColor(std::uint32_t& h, double* c) { double q[3]; for (double& x : q) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; x = double(h & 0xfffu) / 4096.0; } std::sort(q, q + 3); c[0] = 75 + q[2] * 180; c[1] = 75 + q[1] * 160; c[2] = 75 + q[0] * 120; }
  double fuegoSuma(double x, double y, double z, int ch) const { double m = 0, n = 0;
    for (const auto& l : fuego_luz_) { const double d = std::max({std::fabs(x - l.p[0]), std::fabs(y - l.p[1]), std::fabs(z - l.p[2])}); if (d < l.r) { const double x1 = l.c[ch] * std::min(1.0, (l.r - d) / (l.r * 0.35)); if (x1 > m) { n = m; m = x1; } else n = std::max(n, x1); } }
    return 0.8 * m + 0.35 * n; }
  void lanzaLuz() { fuego_luz_.clear(); const double now = nowSeconds(); std::lock_guard<std::mutex> g(lanza_mtx_); const auto& V = lanza_v_; if (!V.hay) return; const double k = std::clamp((now - V.paso) / kGirPaso, 0.0, 1.15);
    std::uint32_t h = (V.n + 1u) * 2246822519u | 1u;
    if (V.quema && now - lanza_boca_t_ < 0.1) { FuegoLuz l{{lanza_boca_[0], lanza_boca_[1], lanza_boca_[2]}, 200, {}}; fuegoColor(h, l.c); fuego_luz_.push_back(l); }
    for (int i = 0; i < LanzaFuego::kN; i += 16) { const auto& e = V.esl[std::size_t(i)]; if (!e.vivo) continue; FuegoLuz l = lanza_luz_[std::size_t(i / 16)]; for (std::size_t c = 0; c < 3; ++c) l.p[c] = (e.p[c] + e.v[c] * (k - 1.0)) * (c == 1 ? -1.0 : 1.0); if (l.r > 0) fuego_luz_.push_back(l); }
    for (const auto& f : V.suelo) if (f.id) { FuegoLuz l{{f.p[0], -f.p[1], f.p[2]}, 100, {}}; fuegoColor(h, l.c); fuego_luz_.push_back(l); } }
