#include "sf3.h"

#define G_MSG_N        0x80129520u
#define G_MSG_COLA     0x80129524u
#define MSG_MAX        100
#define MSG_TAM        28

#define G_CLASES_FIJAS 0x8010f340u
#define G_CLASES_PTR   0x8012e2c8u
#define G_TIPO_OBJ_FN  0x8010f0f0u
#define TODOS          0xffffu
#define MISION         0xfffeu

static void mensaje_enviar_(uint32_t sp, uint32_t clase, uint32_t tipo, uint32_t id_a, uint32_t id_b,
                            uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3)
{
    clase &= 0xff;
    if (clase == 0) return;
    int32_t n = (int32_t)r32(G_MSG_N);
    if (n >= MSG_MAX) return;
    uint32_t e = G_MSG_COLA + (uint32_t)n * MSG_TAM;
    w32(e + 0x0c, p0); w32(e + 0x10, p1); w32(e + 0x14, p2); w32(e + 0x18, p3);

    if (id_a == TODOS) {
        uint32_t fn = r32(G_CLASES_FIJAS + 4 + clase * 12);
        if (fn) sf3_llamar(fn, 5, e, p0, p1, p2, p3);
    } else if (id_a == MISION) {
        uint32_t fn = r32(r32(G_CLASES_PTR) + clase * 12 + 8);
        if (fn) sf3_llamar(fn, 5, e, p0, p1, p2, p3);
    }

    if ((tipo & 0xff) == 5) {
        if (id_b == TODOS) {
            w32(e + 0x0c, p0);
            sf3_llamar(r32(G_CLASES_FIJAS + clase * 12), 4, e, clase, id_a, id_b);
        } else if (id_b == MISION) {
            sf3_llamar(r32(r32(G_CLASES_PTR) + clase * 12 + 4), 4, e, clase, id_a, id_b);
        } else {
            uint32_t obj = r32(G_OBJETOS) + id_b * 76;
            uint32_t tobj = r8(obj + 0x2a);
            uint32_t inst = personaje((int32_t)id_b);
            uint32_t fn = r32(G_TIPO_OBJ_FN + tobj * 4);
            uint32_t m = sp + 0x18;
            w16(m + 0, (uint16_t)clase); w16(m + 2, (uint16_t)(tipo & 0xff));
            w32(m + 4, id_a); w32(m + 8, id_b);
            w32(m + 0x0c, p0); w32(m + 0x10, p1); w32(m + 0x14, p2); w32(m + 0x18, p3);
            if (fn) sf3_llamar(fn, 4, m, 0, inst, tobj);
        }
        return;
    }

    int difusion_b = (id_b == MISION || id_b == TODOS);
    n = (int32_t)r32(G_MSG_N);
    for (int32_t i = 0; i < n; ++i) {
        uint32_t q = G_MSG_COLA + (uint32_t)i * MSG_TAM;
        if (r16(q) == clase && r32(q + 4) == id_a && r32(q + 8) == id_b && !difusion_b) return;
    }
    w16(e + 0, (uint16_t)clase); w16(e + 2, (uint16_t)(tipo & 0xff));
    w32(e + 4, id_a); w32(e + 8, id_b); w32(e + 0x0c, p0);
    w32(G_MSG_N, r32(G_MSG_N) + 1);
}
void mensaje_enviar(uint32_t clase, uint32_t tipo, uint32_t id_a, uint32_t id_b,
                    uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3)
{
    uint32_t s0 = sf3_sp(); uint32_t sp = sf3_pila(0x68);
    mensaje_enviar_(sp, clase, tipo, id_a, id_b, p0, p1, p2, p3);
    sf3_sp_poner(s0);
}
static uint32_t t_mensaje_enviar(const uint32_t* a) { mensaje_enviar(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]); return 0; }
