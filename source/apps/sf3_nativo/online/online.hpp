#pragma once
#ifdef SF3_MULTIJUGADOR
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <cstdlib>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <mutex>
#include <span>
#include <string>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using sf3o_sock = SOCKET;
#define SF3O_BAD INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
using sf3o_sock = int;
#define SF3O_BAD (-1)
#endif

namespace online {

constexpr std::uint32_t kMagic = 0x4f334653u;
constexpr std::uint32_t kMagicHit = 0x48334653u;
constexpr std::uint32_t kMagicCfg = 0x43334653u;
constexpr std::uint32_t kMagicKill = 0x4b334653u;
constexpr std::uint32_t kMagicBoom = 0x42334653u;
constexpr std::uint32_t kMagicQuery = 0x51334653u;
constexpr std::uint32_t kMagicRoom = 0x52334653u;
constexpr std::uint32_t kMagicJoin = 0x4a334653u;
constexpr std::uint32_t kMagicState = 0x53334653u;
constexpr std::uint32_t kMagicChunk = 0x54334653u;
constexpr std::uint32_t kMagicWant = 0x57334653u;
constexpr std::uint32_t kMagicInput = 0x49334653u;
constexpr std::uint32_t kMagicSum = 0x59334653u;
constexpr std::uint32_t kMagicCosa = 0x47334653u;
constexpr std::uint32_t kMagicAim = 0x41334653u;
constexpr std::uint32_t kMagicPuppet = 0x50334653u;
constexpr std::uint32_t kMagicNpc = 0x58334653u;
constexpr std::uint32_t kMagicPick = 0x5a334653u;
constexpr std::uint32_t kMagicMapInfo = 0x4d334653u;
constexpr std::uint32_t kMagicMapWant = 0x56334653u;
constexpr std::uint32_t kMagicMapChunk = 0x4e334653u;
constexpr std::uint32_t kMagicInReq = 0x51334653u;
constexpr std::uint32_t kMagicFin = 0x45334653u;
constexpr std::uint32_t kMagicMarca = 0x44334653u;
constexpr std::uint32_t kMapaMax = 8u * 1024u * 1024u;
constexpr int kMaxParts = 32;
constexpr int kChunk = 1200;
constexpr int kMaxPlayers = 6;

inline bool& modoMarionetasN() { static bool b = false; return b; }
inline int maxJugadores() {
  static const bool mj = std::getenv("SF3O_MINIJUEGO") != nullptr;
  if ((modoMarionetasN() || mj) && !std::getenv("SF3O_MAX_JUGADORES")) return kMaxPlayers;
  static const int m = [] {
    if (const char* v = std::getenv("SF3O_MAX_JUGADORES")) return std::clamp(std::atoi(v), 2, kMaxPlayers);
    return std::getenv("SF3O_EXPERIMENTAL_N") ? kMaxPlayers : 2; }();
  return m;
}
constexpr int kPortFirst = 27960, kPortLast = 27967;

#pragma pack(push, 1)
struct PoseHeader {
  std::uint32_t magic;
  std::uint16_t version;
  std::uint16_t nparts;
  std::uint32_t player;
  std::uint32_t seq;
  char model[16];
  char mission[16];
  std::uint32_t present;
  char name[16];
};
#pragma pack(pop)

#pragma pack(push, 1)
struct AimMsg { std::uint32_t magic, from, target, seq; };
struct HitMsg {
  std::uint32_t magic;
  std::uint32_t shooter, target, seq;
  std::int32_t damage;
  float pos[3], dir[3];
  std::int32_t codigo;
  std::int32_t arma;
};
constexpr int kHitMsgSinCodigo = int(sizeof(HitMsg)) - 8;
#pragma pack(pop)

#pragma pack(push, 1)
struct CosaMsg {
  std::uint32_t magic, from, seq;
  std::int32_t cosa, indice, tipo;
  std::int32_t hayD, d[3], hayP, p[3];
  std::int32_t clase, dano, zona, directo, codigo;
  char mission[16];
};
struct BoomMsg {
  std::uint32_t magic, shooter, seq;
  std::int32_t type, kind, extra;
  std::int32_t pos[3];
  char mission[16];
};
#pragma pack(pop)

#pragma pack(push, 1)
struct FinMsg {
  std::uint32_t magic, from; std::uint32_t start; std::uint8_t tipo, porque, equipo, n, gana, res[3];
  std::uint32_t ids[6]; std::uint16_t bajas[6], muertes[6];
};
#pragma pack(pop)

#pragma pack(push, 1)
struct CfgMsg {
  std::uint32_t magic;
  std::uint32_t from, seq;
  std::uint8_t arena, type, diff, kills;
  std::int16_t damage;
  std::uint16_t start;
  char name[16];
};
struct KillMsg {
  std::uint32_t magic;
  std::uint32_t victim, killer, seq;
  char name[16];
  std::uint8_t arma, modo, res[2];
};
constexpr int kKillMsgSinArma = int(sizeof(KillMsg)) - 4;
#pragma pack(pop)

#pragma pack(push, 1)
struct QueryMsg { std::uint32_t magic, from; std::uint32_t t; };
constexpr int kQueryMsgSinT = 8;
struct RoomMsg {
  std::uint32_t magic, host;
  char name[16];
  std::uint8_t map, players, max, playing;

  std::uint8_t modo, kills, vidas, tiempo, blindaje, respawn, opciones, idioma;
  std::uint32_t t;
};
constexpr int kRoomMsgSinReglas = 28;
struct JoinMsg {
  std::uint32_t magic, from, seq;
  char name[16];
  std::uint8_t skin, team, ready, leave;
  std::uint8_t equipo, mapa[3];
};
struct RoomPlayer {
  std::uint32_t id;
  char name[16];
  std::uint8_t skin, team, ready, equipo;
  std::uint32_t ip;
  std::uint16_t port, pad2;
};
struct StateMsg {
  std::uint32_t magic, host, seq;
  std::uint8_t map, headshots, kills, n;
  std::uint16_t health;
  std::uint16_t start;
  std::uint8_t type, diff, equipos, ffPct;

  RoomPlayer p[kMaxPlayers];
  std::uint8_t cuenta, pad4[3];

  std::uint8_t modo, blindaje, tiempo, vidas, municion, respawn, barra, pad5;
  std::uint64_t armas;
  std::uint64_t especiales;
};
#pragma pack(pop)

struct FoundRoom { RoomMsg r{}; sockaddr_in addr{}; double when = 0; bool reglas = false; float eco[8] = {-1, -1, -1, -1, -1, -1, -1, -1}; int necos = 0;
  int ping() const { float m = -1; for (float e : eco) if (e >= 0 && (m < 0 || e < m)) m = e; return m < 0 ? -1 : int(m + 0.5f); } };

#pragma pack(push, 1)
struct ChunkMsg { std::uint32_t magic, from, id, idx, total, size; std::uint16_t len; };
struct WantMsg { std::uint32_t magic, from, id; std::uint8_t loaded, n; std::uint16_t pad; std::uint32_t idx[64]; };
struct PadIn { std::uint16_t buttons; std::uint8_t sticks[4]; };
struct InputMsg { std::uint32_t magic, from, frame; std::uint8_t n, pad[3]; PadIn in[16]; };
struct InReqMsg { std::uint32_t magic, from, to, frame; };
struct SumMsg { std::uint32_t magic, from, frame; std::uint64_t sum; };
struct MapInfoMsg { std::uint32_t magic, from; std::uint64_t hash; std::uint32_t size; std::uint8_t map, pad[3]; };
struct MapWantMsg { std::uint32_t magic, from; std::uint64_t hash; std::uint32_t n, idx[48]; };
struct MapChunkMsg { std::uint32_t magic, from; std::uint64_t hash; std::uint32_t idx, total, size, len; };

struct PuppetMsg { std::uint32_t magic, from, seq, frame; std::int32_t pos[3], heading, pitch, hp; std::uint16_t buttons; std::uint8_t sticks[4]; std::uint8_t ch, arma;
                   std::uint32_t armas[2], municion; std::int32_t blindaje;
                   std::int32_t apunta[5]; std::uint8_t armaVista, fraseId, fraseSeq, pad2;
                   std::uint32_t cabeza;
                   std::uint16_t disparos, pad3;
                   std::uint16_t recog[4]; std::uint8_t recogSeq[4], recogTipo[4]; };
#pragma pack(pop)

#pragma pack(push, 1)
struct NpcHeader { std::uint32_t magic, from, seq; char mission[16]; };
struct PickMsg { std::uint32_t magic, from; std::uint16_t id, nada; };
struct MarcaMsg { std::uint32_t magic, from, start; std::uint8_t n, res[3]; std::uint32_t ids[6]; std::uint16_t v[6][2]; };
#pragma pack(pop)
struct Remote {
  PoseHeader h{};
  std::vector<float> parts;
  double when = 0;

  std::vector<float> prev;
  std::uint32_t prev_present = 0;
  double prev_when = 0;

  bool hayArma = false; char arma[16]{}; std::array<float, 12> armaXf{}; std::uint8_t armaFlags = 0;
  std::uint8_t armaShots = 0;
};

class Vistos {
  struct V { std::uint32_t alto = 0; std::uint64_t bits = 0; };
  std::map<std::uint32_t, V> v_;
 public:
  bool nuevo(std::uint32_t id, std::uint32_t seq) {
    auto [it, primero] = v_.try_emplace(id); V& v = it->second; if (primero) { v = {seq, 1u}; return true; }
    const std::int32_t d = std::int32_t(seq - v.alto);
    if (d > 0) { v.bits = d < 64 ? (v.bits << d) | 1u : 1u; v.alto = seq; return true; }
    if (d <= -64) return false;
    const std::uint64_t b = 1ull << -d; if (v.bits & b) return false; v.bits |= b; return true; }
  void limpia() { v_.clear(); }
};

class Net {
 public:

  bool open(std::FILE* log, int iniPort = 27960, const std::string& iniDest = "") {
    log_ = log;
#ifdef _WIN32
    WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return false;
#endif
    const char* pe = std::getenv("SF3O_PUERTO");
    int port = pe ? std::atoi(pe) : iniPort;
    s_ = socket(AF_INET, SOCK_DGRAM, 0);
    if (s_ == SF3O_BAD) return false;

    for (int tries = 0;; ++tries) {
      sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons(std::uint16_t(port));
      if (bind(s_, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0) break;
      if (pe || tries >= kPortLast - kPortFirst) { if (log_) std::fprintf(log_, "multijugador: no se pudo abrir el puerto %d\n", port); return false; }
      ++port;
    }
    port_ = port;
    { int yes = 1; setsockopt(s_, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&yes), sizeof yes); }
#ifdef _WIN32
    u_long nb = 1; ioctlsocket(s_, FIONBIO, &nb);

    { BOOL no = FALSE; DWORD by = 0; WSAIoctl(s_, _WSAIOW(IOC_VENDOR, 12), &no, sizeof no, nullptr, 0, &by, nullptr, nullptr); }
#else
    fcntl(s_, F_SETFL, fcntl(s_, F_GETFL, 0) | O_NONBLOCK);
#endif
    if (const char* d = std::getenv("SF3O_DESTINO") ? std::getenv("SF3O_DESTINO") : (iniDest.empty() ? nullptr : iniDest.c_str())) {
      std::string all = d; std::size_t p = 0;
      while (p <= all.size()) {
        auto q = all.find(',', p); if (q == std::string::npos) q = all.size();
        const std::string one = all.substr(p, q - p); p = q + 1;
        const auto c = one.rfind(':'); if (c == std::string::npos) continue;
        sockaddr_in t{}; t.sin_family = AF_INET; t.sin_port = htons(std::uint16_t(std::atoi(one.substr(c + 1).c_str())));
        addrinfo hints{}, *res = nullptr; hints.ai_family = AF_INET; hints.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(one.substr(0, c).c_str(), nullptr, &hints, &res) == 0 && res) {
          t.sin_addr = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr; freeaddrinfo(res); extra_.push_back(t);
        }
      }
    }
    me_ = std::uint32_t(std::chrono::steady_clock::now().time_since_epoch().count()) ^ std::uint32_t(port * 2654435761u);
    if (log_) std::fprintf(log_, "multijugador: puerto %d, %zu direcciones fijas, id %08x\n", port, extra_.size(), me_);
    ok_ = true;
    return true;
  }

  bool cambiaPuerto(int puerto, const std::string& iniDest) {
    if (!ok_ || mode() != Mode::None || std::getenv("SF3O_PUERTO")) return false;
    if (puerto == port_) return true;
    const auto s = s_; const auto id = me_; const int p = port_; const auto ex = extra_; extra_.clear();
    const bool bien = open(log_, puerto, iniDest); me_ = id;
    if (!bien) { s_ = s; port_ = p; extra_ = ex; ok_ = true; return false; }
#ifdef _WIN32
    closesocket(s);
#else
    ::close(s);
#endif
    return true;
  }
  bool ok() const { return ok_; }
  void sendPose(const std::string& model, const std::string& mission, const std::vector<std::array<float, 12>>& parts, std::uint32_t present,
                const std::string& arma = std::string(), const std::array<float, 12>* armaXf = nullptr, std::uint8_t armaFlags = 0, std::uint8_t armaShots = 0) {
    if (!ok_ || peers_.empty()) return;
    std::vector<unsigned char> buf(sizeof(PoseHeader) + parts.size() * 12 * sizeof(float) + (armaXf ? 64u : 0u));
    if (armaXf) { char nm[16]{}; std::strncpy(nm, arma.c_str(), 14); nm[14] = char(armaShots); nm[15] = char(armaFlags); std::memcpy(buf.data() + sizeof(PoseHeader) + parts.size() * 48, nm, 16); std::memcpy(buf.data() + sizeof(PoseHeader) + parts.size() * 48 + 16, armaXf->data(), 48); }
    PoseHeader h{}; h.magic = kMagic; h.version = 2; h.nparts = std::uint16_t(parts.size()); h.player = me_; h.seq = ++seq_; h.present = (oculto_.load() ? 0u : present) | estado_bits_ | (arde_ ? 0x20000000u : 0u);
    std::strncpy(h.model, model.c_str(), sizeof h.model - 1); std::strncpy(h.name, name_.c_str(), sizeof h.name - 1); std::strncpy(h.mission, mission.c_str(), sizeof h.mission - 1);
    std::memcpy(buf.data(), &h, sizeof h);
    for (std::size_t k = 0; k < parts.size(); ++k) std::memcpy(buf.data() + sizeof h + k * 48, parts[k].data(), 48);
    for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(buf.data()), int(buf.size()), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p);
  }

  void sendAim(std::uint32_t target) {
    if (!ok_) return;
    AimMsg m{}; m.magic = kMagicAim; m.from = me_; m.target = target; m.seq = ++aim_seq_;
    for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p);
  }
  double aimedAtMe() const { return aim_me_t_; }
  void sendCosa(CosaMsg m, const std::string& mission) {
    if (!ok_) return;
    m.magic = kMagicCosa; m.from = me_; m.seq = ++cosa_seq_; std::memset(m.mission, 0, sizeof m.mission); std::strncpy(m.mission, mission.c_str(), sizeof m.mission - 1);
    for (int r = 0; r < 2; ++r) for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p);
  }
  std::vector<CosaMsg> takeCosas() { std::vector<CosaMsg> v; v.swap(cosas_); return v; }
  void sendHit(std::uint32_t target, int damage, const double pos[3], const double dir[3], int codigo = 0, int arma = 0) {
    if (!ok_) return;
    HitMsg m{}; m.magic = kMagicHit; m.shooter = me_; m.target = target; m.seq = ++hit_seq_; m.damage = damage; m.codigo = codigo; m.arma = arma;
    for (int i = 0; i < 3; ++i) { m.pos[i] = float(pos[i]); m.dir[i] = float(dir[i]); }
    for (int rep = 0; rep < 3; ++rep)
      for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p);
    if (log_) std::fprintf(log_, "multijugador: golpe a %08x (%d)\n", target, damage);
  }

  void sendBoom(int type, int kind, int extra, const std::int32_t pos[3], const std::string& mission) {
    if (!ok_) return;
    BoomMsg m{}; m.magic = kMagicBoom; m.shooter = me_; m.seq = ++boom_seq_; m.type = type; m.kind = kind; m.extra = extra;
    for (int i = 0; i < 3; ++i) m.pos[i] = pos[i];
    std::strncpy(m.mission, mission.c_str(), sizeof m.mission - 1);
    for (int rep = 0; rep < 3; ++rep)
      for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p);
    if (log_) std::fprintf(log_, "multijugador: mi explosion (tipo %d, clase %d) en %d %d %d\n", type, kind, int(pos[0]), int(pos[1]), int(pos[2]));
  }
  std::vector<BoomMsg> takeBooms() { std::vector<BoomMsg> v; v.swap(booms_); return v; }

  void sendCfg(CfgMsg m) {
    if (!ok_) return;
    m.magic = kMagicCfg; m.from = me_; m.seq = ++cfg_seq_;
    std::strncpy(m.name, name_.c_str(), sizeof m.name - 1);
    for (int rep = 0; rep < 2; ++rep)
      for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p);
  }
  bool takeCfg(CfgMsg& out) { if (!cfg_new_) return false; cfg_new_ = false; out = cfg_; return true; }
  void sendKill(std::uint32_t killer, int arma = 0, int modo = 0) {
    if (!ok_) return;
    KillMsg m{}; m.magic = kMagicKill; m.victim = me_; m.killer = killer; m.seq = ++kill_seq_; m.arma = std::uint8_t(arma); m.modo = std::uint8_t(modo);
    std::strncpy(m.name, name_.c_str(), sizeof m.name - 1);
    for (int rep = 0; rep < 3; ++rep)
      for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p);
  }

  void sendNpc(const std::string& mission, const std::vector<char>& d) {
    if (!ok_ || peers_.empty()) return; NpcHeader h{}; h.magic = kMagicNpc; h.from = me_; h.seq = ++npc_seq_; std::strncpy(h.mission, mission.c_str(), sizeof h.mission - 1);
    std::vector<char> b(sizeof h + d.size()); std::memcpy(b.data(), &h, sizeof h); if (!d.empty()) std::memcpy(b.data() + sizeof h, d.data(), d.size());
    for (const auto& p : peers_) sendto(s_, b.data(), int(b.size()), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p); }
  bool takeNpc(const std::string& mission, std::vector<char>& d) { if (!npc_hay_ || npc_mis_ != mission) return false; npc_hay_ = false; d.swap(npc_d_); return true; }

  void marcaMira() { if (marca_start_ != std::uint32_t(state_.start)) { marca_start_ = std::uint32_t(state_.start); marcas_.clear(); } }
  void marcasFuera() { marcas_.clear(); }
  void marca(std::uint32_t quien, int que) { marcaMira(); ++marcas_[me_][quien][std::size_t(que)]; marca_t_ = -1e9; }
  void sendMarca(double now) { marcaMira(); if (!ok_ || peers_.empty() || now - marca_t_ < 0.4) return; marca_t_ = now; const auto it = marcas_.find(me_); if (it == marcas_.end()) return;
    MarcaMsg m{}; m.magic = kMagicMarca; m.from = me_; m.start = marca_start_; for (const auto& [id, v] : it->second) if (m.n < 6) { m.ids[m.n] = id; m.v[m.n][0] = v[0]; m.v[m.n][1] = v[1]; ++m.n; }
    for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p); }
  std::array<int, 3> marcaDe(std::uint32_t id) { marcaMira(); std::array<int, 3> r{};
    for (const auto& [de, t] : marcas_) for (const auto& [quien, v] : t) { if (de == id) r[0] += v[0]; if (quien == id) { r[1] += v[0]; r[2] += v[1]; } } return r; }
  void sendPick(std::uint16_t id) { if (!ok_) return; PickMsg m{kMagicPick, me_, id, 0}; for (int rep = 0; rep < 2; ++rep) for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p); }
  std::vector<std::pair<std::uint16_t, std::uint32_t>> takePicks() { std::vector<std::pair<std::uint16_t, std::uint32_t>> v; v.swap(picks_); return v; }

  void ponNpc(std::uint32_t id, const std::string& model, const std::string& mission, const std::vector<std::array<float, 12>>& pz, std::uint32_t present, const std::string& arma, const std::array<float, 12>& armaXf, double now) {
    auto& r = remotes_[id]; if (r.when > 0 && now - r.when < 0.004) return;
    if (r.when > 0 && r.parts.size() == pz.size() * 12u) { r.prev = r.parts; r.prev_present = r.h.present; r.prev_when = r.when; } else { r.prev.clear(); r.prev_when = 0; }
    r.h = PoseHeader{}; r.h.magic = kMagic; r.h.version = 2; r.h.nparts = std::uint16_t(pz.size()); r.h.player = id; r.h.present = present;
    std::strncpy(r.h.model, model.c_str(), sizeof r.h.model - 1); std::strncpy(r.h.mission, mission.c_str(), sizeof r.h.mission - 1);
    r.parts.resize(pz.size() * 12u); for (std::size_t k = 0; k < pz.size(); ++k) std::memcpy(r.parts.data() + k * 12u, pz[k].data(), 48);
    r.hayArma = true; std::memset(r.arma, 0, sizeof r.arma); std::strncpy(r.arma, arma.c_str(), 14); r.armaXf = armaXf; r.armaFlags = 0; r.armaShots = 0; r.when = now; }
  void quitaNpc(std::uint32_t id) { remotes_.erase(id); npc_hay_ = false; npc_ult_ = 0; }
  std::vector<KillMsg> takeKills() { std::vector<KillMsg> v; v.swap(kills_); return v; }
  void sendPuppet(PuppetMsg m) {
    if (!ok_) return;
    m.magic = kMagicPuppet; m.from = me_; m.seq = ++pup_seq_;
    for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p);
  }
  struct PuppetIn { PuppetMsg m; double when = 0; };
  const std::map<std::uint32_t, PuppetIn>& puppets() const { return puppets_; }
  const std::string& name() const { return name_; }
  std::string nameOf(std::uint32_t id) const {
    if (id == me_) return name_;
    if (auto it = names_.find(id); it != names_.end()) return it->second;
    for (int i = 0; i < state_.n && i < kMaxPlayers; ++i) if (state_.p[i].id == id) return std::string(state_.p[i].name, strnlen(state_.p[i].name, sizeof state_.p[i].name));
    return "?";
  }

  std::vector<std::string> present(double now) const {
    std::vector<std::string> v;
    for (const auto& [id, t] : heard_) if (now - t < 3.0) v.push_back(nameOf(id));
    return v;
  }

  std::vector<HitMsg> takeHits() { std::vector<HitMsg> v; v.swap(hits_); return v; }
  std::uint32_t me() const { return me_; }

  void poll(double now) {
    if (!ok_) return;
    unsigned char buf[2048]; int raros = 0;
    for (;;) {
      sockaddr_in from{};
#ifdef _WIN32
      int fl = sizeof from;
#else
      socklen_t fl = sizeof from;
#endif
      const int n = int(recvfrom(s_, reinterpret_cast<char*>(buf), sizeof buf, 0, reinterpret_cast<sockaddr*>(&from), &fl));
      if (n < 0) {
#ifdef _WIN32
        const int er = WSAGetLastError(); if ((er == WSAEMSGSIZE || er == WSAECONNRESET) && ++raros < 64) continue;
#endif
        break; }
      if (n < 4) continue;
      std::uint32_t mg; std::memcpy(&mg, buf, 4);
      if (lobbyPacket(mg, buf, n, from, now)) continue;
      if (mg == kMagicCfg && n >= int(sizeof(CfgMsg))) {
        CfgMsg m; std::memcpy(&m, buf, sizeof m);
        if (deSala(m.from) && cfg_seen_.nuevo(m.from, m.seq)) {
          cfg_ = m; cfg_new_ = true;
          names_[m.from] = std::string(m.name, strnlen(m.name, sizeof m.name)); heard_[m.from] = now;
          if (log_) std::fprintf(log_, "multijugador: condiciones de %.16s (mapa %d tipo %d dificultad %d dano %d muertes %d empezar %d)\n", m.name, m.arena, m.type, m.diff, m.damage, m.kills, m.start);
        }
        continue;
      }
      if (mg == kMagicKill && n >= kKillMsgSinArma) {
        KillMsg m{}; std::memcpy(&m, buf, std::min<std::size_t>(sizeof m, std::size_t(n)));
        if (deSala(m.victim) && kill_seen_.nuevo(m.victim, m.seq)) {
          if (kills_.size() < 64) kills_.push_back(m); kill_t_[m.victim] = now;
          names_[m.victim] = std::string(m.name, strnlen(m.name, sizeof m.name));
          if (log_) std::fprintf(log_, "multijugador: %.16s muerto por %08x\n", m.name, m.killer);
        }
        continue;
      }
      if (mg == kMagicNpc && n >= int(sizeof(NpcHeader))) {
        NpcHeader h; std::memcpy(&h, buf, sizeof h);
        if (h.from != me_ && !isHost() && state_.n > 0 && h.from == state_.p[0].id && (npc_ult_ == 0 || std::int32_t(h.seq - npc_ult_) > 0 || now - npc_t_ > 3.0)) {
          npc_ult_ = h.seq; npc_t_ = now; npc_hay_ = true; npc_mis_.assign(h.mission, strnlen(h.mission, sizeof h.mission)); npc_d_.assign(reinterpret_cast<const char*>(buf) + sizeof h, reinterpret_cast<const char*>(buf) + n); }
        continue;
      }
      if (mg == kMagicPick && n >= int(sizeof(PickMsg))) {
        PickMsg m; std::memcpy(&m, buf, sizeof m); if (m.from != me_ && isHost() && picks_.size() < 32) for (int i = 0; i < state_.n && i < kMaxPlayers; ++i) if (state_.p[i].id == m.from) { picks_.push_back({m.id, m.from}); break; }
        continue;
      }
      if (mg == kMagicMarca && n >= int(sizeof(MarcaMsg))) {
        MarcaMsg m; std::memcpy(&m, buf, sizeof m); marcaMira();
        if (m.from != me_ && m.n <= 6 && m.start == marca_start_) for (int i = 0; i < state_.n && i < kMaxPlayers; ++i) if (state_.p[i].id == m.from) { auto& t = marcas_[m.from];
          for (int k = 0; k < m.n; ++k) { auto& v = t[m.ids[k]]; v[0] = std::max(v[0], m.v[k][0]); if (state_.p[0].id == m.from) v[1] = std::max(v[1], m.v[k][1]); } break; }
        continue;
      }
      if (mg == kMagicFin && n >= int(sizeof(FinMsg))) {
        FinMsg m; std::memcpy(&m, buf, sizeof m); if (!isHost() && state_.n > 0 && m.from == state_.p[0].id && m.start == state_.start && m.n <= 6) { fin_ = m; fin_hay_ = true; }
        continue;
      }
      if (mg == kMagicPuppet && n >= int(sizeof(PuppetMsg))) {
        PuppetMsg m; std::memcpy(&m, buf, sizeof m);
        if (deSala(m.from)) { auto& q = puppets_[m.from]; if (q.when <= 0 || std::int32_t(m.seq - q.m.seq) > 0) { q.m = m; q.when = now; heard_[m.from] = now; } }
        continue;
      }
      if (mg == kMagicBoom && n >= int(sizeof(BoomMsg))) {
        BoomMsg m; std::memcpy(&m, buf, sizeof m);
        if (deSala(m.shooter) && boom_seen_.nuevo(m.shooter, m.seq)) { if (booms_.size() < 16) booms_.push_back(m); if (log_) std::fprintf(log_, "multijugador: explosion de %08x (tipo %d) en %d %d %d\n", m.shooter, int(m.type), int(m.pos[0]), int(m.pos[1]), int(m.pos[2])); }
        continue;
      }
      if (mg == kMagicCosa && n >= int(sizeof(CosaMsg))) {
        CosaMsg m; std::memcpy(&m, buf, sizeof m); const std::uint64_t k = (std::uint64_t(m.from) << 32) | m.seq;
        if (deSala(m.from) && !cosa_seen_.count(k)) { cosa_seen_.insert(k); cosa_seen_q_.push_back(k); if (cosa_seen_q_.size() > 512) { cosa_seen_.erase(cosa_seen_q_.front()); cosa_seen_q_.pop_front(); }
          if (cosas_.size() < 64) cosas_.push_back(m); }
        continue;
      }
      if (mg == kMagicAim && n >= int(sizeof(AimMsg))) { AimMsg m; std::memcpy(&m, buf, sizeof m); if (m.target == me_ && deSala(m.from)) aim_me_t_ = now; continue; }
      if (mg == kMagicHit && n >= kHitMsgSinCodigo) {
        HitMsg m{}; std::memcpy(&m, buf, std::min<std::size_t>(sizeof m, std::size_t(n)));
        if (m.target == me_ && deSala(m.shooter) && hit_seen_.nuevo(m.shooter, m.seq)) { if (hits_.size() < 64) hits_.push_back(m); if (log_) std::fprintf(log_, "multijugador: me dio %08x (%d)\n", m.shooter, m.damage); }
        continue;
      }
      if (n < int(sizeof(PoseHeader))) continue;
      PoseHeader h; std::memcpy(&h, buf, sizeof h);
      if (h.magic != kMagic || h.version != 2 || !deSala(h.player) || h.nparts > kMaxParts || n < int(sizeof h + h.nparts * 48u)) continue;
      if (bool mal = false; true) { float v = 0; for (std::size_t k = 0; k < h.nparts * 12u && !mal; ++k) { std::memcpy(&v, buf + sizeof h + k * 4u, 4); mal = !std::isfinite(v) || std::fabs(v) > 1e6f; } if (mal) continue; }
      auto& r = remotes_[h.player];
      if (r.when > 0 && std::int32_t(h.seq - r.h.seq) <= 0) continue;
      if (r.when > 0 && r.h.nparts == h.nparts) { r.prev = r.parts; r.prev_present = r.h.present; r.prev_when = r.when; } else { r.prev.clear(); r.prev_when = 0; }
      r.h = h; r.parts.assign(h.nparts * 12u, 0.f);
      std::memcpy(r.parts.data(), buf + sizeof h, h.nparts * 48u);

      if (!r.prev.empty() && (r.prev_present & 1u) && (h.present & 1u) && r.prev.size() >= 12u) {
        const float dx = r.parts[9] - r.prev[9], dy = r.parts[10] - r.prev[10], dz = r.parts[11] - r.prev[11];
        if (dx * dx + dy * dy + dz * dz > 400.f * 400.f && !std::getenv("SF3O_MJ_SALTO_INTERPOLADO")) { r.prev.clear(); r.prev_when = 0; if (log_) std::fprintf(log_, "multijugador: %08x salta %.0f (sin interpolar)\n", h.player, std::sqrt(dx * dx + dy * dy + dz * dz)); }
      }
      r.hayArma = n >= int(sizeof h + h.nparts * 48u + 64u);
      if (r.hayArma) { std::memcpy(r.arma, buf + sizeof h + h.nparts * 48u, 16); r.armaFlags = std::uint8_t(r.arma[15]); r.armaShots = std::uint8_t(r.arma[14]); r.arma[14] = 0; r.arma[15] = 0; std::memcpy(r.armaXf.data(), buf + sizeof h + h.nparts * 48u + 16, 48); }
      if (!seen_.count(h.player) && log_) std::fprintf(log_, "multijugador: llega %.16s (%08x, %s en %s)\n", h.name, h.player, h.model, h.mission);
      seen_[h.player] = true;
      r.when = now;
      names_[h.player] = std::string(h.name, strnlen(h.name, sizeof h.name)); heard_[h.player] = now;
    }
  }
  const std::map<std::uint32_t, Remote>& remotes() const { return remotes_; }
  void setName(const std::string& n) { name_ = n; }
  int port() const { return port_; }

  void stateSend(std::vector<char> data) {
    st_out_ = std::move(data); st_id_ = ++st_seq_ ^ (me_ << 8); st_total_ = std::uint32_t((st_out_.size() + kChunk - 1) / kChunk);
    st_next_ = 0; st_peer_loaded_ = false; st_loaded_ids_.clear();
    if (log_) std::fprintf(log_, "multijugador: estado de inicio %zu bytes, %u trozos\n", st_out_.size(), st_total_);
  }
  bool stateLoadedByPeer() const { return st_peer_loaded_; }

  bool stateLoadedByAll() const { int n = 0; for (const auto& [id, m] : members_) if (st_loaded_ids_.count(id)) ++n; return n >= int(members_.size()) && n > 0; }
  void stateTick() {
    if (st_out_.empty() || peers_.empty()) return;
    for (int k = 0; k < 12 && st_next_ < st_total_; ++k) sendChunk(st_next_++);
  }
  bool stateComplete() const { return st_in_total_ > 0 && st_have_ == st_in_total_; }
  std::vector<char> takeState() { std::vector<char> v; v.swap(st_in_); st_in_total_ = 0; st_have_ = 0; st_got_.clear(); return v; }
  void stateWantTick(double now) {
    if (st_in_total_ == 0 || stateComplete() || now - want_t_ < 0.15) return;
    want_t_ = now;
    if (log_ && now - want_log_t_ > 2.0) { want_log_t_ = now; std::fprintf(log_, "multijugador: estado de inicio: %u de %u trozos\n", st_have_, st_in_total_); }
    WantMsg w{}; w.magic = kMagicWant; w.from = me_; w.id = st_in_id_;
    for (std::uint32_t i = 0; i < st_in_total_ && w.n < 64; ++i) if (!st_got_[i]) w.idx[w.n++] = i;
    sendToHost(&w, sizeof w);
  }
  void stateSayLoaded() { WantMsg w{}; w.magic = kMagicWant; w.from = me_; w.id = st_in_id_; w.loaded = 1; for (int r = 0; r < 3; ++r) sendToHost(&w, sizeof w); }
  bool stateIncoming() const { return st_in_total_ > 0; }
  double stateProgress() const { return st_in_total_ ? double(st_have_) / double(st_in_total_) : 0.0; }

  void inputsReset() { in_remote_.clear(); in_local_.clear(); sums_remote_.clear(); in_by_.clear(); }

  std::vector<std::uint32_t> seats() const { std::vector<std::uint32_t> v; for (int i = 0; i < state_.n && i < kMaxPlayers; ++i) v.push_back(state_.p[i].id); return v; }
  std::uint32_t myId() const { return me_; }
  bool inputFrom(std::uint32_t from, std::uint32_t frame, PadIn& out) const {
    auto a = in_by_.find(from); if (a == in_by_.end()) return false;
    auto it = a->second.find(frame); if (it == a->second.end()) return false; out = it->second; return true;
  }
  void inputLocal(std::uint32_t frame, const PadIn& p) {
    in_local_[frame] = p;
    InputMsg m{}; m.magic = kMagicInput; m.from = me_; m.frame = frame;
    for (std::uint32_t k = 0; k < 16 && k <= frame; ++k) { auto it = in_local_.find(frame - k); if (it == in_local_.end()) break; m.in[k] = it->second; m.n = std::uint8_t(k + 1); }
    for (const auto& a : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a);
    if (in_local_.size() > 1500) in_local_.erase(in_local_.begin());
  }
  bool inputLocalGet(std::uint32_t frame, PadIn& out) const { auto it = in_local_.find(frame); if (it == in_local_.end()) return false; out = it->second; return true; }
  void inputResend(std::uint32_t frame) { if (in_local_.count(frame)) { const PadIn p = in_local_.at(frame); inputLocal(frame, p); } }

  void inputPide(std::uint32_t id, std::uint32_t frame) { InReqMsg m{kMagicInReq, me_, id, frame}; for (const auto& a : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a); }
  void inputResponde(std::uint32_t frame, const sockaddr_in& a) {
    if (in_local_.empty() || frame > in_local_.rbegin()->first) return;
    for (int v = 0; v < 4; ++v, frame += 16) {
      const std::uint32_t f = std::min(frame + 15u, in_local_.rbegin()->first); if (f < frame) break;
      InputMsg m{}; m.magic = kMagicInput; m.from = me_; m.frame = f;
      for (std::uint32_t k = 0; k < 16 && k <= f; ++k) { auto it = in_local_.find(f - k); if (it == in_local_.end()) break; m.in[k] = it->second; m.n = std::uint8_t(k + 1); }
      if (m.n) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a); } }
  std::uint32_t inputUltimo(std::uint32_t from) const { auto a = in_by_.find(from); return a == in_by_.end() || a->second.empty() ? 0u : a->second.rbegin()->first; }
  bool inputRemote(std::uint32_t frame, PadIn& out) const {
    auto it = in_remote_.find(frame); if (it == in_remote_.end()) return false; out = it->second; return true;
  }
  void dropRemoteBefore(std::uint32_t frame) {
    while (!in_remote_.empty() && in_remote_.begin()->first + 300 < frame) in_remote_.erase(in_remote_.begin());
    for (auto& [id, mp] : in_by_) while (!mp.empty() && mp.begin()->first + 300 < frame) mp.erase(mp.begin());
  }
  void sendSum(std::uint32_t frame, std::uint64_t sum) {
    SumMsg m{kMagicSum, me_, frame, sum};
    for (int r = 0; r < 2; ++r) for (const auto& a : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a);
  }

  std::map<std::uint32_t, std::uint64_t> takeSums(std::uint32_t frame) { std::map<std::uint32_t, std::uint64_t> r; auto it = sums_by_.find(frame); if (it != sums_by_.end()) { r = it->second; sums_by_.erase(it); } sums_remote_.erase(frame); return r; }
  bool remoteSum(std::uint32_t frame, std::uint64_t& sum) { auto it = sums_remote_.find(frame); if (it == sums_remote_.end()) return false; sum = it->second; sums_remote_.erase(it); return true; }
  double lastHeardPeer() const { return last_peer_rx_; }

  static std::uint32_t mapaMarca(std::uint64_t h) { if (!h) return 0u; const auto v = std::uint32_t((h ^ (h >> 24) ^ (h >> 48)) & 0xffffffu); return v ? v : 1u; }
  void mapaPon(int map, std::uint64_t hash, std::vector<char> data) { mp_map_ = map; mp_hash_ = hash; mp_data_ = std::move(data); }
  int mapaFaltan() const { int n = 0; if (mode_ == Mode::Host && mp_hash_) for (const auto& [id, m] : members_) if (m.mapa != mapaMarca(mp_hash_)) ++n; return n; }
  bool mapaInfo(int& map, std::uint64_t& hash, std::uint32_t& size) const { if (mode_ != Mode::Member || !mi_ok_) return false; map = mi_map_; hash = mi_hash_; size = mi_size_; return true; }
  void mapaTengo(std::uint64_t hash) { mapa_tengo_ = mapaMarca(hash); }
  void mapaPide(std::uint64_t hash, std::uint32_t size, double now) {
    if (size == 0 || size > kMapaMax) return;
    if (mr_hash_ != hash) { mr_hash_ = hash; mr_data_.assign(size, 0); mr_tiene_.assign((size + kChunk - 1) / kChunk, 0); mr_n_ = 0; mr_pedidos_ = 0; mr_t_ = -10; mr_tanda_ = 0; mr_ven_ = 8; }
    if (mr_n_ >= mr_tiene_.size()) return;

    if (mr_tanda_ > 0) {
      const int llegados = mr_tanda_ - mr_pedidos_;
      if (mr_pedidos_ > 0 && (llegados > 0 ? now - mr_rx_ < 0.2 : now - mr_t_ < 0.7)) return;
      if (llegados * 3 >= mr_tanda_ * 2) mr_ven_ = std::min(48, mr_ven_ + 8); else mr_ven_ = std::max(2, mr_ven_ / 2);
    }
    MapWantMsg w{}; w.magic = kMagicMapWant; w.from = me_; w.hash = hash;
    for (std::uint32_t i = 0; i < mr_tiene_.size() && w.n < std::uint32_t(mr_ven_); ++i) if (!mr_tiene_[i]) w.idx[w.n++] = i;
    mr_pedidos_ = mr_tanda_ = int(w.n); mr_t_ = now; sendToHost(&w, sizeof w);
  }
  int mapaDe() const { return mp_map_; }
  int mapaPct() const { return mr_tiene_.empty() ? 0 : int(100u * mr_n_ / mr_tiene_.size()); }
  bool mapaLlego(std::uint64_t hash, std::vector<char>& out) {
    if (mr_hash_ != hash || mr_tiene_.empty() || mr_n_ < mr_tiene_.size()) return false;
    out = std::move(mr_data_); mr_hash_ = 0; mr_tiene_.clear(); mr_data_.clear(); mr_n_ = 0; return true; }

  void sendFin(FinMsg m) { if (!ok_ || mode_ != Mode::Host) return; m.magic = kMagicFin; m.from = me_; m.start = state_.start; for (const auto& p : peers_) sendto(s_, reinterpret_cast<const char*>(&m), int(sizeof m), 0, reinterpret_cast<const sockaddr*>(&p), sizeof p); }
  bool takeFin(FinMsg& m) { if (!fin_hay_) return false; fin_hay_ = false; m = fin_; return true; }

  struct Mine { int skin = 0, team = 0, equipo = 0; bool ready = false; };
  struct Params { int map = 0, health = 100, kills = 10, type = 3, diff = 0; bool headshots = true, marionetas = false; bool ff = true; int ffPct = 100, nombres = 1; bool cuadro = true; int cuenta = 0;
                  int modo = 0, blindaje = 100, tiempo = 0, vidas = 0, respawn = 0; bool municion = false, barra = true; std::uint64_t armas = ~0ull, especiales = 0; };
  enum class Mode { None, Host, Joining, Member };
  Mode mode() const { return mode_; }
  bool inRoom() const { return mode_ == Mode::Host || mode_ == Mode::Member; }
  bool isHost() const { return mode_ == Mode::Host; }

  bool deSala(std::uint32_t id) const {
    if (id == me_) return false; if (!inRoom()) return !extra_.empty();
    for (int i = 0; i < state_.n && i < kMaxPlayers; ++i) if (state_.p[i].id == id) return true;
    return mode_ == Mode::Host ? members_.count(id) != 0 : !extra_.empty(); }
  void setMine(const Mine& m) { mine_ = m; }
  const Mine& mine() const { return mine_; }
  void setParams(const Params& p) { if (mode_ == Mode::Host) params_ = p; }

  Params params() const {
    if (mode_ == Mode::Host) return params_;
    Params p; p.map = state_.map; p.health = state_.health ? state_.health : 100; p.kills = state_.kills; p.headshots = (state_.headshots & 1u) != 0; p.marionetas = (state_.headshots & 2u) != 0; p.type = state_.type; p.diff = state_.diff;
    p.ff = (state_.equipos & 1u) != 0; p.nombres = (state_.equipos >> 1) & 3; p.cuadro = (state_.equipos & 8u) != 0; p.ffPct = state_.ffPct; p.cuenta = state_.cuenta;
    p.modo = state_.modo; p.blindaje = state_.blindaje; p.tiempo = state_.tiempo; p.vidas = state_.vidas; p.municion = state_.municion != 0; p.respawn = state_.respawn; p.barra = state_.barra != 0; p.armas = state_.armas; p.especiales = state_.especiales;
    return p;
  }
  const StateMsg& state() const { return state_; }
  double joinStarted() const { return join_t0_; }
  void host(double now) {
    leave(now);
    mode_ = Mode::Host; state_ = StateMsg{}; start_ = 0; members_.clear(); state_.start = 0;
    if (log_) std::fprintf(log_, "multijugador: sala creada (puerto %d)\n", port_);
    buildState(); state_t_ = 0;
  }
  bool joinAddr(const sockaddr_in& a, double now) {
    leave(now);
    host_addr_ = a; mode_ = Mode::Joining; join_t0_ = now; join_t_ = 0; state_ = StateMsg{};
    if (log_) { char b[32]; inet_ntop(AF_INET, &a.sin_addr, b, sizeof b); std::fprintf(log_, "multijugador: entrando en la sala de %s:%d\n", b, ntohs(a.sin_port)); }
    return true;
  }

  bool joinText(const std::string& t, double now) {
    std::string h = t; int p = kPortFirst;
    if (const auto c = t.rfind(':'); c != std::string::npos) { h = t.substr(0, c); p = std::atoi(t.substr(c + 1).c_str()); }
    if (h.empty() || p <= 0 || p > 65535) return false;
    addrinfo hints{}, *res = nullptr; hints.ai_family = AF_INET; hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(h.c_str(), nullptr, &hints, &res) != 0 || !res) return false;
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(std::uint16_t(p)); a.sin_addr = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr; freeaddrinfo(res);
    return joinAddr(a, now);
  }
  void leave(double) {
    if (mode_ == Mode::Member || mode_ == Mode::Joining) { for (int r = 0; r < 3; ++r) sendJoin(true); }
    if (mode_ == Mode::Host) { state_.n = 0; state_.start = 0xffff; for (int r = 0; r < 3; ++r) sendStateToAll(); }
    if (mode_ != Mode::None && log_) std::fprintf(log_, "multijugador: fuera de la sala\n");
    mode_ = Mode::None; members_.clear(); peers_.clear(); state_ = StateMsg{};
    remotes_.clear(); puppets_.clear(); hits_.clear(); kills_.clear(); booms_.clear(); cosas_.clear(); picks_.clear(); kill_t_.clear(); heard_.clear(); names_.clear(); npc_hay_ = false; npc_ult_ = 0; fin_hay_ = false; cfg_new_ = false; aim_me_t_ = -1e9; inputsReset(); sums_by_.clear();
    mi_ok_ = false; mapa_tengo_ = 0; mr_hash_ = 0; mr_data_.clear(); mr_tiene_.clear(); mr_n_ = 0; mp_map_ = -1; mp_hash_ = 0; mp_data_.clear();
  }
  void hostFin() { if (mode_ == Mode::Host) { start_ = 0; buildState(); sendStateToAll(); sendStateToAll(); } }
  void hostStart() { if (mode_ == Mode::Host) { ult_start_ = ult_start_ >= 0xfffe ? 1 : ult_start_ + 1; start_ = ult_start_; buildState(); sendStateToAll(); sendStateToAll(); } }

  std::string takeNotice() { std::string t; t.swap(notice_); return t; }

  bool takeStateArrived() { const bool r = st_arrived_; st_arrived_ = false; return r; }
  void lobbyTick(double now, bool browsing) {
    if (!ok_) return;
    if (browsing && now - query_t_ > (ver_conocidas_ ? 0.47 : 1.0)) {
      query_t_ = now;
      const QueryMsg q{kMagicQuery, me_, reloj(now)};
      std::vector<sockaddr_in> redes = redesLocales(now);
      for (int p = kPortFirst; p <= kPortLast; ++p) {
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(std::uint16_t(p));
        a.sin_addr.s_addr = htonl(INADDR_BROADCAST); sendto(s_, reinterpret_cast<const char*>(&q), int(sizeof q), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a);
        for (const auto& r : redes) { a.sin_addr = r.sin_addr; sendto(s_, reinterpret_cast<const char*>(&q), int(sizeof q), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a); }
        if (p != port_) { a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); sendto(s_, reinterpret_cast<const char*>(&q), int(sizeof q), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a); }
      }
      for (const auto& a : extra_) sendto(s_, reinterpret_cast<const char*>(&q), int(sizeof q), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a);
      if (ver_conocidas_) for (const auto& a : conocidas_) sendto(s_, reinterpret_cast<const char*>(&q), int(sizeof q), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a);
    }
    if (mode_ == Mode::Host) {
      for (auto it = members_.begin(); it != members_.end();) {
        if (now - it->second.heard > 15.0) {
          if (log_) std::fprintf(log_, "multijugador: %s se fue (sin noticias)\n", it->second.p.name); notice_ = std::string(it->second.p.name, strnlen(it->second.p.name, 16)) + " SALIO DE LA SALA"; it = members_.erase(it); } else ++it;
      }
      if (now - state_t_ > 0.25) { state_t_ = now; buildState(); sendStateToAll(); }
    } else if (mode_ == Mode::Joining || mode_ == Mode::Member) {
      if (now - join_t_ > 0.4) { join_t_ = now; sendJoin(false); }
      if (mode_ == Mode::Joining && now - join_t0_ > 6.0) { notice_ = "LA SALA NO RESPONDE"; leave(now); }
      else if (mode_ == Mode::Member && now - state_rx_ > 15.0) { notice_ = "SE PERDIO LA CONEXION CON LA SALA"; leave(now); }
    }
  }

  void setConocidas(const std::string& t) {
    conocidas_.clear(); std::size_t a = 0;
    while (a < t.size() && conocidas_.size() < 12) { auto b = t.find(',', a); if (b == std::string::npos) b = t.size(); const std::string u = t.substr(a, b - a); a = b + 1;
      const auto c = u.rfind(':'); sockaddr_in d{}; d.sin_family = AF_INET; const int p = c == std::string::npos ? kPortFirst : std::atoi(u.c_str() + c + 1);
      if (p <= 0 || p > 65535 || inet_pton(AF_INET, u.substr(0, c).c_str(), &d.sin_addr) != 1) continue;
      d.sin_port = htons(std::uint16_t(p)); conocidas_.push_back(d); }
  }
  void verConocidas(bool si) { if (si && !ver_conocidas_) query_t_ = -10; ver_conocidas_ = si; }
  std::string hostTexto() const { char b[32] = ""; inet_ntop(AF_INET, &host_addr_.sin_addr, b, sizeof b); return std::string(b) + ":" + std::to_string(ntohs(host_addr_.sin_port)); }
  std::vector<FoundRoom> found(double now) const {
    std::vector<FoundRoom> v;
    for (const auto& [k, f] : found_) if (now - f.when < 4.0) v.push_back(f);
    return v;
  }

  int equipoOf(std::uint32_t id) const {
    if (id == me_) return mine_.equipo;
    for (int i = 0; i < state_.n && i < kMaxPlayers; ++i) if (state_.p[i].id == id) return state_.p[i].equipo;
    return 0;
  }
  int teamOf(std::uint32_t id) const {
    for (int i = 0; i < state_.n && i < kMaxPlayers; ++i) if (state_.p[i].id == id) return state_.p[i].team;
    return -1;
  }

 private:
  static std::uint32_t reloj(double now) { const auto v = std::uint32_t(std::uint64_t(now * 10000.0)); return v ? v : 1u; }
  std::vector<sockaddr_in> conocidas_, redes_; bool ver_conocidas_ = false; double redes_t_ = -100;
  const std::vector<sockaddr_in>& redesLocales(double now) {
#ifdef _WIN32
    if (now - redes_t_ > 10.0) { redes_t_ = now; redes_.clear(); INTERFACE_INFO inf[32]; DWORD by = 0;
      if (WSAIoctl(s_, SIO_GET_INTERFACE_LIST, nullptr, 0, inf, sizeof inf, &by, nullptr, nullptr) == 0)
        for (DWORD i = 0; i < by / sizeof(INTERFACE_INFO); ++i) { const auto fl = inf[i].iiFlags; if (!(fl & IFF_UP) || (fl & IFF_LOOPBACK) || !(fl & IFF_BROADCAST)) continue;
          const std::uint32_t ip = inf[i].iiAddress.AddressIn.sin_addr.s_addr, ma = inf[i].iiNetmask.AddressIn.sin_addr.s_addr; if (ma == 0 || ma == 0xffffffffu) continue;
          sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = ip | ~ma; redes_.push_back(a); } }
#else
    (void)now;
#endif
    return redes_;
  }
  struct Member { RoomPlayer p{}; sockaddr_in addr{}; double heard = 0; std::uint32_t seq = 0, mapa = 0; bool pose = false; };
  bool lobbyPacket(std::uint32_t mg, const unsigned char* buf, int n, const sockaddr_in& from, double now) {
    if (mg == kMagicInput && n >= int(sizeof(InputMsg))) {
      InputMsg m; std::memcpy(&m, buf, sizeof m);
      if (!deSala(m.from)) return true;
      last_peer_rx_ = now;
      for (std::uint32_t k = 0; k < m.n && k < 16 && k <= m.frame; ++k) { in_remote_.emplace(m.frame - k, m.in[k]); in_by_[m.from].emplace(m.frame - k, m.in[k]); }
      return true;
    }
    if (mg == kMagicInReq && n >= int(sizeof(InReqMsg))) {
      InReqMsg m; std::memcpy(&m, buf, sizeof m); if (m.to == me_ && deSala(m.from)) inputResponde(m.frame, from);
      return true;
    }
    if (mg == kMagicSum && n >= int(sizeof(SumMsg))) {
      SumMsg m; std::memcpy(&m, buf, sizeof m);
      if (deSala(m.from) && sums_by_.size() < 4096) { sums_remote_[m.frame] = m.sum; sums_by_[m.frame][m.from] = m.sum; }
      return true;
    }
    if (mg == kMagicMapInfo && n >= int(sizeof(MapInfoMsg))) {
      MapInfoMsg m; std::memcpy(&m, buf, sizeof m);
      if (mode_ == Mode::Member && from.sin_addr.s_addr == host_addr_.sin_addr.s_addr && from.sin_port == host_addr_.sin_port) { mi_ok_ = true; mi_map_ = m.map; mi_hash_ = m.hash; mi_size_ = m.size; }
      return true;
    }
    if (mg == kMagicMapWant && n >= int(sizeof(MapWantMsg))) {
      MapWantMsg w; std::memcpy(&w, buf, sizeof w);
      if (mode_ != Mode::Host || !mp_hash_ || w.hash != mp_hash_ || !members_.count(w.from)) return true;
      const auto total = std::uint32_t((mp_data_.size() + kChunk - 1) / kChunk);
      for (std::uint32_t k = 0; k < w.n && k < 48; ++k) {
        if (w.idx[k] >= total) continue;
        unsigned char b[sizeof(MapChunkMsg) + kChunk]; MapChunkMsg c{}; c.magic = kMagicMapChunk; c.from = me_; c.hash = mp_hash_; c.idx = w.idx[k]; c.total = total; c.size = std::uint32_t(mp_data_.size());
        const std::size_t off = std::size_t(c.idx) * kChunk; c.len = std::uint32_t(std::min<std::size_t>(kChunk, mp_data_.size() - off));
        std::memcpy(b, &c, sizeof c); std::memcpy(b + sizeof c, mp_data_.data() + off, c.len);
        sendto(s_, reinterpret_cast<const char*>(b), int(sizeof c + c.len), 0, reinterpret_cast<const sockaddr*>(&from), sizeof from);
      }
      return true;
    }
    if (mg == kMagicMapChunk && n >= int(sizeof(MapChunkMsg))) {
      MapChunkMsg c; std::memcpy(&c, buf, sizeof c);
      if (mode_ != Mode::Member || from.sin_addr.s_addr != host_addr_.sin_addr.s_addr || from.sin_port != host_addr_.sin_port) return true;
      if (c.hash != mr_hash_ || c.size != mr_data_.size() || c.idx >= mr_tiene_.size() || c.len > std::uint32_t(kChunk) || n < int(sizeof c + c.len)) return true;
      if (std::size_t(c.idx) * kChunk + c.len > mr_data_.size() || mr_tiene_[c.idx]) return true;
      std::memcpy(mr_data_.data() + std::size_t(c.idx) * kChunk, buf + sizeof c, c.len); mr_tiene_[c.idx] = 1; ++mr_n_; mr_rx_ = now; if (mr_pedidos_ > 0) --mr_pedidos_;
      return true;
    }
    if (mg == kMagicChunk && n >= int(sizeof(ChunkMsg))) {
      ChunkMsg c; std::memcpy(&c, buf, sizeof c);
      if (!deSala(c.from) || n < int(sizeof c + c.len) || c.size == 0 || c.size > 64u * 1024u * 1024u || c.total != (c.size + kChunk - 1) / kChunk) return true;
      state_rx_ = now;
      if (c.id != st_in_id_) {
        st_in_id_ = c.id; st_in_total_ = c.total; st_have_ = 0; st_in_.assign(c.size, 0); st_got_.assign(c.total, 0);
        st_arrived_ = true;
        if (log_) std::fprintf(log_, "multijugador: llega el estado de inicio (%u bytes)\n", c.size);
      }
      if (c.idx < st_in_total_ && !st_got_[c.idx] && std::size_t(c.idx) * kChunk + c.len <= st_in_.size()) {
        std::memcpy(st_in_.data() + std::size_t(c.idx) * kChunk, buf + sizeof c, c.len); st_got_[c.idx] = 1; ++st_have_;
      }
      return true;
    }
    if (mg == kMagicWant && n >= int(sizeof(WantMsg))) {
      WantMsg w; std::memcpy(&w, buf, sizeof w);
      if (!deSala(w.from) || w.id != st_id_) return true;
      if (w.loaded) { if (!st_loaded_ids_.count(w.from) && log_) std::fprintf(log_, "multijugador: %08x ya cargo el estado\n", w.from); st_peer_loaded_ = true; st_loaded_ids_.insert(w.from); return true; }
      for (int k = 0; k < w.n && k < 64; ++k) if (w.idx[k] < st_total_) sendChunk(w.idx[k]);
      return true;
    }
    if (mg == kMagicQuery && n >= kQueryMsgSinT) {
      QueryMsg q{}; std::memcpy(&q, buf, std::min<std::size_t>(std::size_t(n), sizeof q));
      if (q.from != me_ && mode_ == Mode::Host) {
        RoomMsg r{}; r.magic = kMagicRoom; r.host = me_; std::strncpy(r.name, name_.c_str(), sizeof r.name - 1);
        r.map = std::uint8_t(params_.map); r.players = std::uint8_t(1 + members_.size()); r.max = maxJugadores(); r.playing = start_ != 0;
        r.modo = std::uint8_t(std::clamp(params_.modo, 0, 3)); r.kills = std::uint8_t(std::clamp(params_.kills, 0, 255)); r.vidas = std::uint8_t(std::clamp(params_.vidas, 0, 99)); r.tiempo = std::uint8_t(std::clamp(params_.tiempo, 0, 99));
        r.blindaje = std::uint8_t(std::clamp(params_.blindaje, 0, 250)); r.respawn = std::uint8_t(std::clamp(params_.respawn, 0, 30)); r.idioma = std::uint8_t(mine_.team);
        r.opciones = std::uint8_t((params_.ff ? 1u : 0u) | (params_.municion ? 2u : 0u) | (params_.headshots ? 4u : 0u)); r.t = q.t;
        sendto(s_, reinterpret_cast<const char*>(&r), int(sizeof r), 0, reinterpret_cast<const sockaddr*>(&from), sizeof from);
      }
      return true;
    }
    if (mg == kMagicRoom && n >= kRoomMsgSinReglas) {
      RoomMsg r{}; std::memcpy(&r, buf, std::min<std::size_t>(std::size_t(n), sizeof r)); r.name[sizeof r.name - 1] = 0;
      if (r.host != me_) { auto& f = found_[r.host]; f.r = r; f.addr = from; f.when = now; f.reglas = n >= int(sizeof r);
        if (f.reglas && r.t) { const std::uint32_t d = reloj(now) - r.t; if (d < 50000u) f.eco[f.necos++ & 7] = float(d) * 0.1f; } }
      return true;
    }
    if (mg == kMagicJoin && n >= int(sizeof(JoinMsg))) {
      JoinMsg j; std::memcpy(&j, buf, sizeof j); j.name[sizeof j.name - 1] = 0;
      if (mode_ != Mode::Host || j.from == me_) return true;
      auto it = members_.find(j.from);
      if (j.leave) { if (it != members_.end()) { notice_ = std::string(it->second.p.name, strnlen(it->second.p.name, 16)) + " SALIO DE LA SALA"; members_.erase(it); buildState(); sendStateToAll(); } return true; }
      if (it == members_.end()) {
        if (int(members_.size()) + 1 >= maxJugadores()) return true;
        it = members_.emplace(j.from, Member{}).first;
        notice_ = std::string(j.name, strnlen(j.name, 16)) + " ENTRO EN LA SALA";
        if (log_) std::fprintf(log_, "multijugador: entra %.16s (%08x)\n", j.name, j.from);
      }
      Member& m = it->second;
      m.addr = from; m.heard = now;
      m.p.id = j.from; std::memcpy(m.p.name, j.name, 16); m.p.skin = j.skin; m.p.team = j.team % 3; m.p.ready = j.ready; m.p.equipo = std::uint8_t(j.equipo % 8u); m.pose = (j.equipo & 8u) != 0;         m.mapa = std::uint32_t(j.mapa[0]) | std::uint32_t(j.mapa[1]) << 8 | std::uint32_t(j.mapa[2]) << 16;
      m.p.ip = from.sin_addr.s_addr; m.p.port = from.sin_port;
      return true;
    }
    if (mg == kMagicState && n >= int(sizeof(StateMsg))) {
      StateMsg st; std::memcpy(&st, buf, sizeof st); st.n = std::min<std::uint8_t>(st.n, std::uint8_t(kMaxPlayers)); for (auto& p : st.p) p.name[sizeof p.name - 1] = 0;
      if ((mode_ != Mode::Joining && mode_ != Mode::Member) || from.sin_addr.s_addr != host_addr_.sin_addr.s_addr || from.sin_port != host_addr_.sin_port) return true;
      if (st.start == 0xffff) { notice_ = "EL ANFITRION CERRO LA SALA"; leave(now); return true; }
      bool inside = false;
      for (int i = 0; i < st.n && i < kMaxPlayers; ++i) if (st.p[i].id == me_) inside = true;
      if (!inside) { if (mode_ == Mode::Joining && st.n >= ((st.headshots & 2u) ? kMaxPlayers : maxJugadores()) && now - join_t0_ > 2.0) { notice_ = "LA SALA ESTA LLENA"; leave(now); } return true; }
      if (mode_ == Mode::Joining && log_) std::fprintf(log_, "multijugador: dentro de la sala (%d jugadores)\n", st.n);
      mode_ = Mode::Member; state_ = st; state_rx_ = now;

      peers_.clear();
      for (int i = 0; i < st.n && i < kMaxPlayers; ++i) {
        if (st.p[i].id == me_) continue;
        sockaddr_in a{}; a.sin_family = AF_INET;
        if (st.p[i].ip == 0) a = host_addr_;
        else { a.sin_addr.s_addr = st.p[i].ip; a.sin_port = st.p[i].port; }
        peers_.push_back(a);
      }
      for (const auto& a : extra_) peers_.push_back(a);
      return true;
    }
    return false;
  }
  void sendChunk(std::uint32_t i) {
    unsigned char b[sizeof(ChunkMsg) + kChunk];
    ChunkMsg c{}; c.magic = kMagicChunk; c.from = me_; c.id = st_id_; c.idx = i; c.total = st_total_; c.size = std::uint32_t(st_out_.size());
    const std::size_t off = std::size_t(i) * kChunk; c.len = std::uint16_t(std::min<std::size_t>(kChunk, st_out_.size() - off));
    std::memcpy(b, &c, sizeof c); std::memcpy(b + sizeof c, st_out_.data() + off, c.len);
    for (const auto& a : peers_) sendto(s_, reinterpret_cast<const char*>(b), int(sizeof c + c.len), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a);
  }
  void sendToHost(const void* p, std::size_t n) { sendto(s_, reinterpret_cast<const char*>(p), int(n), 0, reinterpret_cast<const sockaddr*>(&host_addr_), sizeof host_addr_); }
  void sendJoin(bool leaving) {
    JoinMsg j{}; j.magic = kMagicJoin; j.from = me_; j.seq = ++join_seq_; std::strncpy(j.name, name_.c_str(), sizeof j.name - 1);
    j.skin = std::uint8_t(mine_.skin); j.team = std::uint8_t(mine_.team); j.ready = mine_.ready; j.leave = leaving; j.equipo = std::uint8_t((mine_.equipo & 7) | (sinPose() ? 0 : 8)); for (int k = 0; k < 3; ++k) j.mapa[k] = std::uint8_t(mapa_tengo_ >> (8 * k));
    sendto(s_, reinterpret_cast<const char*>(&j), int(sizeof j), 0, reinterpret_cast<const sockaddr*>(&host_addr_), sizeof host_addr_);
  }
  static bool sinPose() { static const bool v = std::getenv("SF3O_SIN_POSE") != nullptr; return v; }
  void buildState() {
StateMsg& st = state_;
    st.magic = kMagicState; st.host = me_; st.seq = ++state_seq_;
    st.map = std::uint8_t(params_.map); st.headshots = std::uint8_t((params_.headshots ? 1u : 0u) | (params_.marionetas ? 2u : 0u)); st.kills = std::uint8_t(params_.kills); st.health = std::uint16_t(params_.health); st.type = std::uint8_t(params_.type); st.diff = std::uint8_t(params_.diff);
    st.equipos = std::uint8_t((params_.ff ? 1u : 0u) | (std::uint32_t(params_.nombres & 3) << 1) | (params_.cuadro ? 8u : 0u)); st.ffPct = std::uint8_t(std::clamp(params_.ffPct, 0, 100)); st.cuenta = std::uint8_t(std::clamp(params_.cuenta, 0, 9));
    st.modo = std::uint8_t(std::clamp(params_.modo, 0, 3)); st.blindaje = std::uint8_t(std::clamp(params_.blindaje, 0, 250)); st.tiempo = std::uint8_t(std::clamp(params_.tiempo, 0, 99));
    st.vidas = std::uint8_t(std::clamp(params_.vidas, 0, 99)); st.municion = params_.municion ? 1u : 0u; st.respawn = std::uint8_t(std::clamp(params_.respawn, 0, 30)); st.barra = params_.barra ? 1u : 0u; st.armas = params_.armas; st.especiales = params_.especiales;
    st.start = std::uint16_t(start_);
    { bool todos = !sinPose(); for (const auto& [id, m] : members_) if (!m.pose) todos = false; st.pad4[0] = todos ? 1 : 0; }
int k = 0;
    RoomPlayer& h = st.p[k++]; h = RoomPlayer{}; h.id = me_; std::strncpy(h.name, name_.c_str(), sizeof h.name - 1);
    h.skin = std::uint8_t(mine_.skin); h.team = std::uint8_t(mine_.team); h.ready = 1; h.ip = 0; h.port = 0; h.equipo = std::uint8_t(mine_.equipo);
    peers_.clear();
    for (const auto& [id, m] : members_) { if (k >= kMaxPlayers) break; st.p[k++] = m.p; peers_.push_back(m.addr); }
    for (const auto& a : extra_) peers_.push_back(a);
    st.n = std::uint8_t(k);
    for (int i = k; i < kMaxPlayers; ++i) st.p[i] = RoomPlayer{};
  }
  void sendStateToAll() {
    for (const auto& [id, m] : members_) sendto(s_, reinterpret_cast<const char*>(&state_), int(sizeof state_), 0, reinterpret_cast<const sockaddr*>(&m.addr), sizeof m.addr);
    if (state_.n == 0 || mp_map_ != int(state_.map)) return;
    MapInfoMsg i{}; i.magic = kMagicMapInfo; i.from = me_; i.hash = mp_hash_; i.size = std::uint32_t(mp_data_.size()); i.map = state_.map;
    for (const auto& [id, m] : members_) sendto(s_, reinterpret_cast<const char*>(&i), int(sizeof i), 0, reinterpret_cast<const sockaddr*>(&m.addr), sizeof m.addr);
  }
  Mode mode_ = Mode::None;
  Mine mine_; Params params_;
  StateMsg state_{};
  std::map<std::uint32_t, Member> members_;
  std::map<std::uint32_t, FoundRoom> found_;
  sockaddr_in host_addr_{};
  std::vector<sockaddr_in> extra_;
  double query_t_ = -10, state_t_ = 0, join_t_ = 0, join_t0_ = 0, state_rx_ = 0;
  std::uint32_t join_seq_ = 0, state_seq_ = 0;
  int start_ = 0, ult_start_ = 0, port_ = 0;
  std::string notice_;

  std::vector<char> st_out_, st_in_; std::vector<std::uint8_t> st_got_;
  bool st_arrived_ = false;

  int mp_map_ = -1; std::uint64_t mp_hash_ = 0; std::vector<char> mp_data_;
  bool mi_ok_ = false; int mi_map_ = -1; std::uint64_t mi_hash_ = 0; std::uint32_t mi_size_ = 0, mapa_tengo_ = 0;
  std::uint64_t mr_hash_ = 0; std::vector<char> mr_data_; std::vector<std::uint8_t> mr_tiene_; std::uint32_t mr_n_ = 0; int mr_pedidos_ = 0, mr_tanda_ = 0, mr_ven_ = 8; double mr_t_ = -10, mr_rx_ = -10;
  std::uint32_t st_id_ = 0, st_seq_ = 0, st_total_ = 0, st_next_ = 0, st_in_id_ = 0, st_in_total_ = 0, st_have_ = 0;
  bool st_peer_loaded_ = false; double want_t_ = 0, want_log_t_ = 0, last_peer_rx_ = 0;
  std::map<std::uint32_t, PadIn> in_remote_, in_local_;
  std::map<std::uint32_t, std::uint64_t> sums_remote_;
  std::map<std::uint32_t, std::map<std::uint32_t, PadIn>> in_by_;
  std::map<std::uint32_t, std::map<std::uint32_t, std::uint64_t>> sums_by_;
  std::set<std::uint32_t> st_loaded_ids_;

  sf3o_sock s_ = SF3O_BAD;
  std::vector<sockaddr_in> peers_;
  std::map<std::uint32_t, Remote> remotes_;
  std::map<std::uint32_t, PuppetIn> puppets_;
  std::uint32_t pup_seq_ = 0;
  FinMsg fin_{}; bool fin_hay_ = false;
  std::map<std::uint32_t, std::map<std::uint32_t, std::array<std::uint16_t, 2>>> marcas_; std::uint32_t marca_start_ = 0; double marca_t_ = -1e9;
  std::uint32_t npc_seq_ = 0, npc_ult_ = 0; double npc_t_ = -1e9; bool npc_hay_ = false; std::string npc_mis_; std::vector<char> npc_d_; std::vector<std::pair<std::uint16_t, std::uint32_t>> picks_;
  std::map<std::uint32_t, bool> seen_;
  std::uint32_t me_ = 0, seq_ = 0;
  bool ok_ = false;
  std::string name_ = "Jugador";
  std::uint32_t hit_seq_ = 0, boom_seq_ = 0, aim_seq_ = 0; double aim_me_t_ = -1e9;
  Vistos boom_seen_;
  std::uint32_t cosa_seq_ = 0; std::vector<CosaMsg> cosas_; std::set<std::uint64_t> cosa_seen_; std::deque<std::uint64_t> cosa_seen_q_;
  std::vector<BoomMsg> booms_;
  Vistos hit_seen_;
  std::vector<HitMsg> hits_;
  std::map<std::uint32_t, double> kill_t_;
public:
  bool arde_ = false;
  std::uint32_t estado_bits_ = 0;
  std::atomic<bool> oculto_{false};
  void setMuerto(bool m) { estado_bits_ = 0x40000000u | (m ? 0x80000000u : 0u); }
  double killTime(std::uint32_t id) const { auto it = kill_t_.find(id); return it == kill_t_.end() ? -1e9 : it->second; }
private:
  std::uint32_t cfg_seq_ = 0, kill_seq_ = 0;
  CfgMsg cfg_{}; bool cfg_new_ = false;
  Vistos cfg_seen_, kill_seen_;
  std::vector<KillMsg> kills_;
  std::map<std::uint32_t, std::string> names_;
  std::map<std::uint32_t, double> heard_;
  std::FILE* log_ = nullptr;
};

inline Net& net() { static Net n; return n; }

inline std::recursive_mutex& mtx() { static std::recursive_mutex m; return m; }

}
#endif
