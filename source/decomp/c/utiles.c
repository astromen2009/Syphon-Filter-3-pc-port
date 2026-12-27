#include "sf3.h"

uint32_t vec3_a_fijo12(uint32_t origen, uint32_t destino)
{
    w32(destino + 0, r32(origen + 0) << 12);
    w32(destino + 4, r32(origen + 4) << 12);
    w32(destino + 8, r32(origen + 8) << 12);
    return 0;
}

uint32_t lista_anadir(uint32_t lista, uint32_t valor)
{
    uint32_t n = r8(lista);
    if (n < r8(lista + 1)) {
        w8(lista, (uint8_t)(n + 1));
        w32(r32(lista + 4) + n * 4, valor);
    }
    return 1;
}

void bits_quitar(uint32_t destino, uint32_t quitar, int32_t bits)
{
    int32_t i = bits >> 5;
    do {
        if (quitar == 0) w32(destino + (uint32_t)i * 4, 0);
        else w32(destino + (uint32_t)i * 4, r32(destino + (uint32_t)i * 4) & ~r32(quitar + (uint32_t)i * 4));
    } while (--i != -1);
}

void bits_poner(uint32_t destino, uint32_t poner, int32_t bits)
{
    int32_t i = bits >> 5;
    do w32(destino + (uint32_t)i * 4, r32(destino + (uint32_t)i * 4) | r32(poner + (uint32_t)i * 4));
    while (--i != -1);
}

uint32_t bits_contiene(uint32_t a, uint32_t b, int32_t bits)
{
    int32_t n = bits >> 5, iguales = 0, i = n;
    do { uint32_t vb = r32(b + (uint32_t)i * 4); if ((r32(a + (uint32_t)i * 4) & vb) == vb) ++iguales; } while (--i != -1);
    return iguales == n + 1;
}

uint32_t bits_comunes(uint32_t a, uint32_t b, int32_t bits)
{
    int32_t i = bits >> 5; uint32_t n = 0;
    do { if (r32(a + (uint32_t)i * 4) & r32(b + (uint32_t)i * 4)) ++n; } while (--i != -1);
    return n & 0xff;
}

uint32_t lista_buscar(uint32_t cabeza, uint32_t nodo, uint32_t clave)
{
    for (uint32_t p = r32(cabeza); p != 0; p = r32(p + 8)) {
        if (p == nodo) return p;
        if (r32(p) == clave) return p;
    }
    return 0;
}

int32_t limitar(int32_t x, int32_t limite)
{
    if (limite < x) return limite;
    if (x < -limite) return -limite;
    return x;
}

static uint32_t t_vec3_a_fijo12(const uint32_t* a) { return vec3_a_fijo12(a[0], a[1]); }
static uint32_t t_lista_anadir(const uint32_t* a) { return lista_anadir(a[0], a[1]); }
static uint32_t t_bits_quitar(const uint32_t* a) { bits_quitar(a[0], a[1], (int32_t)a[2]); return 0; }
static uint32_t t_bits_poner(const uint32_t* a) { bits_poner(a[0], a[1], (int32_t)a[2]); return 0; }
static uint32_t t_bits_contiene(const uint32_t* a) { return bits_contiene(a[0], a[1], (int32_t)a[2]); }
static uint32_t t_bits_comunes(const uint32_t* a) { return bits_comunes(a[0], a[1], (int32_t)a[2]); }
static uint32_t t_lista_buscar(const uint32_t* a) { return lista_buscar(a[0], a[1], a[2]); }
static uint32_t t_limitar(const uint32_t* a) { return (uint32_t)limitar((int32_t)a[0], (int32_t)a[1]); }
