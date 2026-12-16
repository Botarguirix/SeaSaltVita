"""Adapta los shaders .esf al traductor GLSL de vitaGL. Uso: shaders_vita.py carpeta_shaders carpeta_salida [a|b|c]
a: sin comentarios y cada instruccion en una linea. b: a + rayos sin 'vec4(1.0...) *'. c: b + productos de los rayos sin '*' (dot)."""
import glob, os, re, sys
ent, sal = sys.argv[1:3]; modo = sys.argv[3] if len(sys.argv) > 3 else 'a'; os.makedirs(sal, exist_ok=True)
def limpia(s):
    s = re.sub(r'/\*.*?\*/', '', s, flags=re.S); s = re.sub(r'//[^\n]*', '', s); out = []; cur = ''
    for l in s.replace('\r', '').replace('\t', ' ').split('\n'):
        l = re.sub(r' +', ' ', l).strip()
        if not l: continue
        if l[0] == '#':
            if cur: out.append(cur); cur = ''
            out.append(l); continue
        cur = (cur + ' ' + l) if cur else l
        if cur.count('(') == cur.count(')') and cur[-1] in ';{})': out.append(cur); cur = ''
    return '\n'.join(out + ([cur] if cur else [])) + '\n'
def rayos(s):
    s = re.sub(r'vec4\(1\.0, 1\.0, 1\.0, 1\.0\) \* (rayStrength\([^;]*\));', r'vec4(1.0, 1.0, 1.0, 1.0); RAY\1', s)
    return re.sub(r'vec4 (rays\d) = vec4\(1\.0, 1\.0, 1\.0, 1\.0\); RAY(rayStrength\([^;]*\)\)?)(?=\n)', r'float f\1 = \2; vec4 \1 = vec4(f\1, f\1, f\1, f\1);', s)
def sinpor(s):
    i = s.find('float rayStrength'); 
    if i < 0: return s
    j = s.index('void main', i); m = re.search(r'iResolution\.x, ([\d.]+), 1\.0\)', s[i:j])
    cab = s[i:s.index('{', i)]
    return s[:i] + cab + '{\nvec2 sourceToCoord = coord - raySource;\nfloat cosAngle = dot(normalize(sourceToCoord), rayRefDirection);\nfloat t = dot(iTime, speed);\nfloat sa = sin(dot(cosAngle, seedA) + t);\nfloat sb = cos(t - dot(cosAngle, seedB));\nsa *= 0.15;\nsb *= 0.2;\nfloat r = clamp(0.75 + sa + sb, 0.0, 1.0);\nr *= clamp((iResolution.x - length(sourceToCoord)) / iResolution.x, ' + m[1] + ', 1.0);\nreturn r;\n}\n' + s[j:]
for f in glob.glob(ent + '/*.esf'):
    s = limpia(open(f, encoding='latin1').read())
    if modo in 'bc': s = rayos(s)
    if modo == 'c': s = re.sub(r'\* (-[\d.]+)', r'* (\1)', sinpor(s))
    open(sal + '/' + os.path.basename(f), 'w', newline='\n').write(s)
