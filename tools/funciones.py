"""Funciones integradas que usa un data.win (bytecode 15/16) y cuales no estan en el motor. Uso: funciones.py data.win carpeta_src"""
import struct, sys, re, glob
b = open(sys.argv[1], 'rb').read(); u = lambda o: struct.unpack_from('<I', b, o)[0]; st = lambda o: b[o:b.index(b'\0', o)].decode('utf8', 'replace'); ch = {}; o = 8
while o < len(b) - 8: ch[b[o:o+4].decode('latin1')] = o + 8; o += 8 + u(o + 4)
f = ch['FUNC']; F = [(st(u(f + 4 + 12 * k)), u(f + 8 + 12 * k)) for k in range(u(f))]
src = '\n'.join(open(x, encoding='utf8', errors='replace').read() for x in glob.glob(sys.argv[2] + '/*.cpp')); have = set(re.findall(r'[a-z_0-9]+', src)); scr = {st(u(u(ch['SCPT'] + 4 + 4 * k))) for k in range(u(ch['SCPT']))}
I = [(n, c) for n, c in F if c and n not in scr and not n.startswith('gml_')]; M = [x for x in I if x[0] not in have]
print('integradas', len(I), 'faltan', len(M)); print(sorted(M, key=lambda x: -x[1]))
