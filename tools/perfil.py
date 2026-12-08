"""Resume el perfil por funcion (VS_PERFIL). Uso: perfil.py registro build/vita/vsvita sala [cuantas]   (arm-vita-eabi-addr2line y nm en el PATH)"""
import collections, re, subprocess, sys
log, elf, sala = sys.argv[1:4]; N = int(sys.argv[4]) if len(sys.argv) > 4 else 40; base = 0; cur = None; T = collections.Counter(); C = collections.defaultdict(collections.Counter); tot = 0; lst = collections.defaultdict(list)
for l in open(log, encoding='latin1'):
    if m := re.search(r'\[perfil\] base (\w+)', l): base = int(m[1], 16)
    elif m := re.search(r'\[perfil\] (\d+) muestras sala (\S+)', l): cur = m[2]; lst[cur].append([int(m[1]), []])
    elif l.startswith('[perfil] ') and cur: lst[cur][-1][1] += [x.split(':') for x in l.split()[1:]]
b = lst[sala][1:] or lst[sala]   # sin el primer tramo (entrada a la sala)
for n, v in b:
    tot += n
    for f, p, k in v: T[int(f, 16)] += int(k); C[int(f, 16)][int(p, 16)] += int(k)
ref = int(re.search(r'^(\w+) T main$', subprocess.run(['arm-vita-eabi-nm', elf], capture_output=True, text=True).stdout, re.M)[1], 16) & ~1
def nom(a, c={0: '-'}):
    if a not in c: c[a] = re.sub(r'\((?!anonymous).*', '', subprocess.run(['arm-vita-eabi-addr2line', '-Cfe', elf, hex((a & ~1) - (base & ~1) + ref)], capture_output=True, text=True).stdout.split('\n')[0])[:60]
    return c[a]
print(sala, tot, 'muestras')
for f, k in T.most_common(N): print('%5.1f%% %-48s <- %s' % (100 * k / tot, nom(f), ', '.join('%s %.1f' % (nom(p)[:34], 100 * q / tot) for p, q in C[f].most_common(3))))
