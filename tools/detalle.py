"""Velocidad, objetos por sala, capas, llamadas a shaders y formato del audio. Uso: detalle.py carpeta_del_juego"""
import struct, sys, glob, os
from collections import Counter
b = open(sys.argv[1] + '/data.win', 'rb').read(); u = lambda o: struct.unpack_from('<I', b, o)[0]; st = lambda o: b[o:b.index(b'\0', o)].decode('utf8', 'replace'); ch = {}; o = 8
while o < len(b) - 8: ch[b[o:o+4].decode('latin1')] = (o + 8, u(o + 4)); o += 8 + u(o + 4)
P = lambda q: [u(q + 4 + 4 * k) for k in range(u(q))]
g, n = ch['GEN8']; print('GEN8 final', b[g + n - 48:g + n].hex()); k = g + 128; k += 4 + 4 * u(k); print('fps', struct.unpack_from('<f', b, k + 40))
ob = [st(u(q)) for q in P(ch['OBJT'][0])]
for q in P(ch['ROOM'][0]):
    c = Counter(ob[u(i + 8)] for i in P(u(q + 48)))
    if sum(c.values()) > 600: print(st(u(q)), sum(c.values()), c.most_common(7))
f = ch['FUNC'][0]
print([(st(u(f + 4 + 12 * k)), u(f + 8 + 12 * k)) for k in range(u(f)) if st(u(f + 4 + 12 * k)) in ('shader_set', 'surface_create', 'surface_set_target', 'draw_text', 'instance_nearest', 'mp_grid_path', 'place_meeting', 'collision_line', 'ds_grid_create', 'gamepad_button_check', 'gamepad_axis_value', 'collision_circle', 'application_surface_draw_enable')])
def aud(d, o):
    r = Counter()
    for p in [struct.unpack_from('<I', d, o + 4 + 4 * k)[0] for k in range(struct.unpack_from('<I', d, o)[0])]: r[d[p+4:p+8]] += struct.unpack_from('<I', d, p)[0]
    return {a.decode('latin1'): round(v / 2**20, 1) for a, v in r.items()}
print('data.win', aud(b, ch['AUDO'][0]))
for x in sorted(glob.glob(sys.argv[1] + '/audiogroup*.dat')):
    d = open(x, 'rb').read(); print(os.path.basename(x), aud(d, d.index(b'AUDO') + 8))
