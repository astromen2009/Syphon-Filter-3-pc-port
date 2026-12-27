#!/usr/bin/env python3
# decomp/herramientas/recomp.py - TRADUCTOR AUTOMATICO de las funciones del juego a C.
#
# Cada funcion MIPS del ejecutable se convierte, instruccion a instruccion, en una funcion C
# (c/auto/rc_XXXX.c) que hace exactamente lo mismo sobre la memoria del juego: los registros
# son c->r[n], la pila es la del juego, los saltos son goto. No es C "bonito": es C fiel.
# Sirve para tener YA toda la logica corriendo como codigo propio (sin emulador) y comprobada
# con SF3N_DECOMP=comprobar; las funciones que queramos cambiar se reescriben a mano despues
# (c/dano.c, c/mensajes.c...), y esas mandan sobre las automaticas.
#
# Lo que no se traduce (coprocesador GTE, syscall, saltos raros) no se inventa: en ese punto la
# funcion "sale" (c->pc = direccion; return 1) y el emulador sigue desde ahi hasta que vuelve.
#
# Uso: python3 recomp.py            (lee mapas/funciones.csv y original/SCUS_946.40)
import struct, os, csv, collections

AQUI = os.path.dirname(os.path.abspath(__file__)); RAIZ = os.path.dirname(AQUI)
EXE = os.path.join(RAIZ, 'original', 'SCUS_946.40'); BASE = 0x80010000
b = open(EXE, 'rb').read()[0x800:]
W = struct.unpack('<%dI' % (len(b) // 4), b[:len(b) // 4 * 4])
def w(a): return W[(a - BASE) >> 2]
def s16(x): return x - 0x10000 if x & 0x8000 else x

F = [r for r in csv.DictReader(open(os.path.join(RAIZ, 'mapas', 'funciones.csv'))) if r['zona'] == 'juego']
INI = {int(r['dir'], 16): int(r['fin'], 16) for r in F}
NOM = {int(r['dir'], 16): r['nombre'] for r in F}
IDX = {a: i for i, a in enumerate(sorted(INI))}
SIMB = {}
for l in open(os.path.join(RAIZ, 'mapas', 'simbolos.txt'), encoding='utf-8'):
    t = l.split('#')[0].split()
    if len(t) >= 2:
        try: SIMB[int(t[0], 16)] = t[1]
        except ValueError: pass
# modo propio: llamadas en C ANTES de una instruccion (direccion -> codigo C)
GANCHOS_C = {0x8004dde4: 'rc_rival(c);',
             # (diagnostico del combate: solo si el port pone sf3_rc_diag)
             0x8008dc04: 'rc_diag(c, 1u);', 0x8008ccc0: 'rc_diag(c, 2u);', 0x8008bae0: 'rc_diag(c, 3u); rc_golpe(c);', 0x8004f2f8: 'rc_diag(c, 4u);'}   # func_8004dd74: rival = jugador mas cercano (con extras)
MANUAL = set()   # funciones reescritas a mano en c/manual/rc_XXXXXXXX.c (mandan sobre las automaticas)
_md = os.path.join(RAIZ, 'c', 'manual')
if os.path.isdir(_md):
    for f in os.listdir(_md):
        if f.startswith('rc_') and f.endswith('.c'):
            try: MANUAL.add(int(f[3:11], 16))
            except ValueError: pass
ZCOD = [(0x80010000, 0x800c8000), (0x800f0000, 0x8010c000)]
def en_codigo(a): return any(lo <= a < hi for lo, hi in ZCOD)
# destinos de tablas de saltos (switch): palabras de las zonas de datos que apuntan a codigo
TABLAS = collections.defaultdict(set)
inis = sorted(INI)
import bisect
def func_de(a):
    k = bisect.bisect_right(inis, a) - 1
    return inis[k] if k >= 0 and a < INI[inis[k]] else None
for i, x in enumerate(W):
    a = BASE + i * 4
    if not en_codigo(a) and x & 3 == 0 and 0x80010000 <= x < 0x800c8000:
        f = func_de(x)
        if f is not None and x != f: TABLAS[f].add(x)

INFO = {}
ENTRADAS = {}
def R(n): return 'c->r[%d]' % n
def campos(x): return x >> 26, (x >> 21) & 31, (x >> 16) & 31, (x >> 11) & 31, (x >> 6) & 31, x & 63

def lee(x):
    """registros que LEE la instruccion (para el retraso de carga del R3000)."""
    op, rs, rt, rd, sh, fn = campos(x)
    if op == 0:
        if fn in (0, 2, 3): return {rt}
        if fn in (8, 9, 17, 19): return {rs}
        if fn in (16, 18, 12, 13): return set()
        return {rs, rt}
    if op == 1: return {rs}
    if op in (2, 3, 15): return set()
    if op in (4, 5): return {rs, rt}
    if op in (6, 7): return {rs}
    if 8 <= op <= 14: return {rs}
    if op in (32, 33, 35, 36, 37): return {rs}
    if op in (34, 38): return {rs, rt}
    if op in (40, 41, 43, 42, 46): return {rs, rt}
    return {rs, rt}
def es_carga(x):   # (mfc2/cfc2 tambien llegan con retraso, como una carga)
    return (x >> 26) in (32, 33, 34, 35, 36, 37, 38) or ((x >> 26) == 18 and not (x >> 25) & 1 and ((x >> 21) & 31) in (0, 2))
def es_salto(x):
    op, rs, rt, rd, sh, fn = campos(x)
    return op in (2, 3, 4, 5, 6, 7) or (op == 1 and rt in (0, 1, 16, 17)) or (op == 0 and fn in (8, 9))

def simple(a, x):
    """C de una instruccion sin salto. None = no se traduce (se sale al emulador)."""
    op, rs, rt, rd, sh, fn = campos(x); im = x & 0xffff; si = s16(im)
    def D(n, e): return ('%s = %s;' % (R(n), e)) if n else '(void)(%s);' % e
    if x == 0: return ';'
    if op == 0:
        if fn == 0: return D(rd, '%s << %d' % (R(rt), sh))
        if fn == 2: return D(rd, '%s >> %d' % (R(rt), sh))
        if fn == 3: return D(rd, '(uint32_t)((int32_t)%s >> %d)' % (R(rt), sh))
        if fn == 4: return D(rd, '%s << (%s & 31)' % (R(rt), R(rs)))
        if fn == 6: return D(rd, '%s >> (%s & 31)' % (R(rt), R(rs)))
        if fn == 7: return D(rd, '(uint32_t)((int32_t)%s >> (%s & 31))' % (R(rt), R(rs)))
        if fn == 16: return D(rd, 'c->hi')
        if fn == 18: return D(rd, 'c->lo')
        if fn == 17: return 'c->hi = %s;' % R(rs)
        if fn == 19: return 'c->lo = %s;' % R(rs)
        if fn == 24: return '{ int64_t t = (int64_t)(int32_t)%s * (int64_t)(int32_t)%s; c->lo = (uint32_t)t; c->hi = (uint32_t)((uint64_t)t >> 32); }' % (R(rs), R(rt))
        if fn == 25: return '{ uint64_t t = (uint64_t)%s * (uint64_t)%s; c->lo = (uint32_t)t; c->hi = (uint32_t)(t >> 32); }' % (R(rs), R(rt))
        if fn == 26: return 'rc_div(c, %s, %s);' % (R(rs), R(rt))
        if fn == 27: return 'rc_divu(c, %s, %s);' % (R(rs), R(rt))
        if fn in (32, 33): return D(rd, '%s + %s' % (R(rs), R(rt)))
        if fn in (34, 35): return D(rd, '%s - %s' % (R(rs), R(rt)))
        if fn == 36: return D(rd, '%s & %s' % (R(rs), R(rt)))
        if fn == 37: return D(rd, '%s | %s' % (R(rs), R(rt)))
        if fn == 38: return D(rd, '%s ^ %s' % (R(rs), R(rt)))
        if fn == 39: return D(rd, '~(%s | %s)' % (R(rs), R(rt)))
        if fn == 42: return D(rd, '(uint32_t)((int32_t)%s < (int32_t)%s)' % (R(rs), R(rt)))
        if fn == 43: return D(rd, '(uint32_t)(%s < %s)' % (R(rs), R(rt)))
        return None
    if op in (8, 9): return D(rt, '%s + %s' % (R(rs), '0x%xu' % (si & 0xffffffff)))
    if op == 10: return D(rt, '(uint32_t)((int32_t)%s < %d)' % (R(rs), si))
    if op == 11: return D(rt, '(uint32_t)(%s < 0x%xu)' % (R(rs), si & 0xffffffff))
    if op == 12: return D(rt, '%s & 0x%xu' % (R(rs), im))
    if op == 13: return D(rt, '%s | 0x%xu' % (R(rs), im))
    if op == 14: return D(rt, '%s ^ 0x%xu' % (R(rs), im))
    if op == 15: return D(rt, '0x%xu' % (im << 16))
    ad = '%s + 0x%xu' % (R(rs), si & 0xffffffff)
    # acceso a memoria: si no es RAM ni scratchpad (hardware), se sale al emulador ANTES de hacerlo
    # (%%SAL%% lo cambia traduce() por la salida con el ajuste de tiempo)
    def M(alineada, cuerpo):
        return '{ uint8_t* p = rc_p(%s); if (!p) { %%SAL%% } %s }' % (('(%s) & ~3u' % ad) if alineada else ad, cuerpo)
    if op == 32: return M(0, D(rt, '(uint32_t)(int32_t)(int8_t)*p'))
    if op == 33: return M(0, D(rt, '(uint32_t)(int32_t)(int16_t)rc_ld16(p)'))
    if op == 35: return M(0, D(rt, 'rc_ld32(p)'))
    if op == 36: return M(0, D(rt, '(uint32_t)*p'))
    if op == 37: return M(0, D(rt, '(uint32_t)rc_ld16(p)'))
    if op == 34: return M(1, D(rt, 'rc_lwl_p(%s, %s, p)' % (R(rt), ad)))
    if op == 38: return M(1, D(rt, 'rc_lwr_p(%s, %s, p)' % (R(rt), ad)))
    if op == 40: return M(0, '*p = (uint8_t)%s;' % R(rt))
    if op == 41: return M(0, 'rc_st16(p, (uint16_t)%s);' % R(rt))
    if op == 43: return M(0, 'rc_st32(p, %s);' % R(rt))
    if op == 42: return M(1, 'rc_swl_p(%s, %s, p);' % (ad, R(rt)))
    if op == 46: return M(1, 'rc_swr_p(%s, %s, p);' % (ad, R(rt)))
    # GTE (coprocesador 2): se usa el del emulador, sobre su mismo estado
    if op == 18:
        if (x >> 25) & 1: return 'sf3_gte_cmd(0x%08xu);' % x
        if rs == 0: return D(rt, 'sf3_gte_rd(%d)' % rd)
        if rs == 2: return D(rt, 'sf3_gte_rc(%d)' % rd)
        if rs == 4: return 'sf3_gte_wd(%d, %s);' % (rd, R(rt))
        if rs == 6: return 'sf3_gte_wc(%d, %s);' % (rd, R(rt))
        return None
    if op == 50: return M(0, 'sf3_gte_wd(%d, rc_ld32(p));' % rt)
    if op == 58: return M(0, 'rc_st32(p, sf3_gte_rd(%d));' % rt)
    return None   # cop0 (estado de la CPU), syscall, etc.

def condicion(x):
    op, rs, rt, rd, sh, fn = campos(x)
    if op == 4: return '%s == %s' % (R(rs), R(rt))
    if op == 5: return '%s != %s' % (R(rs), R(rt))
    if op == 6: return '(int32_t)%s <= 0' % R(rs)
    if op == 7: return '(int32_t)%s > 0' % R(rs)
    if op == 1 and rt == 0: return '(int32_t)%s < 0' % R(rs)
    if op == 1 and rt == 1: return '(int32_t)%s >= 0' % R(rs)
    return None

def constantes(ini, fin):
    """(modo propio) propagacion de constantes por la funcion: direccion -> {registro: valor} a la ENTRADA de
    cada instruccion (solo lo que vale lo mismo por todos los caminos). Sirve para ver lw de 0x8012dd30 escritos
    como base+desplazamiento (p. ej. g_j1 + 0x594)."""
    def escribe(x):
        op, rs, rt, rd, sh, fn = campos(x)
        if op == 0: return rd if fn not in (8, 24, 25, 26, 27, 17, 19, 12, 13) else None
        if 8 <= op <= 15 or 32 <= op <= 38: return rt
        if op in (16, 18) and rs in (0, 2): return rt
        return None
    def paso(st, a, x):
        op, rs, rt, rd, sh, fn = campos(x); im = x & 0xffff
        n = dict(st); d = escribe(x)
        v = None
        if op == 15: v = im << 16
        elif op in (8, 9) and (rs == 0 or rs in st): v = ((st.get(rs, 0) if rs else 0) + s16(im)) & 0xffffffff
        elif op == 13 and (rs == 0 or rs in st): v = (st.get(rs, 0) if rs else 0) | im
        elif op == 0 and fn == 33 and (rs == 0 or rs in st) and (rt == 0 or rt in st): v = ((st.get(rs, 0) if rs else 0) + (st.get(rt, 0) if rt else 0)) & 0xffffffff
        if d:
            n.pop(d, None)
            if v is not None: n[d] = v
        if op == 3 or (op == 0 and fn == 9):   # llamada: se pierden los registros que no se guardan
            for r_ in [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 31]: n.pop(r_, None)
        return n
    ENT = {ini: {}}; pend = [ini]
    def junta(a, st):
        if not (ini <= a < fin): return
        if a not in ENT: ENT[a] = dict(st); pend.append(a); return
        v = ENT[a]; m = {k: val for k, val in v.items() if st.get(k) == val}
        if m != v: ENT[a] = m; pend.append(a)
    vueltas = 0
    while pend and vueltas < 200000:
        vueltas += 1
        a = pend.pop(); st = ENT[a]; x = w(a)
        if not es_salto(x):
            junta(a + 4, paso(st, a, x)); continue
        op, rs, rt, rd, sh, fn = campos(x)
        st1 = paso(st, a, x)
        if a + 4 >= fin: continue
        st2 = paso(st1, a + 4, w(a + 4))
        if op == 2: junta((a & 0xf0000000) | ((x & 0x3ffffff) << 2), st2)
        elif op == 0 and fn == 8: pass
        elif op == 3 or (op == 0 and fn == 9): junta(a + 8, st2)
        else:
            junta(a + 4 + (s16(x & 0xffff) << 2), st2); junta(a + 8, st2)
    return ENT

def traduce(ini, fin, out, st):
    n = (fin - ini) // 4
    etiquetas = set(TABLAS.get(ini, ()))
    for a in range(ini, fin, 4):
        x = w(a); op = x >> 26
        if condicion(x): etiquetas.add(a + 4 + (s16(x & 0xffff) << 2))
        if op == 2: etiquetas.add((a & 0xf0000000) | ((x & 0x3ffffff) << 2))
        if op == 1 and ((x >> 16) & 31) in (16, 17): etiquetas.add(a + 4 + (s16(x & 0xffff) << 2))   # bal local
    etiquetas = {e for e in etiquetas if ini <= e < fin}
    # TIEMPO: 1 tic por instruccion, como el emulador. Tramos = trozos lineales (empiezan en la
    # entrada, en cada etiqueta y tras cada salto con su hueco). Al empezar un tramo se suma su
    # largo; si con el se pasaria del limite (siguiente evento de la maquina), se sale al emulador
    # al principio del tramo, y el emulador sigue instruccion a instruccion (tiempo exacto).
    huecos = {a + 4 for a in range(ini, fin, 4) if es_salto(w(a))}
    inicios = {ini} | (etiquetas - huecos)      # (un salto directo a un hueco de retraso se cuenta aparte)
    for a in range(ini, fin, 4):
        if es_salto(w(a)) and a + 8 < fin: inicios.add(a + 8)
    inicios = sorted(i for i in inicios if ini <= i < fin)
    finde = {}
    for k, i0 in enumerate(inicios):
        e = inicios[k + 1] if k + 1 < len(inicios) else fin
        for q in range(i0, e, 4): finde[q] = e
    def sale(a, vuelve=None):
        """sale al emulador ANTES de ejecutar 'vuelve' (por defecto a); descuenta lo no ejecutado del tramo."""
        v = a if vuelve is None else vuelve
        resto = (finde[v] - v) // 4 if v in finde else 0    # fuera de la funcion: ya se ejecuto todo el tramo
        return ('c->n -= %d; ' % resto if resto else '') + 'c->pc = 0x%08xu; return 1;' % v
    def tramo(a):
        if a not in inicios: return ''
        k = (finde[a] - a) // 4
        return 'if (c->n + %d > c->lim) { c->pc = 0x%08xu; return 1; } c->n += %d; ' % (k, a, k)
    def ir(t):
        if ini <= t < fin: return 'goto L_%08x;' % t
        if t in INI: return 'if (sf3_rc_vale[%d]) { c->pc = 0x%08xu; return rc_%08x(c); } %s' % (IDX[t], t, t, sale(t))   # salto de cola
        return sale(t)
    def carga_mal(a, x):
        """carga cuyo resultado lee la instruccion siguiente (retraso de carga): no se traduce."""
        if not es_carga(x) or a + 4 >= fin: return False
        rt = (x >> 16) & 31; nx = w(a + 4)
        if rt == 0 or rt not in lee(nx): return False
        if (x >> 26) in (34, 38) and (nx >> 26) in (34, 38) and ((nx >> 16) & 31) == rt: return False   # lwl+lwr
        return True
    if ini in MANUAL:
        # reescrita a mano: c/manual/rc_%08x.c. Aqui solo se calculan sus entradas (las mismas).
        out_real = out; out = []
    out.append('int rc_%08x(sf3_ctx* c)   /* %s, %d instrucciones */\n{' % (ini, NOM[ini], n))
    # Se puede entrar al principio (c->pc = ini) o REANUDAR en cualquier inicio de tramo (el port vuelve
    # al C despues de que el emulador hiciera algo). Al reanudar no se sabe a donde vuelve la funcion
    # (ra0 = 1, imposible): su "jr ra" devuelve 1 y el port sigue desde alli.
    out.append('    uint32_t ra0 = c->r[31];')
    out.append('    if (c->pc != 0x%08xu) { ra0 = 1u; switch (c->pc) { %s default: return 1; } }' % (ini, ' '.join('case 0x%08xu: goto L_%08x;' % (e, e) for e in inicios if e != ini)))
    ENTRADAS[ini] = [(e, lee(w(e))) for e in inicios]
    a = ini; salidas = 0
    luis = {}    # registro -> valor de su ultimo lui (solo para los comentarios)
    # MODO PROPIO (N jugadores): registros con el personaje del J2 ('p', lw de 0x8012dd30) o su indice
    # ('i', lh +2 de ese personaje). Al compararlos con otro registro se usa rc_esj2(): verdad si es el
    # J2 O CUALQUIER JUGADOR EXTRA. Asi el codigo "es un jugador?" del juego vale para N jugadores.
    j2 = {}
    CST = constantes(ini, fin)
    BALRET = set()
    for q in range(ini, fin, 4):
        xq = w(q)
        if (xq >> 26) == 1 and ((xq >> 16) & 31) in (16, 17) and ini <= q + 4 + (s16(xq & 0xffff) << 2) < fin: BALRET.add(q + 8)
    while a < fin:
        x = w(a); op, rs, rt, rd, sh, fn = campos(x)
        if a in inicios: luis = {}; j2 = {}
        luis0 = dict(luis); j20 = dict(j2)
        dst = rd if op == 0 else (rt if (8 <= op <= 15 or 32 <= op <= 38) else (31 if op == 3 else None))
        if dst: j2.pop(dst, None)
        if op == 35 and luis0.get(rs) is not None and ((luis0[rs] + s16(x & 0xffff)) & 0xffffffff) == 0x8012dd30: j2[rt] = 'p'
        elif op == 35 and rs and CST.get(a, {}).get(rs) is not None and ((CST[a][rs] + s16(x & 0xffff)) & 0xffffffff) == 0x8012dd30: j2[rt] = 'p'
        if op == 33 and j20.get(rs) == 'p' and (x & 0xffff) == 2: j2[rt] = 'i'
        if op == 15: luis[rt] = (x & 0xffff) << 16
        elif rt in luis and op not in (40, 41, 42, 43, 46, 4, 5, 6, 7, 1) and not (op in (8, 9) and rs == rt): luis.pop(rt, None)
        if op == 0 and rd in luis: luis.pop(rd, None)
        pre = (('L_%08x: ' % a) if (a in etiquetas or a in inicios) else '') + tramo(a)
        if a in GANCHOS_C: pre += GANCHOS_C[a] + ' '
        if not es_salto(x):
            cc = None if carga_mal(a, x) else simple(a, x)
            if cc is not None and op == 0 and fn == 38 and rd and (rs in j20 or rt in j20) and not (rs in j20 and rt in j20):
                t_, o_ = (rs, rt) if rs in j20 else (rt, rs)
                cc = '%s = rc_esj2(%s, %s, %d) ? 0u : 1u;   /* modo propio: J2 o extra */' % (R(rd), R(o_), R(t_), 1 if j20[t_] == 'i' else 0)
            if cc is not None and op in (8, 9, 32, 33, 34, 35, 36, 37, 38, 40, 41, 42, 43, 46) and luis0.get(rs) is not None:
                ea = (luis0[rs] + s16(x & 0xffff)) & 0xffffffff
                nm = SIMB.get(ea)
                if nm is None:
                    for k_ in range(1, 0x10):
                        if (ea - k_) in SIMB: nm = '%s+0x%x' % (SIMB[ea - k_], k_); break
                if nm: cc += '   /* %s */' % nm
            if cc is None: cc = sale(a); salidas += 1
            cc = cc.replace('%SAL%', sale(a))
            out.append('    %s%s' % (pre, cc)); a += 4; continue
        # salto con hueco de retraso
        d = a + 4
        if d >= fin: out.append('    %s%s' % (pre, sale(a))); salidas += 1; a += 4; continue
        xd = w(d)
        cd = None if (es_salto(xd) or carga_mal(d, xd) or d in inicios) else simple(d, xd)   # (d en inicios: datos que parecen codigo)
        if cd is None: out.append('    %s%s' % (pre, sale(a))); salidas += 1; a += 4; continue
        cd = cd.replace('%SAL%', sale(a, a))      # hardware en el hueco: el emulador repite desde el salto
        ret = a + 8
        L = []
        cond = condicion(x)
        if op in (4, 5) and (rs in j20 or rt in j20) and not (rs in j20 and rt in j20) and rs and rt:
            t_, o_ = (rs, rt) if rs in j20 else (rt, rs)
            cond = '%src_esj2(%s, %s, %d)' % ('' if op == 4 else '!', R(o_), R(t_), 1 if j20[t_] == 'i' else 0)
        if cond:
            t = a + 4 + (s16(x & 0xffff) << 2)
            L = ['{ const int s = %s; %s if (s) { %s } }' % (cond, cd, ir(t))]
        elif op == 2:
            t = (a & 0xf0000000) | ((x & 0x3ffffff) << 2)
            L = ['%s %s' % (cd, ir(t))]
        elif op == 3:
            t = (a & 0xf0000000) | ((x & 0x3ffffff) << 2)
            if t in INI: llama = 'if (rc_llama(c, %d, rc_%08x, 0x%08xu, 0x%08xu, sp0)) return 1;   /* %s */' % (IDX[t], t, t, ret, NOM.get(t, ''))
            else: llama = 'if (rc_fuera(c, 0x%08xu, 0x%08xu, sp0)) return 1;' % (t, ret)
            L = ['{ c->r[31] = 0x%08xu; %s { const uint32_t sp0 = c->r[29]; %s } }' % (ret, cd, llama)]
        elif op == 0 and fn == 8:      # jr
            if rs == 31:
                # vueltas de subrutinas locales (bal/bgezal dentro de la funcion): siguen en C
                locales = ' '.join('if (t == 0x%08xu) goto L_%08x;' % (r_, r_) for r_ in sorted(BALRET))
                L = ['{ const uint32_t t = c->r[31]; %s %s c->pc = t; return t != ra0; }' % (cd, locales)]
            else:
                casos = ' '.join('case 0x%08xu: goto L_%08x;' % (e, e) for e in sorted(TABLAS.get(ini, ())) if ini <= e < fin)
                L = ['{ const uint32_t t = %s; %s switch (t) { %s default: c->pc = t; return 1; } }' % (R(rs), cd, casos)]
        elif op == 0 and fn == 9:      # jalr
            L = ['{ const uint32_t t = %s; %s %s { const uint32_t sp0 = c->r[29]; if (sf3_rc_llamar(c, t, 0x%08xu, sp0)) return 1; } }'
                 % (R(rs), ('c->r[%d] = 0x%08xu;' % (rd, ret)) if rd else '', cd, ret)]
        elif op == 1 and rt in (16, 17) and ini <= a + 4 + (s16(x & 0xffff) << 2) < fin:
            # bltzal/bgezal a una subrutina local (dibuja_sala: "bal"): ra = a+8 y salto dentro de la funcion
            t = a + 4 + (s16(x & 0xffff) << 2)
            cnd = '1' if rs == 0 and rt == 17 else ('(int32_t)%s >= 0' % R(rs) if rt == 17 else '(int32_t)%s < 0' % R(rs))
            L = ['{ const int s = %s; c->r[31] = 0x%08xu; %s if (s) { goto L_%08x; } }' % (cnd, ret, cd, t)]
        else:
            L = [sale(a)]; salidas += 1    # bltzal/bgezal
        out.append('    %s%s' % (pre, L[0]))
        # el hueco de retraso, por si alguien salta justo a el
        if d in etiquetas:
            out.append('    goto L_%08x_sig;' % d)
            out.append('    L_%08x: if (c->n + 1 > c->lim) { c->pc = 0x%08xu; return 1; } c->n += 1; %s' % (d, d, cd.replace(sale(a, a), 'c->pc = 0x%08xu; return 1;' % d)))
            out.append('    L_%08x_sig: ;' % d)
        a += 8
    out.append('    c->pc = 0x%08xu; return 1;\n}\n' % fin)
    if ini in MANUAL: out_real.append('/* %s (%08x): reescrita a mano en c/manual/rc_%08x.c */\n' % (NOM[ini], ini, ini)); out = out_real
    st['salidas'] += salidas
    llam = set(); indirectas = 0
    for q in range(ini, fin, 4):
        x = w(q); op = x >> 26
        if op == 3: llam.add((q & 0xf0000000) | ((x & 0x3ffffff) << 2))
        if op == 2:
            t = (q & 0xf0000000) | ((x & 0x3ffffff) << 2)
            if not (ini <= t < fin): llam.add(t)
        if op == 0 and (x & 63) == 9: indirectas += 1
        if op == 0 and (x & 63) == 8 and ((x >> 21) & 31) != 31: indirectas += 1
    INFO[ini] = (salidas, indirectas, sorted(llam))
    return salidas

def main():
    dest = os.path.join(RAIZ, 'c', 'auto'); os.makedirs(dest, exist_ok=True)
    for f in os.listdir(dest):
        if f.startswith('rc_') and f.endswith('.c'): os.remove(os.path.join(dest, f))
    st = collections.Counter(); grupos = collections.defaultdict(list)
    for a in inis: grupos[a >> 16].append(a)
    with open(os.path.join(dest, 'rc_decl.h'), 'w') as fh:
        fh.write('// GENERADO por herramientas/recomp.py. No editar.\n')
        for a in inis: fh.write('int rc_%08x(sf3_ctx* c);\n' % a)
        for a in inis: fh.write('#define RCIDX_%08x %d\n' % (a, IDX[a]))   # indice en sf3_rc_tabla
    con_salidas = {}
    for g, lst in sorted(grupos.items()):
        out = ['// GENERADO por herramientas/recomp.py desde original/SCUS_946.40. No editar a mano:',
               '// para cambiar una funcion se reescribe en c/*.c y se apunta en c/tabla.c.',
               '#include "rc.h"\n']
        for a in lst:
            k = traduce(a, INI[a], out, st)
            if k: con_salidas[a] = k
        open(os.path.join(dest, 'rc_%04x.c' % g), 'w').write('\n'.join(out))
    with open(os.path.join(dest, 'rc_tabla.c'), 'w') as fh:
        fh.write('// GENERADO por herramientas/recomp.py. No editar.\n#include "rc.h"\n')
        for a in inis:
            if INFO[a][2]: fh.write('static const uint32_t ll_%08x[] = {%s};\n' % (a, ', '.join('0x%08xu' % t for t in INFO[a][2])))
        for a in inis:
            fh.write('static const uint32_t en_%08x[] = {%s};\n' % (a, ', '.join('0x%08xu, 0x%08xu' % (e, sum(1 << r_ for r_ in m)) for e, m in ENTRADAS[a])))
        fh.write('const sf3_rc sf3_rc_tabla[] = {\n')
        for a in inis:
            sal, ind, ll = INFO[a]
            m0 = 0
            for r_ in lee(w(a)): m0 |= 1 << r_
            h = 2166136261
            for q in range(a, INI[a], 4): h = ((h ^ w(q)) * 16777619) & 0xffffffff
            fh.write('    {0x%08xu, 0x%08xu, rc_%08x, "%s", %d, %d, %d, %s, 0x%08xu, 0x%08xu, %d, en_%08x},\n' % (a, INI[a], a, NOM[a], sal, ind, len(ll), ('ll_%08x' % a) if ll else '0', m0, h, len(ENTRADAS[a]), a))
        fh.write('};\nconst int sf3_rc_tabla_n = %d;\n' % len(inis))
    print('funciones traducidas:', len(inis), ' instrucciones:', sum((INI[a] - a) // 4 for a in inis))
    print('funciones con algun punto sin traducir (salen al emulador):', len(con_salidas), ' puntos:', st['salidas'])

if __name__ == '__main__':
    main()
