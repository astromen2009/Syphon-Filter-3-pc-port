 public:
  bool demo_on_ = false; int demo_k_ = 0, demo_n_ = 0; DemoMem* demo_m_ = nullptr;
  std::atomic<bool> demo_humano_{false}, demo_tapa_{false};
  std::atomic<std::uint16_t> demo_b_{0}; std::atomic<int> demo_lat_{0x80}, demo_arma_{0};
  double demo_cayo_[3] = {0, 0, 0}; bool demo_cayo_ok_ = false;
  bool demoAuto() const { return demo_on_ && !demo_humano_.load(); }
  bool demoActiva() const { return !demo_on_ || demo_m_->activo == demo_k_; }
  const DemoEscena& demoEsc() const { const auto& v = demoEscenas(); return v[std::size_t(std::clamp(int(demo_m_->escena), 0, int(v.size()) - 1))]; }
  double demoGiro() const { return demo_yaw_; }
  void demoAbre() {
#ifdef _WIN32
    const char* e = envC("SF3O_DEMO"); if (!e) return; char nom[64]{}; if (std::sscanf(e, "%d,%d,%63s", &demo_k_, &demo_n_, nom) != 3) return;
    const HANDLE h = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, nom); demo_m_ = h ? static_cast<DemoMem*>(MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(DemoMem))) : nullptr; if (!demo_m_) return;
    demo_on_ = true; demo_tapa_ = true; demo_rng_ = 0x9e3779b9u * std::uint32_t(demo_k_ + 1) ^ std::uint32_t(GetTickCount());
    movement_free_ = true; movement_modern_ = false; camera_firm_ = true;
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    if (!envC("SF3O_DEMO_VENTANA")) { full_ = true; SDL_SetWindowFullscreen(g_window, SDL_WINDOW_FULLSCREEN_DESKTOP); }
    SDL_SysWMinfo wi; SDL_VERSION(&wi.version); if (SDL_GetWindowWMInfo(g_window, &wi)) demo_m_->hwnd[demo_k_] = reinterpret_cast<long long>(wi.info.win.window);
    if (demo_k_ == int(demo_m_->activo)) demoDelante(demo_k_); else if (HWND a = reinterpret_cast<HWND>(demo_m_->hwnd[demo_m_->activo]); a) SetForegroundWindow(a);
    std::fprintf(log, "demo: copia %d de %d\n", demo_k_ + 1, demo_n_);
#endif
  }
  bool demoSolo() const { return demo_on_ && !demo_humano_.load(); }

  mutable std::vector<std::array<double, 3>> demo_sem_;
  template <class V> std::size_t demoPunto(const V& p) const {
    const std::size_t np = p.size(); demo_sem_.clear(); for (const auto& q : p) demo_sem_.push_back({double(q.p[0]), -double(q.p[1]), double(q.p[2])}); std::fprintf(log, "demo: %zu salidas:", np); for (const auto& q : p) std::fprintf(log, " (%d %d %d)", q.p[0], q.p[1], q.p[2]); std::fprintf(log, "\n"); if (np < 2) return 0; if (lms()) return (std::size_t(demo_k_) + std::size_t(demo_m_->serie) * 3u) % np;
    auto dis = [&](std::size_t a, std::size_t b) { return std::hypot(double(p[a].p[0] - p[b].p[0]), double(p[a].p[2] - p[b].p[2])) + 1.5 * std::fabs(double(p[a].p[1] - p[b].p[1])); };
    std::vector<std::size_t> s{std::size_t(demo_m_->serie) * 5u % np}; const int modo = demoEsc().salida;
    while (int(s.size()) <= demo_k_ && s.size() < np) { std::size_t b = 0; double bm = -1e18; const bool cerca = modo == kDemoJuntos || (modo == kDemoParejas && (s.size() & 1u));
      for (std::size_t i = 0; i < np; ++i) { if (std::find(s.begin(), s.end(), i) != s.end()) continue; double d = 1e18; if (cerca) d = dis(i, modo == kDemoJuntos ? s[0] : s.back()); else for (const auto o : s) d = std::min(d, dis(i, o)); if (cerca) d = -d; if (d > bm) { bm = d; b = i; } }
      s.push_back(b); }
    return s[std::size_t(demo_k_) % s.size()]; }

 private:

  struct DemoRival { double t0 = -1, visto = -1e9, x = 0, y = 0, z = 0, d = 0; bool ve = false; };
  struct DemoPlan { std::vector<int> cam; std::size_t i = 0; int meta = -1; double t = -1e9; };
  DemoNav demo_nav_; double demo_nav_t_ = -1; std::map<std::uint32_t, DemoRival> demo_riv_; DemoPlan demo_plan_;
  double demo_yaw_ = 0, demo_ult_ = 0, demo_px_ = 0, demo_pz_ = 0, demo_pt_ = 0, demo_quieto_ = 0, demo_esq_t_ = 0, demo_esq_a_ = 0;
  std::uint32_t demo_rng_ = 1, demo_tgt_ = 0; int demo_tact_ = 0, demo_lado_ = 1; double demo_tact_t_ = 0, demo_r1_t_ = -1e9, demo_r1_no_ = 0, demo_tiro_ = 0, demo_rafaga_ = 0, demo_pausa_ = 0, demo_cubre_ = 0, demo_busca_ = 0, demo_arma_t_ = 0, demo_fin_apunta_ = 0, demo_ini_apunta_ = 0, demo_err_y_ = 0, demo_err_p_ = 0, demo_otra_apunta_ = 0, demo_gira_ojo_ = 0, demo_ojo_t_ = 0, demo_empuja_ = 0, demo_no_empuja_ = 0, demo_huye_ = 0, demo_vida_ant_ = 0, demo_dano_t_ = -1e9;
  std::uint32_t demo_apunta_id_ = 0; int demo_ini_ = 0, demo_balas_ = 0; double demo_reac_ = 0.3; std::set<int> demo_visitas_; double demo_log_t_ = 0;
  double demoAzar() { demo_rng_ ^= demo_rng_ << 13; demo_rng_ ^= demo_rng_ >> 17; demo_rng_ ^= demo_rng_ << 5; return double(demo_rng_ & 0xffffffu) / 16777216.0; }
  double demoAzar(double a, double b) { return a + (b - a) * demoAzar(); }
  static double demoVuelta(double d) { while (d > 2048) d -= 4096; while (d < -2048) d += 4096; return d; }
  static double demoHacia(double dx, double dz) { return std::atan2(dx, dz) * 4096.0 / 6.283185307179586; }
  void demoOlvida() { demo_plan_ = {}; demo_tgt_ = 0; demo_b_ = 0; demo_lat_ = 0x80; demo_fin_apunta_ = 0; demo_rafaga_ = 0; demo_quieto_ = 0; demo_cubre_ = 0; demo_empuja_ = 0; }

  void demoDelante(int k) {
#ifdef _WIN32
    if (HWND h = reinterpret_cast<HWND>(demo_m_->hwnd[k]); h) { AllowSetForegroundWindow(ASFW_ANY); SetWindowPos(h, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_ASYNCWINDOWPOS); SetForegroundWindow(h); }
#endif
  }
  void demoCamara(int d) { int k = demo_k_; for (int i = 0; i < demo_n_; ++i) { k = (k + d + demo_n_) % demo_n_; if (k != demo_k_ && demo_m_->vivo[k] && demo_m_->hwnd[k]) break; } if (k != demo_k_ && demo_m_->hwnd[k]) demoVer(k); }
  void demoVer(int k) { if (k == demo_k_ || k < 0 || k >= demo_n_ || !demo_m_->hwnd[k]) return; if (demo_humano_.exchange(false)) demoOlvida(); demo_m_->activo = k; demoDelante(k); std::fprintf(log, "demo: se ve al jugador %d\n", k + 1); }
  void demoUsuario(double now) {
    static std::uint32_t antes = ~0u; static double activa = -1; if (demo_m_->salir) { quit = true; return; }
    if (!demoActiva() || !(SDL_GetWindowFlags(g_window) & SDL_WINDOW_INPUT_FOCUS)) { antes = ~0u; activa = now; if (demo_humano_.load() && !demoActiva()) { demo_humano_ = false; demoOlvida(); }
      if (demoActiva()) { static double t = 0; if (now - t > 1.0 && now < demo_abierta_ + 25.0) { t = now; demoDelante(demo_k_); } } return; }
    if (demo_abierta_ < 0) demo_abierta_ = now;
    const Uint8* k = SDL_GetKeyboardState(nullptr); std::uint32_t b = 0; const std::uint16_t j = rawButtonsReal(); SDL_GameController* p = p1Pad();
    auto bot = [&](SDL_GameControllerButton q) { return p && SDL_GameControllerGetButton(p, q); };
    if (j & 0x0400u) b |= 1; if (j & 0x0800u) b |= 2; if (k[SDL_SCANCODE_C] || bot(SDL_CONTROLLER_BUTTON_RIGHTSTICK)) b |= 4; for (int i = 0; i < 4; ++i) if (k[SDL_SCANCODE_1 + i]) b |= 8u << i;
    if (k[SDL_SCANCODE_N] || bot(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) b |= 128; if (k[SDL_SCANCODE_B] || bot(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) b |= 256; if (k[SDL_SCANCODE_M] || bot(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) b |= 512; if (k[SDL_SCANCODE_ESCAPE]) b |= 1024;
    if (static const char* tc = envC("SF3O_DEMO_TECLAS"); tc && mj_reloj_t0_.load() > 0) {
      const double tp = now - mj_reloj_t0_.load(); for (const char* c = tc; c && *c; c = std::strchr(c, ',') ? std::strchr(c, ',') + 1 : nullptr) { double s = 0; unsigned q = 0; if (std::sscanf(c, "%lf:%u", &s, &q) == 2 && tp >= s && tp < s + 0.2) b |= q; } }
    const std::uint32_t n = b & ~antes; antes = b; if (now - activa < 0.15) return;
    if (n & 1024) { demo_m_->salir = 1; return; }
    if (n & 4) { const bool h = !demo_humano_.load(); if (!h || demoJugando()) { demoOlvida(); demo_humano_ = h; std::fprintf(log, "demo: %s\n", h ? "a mano" : "vuelve a ir solo"); } return; }
    for (int i = 0; i < 4; ++i) if (n & (8u << i)) { demoVer(i); return; }
    if (demo_humano_.load()) return;
    if (n & 1) demoCamara(-1); else if (n & 2) demoCamara(1);
    if (n & 128) demo_m_->pide = 1; else if (n & 256) demo_m_->pide = 2; else if (n & 512) demo_m_->pide = 3; }
  double demo_abierta_ = -1;
  bool demoJugando() const { return on_mj_.load() && mj_reloj_t0_.load() > 0 && fin_t0_.load() <= 0 && on_cover_.load() == 0; }

  int demo_puesta_ = -1, demo_paso_ = 1; double demo_puesta_t_ = 0, demo_sala_t_ = 0; bool demo_hubo_ = false;
  void demoCampo(double now) {
    if (!demo_on_) return; auto& N = online::net(); demo_tapa_ = mj_reloj_t0_.load() <= 0; demoUsuario(now);
    demo_m_->vivo[demo_k_] = yoEliminado() ? 0 : 1;
    if (!demoJugando() && demo_humano_.load() && mj_reloj_t0_.load() <= 0) { demo_humano_ = false; demoOlvida(); }
    const bool partida = mj_reloj_t0_.load() > 0; if (partida) { demo_hubo_ = true; demo_sala_t_ = 0; }
    static const int total = int(demoEscenas().size());
    if (static const char* tc = envC("SF3O_DEMO_PIDE"); tc && demo_k_ == 0) {
      static int hechas = 0, serie = -1; static std::vector<double> v = [] { std::vector<double> q; for (const char* c = envC("SF3O_DEMO_PIDE"); c && *c; c = std::strchr(c, ',') ? std::strchr(c, ',') + 1 : nullptr) q.push_back(std::atof(c)); return q; }();
      if (demo_carga_t_ > 0 && serie != int(demo_m_->serie) && hechas < int(v.size()) && (v[std::size_t(hechas)] < 0 ? partida : now - demo_carga_t_ > v[std::size_t(hechas)])) { serie = demo_m_->serie; ++hechas; demo_m_->pide = 1; } }

    if (demo_k_ == 0 && (partida || N.state().start != 0)) if (const long p = InterlockedExchange(&demo_m_->pide, 0); p) {
      demo_hubo_ = true;
      demo_paso_ = p == 1 ? 1 : p == 2 ? total - 1 : 0; std::fprintf(log, "demo: se pide otro escenario (%ld)\n", p); mj_reloj_t0_ = 0; fin_t0_ = 0; on_ready_ = false; N.hostFin(); onlinePushMine(); on_salir_req_ = true; return; }
    if (demo_k_ == 0 && demo_puesta_ >= 0 && !partida && N.inRoom() && N.state().start == 0) if (const long p = InterlockedExchange(&demo_m_->pide, 0); p) {
      const int q = p == 1 ? 1 : p == 2 ? total - 1 : 0; if (demo_hubo_) demo_paso_ = q; else demo_m_->escena = (demo_m_->escena + q) % total; }
    if (partida || !N.inRoom() || on_start_req_.load() || on_cover_.load() || N.state().start != 0 || on_salir_req_.load()) return;
    if (demo_k_ == 0 && demo_hubo_) { demo_hubo_ = false; demo_m_->escena = (demo_m_->escena + demo_paso_) % total; demo_paso_ = 1; }
    if (demo_puesta_ != int(demo_m_->escena) || (demo_hubo_ && demo_k_)) { demo_puesta_ = int(demo_m_->escena); demo_hubo_ = false; demo_puesta_t_ = now; demoPone(); }
    if (now - demo_puesta_t_ > 0.8) on_ready_ = true;
    if (demo_k_ != 0) return;
    if (N.state().n >= demo_n_ && title_top_.load() && onlineAllReady() && now - demo_puesta_t_ > 2.5) { if (demo_sala_t_ == 0) demo_sala_t_ = now; } else demo_sala_t_ = 0;
    if (demo_sala_t_ > 0 && now - demo_sala_t_ > 1.0) { demo_sala_t_ = 0; demo_m_->serie = demo_m_->serie + 1; demo_puesta_t_ = now + 5.0; N.hostStart(); on_start_seen_ = N.state().start; std::fprintf(log, "demo: ESCENARIO %d de %d: %s\n", demo_puesta_ + 1, total, demoEsc().nombre); onlineStartNow(N.name()); demo_carga_t_ = now; } }
  double demo_carga_t_ = 0;
  void demoPone() {
    const auto& E = demoEsc(); const std::string pj = E.j[demo_k_ % 4].pj; int c = -1; for (std::size_t i = 0; i < on_chars_.size(); ++i) if (on_chars_[i] == pj) c = int(i); if (c < 0) for (std::size_t i = 0; i < on_chars_.size(); ++i) if (on_chars_[i].rfind(pj.substr(0, 4), 0) == 0) { c = int(i); break; } if (c >= 0) on_char_ = c;
    static const char* const nombres[8] = {"Pollo", "Leon", "GaBe", "Lili", "José", "Layun", "Ruso", "Chayanne"}; online::net().setName(nombres[(demo_k_ + int(demo_m_->escena) / 3 * 3) % 8]);
    on_ready_ = false; if (demo_k_) return;
    if (E.modo == 2) { lmsPon(true); on_arena_ = E.arena; } else { lmsPon(false, E.modo); on_arena_ = E.arena; on_vidas_ = E.vidas; on_kills_ = E.puntos; on_blindaje_ = 50; on_respawn_ = 0; on_municion_ = false; on_head_ = true; on_barra_ = true; on_health_ = 100; on_especiales_ = 0;
      std::uint64_t m = 0; std::string s = E.armas; for (std::size_t p = 0; p <= s.size();) { auto q = s.find(',', p); if (q == std::string::npos) q = s.size(); m |= salaTims({s.substr(p, q - p).c_str()}); p = q + 1; } on_armas_ = m; }
    on_tiempo_ = 0; on_nombres_ = 1; onlinePushMine(); }

  struct DemoYo { double x = 0, y = 0, z = 0, mira = 0, cabeceo = 0; int vida = 0, arma = 0, carg = 0, res = 0; };
  int demoBalas(int id, bool todas = true) const { const std::uint32_t v = ramWord(0x8012d7e0u + 4u * std::uint32_t(id)); return int(std::int16_t(v >> 16)) + (todas ? int(std::int16_t(v & 0xffffu)) : 0); }
  static double demoAlcance(int a) { return a == 16 || a == 37 || a == 17 ? 480 : a == 20 || a == 21 || a == 22 || a == 35 ? 2200 : a == 8 || a == 9 || a == 11 ? 1200 : a == 31 || a == 24 || a == 18 ? 1000 : 800; }
  static bool demoAuto(int a) { return a == 5 || a == 6 || a == 7 || a == 8 || a == 9 || a == 10 || a == 11 || a == 13 || a == 14; }
  static bool demoMira(int a) { return a == 20 || a == 21 || a == 22 || a == 35; }

  void demoVe(DemoYo& Y, const std::string& mis, double now) {
    auto& N = online::net(); std::set<std::uint32_t> hay; const double cam = cam_free_yaw_;
    for (const auto& [id, r] : N.remotes()) { if (id == kGirId || !r.h.nparts || !(r.h.present & 1u) || r.parts.size() < 12 || now - r.when > 1.5 || std::strncmp(r.h.mission, mis.c_str(), sizeof r.h.mission) != 0 || mjEliminado(id) || mjMuerto(N, id, r, now)) continue;
      auto& e = demo_riv_[id]; hay.insert(id); const double x = r.parts[9], z = r.parts[11]; double s = r.parts[10] + 95.0; if (double q; demo_nav_.suelo(x, r.parts[10] - 10.0, z, 260.0, q)) s = q;
      e.d = std::hypot(x - Y.x, z - Y.z); const bool delante = std::fabs(demoVuelta(demoHacia(x - Y.x, z - Y.z) - cam)) < 700.0 || e.d < 380.0 || (id == online_last_shooter_ && now - online_last_hit_ < 1.5) || (e.d < 2200.0 && r.armaShots && now - demo_oye_[id].second < 1.0);
      if (demo_oye_[id].first != r.armaShots) demo_oye_[id] = {r.armaShots, now};
      e.ve = e.d < 5000.0 && (delante || e.t0 >= 0) && demo_nav_.ve(Y.x, Y.y - 135.0, Y.z, x, s - 120.0, z);
      if (e.ve) { if (e.t0 < 0) e.t0 = now; e.visto = now; e.x = x; e.y = s; e.z = z; } else if (now - e.visto > 0.5) e.t0 = -1; }
    std::erase_if(demo_riv_, [&](const auto& q) { return !hay.count(q.first); }); }
  std::map<std::uint32_t, std::pair<int, double>> demo_oye_;

  template <class F> bool demoElige(const DemoYo& Y, int s, const std::vector<float>& extra, double now, int cuantos, F puntos) {
    demo_nav_.desde(s, extra, now); int m = -1; double mp = -1e18; const int nn = int(demo_nav_.n.size());
    for (int k = 0; k < cuantos; ++k) { const int i = std::min(nn - 1, int(demoAzar() * nn)); const auto& q = demo_nav_.n[std::size_t(i)]; if (demo_nav_.d[std::size_t(i)] > 1e8f || q.cerca) continue; const double p = puntos(i, q, double(demo_nav_.d[std::size_t(i)])); if (p > mp) { mp = p; m = i; } }
    if (m < 0) return false; demo_plan_.cam = demo_nav_.camino(m); demo_plan_.i = 0; demo_plan_.meta = m; demo_plan_.t = now; (void)Y; return demo_plan_.cam.size() > 1; }
  bool demoVa(const DemoYo& Y, int s, int meta, const std::vector<float>& extra, double now) { demo_nav_.desde(s, extra, now); demo_plan_.cam = demo_nav_.camino(meta); demo_plan_.i = 0; demo_plan_.meta = meta; demo_plan_.t = now; (void)Y; return demo_plan_.cam.size() > 1; }
  bool demoLlego(const DemoYo& Y) const { if (demo_plan_.cam.empty()) return true; const auto& q = demo_nav_.n[std::size_t(demo_plan_.cam.back())]; return std::hypot(q.x - Y.x, q.z - Y.z) < 90.0; }

  bool demoAnda(const DemoYo& Y, double now, std::uint16_t& b) {
    auto& P = demo_plan_; if (P.cam.size() < 2 || demoLlego(Y)) return false; double md = 1e18; std::size_t m = P.i;
    for (std::size_t i = P.i; i < std::min(P.cam.size(), P.i + 12); ++i) { const auto& q = demo_nav_.n[std::size_t(P.cam[i])]; const double d = std::hypot(q.x - Y.x, q.z - Y.z) + std::fabs(q.y - Y.y); if (d < md) { md = d; m = i; } }
    P.i = m; if (md > 260.0) { P.cam.clear(); return false; }
    std::size_t o = std::min(P.cam.size() - 1, m + 1); for (std::size_t i = std::min(P.cam.size() - 1, m + 12); i > o; --i) { const auto& q = demo_nav_.n[std::size_t(P.cam[i])]; if (demo_nav_.recto(Y.x, Y.y, Y.z, q.x, q.z)) { o = i; break; } }
    const auto& q = demo_nav_.n[std::size_t(P.cam[o])]; demo_yaw_ = demoHacia(q.x - Y.x, q.z - Y.z); b |= 0x0010u;
    if (now < demo_esq_t_) demo_yaw_ += demo_esq_a_;
    return true; }
  void demoAtasco(const DemoYo& Y, bool anda, double now) {
    if (now - demo_pt_ < 0.4) return; const double v = std::hypot(Y.x - demo_px_, Y.z - demo_pz_); const bool q = anda && v < 14.0 && now - demo_pt_ < 1.0; demo_px_ = Y.x; demo_pz_ = Y.z; demo_pt_ = now; if (!q) { demo_quieto_ = 0; return; }
    if (++demo_quieto_ >= 2) { const double a = demo_yaw_ * 6.283185307179586 / 4096.0; demo_nav_.castiga(Y.x + 70 * std::sin(a), Y.y, Y.z + 70 * std::cos(a), 900.f, now + 25.0); demo_esq_t_ = now + 0.5; demo_esq_a_ = demoAzar() < 0.5 ? -900 : 900; demo_plan_.t = -1e9; if (demo_quieto_ >= 6) { demo_plan_.cam.clear(); demo_quieto_ = 0; }
      if (static int nl = 0; nl++ < 60) std::fprintf(log, "demo: atascado en %.0f %.0f %.0f rumbo %.0f\n", Y.x, Y.y, Y.z, demo_yaw_); } }
  void demoOjos(double hacia, double campos, double fuerza = 1.0) {
    const double d = demoVuelta(hacia - cam_free_yaw_); static double v = 0; const double q = std::fabs(d) < 60.0 ? 0.0 : std::clamp(d * 0.055 * fuerza, -58.0 * fuerza, 58.0 * fuerza); v += (q - v) * (1.0 - std::pow(0.80, campos)); cam_stick_ = cam_stick_.load() + v * campos; }

  bool demoApunta(const DemoYo& Y, double x, double y, double z, double campos, double fino) {
    const double oy = shot_o_[1], dx = x - shot_o_[0], dz = z - shot_o_[2], h = std::hypot(dx, dz); if (h < 1.0) return false;
    if (demoAzar() < 0.05 * campos) { demo_err_y_ = demoAzar(-1, 1) * 11.0 * fino; demo_err_p_ = demoAzar(-1, 1) * 8.0 * fino; }
    const double ey = demoVuelta(demoHacia(dx, dz) - Y.mira) + demo_err_y_, ep = demoHacia(y - oy, h) - Y.cabeceo + demo_err_p_, g = 1.0 - std::pow(0.86, campos);
    { std::lock_guard lk(look_mtx_); yaw_accum_ += std::clamp(ey * g, -70.0 * campos, 70.0 * campos); pitch_accum_ += std::clamp(ep * g, -45.0 * campos, 45.0 * campos); }
    return std::fabs(ey) < 14.0 * std::max(1.0, 700.0 / h) && std::fabs(ep) < 14.0 * std::max(1.0, 700.0 / h); }
  bool demoDispara(int a, double now, std::uint16_t& b, bool ya) {
    if (now < demo_rafaga_) { b |= 0x8000u; return true; } if (!ya || now < demo_pausa_) return false;
    if (demoAuto(a)) { demo_rafaga_ = now + demoAzar(0.25, 0.8); demo_pausa_ = demo_rafaga_ + demoAzar(0.18, 0.5); } else { demo_rafaga_ = now + 0.12; demo_pausa_ = now + (a == 16 || a == 37 ? demoAzar(0.75, 1.1) : demoMira(a) ? demoAzar(1.0, 1.6) : a == 31 || a == 32 || a == 24 ? 2.2 : demoAzar(0.28, 0.5)); }
    b |= 0x8000u; return true; }

  bool demoFija(std::uint32_t id, double now, std::uint16_t& b) {
    if (demo_r1_t_ > 0 && !rep_lock_ok_.load() && now - demo_r1_t_ > 0.1) { demo_r1_no_ = now + 0.4; demo_r1_t_ = -1e9; return false; }
    if (now < demo_r1_no_ || (demo_r1_t_ < 0 && !rep_lock_ok_.load())) return false; b |= 0x0800u; if (demo_r1_t_ < 0) demo_r1_t_ = now; if (mj_lock_cur_ == id && rep_lock_ok_.load()) return now - demo_r1_t_ > demo_reac_ * 0.6;
    if (now - demo_r1_t_ > 0.35) { demo_r1_no_ = now + 0.12; demo_r1_t_ = -1e9; b &= std::uint16_t(~0x0800u); } return false; }

  void demoPiensa(const std::string& mis, double now) {
    if (!demo_on_ || !demoAuto()) return; const std::uint32_t per = ramWord(0x8012d79cu), st = per >> 24 == 0x80u ? ramWord(per + 0x18u) : 0u, pl = ramWord(0x8012d890u); DemoYo Y; Y.vida = st >> 24 == 0x80u ? int(std::int16_t(ramWord(st + 8u) & 0xffffu)) : 0;
    const bool vivo = now - shot_o_t_ < 1.0 && Y.vida > 0 && pl >> 24 == 0x80u && !yoEliminado() && (online::net().estado_bits_ & 0x80000000u) == 0;
    if (!demoJugando() || !vivo || !mission_) { demoOlvida(); demo_riv_.clear(); demo_ult_ = now; if (!demoJugando()) demo_ini_ = 0; demo_vida_ant_ = 0; return; }
    const double campos = std::clamp((now - demo_ult_) * 50.0, 0.0, 6.0); if (campos < 0.9) return; demo_ult_ = now;
    if (demo_nav_t_ != mj_reloj_t0_.load()) { demo_nav_t_ = mj_reloj_t0_.load(); los_emu_.hecho = false; los_emu_.build(mission_.get()); { auto se = demo_sem_; se.push_back({shot_o_[0], shot_o_[1] + 40.0, shot_o_[2]}); demo_nav_.haz(los_emu_.tris, se); } int ce = 0; for (const auto& q : demo_nav_.n) ce += q.cerca; demo_nav_.desde(demo_nav_.en(shot_o_[0], shot_o_[1] + 95.0, shot_o_[2], 5), {}, now); int al = 0; for (const float q : demo_nav_.d) al += q < 1e17f; std::fprintf(log, "demo: mapa de %zu triangulos: %zu nodos (%d junto a paredes), llego a %d; cai antes en %.0f %.0f %.0f\n", los_emu_.tris.size(), demo_nav_.n.size(), ce, al, demo_cayo_[0], demo_cayo_[1], demo_cayo_[2]); demoOlvida(); demo_riv_.clear(); demo_yaw_ = cam_free_yaw_; }
    if (!demo_nav_.hecho()) { demo_b_ = 0; return; }
    Y.x = shot_o_[0]; Y.z = shot_o_[2]; if (!demo_nav_.suelo(Y.x, shot_o_[1] - 5.0, Y.z, 400.0, Y.y)) Y.y = shot_o_[1] + 95.0; Y.mira = pending_.aim_yaw; Y.cabeceo = pending_.aim_pitch; Y.arma = ram_.size() > 0x12d880 ? std::to_integer<int>(ram_[0x12d880]) & 63 : 0; Y.carg = demoBalas(Y.arma, false); Y.res = demoBalas(Y.arma) - Y.carg;
    if (Y.vida < demo_vida_ant_) demo_dano_t_ = now; demo_vida_ant_ = Y.vida;
    const int estilo = demoEsc().j[demo_k_ % 4].estilo; demo_reac_ = estilo == kDemoAgresivo ? 0.22 : estilo == kDemoPaciente ? 0.42 : 0.32;
    if (demo_ini_ == 0) { demo_ini_ = 1; demo_arma_t_ = now + 0.4 + demoAzar(); if (const int q = demoEsc().j[demo_k_ % 4].arma; q && q != Y.arma && !lms()) demo_arma_ = q; }
    demo_cayo_[0] = shot_o_[0]; demo_cayo_[1] = -shot_o_[1]; demo_cayo_[2] = shot_o_[2]; demo_cayo_ok_ = true;
    demoVe(Y, mis, now); std::uint16_t b = 0; int lat = 0x80; bool r1 = false; int s = demo_nav_.en(Y.x, Y.y, Y.z, 5);
    if (s < 0) { demo_yaw_ += 40; b = 0x0010u; if (now - demo_log_t_ > 2.0) { demo_log_t_ = now; std::fprintf(log, "demo: fuera del mapa en %.0f %.0f %.0f\n", Y.x, Y.y, Y.z); } if (now - demo_nav_t_ > 2.0 && now - demo_pt_ > 3.0) demo_nav_t_ = -1; demoAtasco(Y, true, now); demo_b_ = b; return; }
    if (lms()) demoLms(Y, s, estilo, campos, now, b, r1); else demoTodos(Y, s, estilo, campos, now, b, lat, r1);
    if (!r1) demo_r1_t_ = -1e9;
    demoAtasco(Y, (b & 0x0010u) && !(b & 0x0c00u), now); demo_b_ = b; demo_lat_ = lat;
    if (static const bool d = envC("SF3O_DEMO_DIAG") != nullptr; d && now - demo_log_t_ > 1.0) { demo_log_t_ = now; std::fprintf(log, "demo: yo %.0f %.0f %.0f vida %d arma %d (%d/%d) botones %04x camino %zu/%zu rival %08x fijado %08x mira %.0f cabeceo %.0f camara %.0f rumbo %.0f\n", Y.x, Y.y, Y.z, Y.vida, Y.arma, Y.carg, Y.res, b, demo_plan_.i, demo_plan_.cam.size(), demo_tgt_, mj_lock_cur_, Y.mira, Y.cabeceo, cam_free_yaw_, demo_yaw_); } }

  void demoTodos(const DemoYo& Y, int s, int estilo, double campos, double now, std::uint16_t& b, int& lat, bool& r1) {
    static const std::vector<float> nada; const DemoRival* T = nullptr; std::uint32_t id = 0; double mp = 1e18;
    for (const auto& [i, e] : demo_riv_) if (e.ve && now - e.t0 > demo_reac_) { const double p = e.d - (i == demo_tgt_ ? 350.0 : 0.0) - (i == online_last_shooter_ && now - online_last_hit_ < 2.0 ? 500.0 : 0.0); if (p < mp) { mp = p; T = &e; id = i; } }
    demo_tgt_ = id; const double alc = demoAlcance(Y.arma);

    if (now > demo_arma_t_) { const bool seco = Y.arma == 30 || (Y.carg <= 0 && Y.res <= 0); demo_arma_t_ = now + (seco ? 0.8 : demoAzar(6.0, 13.0));
      if (seco || (demoAzar() < 0.45 && !demoMira(demoEsc().j[demo_k_ % 4].arma))) { std::uint64_t ids, g, es; armasJuego(ids, g, es); std::vector<int> v; const double d = T ? T->d : 900.0; for (int i = 1; i < 40; ++i) if ((ids >> i & 1ull) && i != 30 && i != Y.arma && demoBalas(i) > 0 && !(i == 31 && d < 450.0) && !((i == 16 || i == 37) && d > 900.0)) v.push_back(i); if (!v.empty()) demo_arma_ = v[std::size_t(demoAzar() * double(v.size())) % v.size()]; else if (seco && Y.arma != 30) demo_arma_ = 30; } }

    if (T && Y.vida < 60 && now - demo_dano_t_ < 1.0 && demo_cubre_ <= 0 && demoAzar() < 0.10 * campos) { const DemoRival E = *T; if (demoElige(Y, s, nada, now, 90, [&](int, const DemoNav::Nodo& q, double c) { const double d = std::hypot(q.x - Y.x, q.z - Y.z); if (d > 1500.0) return -1e9; return (demo_nav_.ve(E.x, E.y - 130.0, E.z, q.x, q.y - 100.0, q.z) ? -2000.0 : 0.0) - c; })) demo_cubre_ = now + demoAzar(2.5, 4.5); }
    if (demo_cubre_ > 0) { if (now > demo_cubre_) demo_cubre_ = 0; else { const bool va = demoAnda(Y, now, b); demoOjos(va ? demo_yaw_ : T ? demoHacia(T->x - Y.x, T->z - Y.z) : demo_yaw_ + 2048, campos); if (va || !T) return; demo_cubre_ = 0; } }
    if (T) {
      const DemoRival E = *T; const double hacia = demoHacia(E.x - Y.x, E.z - Y.z), ojo = demoVuelta(hacia - cam_free_yaw_);

      if (now < demo_fin_apunta_ && demo_apunta_id_ == id && E.d > 260.0) { b |= 0x0400u; const auto it = online::net().remotes().find(id); double cx = E.x, cy = E.y - 165.0, cz = E.z; if (it != online::net().remotes().end()) { const auto& r = it->second; float hy = 1e30f; std::size_t k = 0; for (std::size_t q = 0; q < r.h.nparts; ++q) if ((r.h.present & (1u << q)) && r.parts[q * 12 + 10] < hy) { hy = r.parts[q * 12 + 10]; k = q; } cx = r.parts[k * 12 + 9]; cy = r.parts[k * 12 + 10] + (estilo == kDemoPaciente ? 2.0 : 26.0); cz = r.parts[k * 12 + 11]; }
        const bool enc = demoApunta(Y, cx, cy, cz, campos, estilo == kDemoPaciente ? 1.0 : 1.7); demoDispara(Y.arma, now, b, enc && now - demo_ini_apunta_ > 0.55); return; }
      if (now > demo_otra_apunta_ && (demoMira(Y.arma) || E.d > 1000.0) && E.d > 420.0 && Y.arma != 31) { demoOjos(hacia, campos, 1.6); if (std::fabs(ojo) < 260.0) { demo_otra_apunta_ = now + (demoMira(Y.arma) ? demoAzar(1.2, 2.6) : demoAzar(5.0, 10.0)); if (demoMira(Y.arma) || demoAzar() < 0.5) { demo_fin_apunta_ = now + demoAzar(2.0, 3.8); demo_otra_apunta_ += 3.0; demo_ini_apunta_ = now; demo_apunta_id_ = id; } } }

      r1 = true; const bool fijado = demoFija(id, now, b); const int pre = now - mj_prec_t_.load() < 0.5 ? mj_prec_.load() : 0;
      const bool fijo = fijado && (Y.arma == 30 || Y.arma == 31 || pre >= (estilo == kDemoAgresivo ? 35 : estilo == kDemoPaciente ? 75 : 55) || now - demo_r1_t_ > 2.6); if (Y.arma == 30 ? E.d < 170.0 : Y.arma == 31 ? E.d > 380.0 : true) demoDispara(Y.arma, now, b, fijo);
      if (now > demo_tact_t_) { const double q = demoAzar(); demo_lado_ = demoAzar() < 0.5 ? -1 : 1; demo_tact_ = Y.arma == 30 || E.d > alc * 1.25 ? (q < 0.75 ? 1 : 2) : E.d < alc * 0.45 && Y.arma != 16 && Y.arma != 37 ? (q < 0.6 ? 3 : 2) : q < 0.62 ? 2 : q < 0.82 ? 1 : 0; demo_tact_t_ = now + (demo_tact_ == 0 ? demoAzar(0.4, 0.9) : demoAzar(0.6, 1.7)); }
      auto libre = [&](double g, double l) { const double a = (hacia + g) * 6.283185307179586 / 4096.0; return demo_nav_.recto(Y.x, Y.y, Y.z, Y.x + l * std::sin(a), Y.z + l * std::cos(a), false); };
      if (demo_tact_ == 1 && libre(0, 170)) b |= 0x0010u; else if (demo_tact_ == 3 && libre(2048, 170)) b |= 0x0040u;
      if (demo_tact_ == 2 || demo_tact_ == 1) { if (!libre(demo_lado_ > 0 ? 1024 : -1024, 150)) demo_lado_ = -demo_lado_; if (libre(demo_lado_ > 0 ? 1024 : -1024, 150) && (demo_tact_ == 2 || demo_lado_ > 0)) lat = demo_lado_ > 0 ? 0xff : 0x00; }
      demo_plan_.t = -1e9; return; }

    if (now - demo_plan_.t > 6.0 || demo_plan_.cam.empty() || demoLlego(Y)) {
      const DemoRival* R = nullptr; double rm = 1e18; for (const auto& [i, e] : demo_riv_) { const double p = (now - e.visto < 7.0 ? 0.0 : 3000.0) + e.d; if (p < rm) { rm = p; R = &e; } } double rx = Y.x, rz = Y.z; bool hay = false;
      if (R && now - R->visto < 7.0) { rx = R->x; rz = R->z; hay = true; } else for (const auto& [i, r] : online::net().remotes()) if (demo_riv_.count(i) && r.parts.size() >= 12 && (!hay || demoAzar() < 0.4)) { rx = r.parts[9]; rz = r.parts[11]; hay = true; }
      demoElige(Y, s, nada, now, 60, [&](int, const DemoNav::Nodo& q, double c) { const double d = hay ? std::hypot(q.x - rx, q.z - rz) : 0.0; return -d * 1.2 - std::fabs(d - 250.0) * 0.2 - c * 0.35 - (c < 250.0 ? 1500.0 : 0.0) + demoAzar() * 350.0; }); }
    const bool va = demoAnda(Y, now, b); if (now > demo_ojo_t_) { demo_ojo_t_ = now + demoAzar(1.2, 3.0); demo_gira_ojo_ = demoAzar() < 0.3 ? demoAzar(-420, 420) : 0; } if (va) demoOjos(demo_yaw_ + demo_gira_ojo_, campos); else demo_plan_.t = -1e9; }

  void demoLms(const DemoYo& Y, int s, int estilo, double campos, double now, std::uint16_t& b, bool& r1) {
    const GirEstado& G = gir_e_; const bool hay = girPuesto(); const double gx = hay ? G.x : kGirCentro[0], gz = hay ? G.z : kGirCentro[1], gy = hay ? G.y : Y.y, dg = std::hypot(gx - Y.x, gz - Y.z), giro = double(G.arma) * 4096.0 / 6.283185307179586;
    const bool leVeo = hay && demo_nav_.ve(Y.x, Y.y - 130.0, Y.z, gx, gy - 130.0, gz); const double aMi = std::fabs(demoVuelta(demoHacia(Y.x - gx, Y.z - gz) - giro)); const bool meApunta = leVeo && aMi < 420.0 && dg < 1500.0;

    static std::vector<float> ex; ex.assign(demo_nav_.n.size(), 0.f); double peligroAqui = 0;
    for (std::size_t i = 0; i < ex.size(); ++i) { const auto& q = demo_nav_.n[i]; float c = 0; for (const auto& f : G.fuegos) if (f.fuerza > 60) { const double d = std::hypot(f.x - q.x, f.z - q.z); if (d < 115.0) c += 2500.f; else if (d < 190.0) c += 150.f; }
      for (const auto& f : G.chorro) if (const double d = std::hypot(f.x - q.x, f.z - q.z); d < 170.0) c += 1500.f; const double r = std::hypot(q.x - kGirCentro[0], q.z - kGirCentro[1]); if (G.zona && r > G.zona - 60.0) c += 3000.f;
      if (hay) { const double d = std::hypot(q.x - gx, q.z - gz); if (d < 420.0) c += 500.f; if (d < 1100.0 && std::fabs(demoVuelta(demoHacia(q.x - gx, q.z - gz) - giro)) < (G.modo == GirEstado::kQuema ? 300.0 : 380.0)) c += G.modo == GirEstado::kQuema && d < 900.0 ? 420.f : 60.f; } ex[i] = c; }
    peligroAqui = ex[std::size_t(s)];
    const bool apurado = peligroAqui > 100.0 || (meApunta && dg < 1000.0);

    std::uint32_t vic = 0; const DemoRival* V = nullptr; if (!apurado && now > demo_no_empuja_ && Y.arma == 36) for (const auto& [i, e] : demo_riv_) if (e.ve && e.d < 900.0 && now - e.t0 > demo_reac_) { double f = 1e9; for (const auto& q : G.fuegos) f = std::min(f, std::hypot(q.x - e.x, q.z - e.z)); if (hay) f = std::min(f, std::hypot(gx - e.x, gz - e.z) * 0.6); if (f < (estilo == kDemoTraidor ? 1200.0 : 330.0)) { vic = i; V = &e; } }

    const int gas = demoBalas(32, false); if (gas > 0 && Y.arma != 32 && !apurado && now > demo_arma_t_) for (const auto& [i, e] : demo_riv_) if (e.ve && e.d > 380.0 && e.d < 900.0) { demo_arma_ = 32; demo_arma_t_ = now + 5.0; break; }
    if (Y.arma == 32 && !apurado) for (const auto& [i, e] : demo_riv_) if (e.ve && e.d > 330.0 && e.d < 1000.0) { vic = i; V = &e; }
    if (V && (demo_empuja_ <= 0 || now < demo_empuja_)) { if (demo_empuja_ <= 0) demo_empuja_ = now + (estilo == kDemoTraidor ? demoAzar(1.6, 2.8) : 1.2); r1 = true; const bool f = demoFija(vic, now, b); demoDispara(Y.arma, now, b, f); if (V->d > 420.0) b |= 0x0010u; demo_plan_.t = -1e9; return; }
    if (demo_empuja_ > 0 && (now >= demo_empuja_ || !V)) { demo_empuja_ = 0; demo_no_empuja_ = now + (estilo == kDemoTraidor ? demoAzar(2.0, 4.0) : demoAzar(6.0, 12.0)); }

    const bool balas = Y.arma == 36 && (Y.carg > 0 || Y.res > 0), espalda = leVeo && aMi > 1050.0 && dg < 1500.0 && dg > 260.0 && gir_moch_ok_ && G.modo != GirEstado::kSufre;
    if (now < demo_fin_apunta_) { if (!espalda || apurado || !balas || peligroAqui > 100.0) { demo_fin_apunta_ = 0; demo_otra_apunta_ = now + demoAzar(1.0, 2.5); } else { b |= 0x0400u; const bool enc = demoApunta(Y, gir_mochila_[0], gir_mochila_[1], gir_mochila_[2], campos, estilo == kDemoPaciente ? 0.8 : 1.4); demoDispara(Y.arma, now, b, enc && now - demo_ini_apunta_ > 0.5); return; } }
    if (espalda && !apurado && balas && now > demo_otra_apunta_) { const double h = demoHacia(gx - Y.x, gz - Y.z); demoOjos(h, campos, 1.8); demo_yaw_ = h; if (std::fabs(demoVuelta(h - cam_free_yaw_)) < 260.0) { demo_fin_apunta_ = now + demoAzar(2.2, 3.6); demo_ini_apunta_ = now; demo_otra_apunta_ = demo_fin_apunta_ + demoAzar(1.5, 4.0); } else return; }

    const bool poca = Y.arma != 32 && Y.carg + Y.res < 9; const double cada = apurado ? 0.55 : 2.6;
    bool quema = false; for (std::size_t i = demo_plan_.i; i < std::min(demo_plan_.cam.size(), demo_plan_.i + 7); ++i) quema |= ex[std::size_t(demo_plan_.cam[i])] > 1000.f;
    if ((quema && now - demo_plan_.t > 0.12) || now - demo_plan_.t > cada || demo_plan_.cam.empty() || (demoLlego(Y) && now - demo_plan_.t > (apurado ? 0.2 : demoAzar(0.6, 2.2)))) {
      int mu = -1; double mm = 1e18; for (const auto& m : G.munis) if (!m.quien) { const double d = std::hypot(m.x - Y.x, m.z - Y.z); if (d < mm && (poca || m.gas || d < 700.0)) { mm = d; mu = demo_nav_.en(m.x, Y.y, m.z, 3); } }
      if (mu >= 0 && !apurado && ex[std::size_t(mu)] < 100.f && demoVa(Y, s, mu, ex, now) && demo_nav_.d[std::size_t(mu)] < 2600.f) {}
      else demoElige(Y, s, ex, now, 110, [&](int i, const DemoNav::Nodo& q, double c) { const double d = std::hypot(q.x - gx, q.z - gz); double p = -c * (apurado ? 0.9 : 0.35) - ex[std::size_t(i)]; const bool visto = hay && demo_nav_.ve(gx, gy - 130.0, gz, q.x, q.y - 100.0, q.z); const double detras = std::fabs(demoVuelta(demoHacia(q.x - gx, q.z - gz) - giro));
        p += visto ? (detras > 1100.0 && !apurado ? (estilo == kDemoPaciente ? 900.0 : 500.0) : -900.0) : 350.0; p -= std::fabs(d - (apurado ? 1500.0 : 850.0)) * 0.6; if (c < 200.0) p -= 400.0;
        for (const auto& [k, e] : demo_riv_) { const double r = std::hypot(e.x - q.x, e.z - q.z); if (estilo == kDemoTraidor) p -= std::min(r, 1500.0) * 0.25; else if (r < 350.0) p -= 300.0; } return p + demoAzar() * 200.0; }); }
    const bool va = demoAnda(Y, now, b); const double h = demoHacia(gx - Y.x, gz - Y.z);

    if (va) demoOjos(demo_yaw_, campos, apurado ? 1.4 : 1.0); else if (hay) demoOjos(h, campos); }
 public:
