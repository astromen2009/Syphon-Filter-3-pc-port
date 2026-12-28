#pragma once
#include "../sf3.h"

typedef struct sf3_ctx { uint32_t r[32]; uint32_t hi, lo; uint32_t pc; uint32_t n, lim; } sf3_ctx;

typedef int (*sf3_rc_fn)(sf3_ctx* c);
typedef struct sf3_rc {
    uint32_t dir, fin; sf3_rc_fn fn; const char* nombre;
    int salidas;
    int indirectas;
    int n_llama; const uint32_t* llama;
    uint32_t lee0;
    uint32_t huella;

    int n_entradas; const uint32_t* entradas;

} sf3_rc;
extern const sf3_rc sf3_rc_tabla[]; extern const int sf3_rc_tabla_n;

extern int sf3_rc_anidar;
void sf3_emu_seguir(sf3_ctx* c, uint32_t ret, uint32_t sp0);

int sf3_rc_llamar(sf3_ctx* c, uint32_t destino, uint32_t ret, uint32_t sp0);

uint32_t rc_esj2(uint32_t x, uint32_t j2, int indice);

void rc_rival(sf3_ctx* c);

void rc_golpe(sf3_ctx* c);

extern void (*sf3_rc_diag)(uint32_t id, const sf3_ctx* c);
void rc_diag(sf3_ctx* c, uint32_t id);

uint32_t sf3_io_leer(uint32_t dir, int bytes);
void sf3_io_escribir(uint32_t dir, uint32_t v, int bytes);

static inline uint8_t* rc_p(uint32_t a)
{
    uint32_t k = a & 0x1fffffffu;
    if (k < 0x800000u) return sf3_ram + sf3_indice(k);
    if ((k >> 10) == (0x1f800000u >> 10)) return sf3_spad + (k & 0x3ffu);
    return 0;
}
static inline uint32_t rc_r8(uint32_t a)  { uint8_t* p = rc_p(a); return p ? *p : sf3_io_leer(a, 1); }
static inline uint32_t rc_r16(uint32_t a) { uint8_t* p = rc_p(a); if (!p) return sf3_io_leer(a, 2); uint16_t v; memcpy(&v, p, 2); return v; }
static inline uint32_t rc_r32(uint32_t a) { uint8_t* p = rc_p(a); if (!p) return sf3_io_leer(a, 4); uint32_t v; memcpy(&v, p, 4); return v; }
static inline void rc_w8(uint32_t a, uint8_t v)   { uint8_t* p = rc_p(a); if (p) *p = v; else sf3_io_escribir(a, v, 1); }
static inline void rc_w16(uint32_t a, uint16_t v) { uint8_t* p = rc_p(a); if (p) memcpy(p, &v, 2); else sf3_io_escribir(a, v, 2); }
static inline void rc_w32(uint32_t a, uint32_t v) { uint8_t* p = rc_p(a); if (p) memcpy(p, &v, 4); else sf3_io_escribir(a, v, 4); }
static inline uint32_t rc_lwl(uint32_t rt, uint32_t a) { uint32_t sh = (a & 3) * 8, v = rc_r32(a & ~3u); return (rt & (0x00ffffffu >> sh)) | (v << (24 - sh)); }
static inline uint32_t rc_lwr(uint32_t rt, uint32_t a) { uint32_t sh = (a & 3) * 8, v = rc_r32(a & ~3u); return (rt & ~(0xffffffffu >> sh)) | (v >> sh); }
static inline void rc_swl(uint32_t a, uint32_t rt) { uint32_t sh = (a & 3) * 8, v = rc_r32(a & ~3u); rc_w32(a & ~3u, (v & (0xffffff00u << sh)) | (rt >> (24 - sh))); }
static inline void rc_swr(uint32_t a, uint32_t rt) { uint32_t sh = (a & 3) * 8, v = rc_r32(a & ~3u); rc_w32(a & ~3u, (v & ~(0xffffffffu << sh)) | (rt << sh)); }
static inline uint32_t rc_ld16(const uint8_t* p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline uint32_t rc_ld32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline void rc_st16(uint8_t* p, uint16_t v) { memcpy(p, &v, 2); }
static inline void rc_st32(uint8_t* p, uint32_t v) { memcpy(p, &v, 4); }

static inline uint32_t rc_lwl_p(uint32_t rt, uint32_t a, const uint8_t* p) { uint32_t sh = (a & 3) * 8; return (rt & (0x00ffffffu >> sh)) | (rc_ld32(p) << (24 - sh)); }
static inline uint32_t rc_lwr_p(uint32_t rt, uint32_t a, const uint8_t* p) { uint32_t sh = (a & 3) * 8; return (rt & ~(0xffffffffu >> sh)) | (rc_ld32(p) >> sh); }
static inline void rc_swl_p(uint32_t a, uint32_t rt, uint8_t* p) { uint32_t sh = (a & 3) * 8; rc_st32(p, (rc_ld32(p) & (0xffffff00u << sh)) | (rt >> (24 - sh))); }
static inline void rc_swr_p(uint32_t a, uint32_t rt, uint8_t* p) { uint32_t sh = (a & 3) * 8; rc_st32(p, (rc_ld32(p) & ~(0xffffffffu << sh)) | (rt << sh)); }
static inline void rc_div(sf3_ctx* c, uint32_t a, uint32_t b)
{
    int32_t n = (int32_t)a, d = (int32_t)b;
    if (d == 0) { c->lo = n >= 0 ? 0xffffffffu : 1u; c->hi = a; }
    else if (a == 0x80000000u && d == -1) { c->lo = 0x80000000u; c->hi = 0; }
    else { c->lo = (uint32_t)(n / d); c->hi = (uint32_t)(n % d); }
}
static inline void rc_divu(sf3_ctx* c, uint32_t a, uint32_t b)
{
    if (b == 0) { c->lo = 0xffffffffu; c->hi = a; } else { c->lo = a / b; c->hi = a % b; }
}

extern uint8_t sf3_rc_vale[];

static inline int rc_llama(sf3_ctx* c, int idx, sf3_rc_fn fn, uint32_t destino, uint32_t ret, uint32_t sp0)
{
    c->pc = destino;
    if (sf3_rc_vale[idx] && fn(c) == 0) return 0;
    if (!sf3_rc_anidar) return 1;
    sf3_emu_seguir(c, ret, sp0);
    return 0;
}
static inline int rc_fuera(sf3_ctx* c, uint32_t destino, uint32_t ret, uint32_t sp0)
{
    c->pc = destino;
    if (!sf3_rc_anidar) return 1;
    sf3_emu_seguir(c, ret, sp0);
    return 0;
}

uint32_t sf3_gte_rd(int i); uint32_t sf3_gte_rc(int i);
void sf3_gte_wd(int i, uint32_t v); void sf3_gte_wc(int i, uint32_t v); void sf3_gte_cmd(uint32_t ins);
#include "rc_decl.h"
