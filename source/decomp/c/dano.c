#include "sf3.h"

#define G_NODO_LIBRE   (GP + 0x1ec)
#define G_NODOS_USADOS (GP + 0x1f0)
uint32_t nodo_meter(uint32_t cabeza, uint32_t valor)
{
    uint32_t n = r32(G_NODO_LIBRE);
    if (n == 0) return 0;
    uint32_t sig = r32(n + 8);
    w32(G_NODO_LIBRE, sig);
    w32(sig + 4, 0);
    w32(n, valor);
    uint32_t h = r32(cabeza);
    w32(n + 4, 0);
    w32(n + 8, h);
    h = r32(cabeza);
    if (h) w32(h + 4, n);
    w32(cabeza, n);
    w16(G_NODOS_USADOS, (uint16_t)(r16(G_NODOS_USADOS) + 1));
    return r32(cabeza);
}

uint32_t lista_anadir(uint32_t lista, uint32_t valor);
uint32_t lista_buscar(uint32_t cabeza, uint32_t nodo, uint32_t clave);
#define G_PERS_CON_EVENTOS (GP + 0x4c4)
static void personaje_evento_(uint32_t indice, uint32_t evento)
{
    uint32_t p = personaje((int32_t)indice);
    uint32_t lista = r32(r32(p + 0x10) + 0x10);
    if (evento == 0) return;
    uint32_t t = r32(GP + 0xb0c);
    if (t != 0 && rs16(GP + 0xb08) == rs16(p + 2)) {
        if (t < r32(0x801223b8u) - r32(GP + 0xb10)) { w32(GP + 0xb0c, 0); w32(GP + 0xb10, 0); }
        return;
    }
    if (lista_anadir(lista, evento) & 0xff) {
        if (lista_buscar(G_PERS_CON_EVENTOS, 0, p) == 0) nodo_meter(G_PERS_CON_EVENTOS, p);
    }
}
void personaje_evento(uint32_t indice, uint32_t evento)
{
    uint32_t s0 = sf3_sp(); sf3_pila(0x18);
    personaje_evento_(indice, evento);
    sf3_sp_poner(s0);
}

#define G_GOLPES        0x80138654u
#define G_GOLPE_PRIMERO (GP + 0xd05)
#define G_GOLPE_ULTIMO  (GP + 0xd06)
#define GOLPE_FIN       0x10u

void dano_aplicar(uint32_t herido, uint32_t origen, uint32_t atacante, uint32_t dano,
                  uint32_t zona, uint32_t directo, uint32_t punto, uint32_t dir);
void mensaje_enviar(uint32_t clase, uint32_t tipo, uint32_t id_a, uint32_t id_b, uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3);

uint32_t golpe_nuevo(void)
{
    uint32_t i = r8(G_GOLPE_ULTIMO);
    if (r8(G_GOLPE_PRIMERO) == GOLPE_FIN) {
        w8(G_GOLPES + 0x1d, GOLPE_FIN);
        w8(G_GOLPE_PRIMERO, 0);
        w8(G_GOLPE_ULTIMO, 1);
        return G_GOLPES;
    }
    for (int k = 0; k < 16; ++k) {
        i = i + 1; if (i >= 16) i = 0;
        if (r8(G_GOLPES + i * 32 + 0x1c) == 0) {
            uint32_t g = G_GOLPES + i * 32;
            uint32_t primero = r8(G_GOLPE_PRIMERO);
            w8(G_GOLPE_ULTIMO, (uint8_t)i);
            w8(g + 0x1d, (uint8_t)primero);
            w8(G_GOLPE_PRIMERO, (uint8_t)i);
            return g;
        }
    }
    return 0;
}

void golpe_quitar(uint32_t g, uint32_t anterior)
{
    if (anterior != GOLPE_FIN) w8(G_GOLPES + anterior * 32 + 0x1d, r8(g + 0x1d));
    else w8(G_GOLPE_PRIMERO, r8(g + 0x1d));
}

static void golpes_paso_(uint32_t sp)
{
    uint32_t i = r8(G_GOLPE_PRIMERO), anterior = GOLPE_FIN;
    if (i == GOLPE_FIN) return;
    do {
        uint32_t g = G_GOLPES + i * 32;
        uint8_t c = (uint8_t)(r8(g + 0x1c) - 1);
        w8(g + 0x1c, c);
        if (c != 0) anterior = i;
        else {
            w32(sp + 0x20, r32(g)); w32(sp + 0x24, (uint32_t)rs16(g + 8)); w32(sp + 0x28, r32(g + 4));
            w32(sp + 0x30, (uint32_t)rs16(g + 0xa)); w32(sp + 0x34, (uint32_t)rs16(g + 0xc)); w32(sp + 0x38, (uint32_t)rs16(g + 0xe));
            int32_t herido = rs16(g + 0x10);
            if (herido < 0) {
                sf3_llamar(0x8008a7c0u, 5, (uint32_t)rs16(g + 0x14), 0, r32(g + 0x18), sp + 0x20, sp + 0x30);
            } else {
                uint32_t p = personaje(herido);
                int vale = 1;
                if (r32(r32(p + 8)) == 0) {
                    if (herido != rs16(r32(G_J1) + 2) && !(r8(G_MODO_2J) != 0 && herido == rs16(r32(G_J2) + 2))) vale = 0;
                }
                if (vale && r8(p + 0x26) == 2 && !(r32(r32(p + 0x1c)) & 0x80)) vale = 0;
                if (vale)
                    dano_aplicar((uint32_t)rs16(g + 0x10), (uint32_t)rs16(g + 0x14), (uint32_t)rs16(g + 0x16), (uint32_t)rs16(g + 0x12),
                                 r32(g + 0x18), (uint32_t)(r16(g + 0x1e) & 1), sp + 0x20, sp + 0x30);
            }
            uint32_t w = r32(g + 0x1c);
            if (((w >> 17) & 0xf) > 0) {
                w8(g + 0x1c, 3);
                w = r32(g + 0x1c);
                w32(g + 0x1c, (w & 0xffe1ffffu) | (((((w >> 17) & 0xf) - 1) & 0xf) << 17));
            } else golpe_quitar(g, anterior);
        }
        i = r8(g + 0x1d);
    } while (i != GOLPE_FIN);
}
void golpes_paso(void)
{
    uint32_t s0 = sf3_sp(); uint32_t sp = sf3_pila(0x50);
    golpes_paso_(sp);
    sf3_sp_poner(s0);
}

static void personaje_matar_(int32_t indice)
{
    uint32_t p = personaje(indice);
    uint32_t e = r32(p + 0x18);
    if (rs16(e + 8) != -2) w16(e + 8, 0xffff);
    if (p == r32(G_J1) || p == r32(G_J2)) {
        w16(r32(p + 0x18) + 6, 0);
        if (r32(r32(p + 0x20) + 0x21c) != 0) sf3_llamar(0x80049fe4u, 2, p, 0);
    }
    if ((uint32_t)(r8(p + 0x26) - 1) >= 2) {
        uint32_t m = r32(p + 8);
        if (r8(m + 0xa) & 8) sf3_llamar(0x80018384u, 1, m);
    }
}
void personaje_matar(int32_t indice)
{
    uint32_t s0 = sf3_sp(); sf3_pila(0x18);
    personaje_matar_(indice);
    sf3_sp_poner(s0);
}

void mensaje_enviar(uint32_t clase, uint32_t tipo, uint32_t id_a, uint32_t id_b, uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3);
static int es_indice_de_jugador(int32_t indice)
{
    return indice == rs16(r32(G_J1) + 2) || (r8(G_MODO_2J) != 0 && indice == rs16(r32(G_J2) + 2));
}
void balazo_llega(uint32_t blanco);
static void balazo_(uint32_t a_atacante, uint32_t dato, uint32_t a_blanco, uint32_t a_dano, uint32_t a_codigo)
{
    uint32_t B = personaje((int16_t)a_blanco);
    uint32_t codigo = a_codigo & 0xffff;
    uint32_t dano = a_dano;
    uint32_t a3 = a_dano;
    int32_t blanco = (int16_t)a_blanco;

    if (r8(G_MODO_2J) != 0) {

        if (B == (uint32_t)rs16(r32(G_J1) + 2) || B == (uint32_t)rs16(r32(G_J2) + 2)) {
            uint32_t d = B == r32(G_J1) ? 0u : B == r32(G_J2) ? 0x44u : 0x1fffffbcu;
            if (!((r32(G_J_DATOS + d) >> 8) & 1)) return;
        }
    }

    int32_t atacante = (int16_t)a_atacante;
    uint32_t A = 0, arma = 0;
    if (atacante != -1) {
        A = personaje(atacante);
        if ((uint32_t)(r8(A + 0x26) - 1) < 2) {
            if (A == r32(G_J1) || A == r32(G_J2)) arma = r32(r32(A + 0x20) + 0xe4);
            else arma = r16(objeto(rs16(A + 2)) + 0x24) & 0x3f;
        }
    }

    if (A != 0) {
        if (A == r32(G_J1) || A == r32(G_J2)) {
            uint32_t clase_b = r8(B + 0x26);
            if ((uint32_t)(clase_b - 1) >= 2) {
                if (arma == 0x17 || arma == 0x1c) {
                    if (clase_b == 4 || clase_b == 0xe) dano = r16(r32(B + 0x18) + 8);
                    else {
                        uint32_t c = r8(objeto(rs16(B + 2)) + 0x2a);
                        dano = 0;
                        if (c == 0x61) return;
                    }
                } else if ((int16_t)dano == -2) dano = 0;
            }
            if (r8(0x801223e4u) != 0) {
                int32_t d = (int16_t)dano;
                if (d != -2) {
                    if (B == r32(G_J1) || B == r32(G_J2)) return;
                    a3 = (uint32_t)(d * 10);
                    int32_t s = (int32_t)((uint32_t)(d * 5) << 17) >> 16;
                    dano = (d < s) ? a3 : 0x7fffu;
                }
            }
        } else {
            if (r8(A + 0x26) == 2 && (r32(r32(A + 0x1c) + 4) & 1) && (uint32_t)(r8(B + 0x26) - 1) < 2) dano = 0x7fff;
        }
    }

    if (r8(B + 0x26) == 2) {
        uint32_t q = r32(B + 0x1c);
        if (q != 0 && !(r32(q) & 0x80)) {
            uint32_t e = r32(B + 0x18);
            if (!(rs16(e + 8) < (int16_t)dano)) return;
            w16(e + 8, 0);
            mensaje_enviar(1, 2, 0xffff, 0xffff, r16(B + 2) | 0xd0000u, 0, 0, 0);
            return;
        }
    }

    if ((int16_t)codigo != 0x892 && (arma == 0x18 || arma == 0x1b)) {
        uint32_t v = r32(A + 0x14);
        if (blanco == rs16(v)) {
            if (es_indice_de_jugador(blanco) && rs32(0x8013845cu) > 0) v = 0x80138450u;
            else v = r32(A + 0x14) + 0x4c;
        } else v = v + 0x5c;
        sf3_llamar(arma == 0x18 ? 0x80073798u : 0x8007374cu, 4, (uint32_t)atacante, v, (uint32_t)blanco, a3);
        return;
    }

    w16(r32(B + 0x18) + 4, (uint16_t)a_atacante);
    w16(r32(B + 0x18) + 0xa, (uint16_t)dato);
    uint32_t e = r32(B + 0x18);
    uint32_t d = dano;
    if (atacante != -1 && (r8(B + 0x24) & 0x10)) d = 0;
    w16(e + 0xc, (uint16_t)d);
    w16(r32(B + 0x18) + 0xe, (uint16_t)codigo);
    uint32_t ctl = r32(B + 0x10);
    if (ctl != 0 && rs16(r32(B + 0x18) + 8) > 0) {
        if (!es_indice_de_jugador(blanco) && r8(ctl + 0xc) == 0x11) sf3_llamar(0x80089e7cu, 2, B, A);
        personaje_evento((uint32_t)blanco, 0xf);
    }
    balazo_llega((uint32_t)blanco);
}
void balazo(uint32_t atacante, uint32_t dato, uint32_t blanco, uint32_t dano, uint32_t codigo)
{
    uint32_t s0 = sf3_sp(); sf3_pila(0x28);
    balazo_(atacante, dato, blanco, dano, codigo);
    sf3_sp_poner(s0);
}

#define G_IMPACTO   0x80138644u
static void copia4(uint32_t destino, uint32_t origen)
{
    uint32_t a = r32(origen), b = r32(origen + 4), c = r32(origen + 8), d = r32(origen + 12);
    w32(destino, a); w32(destino + 4, b); w32(destino + 8, c); w32(destino + 12, d);
}
static void impacto_en_hueso(uint32_t hueso)
{
    w32(G_IMPACTO, r32(hueso + 0x14));
    w32(G_IMPACTO + 4, (uint32_t)-(int32_t)r32(hueso + 0x18));
    w32(G_IMPACTO + 8, r32(hueso + 0x1c));
}
static uint32_t arma_de(uint32_t p)
{
    if (p == r32(G_J1) || p == r32(G_J2)) return r32(r32(p + 0x20) + 0xe4);
    return r16(objeto(rs16(p + 2)) + 0x24) & 0x3f;
}
static void balazo_llega_(uint32_t sp, uint32_t a_blanco)
{
    int32_t blanco = (int16_t)a_blanco;
    uint32_t P = personaje(blanco);
    uint32_t E = r32(P + 0x18);
    int32_t atacante = rs16(E + 0xa);
    int32_t origen = rs16(E + 4);
    uint32_t A = atacante != -1 ? personaje(atacante) : 0;
    uint32_t golpe = 0, directo = 0;
    uint32_t vuelo = 0, repeticiones = 0;
    uint32_t dir = sp + 0x20;

    if (r32(r32(P + 8)) == 0 && (A == r32(G_J1) || A == r32(G_J2))) {
        int sigue = 0;
        if (P == r32(G_J1) || P == r32(G_J2)) {
            uint32_t m = r32(P + 0x10), bit = 0x24;
            if (m & 3) { bit = ((m & 3) << 3) + 0x24; m &= ~3u; }
            if (r32(m + (bit >> 5) * 4) & (1u << (bit & 0x1f))) sigue = 1;
        }
        if (!sigue) {
            uint32_t c = r8(objeto(blanco) + 0x2a);
            if (c != 0x5d && c != 0xb) return;
        }
    }

    {
        uint32_t e = r32(P + 0x18);
        if (rs16(e + 8) == 0x7fff && (uint32_t)(r8(P + 0x26) - 1) >= 2) w16(e + 0xc, 0);
    }

    if (rs16(r32(P + 0x18) + 0xe) == 0x892 && r8(P + 0x26) != 0xf) {
        impacto_en_hueso(r32(r32(P + 8) + 0xc));
        copia4(dir, r32(P + 0x14) + 0x6c);
    } else if (origen != -1 && (uint32_t)(r8(A + 0x26) - 1) < 2) {

        uint32_t t = r32(A + 0x14);
        int hecho = 0;
        if (r8(P + 0x26) != 2) directo = 1;
        if (A == r32(G_J1) || A == r32(G_J2)) {
            uint32_t j = r32(A + 0x20);
            if (r32(j + 0x21c) != 0) {
                uint32_t v = r32(j + 0xe4) != 0x15 ? sf3_llamar(0x8004a0e8u, 2, A, 0)
                                                    : sf3_llamar(0x8004a1e0u, 2, A, (uint32_t)blanco);
                copia4(G_IMPACTO, v);
                copia4(dir, t + 0x6c);
                hecho = 1;
            }
        }
        if (!hecho) {
            if (blanco == rs16(t)) { copia4(G_IMPACTO, t + 0x4c); copia4(dir, t + 0x6c); }
            else if (blanco == rs16(t + 0x42)) { copia4(G_IMPACTO, t + 0x5c); copia4(dir, t + 0x7c); }
            else {
                uint32_t h = r32(r32(P + 8) + 0xc);
                w32(G_IMPACTO, r32(h + 0x14));
                directo = 0;
                w32(G_IMPACTO + 4, (uint32_t)-(int32_t)r32(h + 0x18));
                w32(G_IMPACTO + 8, r32(h + 0x1c));
                sf3_llamar(0x8008a400u, 3, G_IMPACTO, A, dir);
            }
        }
    } else {

        uint32_t h;
        if ((uint32_t)(r8(P + 0x26) - 1) < 2) {
            int32_t r = (int32_t)sf3_llamar(0x800f6f60u, 0);
            h = r32(r32(r32(P + 8) + 0x18) + (uint32_t)(r % 15) * 4);
        } else h = r32(r32(P + 8) + 0xc);
        impacto_en_hueso(h);
        if (atacante != -1) sf3_llamar(0x8008a400u, 3, G_IMPACTO, personaje(atacante), dir);
        else {
            uint32_t c = r32(r32(r32(r32(r32(G_J1) + 0x20) + 0xf8)));
            uint32_t x = r32(c + 0x14), y = r32(c + 0x18), z = r32(c + 0x1c);
            w32(dir, x - r32(G_IMPACTO));
            w32(dir + 4, (uint32_t)-(int32_t)y - r32(G_IMPACTO + 4));
            w32(dir + 8, z - r32(G_IMPACTO + 8));
        }
    }

    int aplicar = 1;
    if (es_indice_de_jugador(atacante) && r32(r32(A + 0x20) + 0xe4) == 0x17 && rs16(0x80122514u) == 0) {
        uint32_t v = (r32(0x80132fe4u) >> 6) & 0x3ff;
        if (v == 0x3fe) v = (uint32_t)-2;
        if ((uint32_t)rs16(E + 0xc) != v) aplicar = 0;
    }

    if (aplicar) {
        uint32_t zona = (uint32_t)rs16(r32(P + 0x18) + 2);
        if (origen < 0) {
            dano_aplicar((uint32_t)blanco, (uint32_t)origen, (uint32_t)atacante, (uint32_t)rs16(E + 0xc), zona, directo, G_IMPACTO, dir);
        } else {
            if (arma_de(A) != 0x1e) vuelo = sf3_llamar(0x80070270u, 2, (uint32_t)atacante, G_IMPACTO);
            else {
                vuelo = 3;
                if (rs16(r32(P + 0x18) + 8) != 0x7fff) repeticiones = (sf3_llamar(0x800f6f60u, 0) & 3) + 7;
            }
            if ((int32_t)vuelo > 0) golpe = golpe_nuevo();
            if (golpe != 0) {
                uint32_t w = r32(golpe + 0x1c);
                w32(golpe + 0x18, zona);
                w16(golpe + 0x10, (uint16_t)a_blanco);
                w32(golpe + 0x1c, (w & 0xffe1ffffu) | (repeticiones << 17));
                w8(golpe + 0x1c, (uint8_t)(vuelo + 1));
                w = r32(golpe + 0x1c);
                w16(golpe + 0x16, (uint16_t)atacante);
                w16(golpe + 0x14, (uint16_t)origen);
                w16(golpe + 0x12, r16(E + 0xc));
                w32(golpe + 0x1c, (w & 0xfffeffffu) | (directo << 16));
                w32(golpe, r32(G_IMPACTO));
                w16(golpe + 8, (uint16_t)r32(G_IMPACTO + 4));
                w32(golpe + 4, r32(G_IMPACTO + 8));
                w16(golpe + 0xa, (uint16_t)r32(dir));
                w16(golpe + 0xc, (uint16_t)r32(dir + 4));
                w16(golpe + 0xe, (uint16_t)r32(dir + 8));
            } else {
                dano_aplicar((uint32_t)blanco, (uint32_t)origen, (uint32_t)atacante, (uint32_t)rs16(E + 0xc), zona, directo, G_IMPACTO, dir);
            }
            if (atacante != -1) sf3_llamar(0x800713d0u, 3, A, G_IMPACTO, 0);
        }
    }

    if (es_indice_de_jugador(atacante) && r32(r32(A + 0x20) + 0xe4) == 0x17) return;
    w16(E + 0xa, 0xffff);
    w16(E + 4, 0xffff);
}
void balazo_llega(uint32_t blanco)
{
    uint32_t s0 = sf3_sp(); uint32_t sp = sf3_pila(0x68);
    balazo_llega_(sp, blanco);
    sf3_sp_poner(s0);
}

static uint32_t t_balazo_llega(const uint32_t* a) { balazo_llega(a[0]); return 0; }

#define G_J_BLINDAJE_PCT (G_J_DATOS + 2)
#define G_DANO_X10       0x801223e4u
static uint32_t desp_jugador(uint32_t p)
{
    return p == r32(G_J1) ? 0u : p == r32(G_J2) ? 0x44u : 0x1fffffbcu;
}
static int lleva_blindaje(uint32_t p)
{
    if (p == r32(G_J1) || p == r32(G_J2)) return 1;
    uint32_t o = objeto(rs16(p + 2));
    return r8(o + 0x2a) != 0x41 && (r16(o + 0x24) & 0x4000) != 0;
}
static void avisar(uint32_t p, uint32_t que) { mensaje_enviar(1, 2, 0xffff, 0xffff, r16(p + 2) | que, 0, 0, 0); }
static void empujar(uint32_t p, uint32_t v)
{
    uint32_t m;
    m = r32(p + 0xc); w32(m + 0x70, r32(m + 0x70) + r32(v));
    m = r32(p + 0xc); w32(m + 0x74, r32(m + 0x74) + r32(v + 4));
    m = r32(p + 0xc); w32(m + 0x78, r32(m + 0x78) + r32(v + 8));
}
static void parar_cuerpo(uint32_t p)
{
    w32(r32(p + 0xc) + 0x60, 0); w32(r32(p + 0xc) + 0x64, 0); w32(r32(p + 0xc) + 0x68, 0);
}
static void vector_empujon(uint32_t sp)
{
    w32(sp + 0x24, 0);
    sf3_llamar(0x80010b14u, 2, sp + 0x20, sp + 0x20);
    w32(sp + 0x30, sf3_llamar(0x80010654u, 2, r32(sp + 0x20), 0xfffe8000u));
    w32(sp + 0x34, sf3_llamar(0x80010654u, 2, r32(sp + 0x24), 0xfffe8000u));
    w32(sp + 0x38, sf3_llamar(0x80010654u, 2, r32(sp + 0x28), 0xfffe8000u));
}
static void dano_aplicar_(uint32_t sp, uint32_t a_herido, uint32_t a_origen, uint32_t a_atacante, uint32_t a_dano,
                          uint32_t directo, uint32_t punto, uint32_t dir)
{
    const uint32_t zona = sp + 0x98;
    int32_t herido = (int16_t)a_herido, origen = (int16_t)a_origen, atacante = (int16_t)a_atacante;
    uint32_t P = personaje(herido);
    uint32_t E = r32(P + 0x18);
    int32_t codigo = rs16(E + 0xe);
    int32_t dano = (int32_t)a_dano;
    int es_jug = P == r32(G_J1) || P == r32(G_J2);
    int resta_vida = 1;
    int mortal;

    if (es_indice_de_jugador(origen) && r8(P + 0x26) == 2) sf3_llamar(0x80089c4cu, 1, (uint32_t)herido);

    uint32_t arma = 0;
    if (origen != -1) {
        uint32_t O = personaje(origen);
        if ((uint32_t)(r8(O + 0x26) - 1) < 2) arma = arma_de(O);
    }
    if (arma == 0x12) { sf3_llamar(0x8008ebfcu, 3, (uint32_t)origen, punto, 0); return; }
    if (directo != 0 && arma != 0x18 && (uint32_t)(arma - 0x1b) >= 2)
        sf3_llamar(0x8008db44u, 3, (uint32_t)herido, punto, dir);

    {
        int en_blindaje;
        if (r8(G_MODO_2J) != 0 && es_jug && rs16(r32(P + 0x18) + 6) != 0 && dano != 0x7fff) en_blindaje = 1;
        else {
            int seguir = 1;
            en_blindaje = 0;
            if (rs16(r32(P + 0x18) + 8) == 0x7fff && r8(P + 0x26) == 2 && codigo != 0x13) seguir = 0;
            int a_be90 = !seguir;
            if (seguir) {
                if (!(arma == 0xf || arma == 0xc || (uint32_t)(arma - 0x1c) < 2 || rs16(r32(P + 0x18) + 6) == 0)
                    && (lleva_blindaje(P) || es_jug)) {
                    if (dano < 0) a_be90 = 1;
                    else if (!es_indice_de_jugador(origen)) a_be90 = 1;
                    else if (r32(0x8012d9b8u) == 0) a_be90 = 1;
                }
            }
            if (a_be90) {
                if (!(origen == -1 && codigo != 0x4d)
                    && !(arma == 0x18 || arma == 0x1f || arma == 0x12 || dano == 0x7fff)) en_blindaje = 1;
            }
        }
        if (en_blindaje) w32(zona, 0x17);
        else if (r8(P + 0x26) == 2 && lleva_blindaje(P) && codigo == 0x12) w16(r32(P + 0x18) + 6, 0);
    }

    if ((uint32_t)(r8(P + 0x26) - 1) >= 2) sf3_llamar(0x8008ba80u, 3, P, arma, zona);
    else avisar(P, 0x1f0000u);

    if (dano == -2 && rs16(r32(P + 0x18) + 8) != -2) {
        int32_t vida = rs16(r32(P + 0x18) + 8);
        if ((uint32_t)(r8(P + 0x26) - 1) < 2 && vida > 0 && r32(zona) != 0x17) {
            sf3_llamar(0x80090894u, 1, (uint32_t)rs16(P + 2));
            w16(r32(P + 0x18) + 8, 0xfffe);
            avisar(P, 0x110000u);
            avisar(P, 0x280000u);
            personaje_evento((uint32_t)herido, (uint32_t)codigo);
            sf3_llamar(0x80083bacu, 1, (uint32_t)herido);
            if (es_jug) return;
            if (sf3_llamar(0x80083c78u, 3, (uint32_t)herido, (uint32_t)origen, sp + 0x20) == 0) return;
            copia4(sp + 0x30, sp + 0x20);
            parar_cuerpo(P);
            empujar(P, sp + 0x30);
            return;
        }
        if (r32(zona) != 0x17) return;
        if (es_indice_de_jugador(origen)) sf3_llamar(0x8008b910u, 1, (uint32_t)herido);
        return;
    }

    if (codigo != 0x4d && codigo != 0x13 && codigo != 0x52)
        sf3_llamar(0x8008a7c0u, 5, (uint32_t)origen, P, r32(zona), punto, dir);

    if (rs16(r32(P + 0x18) + 8) == -2 && dano != -2) {
        w16(E + 8, 0xffff);
        sf3_llamar(0x80090894u, 1, (uint32_t)rs16(P + 2));
        avisar(P, 0xd0000u);
        avisar(P, 0x280000u);
        sf3_llamar(0x8007e0a4u, 1, (uint32_t)rs16(P + 2));
        sf3_llamar(0x8008b960u, 2, P, (uint32_t)atacante);
    }

    {
        uint32_t e = r32(P + 0x18);
        uint32_t v = r16(e + 8);
        if (((v + 1) & 0xffff) < 2) return;
        if ((int16_t)v == -2) return;
        mortal = (int16_t)v != 0x7fff;
        if (!mortal) w16(e + 0xc, 0);
    }

    if (mortal) {
        if (dano < 0) dano = -dano;

        if (r32(zona) == 0x17) {
            int32_t blindaje = rs16(r32(P + 0x18) + 6);
            int restar = 1;
            if (es_indice_de_jugador(origen)) {
                sf3_llamar(0x8008b910u, 1, (uint32_t)herido);
                if (r8(G_DANO_X10) != 0) restar = 0;
            }
            if (restar) {
                resta_vida = 0;
                if (r8(G_MODO_2J) == 0) blindaje -= dano;
                else {

                    int32_t pct = r8(G_J_BLINDAJE_PCT + desp_jugador(P));
                    blindaje -= pct != 0 ? (dano * 100) / pct : -1;
                }
            }
            if (blindaje <= 0) {
                blindaje = 0;
                if (r8(P + 0x26) == 2) { uint32_t o = objeto(rs16(P + 2)); w16(o + 0x24, r16(o + 0x24) & 0xbfff); }
            }
            w16(r32(P + 0x18) + 6, (uint16_t)blindaje);
        }

        if (resta_vida) {
            int32_t vida = rs16(r32(P + 0x18) + 8);
            if (dano < vida && vida != 0x7fff) w16(E + 8, (uint16_t)(r16(E + 8) - (uint32_t)dano));
            else if (sf3_llamar(0x8007dc40u, 0) != 0 && es_jug) w16(r32(P + 0x18) + 8, 0x96);
            else w16(E + 8, 0);
        }

        if (rs16(r32(P + 0x18) + 8) == 0) {

            uint32_t q = r32(P + 0x1c);
            if (!(q != 0 && rs32(q + 4) < 0)) sf3_llamar(0x80090894u, 1, (uint32_t)rs16(P + 2));
            avisar(P, 0xd0000u);
            avisar(P, 0x280000u);
            if (r32(P + 0x10) == 0) personaje_matar(herido);
            else {
                int empujon = 0;
                if (!es_jug) {
                    uint32_t v = sf3_llamar(0x80083c78u, 3, (uint32_t)herido, (uint32_t)origen, sp + 0x20);
                    if (v != 0) { codigo = (int32_t)v; empujon = 1; }
                } else {
                    personaje_evento((uint32_t)herido, 0xe);
                    w8(r32(P + 0x20) + 0x580, 0);
                }
                uint32_t evento = (uint32_t)codigo;
                if (!es_jug && !empujon) {
                    uint32_t m = r32(P + 0x10), bit = 1;
                    if (m & 3) { bit = ((m & 3) << 3) + 1; m &= ~3u; }
                    if ((r32(m + (bit >> 5) * 4) & (1u << (bit & 0x1f))) && ((uint32_t)(codigo - 0x10) < 2 || codigo == 0x13)) {
                        if ((int32_t)sf3_llamar(0x800f6f60u, 0) % 100 >= 0x29)
                            evento = (uint32_t)((int32_t)sf3_llamar(0x800f6f60u, 0) % 6 + 0x65);
                    }
                }
                personaje_evento((uint32_t)herido, evento);
                personaje_matar(herido);
                if ((empujon || codigo == 0x12) && (uint32_t)(r8(P + 0x26) - 1) < 2) {
                    if (empujon) {
                        copia4(sp + 0x30, sp + 0x20);
                        parar_cuerpo(P);
                    } else {
                        if (!es_jug) w8(r32(P + 0xc) + 0x102, rs16(objeto(herido) + 0x4a) == 0x5d ? 3 : 5);
                        if (origen != -1) {
                            sf3_llamar(0x8008a400u, 3, punto, personaje(origen), sp + 0x20);
                            uint32_t x = r32(sp + 0x20), z = r32(sp + 0x28);
                            w32(sp + 0x20, (uint32_t)-(int32_t)x);
                            w32(sp + 0x28, (uint32_t)-(int32_t)z);
                            vector_empujon(sp);
                            w32(sp + 0x34, r32(sp + 0x34) + 0x1c000u);
                        } else {
                            sf3_llamar(0x8008a400u, 3, 0x801227acu, P, sp + 0x20);
                            vector_empujon(sp);
                            w32(sp + 0x34, r32(sp + 0x34) + 0x20000u);
                        }
                    }
                    empujar(P, sp + 0x30);
                }
            }
            sf3_llamar(0x8008b960u, 2, P, (uint32_t)atacante);
        } else {

            if ((uint32_t)(r8(P + 0x26) - 1) < 2) {
                copia4(sp + 0x40, 0x8010d674u);
                if (origen != -1) sf3_llamar(0x8008a400u, 3, punto, personaje(origen), sp + 0x40);
                int hay_dir = r32(sp + 0x40) != 0 || r32(sp + 0x44) != 0 || r32(sp + 0x48) != 0;
                if (es_jug) {
                    if (r8(0x801223dcu) == 0) {
                        int32_t n = rs16(0x8012e2c4u);
                        int otra_voz = 0;
                        if (n >= 0x13) {
                            int32_t k = n < 0x1d ? 0 : P == r32(G_J1) ? 0 : P == r32(G_J2) ? 1 : -1;
                            otra_voz = (r32(G_J_DATOS + (uint32_t)(k * 0x44)) >> 12) & 1;
                        }
                        int32_t r = (int32_t)sf3_llamar(0x800f6f60u, 0);
                        if (otra_voz) sf3_llamar(0x8008fa58u, 4, 2, (uint32_t)(r % 5 + 0x2a), P, 0);
                        else sf3_llamar(0x8008fa58u, 4, 1, (uint32_t)(r % 5 + 0x1b), P, 0);
                        if (hay_dir) sf3_llamar(0x800a3400u, 3, P, sp + 0x40, 0);
                        else sf3_llamar(0x800a38b8u, 1, P);
                    }
                } else if (hay_dir) sf3_llamar(0x800a3400u, 3, P, sp + 0x40, 1);
            }
            uint32_t fn = r32(GP + 0x588);
            if (fn != 0) sf3_llamar(fn, 2, (uint32_t)herido, (uint32_t)atacante);
        }
    }

    if (mortal || r8(P + 0x26) == 0xd || rs16(0x8012e2c4u) == 2)
        mensaje_enviar(0xc, 4, (uint32_t)atacante, (uint32_t)herido, 0, 0, 0, 0);
}
void dano_aplicar(uint32_t herido, uint32_t origen, uint32_t atacante, uint32_t dano,
                  uint32_t zona, uint32_t directo, uint32_t punto, uint32_t dir)
{
    uint32_t s0 = sf3_sp(); uint32_t sp = sf3_pila(0x88);
    w32(sp + 0x98, zona);
    dano_aplicar_(sp, herido, origen, atacante, dano, directo, punto, dir);
    sf3_sp_poner(s0);
}
static uint32_t t_dano_aplicar(const uint32_t* a) { dano_aplicar(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]); return 0; }

static uint32_t t_nodo_meter(const uint32_t* a) { return nodo_meter(a[0], a[1]); }
static uint32_t t_personaje_evento(const uint32_t* a) { personaje_evento(a[0], a[1]); return 0; }
static uint32_t t_golpe_nuevo(const uint32_t* a) { (void)a; return golpe_nuevo(); }
static uint32_t t_golpe_quitar(const uint32_t* a) { golpe_quitar(a[0], a[1]); return 0; }
static uint32_t t_golpes_paso(const uint32_t* a) { (void)a; golpes_paso(); return 0; }
static uint32_t t_personaje_matar(const uint32_t* a) { personaje_matar((int16_t)a[0]); return 0; }
static uint32_t t_balazo(const uint32_t* a) { balazo(a[0], a[1], a[2], a[3], a[4]); return 0; }
