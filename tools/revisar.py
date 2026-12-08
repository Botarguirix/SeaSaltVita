"""Revision rapida de un juego de GameMaker para un port a Vita. Uso: revisar.py data.win [juego.exe]. Solo lee."""
import struct, sys, collections, re
b = open(sys.argv[1], 'rb').read(); u = lambda o: struct.unpack_from('<I', b, o)[0]
st = lambda o: b[o:b.index(b'\0', o)].decode('utf8', 'replace') if 0 < o < len(b) else '?'
ch = {}; o = 8
while o < len(b) - 8: ch[b[o:o+4].decode('latin1')] = (o + 8, u(o + 4)); o += 8 + u(o + 4)
L = lambda c: [u(ch[c][0] + 4 + 4 * k) for k in range(u(ch[c][0]))] if ch.get(c, (0, 0))[1] >= 4 else []
g = ch['GEN8'][0]; bc = b[g + 1]; ver = struct.unpack_from('<4I', b, g + 44); gms2 = ver[0] >= 2
print('nombre', st(u(g + 4)), '| formato', bc, '| version', ver, '| ventana', u(g + 60), u(g + 64))
print('bloques MiB', {k: round(v[1] / 2**20, 1) for k, v in ch.items() if v[1] > 300000})
nc = len(L('CODE')); print('CODE: %d entradas, %d KiB -> %s' % (nc, ch.get('CODE', (0, 0))[1] // 1024, 'VM (bytecode)' if nc else 'YYC (codigo nativo en el exe)'))
t0, tn = ch['TXTR']; dim = []; fm = collections.Counter()
for p in L('TXTR'):
    q = next((x for x in struct.unpack_from('<9I', b, p) if t0 < x < t0 + tn and b[x:x+4] in (b'\x89PNG', b'2zoq', b'fioq')), 0)
    if not q: dim.append((0, 0)); fm['externa'] += 1; continue
    m = b[q:q+4]; fm[m] += 1; dim.append(struct.unpack_from('>II', b, q + 16) if m == b'\x89PNG' else struct.unpack_from('<HH', b, q + 4))
px = sum(w * h for w, h in dim); print('texturas', len(dim), dict(fm), 'DXT5 MiB %.0f' % (px / 2**20), collections.Counter(dim).most_common(6))
area = collections.Counter()
for p in L('TPAG'): area[struct.unpack_from('<h', b, p + 20)[0]] += struct.unpack_from('<H', b, p + 4)[0] * struct.unpack_from('<H', b, p + 6)[0]
print('recortes', len(L('TPAG')), 'area usada DXT5 MiB %.0f' % (sum(area.values()) / 2**20))
print({k: len(L(k)) for k in ('SPRT', 'BGND', 'OBJT', 'SCPT', 'ROOM', 'SOND', 'FONT', 'PATH', 'TMLN', 'SHDR', 'SEQN', 'PSYS') if k in ch and k not in ('SEQN', 'PSYS')})
sh = [st(u(p)) for p in L('SHDR')]; print('shaders', len(sh), sh[:40])
vis = collections.Counter(); sp = collections.Counter(); R = []
for p in L('ROOM'):
    n, _, w, h, s = struct.unpack_from('<5I', b, p); bg, vw, ob, tl = struct.unpack_from('<4I', b, p + 40); v = u(vw + 4); r = struct.unpack_from('<9i', b, v); vis[(r[0], r[3:5], r[7:9])] += 1; sp[s] += 1; R.append((u(ob), st(n), w, h))
R.sort(reverse=True); print('vistas', vis.most_common(4), 'velocidad', sp.most_common(3)); print('salas mas pobladas', R[:5], 'media', sum(x[0] for x in R) // max(1, len(R)))
if ch.get('FUNC', (0, 0))[1] > 8 and nc:
    f, n = ch['FUNC']; print('FUNC entradas', u(f) if bc >= 15 else n // 12)
ss = b[ch['STRG'][0]:ch['STRG'][0] + ch['STRG'][1]]; print('grupos de texturas', [st(u(p)) for p in (lambda q: [u(q + 8 + 4 * k) for k in range(u(q + 4))])(ch['TGIN'][0])][:40] if ch.get('TGIN', (0, 0))[1] > 8 else '-')
if 'EXTN' in ch: print('extensiones', [x.decode() for x in sorted(set(re.findall(rb'[\w.]+\.(?:dll|ext)', ss)))][:20])
if len(sys.argv) > 2:
    e = open(sys.argv[2], 'rb').read(); pe = struct.unpack_from('<I', e, 60)[0]; mc, ns = struct.unpack_from('<HH', e, pe + 4); so = pe + 24 + struct.unpack_from('<H', e, pe + 20)[0]
    print('exe', 'x64' if mc == 0x8664 else 'x86' if mc == 0x14c else hex(mc), {e[so+40*k:so+40*k+8].rstrip(b'\0').decode('latin1'): '%.1f MiB' % (struct.unpack_from('<I', e, so + 40 * k + 16)[0] / 2**20) for k in range(ns)})
    nm = sorted(set(re.findall(rb'gml_(?:Script|Object|GlobalScript|Room)_\w+', e))); print('nombres gml_ en el exe', len(nm), '| firmas de proteccion', [x for x in (b'.bind', b'VMProtect', b'.vmp0', b'UPX0', b'Themida') if x in e[:4096]])
