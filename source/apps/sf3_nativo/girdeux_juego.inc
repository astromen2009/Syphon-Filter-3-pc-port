 public:
  std::atomic<float> gir_peligro_{0.f};
  static constexpr int kGirReserva = 30, kGirReservaIni = 18;
  std::atomic<int> gir_muni_{0};
  static constexpr int kGirGasId = 32, kGirGasMax = 2; std::atomic<int> gir_gas_{0};
  bool popEmpujon(double* o) { std::lock_guard<std::mutex> g(gir_mtx_); if (gir_empujon_.empty()) return false; for (int i = 0; i < 3; ++i) o[i] = gir_empujon_.front()[std::size_t(i)]; gir_empujon_.erase(gir_empujon_.begin()); return true; }

  bool girPuesto() const { return gir_puesto_ && mj_reloj_t0_.load() > 0; }
  const std::vector<GirFuego>& girFuegos() const { return gir_e_.fuegos; }
  bool popGirBum(double* o) { if (!gir_bum_hay_) return false; gir_bum_hay_ = false; for (int i = 0; i < 3; ++i) o[i] = gir_mochila_[i]; return true; }
 private:
  std::mutex gir_mtx_; std::vector<std::array<double, 3>> gir_empujon_;
  GirCerebro gir_; GirAnim gir_anim_; GirSonidos gir_son_; GirMusica gir_mus_; bool gir_mus_va_ = false; std::uint8_t gir_fase_v_ = 0; bool gir_anim_ok_ = false, gir_anim_leida_ = false, gir_en_marcha_ = false, gir_puesto_ = false, gir_vivo_ = false;
  LosMundo gir_los_; GirEstado gir_e_, gir_p_;
  double gir_e_t_ = -1e9, gir_pide_t_ = -1e9, gir_fase_ = 0, gir_cambio_t_ = -1e9, gir_ult_t_ = 0, gir_sube_ = 0; std::uint64_t gir_campo_ = 0, gir_arde_campo_ = 0; std::uint8_t gir_nfrase_ = 0, gir_modo_ant_ = 0; bool gir_ardo_ = false, gir_oido_ = false;
  std::string gir_clip_; std::array<float, GirAnim::kP * 12> gir_loc_{}, gir_de_{}; bool gir_loc_ok_ = false; std::set<std::uint16_t> gir_mias_; std::set<std::uint32_t> gir_arden_, gir_muertos_;
  struct GirChispa { double p[3], v[3]; bool ancho; };
  struct GirVista { bool ok = false; GirEstado e; double boca[3]{}; double t = 0, paso = 0; std::map<int, GirChispa> chorro; std::set<std::uint32_t> arden; } gir_vista_;
  double gir_mochila_[3]{}, gir_moch_loc_[3]{}; bool gir_moch_ok_ = false, gir_bum_hay_ = false, gir_sufre_v_ = false;
  std::vector<std::array<float, 2>> gir_zona_pts_; bool gir_zona_v_ = false;
  struct GirCadaver { double t = 0; ActorPose p; }; std::map<std::uint32_t, GirCadaver> gir_cad_; std::atomic<double> gir_mi_fin_{0};
  static constexpr double kGirBoca[3] = {0, 95, -17};

  static bool girToca(const GirEstado& e, double x, double z) {
    for (std::size_t i = 0; i < e.chorro.size(); ++i) { const auto& a = e.chorro[i]; const GirEsl* b = &a; for (const auto& q : e.chorro) if (q.i == (a.i + 1) % 72) b = &q;
      double ux = b->x - a.x, uz = b->z - a.z; const double l = ux * ux + uz * uz; double t = l > 1 && l < 150.0 * 150.0 ? std::clamp(((x - a.x) * ux + (z - a.z) * uz) / l, 0.0, 1.0) : 0.0; if (std::hypot(a.x + ux * t - x, a.z + uz * t - z) < 48.0) return true; }
    for (const auto& f : e.fuegos) if (f.fuerza > 128 && std::hypot(f.x - x, f.z - z) < 48.0) return true;
    if (e.zona && std::hypot(x - kGirCentro[0], z - kGirCentro[1]) > e.zona + 30.0) return true;
    return false; }

  void girFuera() {
    if (gir_puesto_) { online::net().quitaNpc(kGirId); gir_puesto_ = false; }
    { std::lock_guard<std::mutex> g(sfx_mtx_); gir_son_.calla(); gir_mus_.quita(); } gir_mus_va_ = false; gir_fase_v_ = 0; online::net().arde_ = false;
    gir_cad_.clear(); gir_mi_fin_ = 0.0; gir_bum_hay_ = gir_sufre_v_ = gir_zona_v_ = false; gir_en_marcha_ = false; gir_peligro_ = 0.f; gir_loc_ok_ = false; gir_clip_.clear(); gir_mias_.clear(); gir_arden_.clear(); gir_muertos_.clear(); gir_ardo_ = false; gir_oido_ = false; gir_modo_ant_ = 0; gir_e_ = gir_p_ = GirEstado{}; gir_e_t_ = -1e9;
    std::lock_guard<std::mutex> g(gir_mtx_); gir_vista_ = GirVista{}; gir_empujon_.clear(); }

  double girPecho(double x, double y, double z) const { const double s = gir_.mapa.baja(x, y - 10.0, z); return (s > y - 10.0 && s < y + 260.0 ? s : y + 105.0) - 105.0; }
  void girPaso(GirEstado&& e, double now) { if (gir_e_t_ < 0 || std::hypot(e.x - gir_e_.x, e.z - gir_e_.z) > 150.f) gir_p_ = e; else gir_p_ = std::move(gir_e_); gir_e_ = std::move(e); gir_e_t_ = now;
    std::map<int, GirChispa> c; const double k = std::clamp(int(std::uint16_t(gir_e_.cuenta - gir_p_.cuenta)), 1, 6);
    for (const auto& s : gir_e_.chorro) { GirChispa q{{double(s.x), double(s.y), double(s.z)}, {0, 0, 0}, s.choco != 0}; const GirEsl* a = nullptr; for (const auto& t : gir_p_.chorro) if (t.i == s.i) a = &t;
      const double dx = a ? s.x - a->x : 0, dy = a ? s.y - a->y : 0, dz = a ? s.z - a->z : 0;
      if (a && std::hypot(dx, dz) < 60.0 * k) { q.v[0] = dx / k; q.v[1] = dy / k; q.v[2] = dz / k; } else { q.v[0] = std::sin(gir_e_.arma) * 48.2; q.v[2] = std::cos(gir_e_.arma) * 48.2; }
      c[s.i] = q; }
    std::lock_guard<std::mutex> g(gir_mtx_); gir_vista_.chorro.swap(c); gir_vista_.paso = now; }

  void girTick(const std::string& mis, double now, const ActorPose* self) {
    auto& N = online::net();
    if (!lmsPartida() || !mission_ || mj_reloj_t0_.load() <= 0) { if (gir_puesto_ || gir_en_marcha_) girFuera(); return; }
    if (!gir_anim_leida_) { gir_anim_leida_ = true; gir_anim_ok_ = gir_anim_.carga(mapasSf1().datos()); std::lock_guard<std::mutex> g(sfx_mtx_); gir_son_.carga(mapasSf1().datos()); gir_.dura = gir_son_.dura; std::vector<std::byte> m; const bool mus = pakfs::read("mj/girdeux.mus", m) && gir_mus_.carga(m); std::fprintf(log, "girdeux: %zu movimientos, %zu sonidos%s\n", gir_anim_.clips.size(), gir_son_.son.size(), mus ? ", musica" : ", SIN MUSICA"); }
    if (gir_los_.build(mission_.get())) { std::lock_guard<std::mutex> g(gir_mtx_); gir_.mapa.haz(gir_los_.tris, 728, 166, 511); gir_en_marcha_ = false;
      gir_zona_pts_.clear(); for (int i = 0; i < gir_.mapa.celdas(); ++i) { const double x = gir_.mapa.xDe(i), z = gir_.mapa.zDe(i), r = std::hypot(x - kGirCentro[0], z - kGirCentro[1]); if (!gir_.mapa.libre(i) || r < kGirZonaFin) continue; bool cerca = false; for (const auto& p : gir_zona_pts_) if (std::hypot(p[0] - x, p[1] - z) < 150.0) { cerca = true; break; } if (!cerca) gir_zona_pts_.push_back({float(x), float(z)}); }
      std::fprintf(log, "girdeux: mapa de %zu triangulos: %d celdas libres de %d, suelo %.0f\n", gir_los_.tris.size(), gir_.mapa.libres(), gir_.mapa.celdas(), gir_.mapa.suelo()); }
    if (gir_.mapa.libres() < 20) return;

    const bool vivo = now - shot_o_t_ < 1.0 && !yoEliminado() && (N.estado_bits_ & 0x80000000u) == 0; const double yo[3] = {shot_o_[0], girPecho(shot_o_[0], shot_o_[1], shot_o_[2]), shot_o_[2]}; gir_vivo_ = vivo; (void)self;
    const bool fin = fin_t0_.load() > 0; N.sendMarca(now);

    std::set<std::uint32_t> arden; if (gir_ardo_) arden.insert(0); for (const auto& [id, r] : N.remotes()) if (id != kGirId && now - r.when < 1.5 && (r.h.present & 0x20000000u)) arden.insert(id);
    if (N.isHost()) {
      if (!gir_en_marcha_) { gir_en_marcha_ = true; gir_campo_ = field_count_; gir_.empieza(lmsInsane(), std::uint32_t(now * 1000.0) ^ N.me()); std::fprintf(log, "girdeux: en marcha%s en %.0f %.0f\n", lmsInsane() ? " (Insane)" : "", gir_.e.x, gir_.e.z); }
      std::vector<GirCerebro::Jug> js; if (vivo && !fin) js.push_back({N.me(), yo[0], yo[1], yo[2]});
      if (!fin) for (const auto& [id, r] : N.remotes()) if (id != kGirId && r.h.nparts && (r.h.present & 1u) && now - r.when < 1.5 && r.parts.size() >= 12 && std::strncmp(r.h.mission, mis.c_str(), sizeof r.h.mission) == 0 && !mjEliminado(id) && !mjMuerto(N, id, r, now)) js.push_back({id, r.parts[9], girPecho(r.parts[9], r.parts[10], r.parts[11]), r.parts[11]});
      if (static const bool ciego = envC("SF3O_GIR_CIEGO") != nullptr; ciego) gir_.ciego = true;
      for (const auto id : arden) { if (!gir_arden_.count(id)) gir_.quemado(); const std::uint32_t real = id ? id : N.me(); bool sigue = false; for (const auto& j : js) sigue |= j.id == real; if (!sigue && gir_muertos_.insert(real).second) gir_.matado(); }
      for (const auto& [id, quien] : N.takePicks()) if (id == kGirTiroMochila) girMochila(quien); else gir_.pideMuni(id, quien);
      if (field_count_ - gir_campo_ > 15) gir_campo_ = field_count_ - 3;
      bool hubo = false; for (; field_count_ - gir_campo_ >= 3; gir_campo_ += 3) { gir_.paso(js); hubo = true; }
      if (static int pl = 0; gir_.plantes != pl) { pl = gir_.plantes; if (pl) std::fprintf(log, "girdeux: huyendo ve a alguien: se para y lo fija (%d) en %.0f %.0f [campo %llu]\n", pl, gir_.e.x, gir_.e.z, (unsigned long long)field_count_); }
      if (hubo) { GirEstado e = gir_.e; N.sendNpc(mis, girPaquete(e)); girPaso(std::move(e), now); } }
    else if (std::vector<char> d; N.takeNpc(mis, d)) { GirEstado e; if (girLee(d, e)) girPaso(std::move(e), now); }
    gir_arden_ = arden; for (const auto& [id, c] : gir_cad_) if (now - c.t > 4.0) arden.erase(id == N.me() ? 0u : id);
    { std::lock_guard<std::mutex> g(gir_mtx_); gir_vista_.arden = arden; }
    if (static const char* pm = envC("SF3O_GIR_MOCHILA"); pm) { static double hecho = 0; const double t = now - mj_reloj_t0_.load(); for (const char* c = pm; c && *c; c = std::strchr(c, ',') ? std::strchr(c, ',') + 1 : nullptr) if (const double q = std::atof(c); t >= q && hecho < q) { hecho = q; if (N.isHost()) girMochila(N.me()); else N.sendPick(kGirTiroMochila); } }
    girFuria(fin);
    if (gir_e_.zona && !gir_zona_v_ && !fin) { gir_zona_v_ = true; onlineOsd(L3("¡EL FUEGO SE CIERRA! HACIA EL CENTRO", "THE FIRE IS CLOSING IN! GET TO THE CENTER", "ОГОНЬ СЖИМАЕТСЯ! К ЦЕНТРУ!"), 5.0); std::fprintf(log, "girdeux: el cerco: %zu sitios\n", gir_zona_pts_.size()); }
    if (now - gir_e_t_ > 2.0) { gir_peligro_ = 0.f; std::lock_guard<std::mutex> g(sfx_mtx_); gir_son_.calla(); return; }
    const double dt = std::clamp(now - gir_ult_t_, 0.0, 0.1); gir_ult_t_ = now;
    girPostura(N, mis, now, dt); girSuena(yo);

    { const double p = vivo && gir_e_.blanco == N.me() ? gir_e_.peligro / 100.0 : 0.0, a = gir_peligro_.load(); gir_peligro_ = float(p >= a ? std::min(p, a + dt * 6.0) : std::max(p, a - dt * 1.6)); }

    static const bool inmune = envC("SF3O_GIR_INMUNE") != nullptr;
    static const double prende = envC("SF3O_GIR_ARDO") ? std::atof(envC("SF3O_GIR_ARDO")) : 1e9;
    if (vivo && !fin && !gir_ardo_ && ((!inmune && girToca(gir_e_, yo[0], yo[2])) || (now - mj_reloj_t0_.load() > prende && (!demo_on_ || demo_k_ == 0)))) { gir_ardo_ = true; gir_arde_campo_ = field_count_; std::fprintf(log, "girdeux: ardo en %.0f %.0f [campo %llu]\n", yo[0], yo[2], (unsigned long long)field_count_); }
    if (gir_ardo_ && vivo && !fin && field_count_ >= gir_arde_campo_) { gir_arde_campo_ = field_count_ + 3; onlineAtribuir(kGirId, 0, 25); std::lock_guard<std::mutex> g(online_hit_mtx_); if (online_hits_.size() < 8) online_hits_.push_back(OnlineHit{60, {0, 0, 1}, kGirId}); }
    N.arde_ = gir_ardo_;

    for (const auto& m : gir_e_.munis) {
      if (m.quien == N.me() && gir_mias_.insert(m.id).second) { if (m.gas) { ++gir_gas_; onlineOsd(L3("GRANADA DE GAS", "GAS GRENADE", "ГАЗОВАЯ ГРАНАТА"), 2.5); } else gir_muni_ += 12; std::fprintf(log, "girdeux: %s %u cogida\n", m.gas ? "granada de gas" : "municion", unsigned(m.id)); }
      if (!m.quien && vivo && now - gir_pide_t_ > 0.25 && std::hypot(m.x - yo[0], m.z - yo[2]) < 85.0 && girCabe(m.gas != 0)) { gir_pide_t_ = now; if (N.isHost()) gir_.pideMuni(m.id, N.me()); else N.sendPick(m.id); } }
  }

  void girTiro(const double* o, const double* d, bool fijado) {
    double r = 0; { std::lock_guard<std::mutex> g(gir_mtx_); if (!gir_vista_.ok) return; r = gir_vista_.e.rumbo; } const double h = std::hypot(d[0], d[2]); if (!gir_moch_ok_ || h < 0.2) return;
    const double c = (d[0] * std::sin(r) + d[2] * std::cos(r)) / h, v[3] = {gir_mochila_[0] - o[0], gir_mochila_[1] - o[1], gir_mochila_[2] - o[2]}, t = v[0] * d[0] + v[1] * d[1] + v[2] * d[2], p = std::hypot(v[0] - t * d[0], v[1] - t * d[1], v[2] - t * d[2]);
    const bool da = c > 0.15 && (fijado || p < 42.0); std::fprintf(log, "girdeux: tiro mio: %s (de espaldas %.2f, a %.0f de la mochila)\n", da ? "en la mochila" : "no le hace nada", c, p); if (!da) return;
    auto& N = online::net(); if (N.isHost()) girMochila(N.me()); else N.sendPick(kGirTiroMochila); }
  void girMochila(std::uint32_t quien) { if (gir_en_marcha_ && gir_.mochila()) online::net().marca(quien, 1), std::fprintf(log, "girdeux: %08x le ha dado en la mochila, en %.0f %.0f\n", quien, gir_.e.x, gir_.e.z); }

  static void girTizna(Light& l, double q) { if (!l.valid) { l.valid = true; l.llm = {}; l.lcm = {}; l.bk = {2048, 2048, 2048}; } for (double& x : l.bk) x *= q; for (double& x : l.lcm) x *= q; }
  double girNegro(double t) const { return std::clamp(1.0 - (nowSeconds() - t) / 1.8, 0.07, 1.0); }
  void girCadaveres(double now) {
    if (!lmsPartida() || mj_reloj_t0_.load() <= 0) { gir_cad_.clear(); gir_mi_fin_ = 0.0; return; } auto& N = online::net(); const std::uint32_t yo = N.me(); const bool hayYo = !pending_.actors.empty() && ((pending_.actors[0].a0 >> 28) != 0xfu || pending_.actors[0].a0 == 0xf0ee0001u);
    for (const auto& [id, r] : N.remotes()) if (id != kGirId && !gir_cad_.count(id) && mjEliminado(id)) gir_cad_[id].t = now;
    if (!gir_cad_.count(yo) && yoEliminado()) { gir_cad_[yo].t = now; gir_mi_fin_ = now; }
    for (auto& [id, c] : gir_cad_) { ActorPose* a = nullptr; for (auto& x : pending_.actors) if (id == yo ? hayYo && &x == &pending_.actors[0] : x.a0 == (0xf0000000u | (id & 0xffffu))) { a = &x; break; }
      if (a && (now - c.t < 3.0 || c.p.parts.empty())) c.p = *a;
      else if (a && a->parts.size() == c.p.parts.size()) a->parts = c.p.parts;
      else if (!a && !c.p.parts.empty()) { ActorPose q = c.p; if (id == yo) { q.a0 = 0xf0ee0001u; q.id = 0xf00d00ee00000001ull; } pending_.actors.push_back(std::move(q)); a = &pending_.actors.back(); }
      if (a) { const double q = girNegro(c.t); a->lights.resize(a->parts.size()); for (auto& l : a->lights) girTizna(l, q); } } }

  bool girCabe(bool gas) const { std::uint16_t r = 0; if (ram_.size() >= 0x200000) std::memcpy(&r, ram_.data() + 0x12d7e0 + (gas ? 4 * kGirGasId + 2 : 4 * 36), 2); return r < (gas ? kGirGasMax : kGirReserva); }

  void girFuria(bool fin) {
    const auto f = gir_e_.fase; if (gir_e_t_ < 0) return;
    { std::lock_guard<std::mutex> g(sfx_mtx_); if (!gir_mus_va_ && !fin) { gir_mus_va_ = true; gir_mus_.toca(); } if (gir_mus_va_ && fin) gir_mus_.quita(); static const double kR[kGirFases] = {1.0, 1.07, 1.15, 1.26}; gir_mus_.ritmo(kR[std::min<int>(f, kGirFases - 1)]); }
    if (f <= gir_fase_v_ || fin) return; gir_fase_v_ = f;
    onlineOsd(L3("PRECAUCIÓN", "CAUTION", "ОСТОРОЖНО"), 4.0, 0xff3228u);
    std::fprintf(log, "girdeux: furia %u\n", unsigned(f)); }

  void girSuena(const double* yo) {
    std::lock_guard<std::mutex> g(sfx_mtx_); const auto& e = gir_e_; const bool q = e.modo == GirEstado::kQuema, a = gir_modo_ant_ == GirEstado::kQuema; gir_modo_ant_ = e.modo;
    if (q && !a) { gir_son_.pon(0x11, 1); gir_son_.pon(0x12, 2); } if (!q && a) { gir_son_.quita(2); gir_son_.pon(0x13, 1); }
    if (!gir_oido_) { gir_oido_ = true; gir_nfrase_ = e.nfrase; } if (e.nfrase != gir_nfrase_) { gir_nfrase_ = e.nfrase; gir_son_.pon(e.frase, 0); std::fprintf(log, "girdeux: dice %02x\n", unsigned(e.frase)); }
    const double d = std::hypot(e.x - yo[0], e.z - yo[2]), cerca = std::clamp(1.0 - d / 3600.0, 0.0, 1.0), am = disp_view_yaw_.load() * 2.0 * 3.14159265358979 / 4096.0, lado = d > 40 ? std::sin(std::atan2(e.x - yo[0], e.z - yo[2]) - am) * std::min(1.0, d / 400.0) : 0.0; static const bool sinPan = envC("SF3O_GIR_SIN_PAN") != nullptr;
    gir_son_.lugar(cerca * cerca, 0.5 + 0.5 * cerca, sinPan ? 0.0 : std::clamp(lado * 0.6, -0.6, 0.6)); }

  void girPostura(online::Net& N, const std::string& mis, double now, double dt) {
    if (!gir_anim_ok_) return; const double k = std::clamp((now - gir_e_t_ + 1.0 / 59.94) / kGirPaso, 0.0, 1.15);
    GirEstado e; e.modo = gir_e_.modo; e.insane = gir_e_.insane; e.fase = gir_e_.fase; auto mez = [&](float a, float b) { return float(a + (b - a) * k); }; auto ang = [&](float a, float b) { return float(a + std::remainder(double(b) - a, 6.28318530717959) * k); };
    e.x = mez(gir_p_.x, gir_e_.x); e.y = mez(gir_p_.y, gir_e_.y); e.z = mez(gir_p_.z, gir_e_.z); e.rumbo = ang(gir_p_.rumbo, gir_e_.rumbo); e.arma = ang(gir_p_.arma, gir_e_.arma); e.cabeceo = mez(gir_p_.cabeceo, gir_e_.cabeceo); e.vel = gir_e_.vel;
    if (static const char* en = envC("SF3O_GIR_EN"); en) { float x = 0, z = 0, r = 0; if (std::sscanf(en, "%f,%f,%f", &x, &z, &r) == 3) { e.y = 261.f; e.x = x; e.z = z; e.rumbo = e.arma = r; } if (static const char* v = envC("SF3O_GIR_VEL"); v) { e.vel = float(std::atof(v)); e.modo = GirEstado::kBusca; } }
    const char* q = e.modo == GirEstado::kSufre ? "SUFRE" : e.modo == GirEstado::kQuema ? "QUEMA" : e.vel > (gir_clip_ == "CORRE" ? 185.f : 225.f) && gir_anim_.busca("CORRE") ? "CORRE" : e.vel > 20.f ? (e.modo == GirEstado::kPatrulla ? "PATRULLA" : "BUSCA") : "ALERTA";
    const GirAnim::Clip* c = gir_anim_.busca(q); if (!c) c = &gir_anim_.clips[0];
    if (gir_clip_ != q) { if (static const bool l = envC("SF3N_LLAMALOG") != nullptr; l) std::fprintf(log, "girdeux: %s en %.0f %.0f, %.0f por segundo, paso %u\n", q, e.x, e.z, e.vel, unsigned(gir_e_.cuenta)); gir_clip_ = q; gir_de_ = gir_loc_; gir_cambio_t_ = gir_loc_ok_ ? now : -1e9; }
    if (e.modo == GirEstado::kSufre) { if (!gir_sufre_v_) gir_fase_ = 0; gir_fase_ = std::min(gir_fase_ + dt / c->dur, double(c->n - 1) / c->n); }
    else { gir_fase_ += c->vel > 1.f ? dt * e.vel / (c->vel * c->dur) : dt / c->dur; gir_fase_ -= std::floor(gir_fase_); }
    std::array<float, GirAnim::kP * 12> p; GirAnim::postura(*c, gir_fase_, p);
    if (const double w = (now - gir_cambio_t_) / (e.modo == GirEstado::kSufre ? 0.1 : 0.25); w < 1.0) for (std::size_t i = 0; i < p.size(); ++i) p[i] = float(gir_de_[i] + (p[i] - gir_de_[i]) * w * w * (3.0 - 2.0 * w));
    gir_loc_ = p; gir_loc_ok_ = true;

    { const double quiere = e.modo == GirEstado::kQuema ? 1.0 : 0.0; gir_sube_ += std::clamp(quiere - gir_sube_, -dt * 5.0, dt * 5.0);
      if (gir_sube_ > 0.001) { const double g = std::remainder(double(e.arma) - e.rumbo, 6.28318530717959) * gir_sube_, h = double(e.cabeceo) * gir_sube_, cg = std::cos(g), sg = std::sin(g), ch = std::cos(h), sh = std::sin(h); const float* t = &p[13 * 12 + 9]; const double o[3] = {t[0], t[1], t[2]};
        auto gira = [&](double& x, double& y, double& z) { const double y1 = ch * y + sh * z, z1 = -sh * y + ch * z, x1 = x; x = cg * x1 + sg * z1; y = y1; z = -sg * x1 + cg * z1; };
        for (const int n : {0, 2, 3, 5, 8, 9, 11, 13, 15}) { float* m = &p[std::size_t(n) * 12]; for (int col = 0; col < 3; ++col) { double x = m[col], y = m[3 + col], z = m[6 + col]; gira(x, y, z); m[col] = float(x); m[3 + col] = float(y); m[6 + col] = float(z); }
          double x = m[9] - o[0], y = m[10] - o[1], z = m[11] - o[2]; gira(x, y, z); m[9] = float(o[0] + x); m[10] = float(o[1] + y); m[11] = float(o[2] + z); } } }
    const double cs = std::cos(e.rumbo), sn = std::sin(e.rumbo); std::vector<std::array<float, 12>> pz(15); std::array<float, 12> arma{};
    for (int n = 0; n < GirAnim::kP; ++n) { const float* s = &p[std::size_t(n) * 12]; auto& o = n < 15 ? pz[std::size_t(n)] : arma;
      for (int i = 0; i < 3; ++i) { o[std::size_t(i)] = float(cs * s[i] + sn * s[6 + i]); o[std::size_t(3 + i)] = s[3 + i]; o[std::size_t(6 + i)] = float(-sn * s[i] + cs * s[6 + i]); }
      o[9] = float(e.x + cs * s[9] + sn * s[11]); o[10] = e.y + s[10]; o[11] = float(e.z - sn * s[9] + cs * s[11]); }
    if (!gir_moch_ok_) for (const auto& m : mission_->models) if (m.name == "HANPAK.GMD") if (const auto* g = std::get_if<sf::assets::GmdModel>(&m.geometry); g && !g->vertices().empty()) {
      double a[3] = {1e9, 1e9, 1e9}, b[3] = {-1e9, -1e9, -1e9}; for (const auto& v : g->vertices()) { const double q3[3] = {double(v.x), double(v.y), double(v.z)}; for (int i = 0; i < 3; ++i) { a[i] = std::min(a[i], q3[i]); b[i] = std::max(b[i], q3[i]); } }
      for (int i = 0; i < 3; ++i) gir_moch_loc_[i] = (a[i] + b[i]) / 2; gir_moch_ok_ = true; std::fprintf(log, "girdeux: la mochila, en %.0f %.0f %.0f de su tronco\n", gir_moch_loc_[0], gir_moch_loc_[1], gir_moch_loc_[2]); break; }
    { const auto& t = pz[13]; for (std::size_t i = 0; i < 3; ++i) gir_mochila_[i] = t[i * 3] * gir_moch_loc_[0] + t[i * 3 + 1] * gir_moch_loc_[1] + t[i * 3 + 2] * gir_moch_loc_[2] + t[9 + i]; }
    { const bool s = e.modo == GirEstado::kSufre; if (s && !gir_sufre_v_) gir_bum_hay_ = true; gir_sufre_v_ = s; }
    N.ponNpc(kGirId, girModelo(), mis, pz, 0x7fffu | 0x40000000u, "FLAMEGDF.GMD", arma, now); gir_puesto_ = true;
    std::lock_guard<std::mutex> g(gir_mtx_); auto& v = gir_vista_; v.ok = true; v.e = e; v.e.fuegos = gir_e_.fuegos; v.e.zona = gir_e_.zona ? std::uint16_t(gir_p_.zona ? mez(gir_p_.zona, gir_e_.zona) : float(gir_e_.zona)) : std::uint16_t(0); v.t = now;
    for (int i = 0; i < 3; ++i) v.boca[i] = arma[std::size_t(i * 3)] * kGirBoca[0] + arma[std::size_t(i * 3 + 1)] * kGirBoca[1] + arma[std::size_t(i * 3 + 2)] * kGirBoca[2] + arma[std::size_t(9 + i)];
    for (int i = 0; i < 3; ++i) gir_.boca[i] = v.boca[i]; gir_.boca_ok = true; }

  std::string girModelo() {
    static const char* L[] = {"GIRDEU.HMD", "GIRDEUX.HMD"}; for (const char* n : L) for (const auto& m : mission_->models) if (m.name == n) return n;
    for (const auto& m : mission_->models) if (m.name.find("GIRDEU") != std::string::npos) return m.name;
    return mission_->models.empty() ? std::string() : mission_->models[0].name; }

  void girObjetos(double now) {
    if (!gir_puesto_ || !mission_) return;
    auto modelo = [&](const char* n) { std::size_t k = 0; while (k < mission_->models.size() && mission_->models[k].name != n) ++k; return k; };

    if (const std::size_t mo = modelo("HANPAK.GMD"); mo < mission_->models.size())
      for (const auto& a : pending_.actors) if (a.a0 == (0xf0000000u | (kGirId & 0xffffu)) && a.parts.size() > 13 && a.parts[13]) { pending_.objects.push_back(ObjectPose{0xf3000000u, mo, *a.parts[13], 0, a.lights.empty() ? Light{} : a.lights[0], 0u}); break; }
    const std::size_t mi = modelo("REVOLVER.GMD"), mg = modelo("GASBOTE.GMD");
    const Light lz = !mj_loc_lights_.empty() ? mj_loc_lights_[0] : Light{};
    for (const auto& m : gir_e_.munis) { if (m.quien || (m.resto < 35 && int(now * 6.0) % 2)) continue;
      if ((m.gas ? mg : mi) == mission_->models.size()) continue;
      if (m.gas) {
        constexpr double k = 0.3, ci = 0.966, si = 0.259; const double a = now * 2.2 + m.id, c = std::cos(a), s = std::sin(a); Affine A; A.a = {k * c * ci, -k * c * si, k * s, k * si, k * ci, 0, -k * s * ci, k * s * si, k * c};
        A.b = {double(m.x), gir_.mapa.suelo() - 72.0 - 9.0 * std::sin(now * 2.6 + m.id), double(m.z)}; pending_.objects.push_back(ObjectPose{0xf2000000u | m.id, mg, A, 0, lz, 0u}); continue; }
      const double a = now * 2.2 + m.id, c = std::cos(a) * 1.9, s = std::sin(a) * 1.9; Affine A;
      A.a = {-s, c, 0, 0, 0, -1.9, -c, -s, 0}; A.b = {double(m.x), gir_.mapa.suelo() - 72.0 - 9.0 * std::sin(now * 2.6 + m.id), double(m.z)};
      pending_.objects.push_back(ObjectPose{0xf2000000u | m.id, mi, A, 0, lz, 0u}); } }

  static std::vector<char> girPaquete(const GirEstado& e) {
    std::vector<char> d; auto p = [&](const void* q, std::size_t n) { d.insert(d.end(), static_cast<const char*>(q), static_cast<const char*>(q) + n); };
    const float f[7] = {e.x, e.y, e.z, e.rumbo, e.arma, e.cabeceo, e.vel}; p(f, sizeof f); const std::uint8_t b[8] = {e.modo, std::uint8_t((e.insane ? 1 : 0) | e.fase << 1), e.peligro, e.frase, e.nfrase, std::uint8_t(e.chorro.size()), std::uint8_t(e.fuegos.size()), std::uint8_t(e.munis.size())}; p(b, 8); p(&e.blanco, 4); const std::uint32_t c = std::uint32_t(e.cuenta) | std::uint32_t(e.zona) << 16; p(&c, 4);
    static_assert(sizeof(GirEsl) == 8 && sizeof(GirFuego) == 8 && sizeof(GirMuni) == 12); if (!e.chorro.empty()) p(e.chorro.data(), e.chorro.size() * 8); if (!e.fuegos.empty()) p(e.fuegos.data(), e.fuegos.size() * 8); if (!e.munis.empty()) p(e.munis.data(), e.munis.size() * 12); return d; }
  static bool girLee(const std::vector<char>& d, GirEstado& e) {
    if (d.size() < 44) return false; float f[7]; std::memcpy(f, d.data(), 28); std::uint8_t b[8]; std::memcpy(b, d.data() + 28, 8); std::memcpy(&e.blanco, d.data() + 36, 4); std::uint32_t c = 0; std::memcpy(&c, d.data() + 40, 4); for (float x : f) if (!std::isfinite(x) || std::fabs(x) > 1e5f) return false;
    if (b[0] > GirEstado::kSufre || b[5] > 72 || d.size() != 44u + b[5] * 8u + b[6] * 8u + b[7] * 12u) return false; e.x = f[0]; e.y = f[1]; e.z = f[2]; e.rumbo = f[3]; e.arma = f[4]; e.cabeceo = f[5]; e.vel = f[6]; e.modo = b[0]; e.insane = b[1] & 1; e.fase = std::min<std::uint8_t>(b[1] >> 1, kGirFases - 1); e.peligro = b[2]; e.frase = b[3]; e.nfrase = b[4]; e.cuenta = std::uint16_t(c); e.zona = std::uint16_t(c >> 16);
    std::size_t o = 44; auto l = [&](auto& v, std::size_t n) { v.resize(n); const std::size_t t = n * sizeof(v[0]); if (n) std::memcpy(v.data(), d.data() + o, t); o += t; }; l(e.chorro, b[5]); l(e.fuegos, b[6]); l(e.munis, b[7]); return true; }

  struct GirBola { double p[3]{}, v[3]{}; int vida = 0, total = 1; };
  struct GirFoco { GirBola b[2]; double e[3]{}, tam = 48; int espera = 0; bool puesto = false, vivo = true; };
  std::map<std::uint64_t, GirFoco> gir_focos_; double gir_focos_t_ = 0;
  void girNace(GirFoco& f, GirBola& b, bool primera) {
    const double k = f.tam / 48.0; auto r = [&](double a, double c) { return a + (c - a) * flameRand(); };
    if (primera) { b.p[0] = f.e[0] + r(0, 31) * k; b.p[1] = f.e[1] + r(16, 31) * k; b.p[2] = f.e[2] + r(0, 31) * k; for (double& v : b.v) v = 0; }
    else { b.p[0] = f.e[0] + r(-16, 16) * k; b.p[1] = f.e[1] + r(7, 44) * k; b.p[2] = f.e[2] + r(-16, 16) * k; b.v[0] = r(-11, 11) * k; b.v[1] = r(0, 5) * k; b.v[2] = r(-11, 11) * k; }
    b.vida = b.total = 7 + int(flameRand() * 7.99); }
  void girFocosPaso() {
    for (auto it = gir_focos_.begin(); it != gir_focos_.end();) { auto& f = it->second; bool queda = false;
      if (f.espera > 0) { --f.espera; queda = f.vivo; }
      else if (!f.puesto) { f.puesto = true; if (f.vivo) { girNace(f, f.b[0], true); girNace(f, f.b[1], true); queda = true; } }
      else for (auto& b : f.b) { if (b.vida > 0) { for (int c = 0; c < 3; ++c) b.p[c] += b.v[c]; b.v[1] *= f.tam > 30 ? 0.9375 : 0.75; --b.vida; } if (b.vida <= 0 && f.vivo) girNace(f, b, false); queda |= b.vida > 0; }
      it = queda ? std::next(it) : gir_focos_.erase(it); } }
  void girBola(const ViewSetup& view, const GirFoco& f, const GirBola& b, double q, double luz = 1.0) {
    if (b.vida <= 0) return; double c[3]; for (int i = 0; i < 3; ++i) c[i] = b.p[i] + b.v[i] * q; const double z = view.forward[0] * (c[0] - view.eye[0]) + view.forward[1] * (c[1] - view.eye[1]) + view.forward[2] * (c[2] - view.eye[2]); if (z < 24.0) return;
    const int n = std::clamp(7 - 7 * b.vida / b.total, 0, 7); const double h = std::min(6.6 * f.tam, z) * 0.5, u0 = n < 5 ? 0 : 32, v0 = 0, u1 = u0 + 31, v1 = v0 + 31;
    const double bri = 92.0 * luz * (luz < 1.0 ? std::clamp((z - 60.0) / 420.0, 0.0, 1.0) : 1.0);
    const double k = 1.0 - std::min(0.5, 107.0 / z);
    auto mk = [&](double sx, double sy, double u, double v) { double P[3]; for (int i = 0; i < 3; ++i) P[i] = view.eye[i] + (c[i] + (view.right[i] * sx + view.down[i] * sy) * h - view.eye[i]) * k; return CV{P[0], P[1], P[2], u, v, bri, bri, bri, z * k}; };
    const CV a = mk(-1, -1, u0, v0), d = mk(1, -1, u1, v0), e = mk(-1, 1, u0, v1), g = mk(1, 1, u1, v1); constexpr std::uint16_t tp = kFuegoTp, cl = kFuegoCl;
    emitClippedTriangle({a, d, e}, tp, cl, true, false, true); emitClippedTriangle({d, g, e}, tp, cl, true, false, true); }

  void girEslabon(const ViewSetup& view, const double* A, const double* B, bool ancho, int cual) {
    const double az[3] = {A[0] - view.eye[0], A[1] - view.eye[1], A[2] - view.eye[2]}, bz[3] = {B[0] - view.eye[0], B[1] - view.eye[1], B[2] - view.eye[2]};
    auto en = [&](const double* d, const auto& e) { return d[0] * e[0] + d[1] * e[1] + d[2] * e[2]; }; double ad = en(az, view.forward), bd = en(bz, view.forward); if (ad < 24.0 && bd < 24.0) return;
    const double am = std::max(ad, 24.0), bm = std::max(bd, 24.0), ax = en(az, view.right) / am, ay = en(az, view.down) / am, bx = en(bz, view.right) / bm, by = en(bz, view.down) / bm;
    const double k = ancho ? 0.5 : 0.25, px = -(by - ay) * k, py = (bx - ax) * k;
    const double u0 = (cual & 1) * 32, v0 = 0, u1 = u0 + 31, v1 = v0 + 31, r = 88 + int(flameRand() * 60), g = 56 + int(flameRand() * 50), b = 40 + int(flameRand() * 40);
    auto mk = [&](const double* P, double pr, double s, double u, double v) { return CV{P[0] + (view.right[0] * px + view.down[0] * py) * pr * s, P[1] + (view.right[1] * px + view.down[1] * py) * pr * s, P[2] + (view.right[2] * px + view.down[2] * py) * pr * s, u, v, r, g, b, std::max(20.0, std::min(ad, bd))}; };
    const CV a = mk(A, am, 1, u0, v0), c = mk(A, am, -1, u1, v0), d = mk(B, bm, 1, u0, v1), e = mk(B, bm, -1, u1, v1);
    constexpr std::uint16_t tp = kFuegoTp, cl = kFuegoCl; emitClippedTriangle({a, c, d}, tp, cl, true, false, true); emitClippedTriangle({c, e, d}, tp, cl, true, false, true); }

  void girCerco(const ViewSetup& view, double R, double now) {
    if (R <= 0) return; const double suelo = gir_.mapa.suelo(); auto azar = [](unsigned a) { a = a * 2654435761u; a ^= a >> 15; a *= 2246822519u; a ^= a >> 13; return double(a & 0xffffu) / 65536.0; };
    for (std::size_t i = 0; i < gir_zona_pts_.size(); ++i) { const auto& p = gir_zona_pts_[i]; const double r = std::hypot(p[0] - kGirCentro[0], p[1] - kGirCentro[1]), dentro = r - R - 45.0 * azar(unsigned(i) * 7u + 3u); if (dentro < 0 || dentro > 460.0) continue;
      const double crece = std::min(1.0, 0.35 + dentro / 90.0);
      for (unsigned j = 0; j < 2; ++j) { const double t = now * 1.55 + azar(unsigned(i) * 2u + j) + j * 0.5, f = t - std::floor(t); const unsigned k = unsigned(i) * 64u + j + unsigned(std::int64_t(std::floor(t)) & 31) * 4096u;
        GirFoco q; q.tam = (30.0 + 10.0 * azar(k + 5u)) * crece; GirBola b; b.total = 16; b.vida = std::clamp(16 - int(f * 16.0), 1, 16);
        b.p[0] = p[0] + (azar(k) - 0.5) * 90.0; b.p[2] = p[1] + (azar(k + 1u) - 0.5) * 90.0; b.p[1] = suelo - (3.0 * q.tam) * (0.75 + 0.55 * f); girBola(view, q, b, 0.0, 0.999); } } }
  void girDibuja(const ViewSetup& view) {
    if (!lmsPartida()) { gir_focos_.clear(); return; }
    std::lock_guard<std::mutex> g(gir_mtx_); const double now = nowSeconds(); const auto& V = gir_vista_; if (!V.ok || now - V.t > 1.0) return;
    if (static const bool sin = envC("SF3N_SIN_PILOTO") != nullptr; !sin && now - gir_boca_t_ < 0.1) llamaPiloto(view, lanza_piloto_[1], gir_boca_.data(), gir_eje_.data(), 11.0, FuegoTex{kFuegoTp, kFuegoCl, 0, 0}, nullptr);

    const double k = std::clamp((now - V.paso) / kGirPaso, 0.0, 1.15);
    for (const auto& [i, s] : V.chorro) { double P[3], A[3], B[3]; for (int c = 0; c < 3; ++c) { P[c] = s.p[c] - s.v[c] * (1.0 - k); B[c] = P[c] + s.v[c] * 0.5; A[c] = P[c] - s.v[c]; }
      if (const auto it = V.chorro.find((i + 1) % 72); it != V.chorro.end()) { const auto& n = it->second; double d[3]; bool lejos = false; for (int c = 0; c < 3; ++c) { A[c] = n.p[c] - n.v[c] * (2.0 - k); d[c] = A[c] - (P[c] - s.v[c]); lejos |= std::fabs(d[c]) > 8.0 * std::max(2.0, std::fabs(s.v[c])) + 8.0; } if (lejos) for (int c = 0; c < 3; ++c) A[c] = P[c] - s.v[c] + d[c] / 4.0; }
      else if (V.e.modo == GirEstado::kQuema) for (int c = 0; c < 3; ++c) A[c] = now - gir_boca_t_ < 0.1 ? gir_boca_[std::size_t(c)] : V.boca[c];
      girEslabon(view, A, B, s.ancho, i & 3); }

    for (auto& [id, f] : gir_focos_) f.vivo = false;
    for (const auto id : V.arden) for (const auto& a : cur().actors) { const bool es = id ? a.a0 == (0xf0000000u | (id & 0xffffu)) : (a.a0 >> 28) != 0xfu || a.a0 == 0xf0ee0001u; if (!es) continue;
        static constexpr int kTam[4] = {12, 24, 12, 24}, kEsp[4] = {6, 7, 12, 9}, kP[4][4] = {{1, 4, 6, 8}, {7, 10, 12, 9}, {0, 13, 2, 13}, {13, 0, 3, 13}};
        for (int k = 0; k < 4; ++k) { const auto [it, nuevo] = gir_focos_.try_emplace((std::uint64_t(id) << 16) | 0x1000u | unsigned(k)); auto& o = it->second; o.vivo = true; if (nuevo) { o.tam = kTam[k]; o.espera = kEsp[k]; }
          const std::size_t n = std::size_t(kP[k][int(flameRand() * 3.99)]); if (n < a.parts.size() && a.parts[n]) for (int c = 0; c < 3; ++c) o.e[c] = a.parts[n]->b[std::size_t(c)]; } break; }
    if (now - gir_focos_t_ > 0.5 || now < gir_focos_t_) gir_focos_t_ = now; for (; now - gir_focos_t_ >= kGirPaso; gir_focos_t_ += kGirPaso) girFocosPaso();
    const double q = (now - gir_focos_t_) / kGirPaso; const bool tira = no_glow_pull_; no_glow_pull_ = true; for (const auto& [id, f] : gir_focos_) for (const auto& b : f.b) girBola(view, f, b, q); girCerco(view, V.e.zona, now); no_glow_pull_ = tira; }

  void girLuz() { if (!lmsPartida()) return; std::lock_guard<std::mutex> g(gir_mtx_); const auto& V = gir_vista_; const double now = nowSeconds(); if (!V.ok || now - V.t > 0.5) return; int n = 0;
    for (const auto& f : V.e.fuegos) if (f.fuerza > 128 && n < 5 && f.id % 2 == 0) { ++n; flash_seen_.push_back({double(f.x), f.y - 40.0, double(f.z), now}); }
    for (const auto& [i, s] : V.chorro) if ((i & 15) == 3) flash_seen_.push_back({s.p[0], s.p[1], s.p[2], now});
    if (V.e.modo == GirEstado::kQuema) flash_seen_.push_back({V.boca[0], V.boca[1], V.boca[2], now}); }
