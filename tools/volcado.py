"""Lee una caida de la Vita: hilo, registros y posibles llamadas de la pila. Uso: volcado.py volcado.psp2dmp build/vita/vsvita (arm-vita-eabi-addr2line en el PATH)"""
import gzip, struct, subprocess, sys
e = open(sys.argv[1], 'rb').read(); e = gzip.decompress(e) if e[:2] == b'\x1f\x8b' else e; elf = sys.argv[2]
u = lambda b, o: struct.unpack_from('<I', b, o)[0]; cs = lambda b, o: b[o:o + 64].split(b'\0')[0].decode('latin1')
ph = u(e, 0x1C); sz, n = struct.unpack_from('<HH', e, 0x2A); mem = []; nota = {}
for i in range(n):
    t, o, v, _, f = struct.unpack_from('<5I', e, ph + i * sz)
    if t == 1: mem.append((v, e[o:o + f]))
    if t != 4: continue
    p = o
    while p + 12 <= o + f:
        a, d, _ = struct.unpack_from('<3I', e, p); q = p + 12 + (a + 3 & ~3); nota[e[p + 12:p + 12 + a].rstrip(b'\0').decode('latin1')] = e[q:q + d]; p = q + (d + 3 & ~3)
mods = []; b = nota['MODULE_INFO']; p = 8
for _ in range(u(b, 4)):
    k = u(b, p + 0x4C); nom = cs(b, p + 0x24); p += 0x50
    for s in range(k): mods.append((nom, s, u(b, p + 8), u(b, p + 12))); p += 0x14
    p += 0x10
base = u(open(elf, 'rb').read(64), 0x1C); eb = open(elf, 'rb').read(); segs = [p[2] for p in (struct.unpack_from('<8I', eb, base + 32 * i) for i in range(struct.unpack_from('<H', eb, 0x2C)[0])) if p[0] == 1]
principal = 'vsvita'
def sitio(a):
    for nom, s, ini, tam in mods:
        if ini <= a < ini + tam: return nom, s, a - ini
def linea(a):
    r = sitio(a)
    if not r: return '0x%08x' % a
    t = '0x%08x %s@%d+0x%x' % (a, *r)
    if r[0] == principal and r[1] == 0: t += ' ' + subprocess.run(['arm-vita-eabi-addr2line', '-Cfpe', elf, hex((segs[0] + r[2]) & ~1)], capture_output=True, text=True).stdout.strip()[:200]
    return t
b = nota['THREAD_REG_INFO']; p = 8; regs = {}
for _ in range(u(b, 4)): regs[u(b, p + 4)] = [u(b, p + 8 + 4 * i) for i in range(16)]; p += u(b, p)
b = nota['THREAD_INFO']; p = 8
for _ in range(u(b, 4)):
    uid, nom, mot, pc = u(b, p + 4), cs(b, p + 8), u(b, p + 0x74), u(b, p + 0x9C); p += u(b, p); r = regs.get(uid)
    print('%s motivo 0x%x PC %s' % (nom, mot, linea(pc)))
    if not r or (not mot and len(sys.argv) < 4): continue   # con un tercer argumento, la pila de todos los hilos
    print('  ' + ' '.join('r%d=%08x' % (i, x) for i, x in enumerate(r))); print('  LR ' + linea(r[14])); k = 0
    for v, d in mem:
        if v <= r[13] < v + len(d):
            for o in range((r[13] - v) & ~3, len(d) - 3, 4):
                x = u(d, o); q = sitio(x)
                if x & 1 and q and q[0] == principal and q[1] == 0: print('   +%04x %s' % (v + o - r[13], linea(x))); k += 1
