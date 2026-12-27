#pragma once
#include <stdint.h>
#include <string.h>

extern uint8_t* sf3_ram;
extern uint8_t* sf3_spad;

static inline uint32_t sf3_indice(uint32_t fisica)
{
    if (fisica < 0x200000u) return fisica;
    if (fisica - 0x700000u < 0xa0000u) return 0x200000u + (fisica - 0x700000u);
    if (fisica - 0x600000u < 0x100000u) return 0x2a0000u + (fisica - 0x600000u);
    return fisica & 0x1fffffu;
}
static inline uint8_t* RAM(uint32_t a)
{
    uint32_t k = a & 0x1fffffffu;
    if ((k >> 10) == (0x1f800000u >> 10)) return sf3_spad + (k & 0x3ffu);
    return sf3_ram + sf3_indice(k & 0x7fffffu);
}
static inline uint8_t  r8 (uint32_t a) { return *RAM(a); }
static inline uint16_t r16(uint32_t a) { uint16_t v; memcpy(&v, RAM(a), 2); return v; }
static inline uint32_t r32(uint32_t a) { uint32_t v; memcpy(&v, RAM(a), 4); return v; }
static inline int16_t  rs16(uint32_t a) { return (int16_t)r16(a); }
static inline int32_t  rs32(uint32_t a) { return (int32_t)r32(a); }
static inline void w8 (uint32_t a, uint8_t  v) { *RAM(a) = v; }
static inline void w16(uint32_t a, uint16_t v) { memcpy(RAM(a), &v, 2); }
static inline void w32(uint32_t a, uint32_t v) { memcpy(RAM(a), &v, 4); }

uint32_t sf3_llamar(uint32_t dir, int n, ...);

uint32_t sf3_pila(uint32_t bytes);

uint32_t sf3_sp(void);
void sf3_sp_poner(uint32_t sp);

#define GP            0x80121938u
#define G_OBJETOS     0x80121bfcu
#define G_PERSONAJES  0x80121c00u
#define G_MODO_2J     0x80122374u
#define G_J1          0x8012d79cu
#define G_J2          0x8012dd30u
#define G_J_DATOS     0x8012d6b4u

static inline uint32_t personaje(int32_t indice) { return r32(r32(G_PERSONAJES) + (uint32_t)indice * 4); }
static inline uint32_t objeto(int32_t indice) { return r32(G_OBJETOS) + (uint32_t)indice * 76; }

typedef uint32_t (*sf3_fn)(const uint32_t* a);
typedef struct { uint32_t dir; const char* nombre; int n_args; int devuelve; sf3_fn fn; } sf3_func;
