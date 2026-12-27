#pragma once
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <stdint.h>
#include <string.h>

uint8_t* sf3_ram = nullptr;
uint8_t* sf3_spad = nullptr;
uint8_t sf3_rc_vale[4096];
int sf3_rc_anidar = 1;
namespace decomp_port {
inline std::function<std::uint32_t(std::uint32_t, const std::uint32_t*, int, std::uint32_t)> g_call;
inline std::uint32_t g_sp = 0;
}
uint32_t sf3_pila(uint32_t bytes) { decomp_port::g_sp = (decomp_port::g_sp - bytes) & ~7u; return decomp_port::g_sp; }
uint32_t sf3_sp(void) { return decomp_port::g_sp; }
void sf3_sp_poner(uint32_t sp) { decomp_port::g_sp = sp; }
uint32_t sf3_llamar(uint32_t dir, int n, ...) {
    std::uint32_t a[16] = {}; va_list ap; va_start(ap, n);
    for (int i = 0; i < n && i < 16; ++i) a[i] = va_arg(ap, uint32_t);
    va_end(ap);

    const std::uint32_t v = decomp_port::g_call(dir, a, n, decomp_port::g_sp);
    return v;
}

inline std::set<uint32_t>& sf3_salas_vistas() { static std::set<uint32_t> s; return s; }
void sf3_diag_sala(uint32_t emd) { if (emd >= 0x80000000u && emd < 0x80200000u) sf3_salas_vistas().insert(emd); }
#include "tabla.c"
#include "auto/rc.h"

namespace decomp_port {
inline std::function<void(sf3_ctx*, std::uint32_t, std::uint32_t)> g_emu;
inline std::function<std::uint32_t(std::uint32_t, int)> g_io_r;
inline std::function<void(std::uint32_t, std::uint32_t, int)> g_io_w;
inline const sf3_rc* rcFind(std::uint32_t a) {
    int lo = 0, hi = sf3_rc_tabla_n - 1;
    while (lo <= hi) { const int m = (lo + hi) / 2; if (sf3_rc_tabla[m].dir == a) return &sf3_rc_tabla[m]; if (sf3_rc_tabla[m].dir < a) lo = m + 1; else hi = m - 1; }
    return nullptr;
}
}
void sf3_emu_seguir(sf3_ctx* c, uint32_t ret, uint32_t sp0) { decomp_port::g_emu(c, ret, sp0); }
int sf3_rc_llamar(sf3_ctx* c, uint32_t destino, uint32_t ret, uint32_t sp0) {
    c->pc = destino;
    if (const sf3_rc* f = decomp_port::rcFind(destino); f && sf3_rc_vale[f - sf3_rc_tabla] && f->fn(c) == 0) return 0;
    if (!sf3_rc_anidar) return 1;
    decomp_port::g_emu(c, ret, sp0);
    return 0;
}
sf::psx::GteState* sf3_gte_estado = nullptr;
uint32_t sf3_gte_rd(int i) { return sf::psx::GteRuntime::readData(*sf3_gte_estado, std::uint8_t(i)); }
uint32_t sf3_gte_rc(int i) { return sf::psx::GteRuntime::readControl(*sf3_gte_estado, std::uint8_t(i)); }
void sf3_gte_wd(int i, uint32_t v) { sf::psx::GteRuntime::writeData(*sf3_gte_estado, std::uint8_t(i), v); }
void sf3_gte_wc(int i, uint32_t v) { sf::psx::GteRuntime::writeControl(*sf3_gte_estado, std::uint8_t(i), v); }
void sf3_gte_cmd(uint32_t ins) { (void)sf::psx::GteRuntime::executeCommand(*sf3_gte_estado, ins); }
uint32_t sf3_io_leer(uint32_t dir, int bytes) { return decomp_port::g_io_r(dir, bytes); }
void sf3_io_escribir(uint32_t dir, uint32_t v, int bytes) { decomp_port::g_io_w(dir, v, bytes); }

namespace decomp_port {
enum class Mode { off, use, check };
struct Stat { std::uint64_t calls = 0, ok = 0, bad = 0, skipped = 0; };
struct Pending { int idx; std::uint32_t ra, sp; std::uint64_t irq, hits; std::vector<std::uint8_t> ram0; std::vector<std::byte> spad0; std::uint32_t args[16]; };
inline Mode g_mode = Mode::off;
inline std::vector<Stat> g_stats;
inline std::vector<Pending> g_pending;
inline std::vector<bool> g_enabled;
inline std::set<std::uint32_t> g_own;
inline std::uint64_t g_port_hits = 0;
inline bool g_in_c = false;

struct RcStat { std::uint64_t calls = 0, checked = 0, ok = 0, bad = 0, skipped = 0; };
struct RcPending { int idx; std::uint32_t ra, sp; std::uint64_t irq, hits; sf::psx::R3000State st0; std::vector<std::uint8_t> ram0; std::vector<std::byte> spad0; };
inline Mode g_rc_mode = Mode::off;
inline bool g_rc_timeless = false, g_rc_psyq = false;
inline std::uint64_t g_rc_instr = 0, g_rc_chain = 0;
inline std::vector<std::uint64_t> g_port_hook_bits;
inline std::function<std::uint32_t()> g_rc_lim;
inline std::vector<RcStat> g_rc_stats;
inline std::vector<RcPending> g_rc_pending;
inline std::vector<char> g_rc_on;
inline std::vector<char> g_rc_cerrada;
inline int g_rc_muestra = 40;
inline std::vector<char> g_rc_igual;

inline bool rcVerifyCode() {
    bool changed = false;
    if (g_rc_igual.size() != std::size_t(sf3_rc_tabla_n)) { g_rc_igual.assign(std::size_t(sf3_rc_tabla_n), 0); changed = true; }
    for (int i = 0; i < sf3_rc_tabla_n; ++i) {
        const sf3_rc& f = sf3_rc_tabla[i];
        std::uint32_t h = 2166136261u;
        for (std::uint32_t a = f.dir; a < f.fin; a += 4) { std::uint32_t w; std::memcpy(&w, sf3_ram + (a & 0x1fffffu), 4); h = (h ^ w) * 16777619u; }
        const char eq = h == f.huella;
        if (eq != g_rc_igual[std::size_t(i)]) { g_rc_igual[std::size_t(i)] = eq; changed = true; }
    }
    return changed;
}

inline int rcEntry(std::uint32_t a, std::uint32_t* mask) {
    int lo = 0, hi = sf3_rc_tabla_n - 1, k = -1;
    while (lo <= hi) { const int m = (lo + hi) / 2; if (sf3_rc_tabla[m].dir <= a) { k = m; lo = m + 1; } else hi = m - 1; }
    if (k < 0 || a >= sf3_rc_tabla[k].fin) return -1;
    const sf3_rc& f = sf3_rc_tabla[k];
    int l = 0, h = f.n_entradas - 1;
    while (l <= h) { const int m = (l + h) / 2; const std::uint32_t e = f.entradas[2 * m]; if (e == a) { *mask = f.entradas[2 * m + 1]; return k; } if (e < a) l = m + 1; else h = m - 1; }
    return -1;
}
inline int rcIndex(std::uint32_t a) { const sf3_rc* f = rcFind(a); return f ? int(f - sf3_rc_tabla) : -1; }

inline void rcClosure(const std::uint64_t* portHooks) {
    const int n = sf3_rc_tabla_n;
    for (int i = 0; i < n; ++i) {
        const sf3_rc& f = sf3_rc_tabla[i]; bool ok = g_rc_igual[std::size_t(i)];
        for (std::uint32_t a = f.dir; ok && a < f.fin; a += 4) { const auto k = (a & 0x1ffffcu) >> 2; if ((portHooks[k >> 6] >> (k & 63u)) & 1u) ok = false; }
        sf3_rc_vale[i] = ok;
    }
    std::vector<char> st(std::size_t(n), 0);
    std::function<bool(int)> go = [&](int i) -> bool {
        if (st[std::size_t(i)] == 2 || st[std::size_t(i)] == 1) return true;
        if (st[std::size_t(i)] == 3) return false;
        const sf3_rc& f = sf3_rc_tabla[i];
        st[std::size_t(i)] = 1;
        bool ok = f.salidas == 0 && f.indirectas == 0 && sf3_rc_vale[i];
        for (int k = 0; ok && k < f.n_llama; ++k) { const int j = rcIndex(f.llama[k]); if (j < 0 || !go(j)) ok = false; }
        st[std::size_t(i)] = ok ? 2 : 3;
        return ok;
    };

    for (int pass = 0; pass < 8; ++pass) {
        bool changed = false;
        std::vector<char> prev = st;
        for (auto& v : st) if (v != 3) v = 0;
        for (int i = 0; i < n; ++i) go(i);
        for (int i = 0; i < n; ++i) if (st[std::size_t(i)] == 2) {
            const sf3_rc& f = sf3_rc_tabla[i];
            for (int k = 0; k < f.n_llama; ++k) { const int j = rcIndex(f.llama[k]); if (j < 0 || st[std::size_t(j)] != 2) { st[std::size_t(i)] = 3; changed = true; break; } }
        }
        if (!changed && prev == st) break;
    }
    g_rc_cerrada.assign(std::size_t(n), 0);
    for (int i = 0; i < n; ++i) g_rc_cerrada[std::size_t(i)] = st[std::size_t(i)] == 2;
}
inline void rcSummary(FILE* log) {
    if (g_rc_mode == Mode::off) return;
    FILE* f = std::getenv("SF3N_RC") ? std::fopen("rc_resultado.txt", "w") : nullptr;
    std::uint64_t fn = 0, fok = 0, fbad = 0, calls = 0, checked = 0, instr_ok = 0;
    for (int i = 0; i < sf3_rc_tabla_n; ++i) {
        const auto& s = g_rc_stats[std::size_t(i)]; if (!s.calls && !s.checked && !s.skipped) continue;
        ++fn; calls += s.calls; checked += s.checked; if (s.bad) ++fbad; else if (s.ok) { ++fok; instr_ok += (sf3_rc_tabla[i].fin - sf3_rc_tabla[i].dir) / 4; }
        if (f) std::fprintf(f, "%08x %-28s %5u instr  %9llu llamadas, %6llu comprobadas, %6llu iguales, %4llu DISTINTAS, %5llu sin comparar%s\n", sf3_rc_tabla[i].dir, sf3_rc_tabla[i].nombre, (sf3_rc_tabla[i].fin - sf3_rc_tabla[i].dir) / 4,
                            (unsigned long long)s.calls, (unsigned long long)s.checked, (unsigned long long)s.ok, (unsigned long long)s.bad, (unsigned long long)s.skipped, g_rc_cerrada.size() > std::size_t(i) && g_rc_cerrada[std::size_t(i)] ? "  [cerrada]" : "");
    }
    if (g_rc_mode == Mode::use && log) std::fprintf(log, "rc: %llu instrucciones del juego ejecutadas en C propio (%llu encadenadas)\n", (unsigned long long)g_rc_instr, (unsigned long long)g_rc_chain);
    char b[300]; std::snprintf(b, sizeof b, "rc: %llu funciones usadas, %llu llamadas, %llu comprobadas; funciones iguales %llu (%llu instrucciones), con diferencias %llu\n", (unsigned long long)fn, (unsigned long long)calls, (unsigned long long)checked, (unsigned long long)fok, (unsigned long long)instr_ok, (unsigned long long)fbad);
    if (log) std::fputs(b, log);
    if (f) { std::fputs(b, f); std::fclose(f); }
}
inline void init() {
    {
        const char* e = std::getenv("SF3N_RC");
#ifdef SF3_MULTIJUGADOR

        g_rc_mode = !e ? Mode::use : std::string(e) == "comprobar" ? Mode::check : std::string(e) == "usar" ? Mode::use : Mode::off;
#else
        g_rc_mode = !e ? Mode::off : std::string(e) == "comprobar" ? Mode::check : std::string(e) == "usar" ? Mode::use : Mode::off;
#endif
        g_rc_stats.assign(std::size_t(sf3_rc_tabla_n), {}); g_rc_on.assign(std::size_t(sf3_rc_tabla_n), 0); g_rc_cerrada.assign(std::size_t(sf3_rc_tabla_n), 0);
        if (const char* m = std::getenv("SF3N_RC_MUESTRA")) g_rc_muestra = std::atoi(m);
    }
    const char* e = std::getenv("SF3N_DECOMP");
    g_mode = !e ? Mode::off : std::string(e) == "comprobar" ? Mode::check : std::string(e) == "usar" ? Mode::use : Mode::off;
    g_stats.assign(std::size_t(sf3_tabla_n), {}); g_enabled.assign(std::size_t(sf3_tabla_n), true);
    for (int i = 0; i < sf3_tabla_n; ++i) g_own.insert(sf3_tabla[i].dir);
    if (const char* s = std::getenv("SF3N_DECOMP_SOLO")) {
        const std::string l = std::string(",") + s + ",";
        for (int i = 0; i < sf3_tabla_n; ++i) g_enabled[std::size_t(i)] = l.find(std::string(",") + sf3_tabla[i].nombre + ",") != std::string::npos;
    }
}
inline int find(std::uint32_t pc) { for (int i = 0; i < sf3_tabla_n; ++i) if (sf3_tabla[i].dir == pc && g_enabled[std::size_t(i)]) return i; return -1; }
inline void summary(FILE* log) {
    if (g_mode != Mode::check) return;
    FILE* f = std::fopen("decomp_resultado.txt", "w");
    for (int i = 0; i < sf3_tabla_n; ++i) {
        const auto& s = g_stats[std::size_t(i)];
        char b[200]; std::snprintf(b, sizeof b, "decomp: %-28s %08x  %llu llamadas, %llu iguales, %llu DISTINTAS, %llu sin comparar\n", sf3_tabla[i].nombre, sf3_tabla[i].dir, (unsigned long long)s.calls, (unsigned long long)s.ok, (unsigned long long)s.bad, (unsigned long long)s.skipped);
        if (log) std::fputs(b, log);
        if (f) std::fputs(b, f);
    }
    if (f) std::fclose(f);
}
}
