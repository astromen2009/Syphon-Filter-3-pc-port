#!/usr/bin/env python3
# Translates the game code to C from YOUR OWN disc. Nothing it writes is part of the repository.
#   python generar.py DISC      DISC = the .cue or .bin of the USA disc, or an extracted SCUS_946.40
# Output: decomp/c/auto/*.c and decomp/c/manual/rc_*.c (needed to compile the game).
import hashlib, json, os, re, shutil, struct, subprocess, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHA256 = 'b4b32cc92e6b8634762893b637bc9a471442edbeb7569afcfb18eafbe82b9460'


def exe_del_disco(ruta):
    """SCUS_946.40 out of a .cue/.bin (2352 bytes per sector, mode 2) or the file itself."""
    if ruta.lower().endswith('.cue'):
        m = re.search(r'FILE\s+"([^"]+)"', open(ruta, encoding='utf-8', errors='replace').read())
        if not m: sys.exit('no FILE line in ' + ruta)
        ruta = os.path.join(os.path.dirname(os.path.abspath(ruta)), m.group(1))
    with open(ruta, 'rb') as f:
        if f.read(8) == b'PS-X EXE': f.seek(0); return f.read()
        def lee(lba, n):
            out = bytearray()
            for k in range((n + 2047) // 2048): f.seek((lba + k) * 2352 + 24); out += f.read(2048)
            return bytes(out[:n])
        pvd = lee(16, 2048)
        if pvd[1:6] != b'CD001': sys.exit('not a raw .bin disc image: ' + ruta)
        lba, n = struct.unpack_from('<I', pvd, 158)[0], struct.unpack_from('<I', pvd, 166)[0]; d = lee(lba, n); i = 0
        while i < len(d):
            if d[i] == 0: i = (i // 2048 + 1) * 2048; continue
            e = d[i:i + d[i]]
            if e[33:33 + e[32]].split(b';')[0] == b'SCUS_946.40': return lee(struct.unpack_from('<I', e, 2)[0], struct.unpack_from('<I', e, 10)[0])
            i += d[i]
    sys.exit('SCUS_946.40 not found: the USA disc is needed')


def funcion(raiz, direccion):
    """Lines of one translated function."""
    t = open(os.path.join(raiz, 'c', 'auto', 'rc_%s.c' % direccion[:4]), encoding='utf-8').read().split('\n')
    a = next(i for i, l in enumerate(t) if l.startswith('int rc_%s(' % direccion)); b = t.index('}', a)
    return t[a:b + 1]


def aplica(base, cambios):
    out = []; p = 0
    for a, b, nuevo in cambios: out += base[p:a] + nuevo; p = b
    return out + base[p:]


def main():
    if len(sys.argv) != 2: sys.exit('usage: python generar.py DISC.cue')
    b = exe_del_disco(sys.argv[1])
    if hashlib.sha256(b).hexdigest() != SHA256: sys.exit('this SCUS_946.40 is not the expected one (USA disc)')
    os.makedirs(os.path.join(RAIZ, 'original'), exist_ok=True); open(os.path.join(RAIZ, 'original', 'SCUS_946.40'), 'wb').write(b)
    man = os.path.join(RAIZ, 'c', 'manual'); cam = os.path.join(RAIZ, 'cambios'); recomp = [sys.executable, os.path.join(RAIZ, 'herramientas', 'recomp.py')]
    for f in os.listdir(man):
        if re.match(r'rc_[0-9a-f]{8}\.c$', f): os.remove(os.path.join(man, f))
    subprocess.run(recomp, check=True, stdout=subprocess.DEVNULL)
    hechas = [(f[:-5], aplica(funcion(RAIZ, f[3:11]), json.load(open(os.path.join(cam, f), encoding='utf-8')))) for f in sorted(os.listdir(cam)) if f.endswith('.json')]
    for n, t in hechas: open(os.path.join(man, n + '.c'), 'w', encoding='utf-8', newline='\n').write('\n'.join(t))
    subprocess.run(recomp, check=True)


if __name__ == '__main__': main()
