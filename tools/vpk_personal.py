"""VPK personal para la consola propia: el de build/vita mas los datos del juego. NO COMPARTIR.
Uso: vpk_personal.py <carpeta del juego> [salida]   (desde la carpeta del proyecto)"""
import glob, os, shutil, sys, zipfile
juego = sys.argv[1]; sal = sys.argv[2] if len(sys.argv) > 2 else 'build/personal/seasalt_personal.vpk'
os.makedirs(os.path.dirname(sal), exist_ok=True); shutil.copyfile('build/vita/vsvita.vpk', sal); n = t = 0
with zipfile.ZipFile(sal, 'a', zipfile.ZIP_STORED) as z:
    def mete(f, a):
        global n, t
        z.write(f, a); n += 1; t += os.path.getsize(f)
    for d, _, fs in os.walk('work/out/vsdata'):
        for f in fs: mete(os.path.join(d, f), 'vsdata/' + os.path.relpath(os.path.join(d, f), 'work/out/vsdata').replace(os.sep, '/'))
    # musica que el juego lee suelta: la ya comprimida por tools/convertir.py si existe, si no la original
    comp = 'work/para_la_vita/game' if os.path.isdir('work/para_la_vita/game') else None
    for f in glob.glob(glob.escape(comp or juego) + '/*.ogg'): mete(f, 'game/' + os.path.basename(f))
print(sal, n, 'ficheros', t >> 20, 'MB')
