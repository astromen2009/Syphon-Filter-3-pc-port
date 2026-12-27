#pragma once
#include "sf3.h"

#define MODO_BASE        0x80768000u
#define MODO_MAX_EXTRA   6u
#define MODO_ULTIMO_ATACANTE (MODO_BASE + 0x400)
#define MODO_NJ_EXTRA    (MODO_BASE + 0x00)
#define MODO_ITER        (MODO_BASE + 0x04)
#define MODO_CUADRO      (MODO_BASE + 0x14)
#define MODO_CTX         (MODO_BASE + 0x18)
#define MODO_HOSPEDADO   (MODO_BASE + 0x1c)
#define MODO_PERSONAJES  (MODO_BASE + 0x20)
#define MODO_LISTO       (MODO_BASE + 0xe0)
#define MODO_J2_F4       (MODO_BASE + 0xe4)
#define MODO_LLAMADAS    (MODO_BASE + 0xe8)
#define MODO_N_INICIADOS (MODO_BASE + 0x110)
#define MODO_CUADROS     (MODO_BASE + 0x10c)
#define MODO_FISICA      (MODO_BASE + 0x100)
#define MODO_CONTACTO(i) (MODO_BASE + 0x180 + 4u * (uint32_t)(i))

#define MODO_ITER2       (MODO_BASE + 0xf0)
#define MODO_CTX_N       (MODO_BASE + 0x38)
#define MODO_CTX_DIR     (MODO_BASE + 0x40)
#define MODO_CTX_TAM     (MODO_BASE + 0x60)
#define MODO_RAW(i)      (MODO_BASE + 0x80 + 0x10u * (uint32_t)(i))
#define MODO_DESC(i)     (MODO_BASE + 0x200 + 0x40u * (uint32_t)(i))

#define MODO_OBJETOS     (MODO_BASE + 0x3400)
#define MODO_BLOQUES     (MODO_BASE + 0x1000)
#define MODO_BLOQUE(i)   (MODO_BLOQUES + 0x600u * (uint32_t)(i))
#define MODO_IMAGENES    0x80770000u
#define MODO_IMAGEN_TAM  0x4800u
#define MODO_IMAGEN(q)   (MODO_IMAGENES + MODO_IMAGEN_TAM * (uint32_t)(q))

void sf3_modo_contexto(uint32_t quien);
#define MODO_JUGADOR_C00(i) (0x80790000u + 0xc00u * (uint32_t)(i))
