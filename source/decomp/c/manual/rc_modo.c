#include "../modo.h"
#include "../auto/rc.h"

void sf3_modo_contexto(uint32_t quien)
{
    const uint32_t cur = r32(MODO_CTX);
    w32(MODO_LLAMADAS, r32(MODO_LLAMADAS) + 1);
    if (cur == quien) return;
    const uint32_t n = r32(MODO_CTX_N);
    if (n == 0 || n > 8 || cur > MODO_MAX_EXTRA || quien > MODO_MAX_EXTRA) return;
    uint32_t total = 0;
    for (uint32_t k = 0; k < n; ++k) total += r32(MODO_CTX_TAM + 4u * k);
    if (total > MODO_IMAGEN_TAM) return;
    uint32_t off = 0;
    for (uint32_t k = 0; k < n; ++k) {
        const uint32_t dir = r32(MODO_CTX_DIR + 4u * k), tam = r32(MODO_CTX_TAM + 4u * k);
        memcpy(RAM(MODO_IMAGEN(cur) + off), RAM(dir), tam);
        memcpy(RAM(dir), RAM(MODO_IMAGEN(quien) + off), tam);
        off += tam;
    }
    w32(MODO_CTX, quien);
}

static int rc_pos(uint32_t per, int32_t* o)
{
    if (!per) return 0;
    const uint32_t a = r32(per + 0xcu);
    if (!a) return 0;
    o[0] = (int32_t)r32(a); o[1] = (int32_t)r32(a + 4u); o[2] = (int32_t)r32(a + 8u);
    return 1;
}
void rc_rival(sf3_ctx* c)
{
    uint32_t n = r32(MODO_NJ_EXTRA);
    if (!n || r32(MODO_BASE + 0x120u)) return;
    if (n > MODO_MAX_EXTRA) n = MODO_MAX_EXTRA;
    const uint32_t yo = c->r[17];
    int32_t py[3];
    if (!rc_pos(yo, py)) return;
    uint32_t cand[2 + MODO_MAX_EXTRA], nc = 0, mejor = 0;
    cand[nc++] = r32(0x8012d79cu); cand[nc++] = r32(0x8012dd30u);
    for (uint32_t i = 0; i < n; ++i) cand[nc++] = r32(MODO_PERSONAJES + 4u * i);
    int64_t dmin = 0;
    for (uint32_t q = 0; q < nc; ++q) {
        int32_t p[3];
        if (!cand[q] || cand[q] == yo || !rc_pos(cand[q], p)) continue;
        const int64_t dx = p[0] - py[0], dy = p[1] - py[1], dz = p[2] - py[2];
        const int64_t d = dx * dx + dy * dy + dz * dz;
        if (!mejor || d < dmin) { dmin = d; mejor = cand[q]; }
    }
    if (mejor) c->r[2] = mejor;
}

void rc_golpe(sf3_ctx* c)
{
    if (!r32(MODO_NJ_EXTRA)) return;
    const uint32_t v = c->r[4] & 0xffffu, a = c->r[5] & 0xffffu;
    if (v < 256u && a < 0x8000u) w32(MODO_ULTIMO_ATACANTE + 4u * v, a + 1u);
}

void (*sf3_rc_diag)(uint32_t id, const sf3_ctx* c) = 0;
void rc_diag(sf3_ctx* c, uint32_t id) { if (sf3_rc_diag) sf3_rc_diag(id, c); }

uint32_t rc_esj2(uint32_t x, uint32_t j2, int indice)
{
    if (x == j2) return 1u;
    if (r32(MODO_BASE + 0xec)) return 0u;
    uint32_t n = r32(MODO_NJ_EXTRA);
    if (n > MODO_MAX_EXTRA) n = MODO_MAX_EXTRA;
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t per = r32(MODO_PERSONAJES + 4u * i);
        if (!per) continue;
        if (indice ? (x == (uint32_t)(int32_t)(int16_t)r16(per + 2u)) : (x == per)) return 1u;
    }
    return 0u;
}

uint8_t* sf3_rc_vig_lo = 0; uint8_t* sf3_rc_vig_hi = 0;
void (*sf3_rc_vig_fn)(uint8_t* p, uint32_t v, void* desde) = 0;
__attribute__((noinline)) void sf3_rc_vig(uint8_t* p, uint32_t v) { if (sf3_rc_vig_fn) sf3_rc_vig_fn(p, v, __builtin_return_address(0)); }
