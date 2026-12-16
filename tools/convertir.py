"""Convierte TU copia original de Sea Salt (Steam) en los datos que lee el VPK publico. Nada del juego se reparte.
Uso, desde la carpeta del proyecto:   python tools/convertir.py "<carpeta de Sea Salt>"
Sin argumento busca la carpeta de Steam. Deja todo en work/para_la_vita/ con un LEEME.txt; el registro, en work/convertir.log.
Se puede repetir: lo ya convertido no se rehace (--rehacer para empezar de cero)."""
import hashlib, os, shutil, subprocess, sys, time

# Version admitida: la de Steam con la que se hizo el port (app 983350)
DATA_WIN_SHA256 = '91feee0f85a03b564b7676cbf1f053db2401053745e2130af0aa0802d07b70c9'
DATA_WIN_BYTES = 418792730
STEAM = ['C:/Program Files (x86)/Steam/steamapps/common/Sea Salt', 'C:/Program Files/Steam/steamapps/common/Sea Salt',
         os.path.expanduser('~/.steam/steam/steamapps/common/Sea Salt')]
LOG = 'work/convertir.log'


def dice(t):
    print(t, flush=True)
    os.makedirs('work', exist_ok=True)
    with open(LOG, 'a', encoding='utf-8') as f:
        f.write(t + '\n')


def falla(t):
    dice('\nERROR: ' + t + '\nEl registro completo esta en ' + LOG)
    sys.exit(1)


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def herramienta(n):
    for c in ('build/pc/%s.exe' % n, 'build/pc/%s' % n):
        if os.path.exists(c):
            return os.path.abspath(c)   # ruta completa: en Windows una relativa con barras no se encuentra
    return None


def corre(titulo, cmd):
    dice('\n== ' + titulo + '\n   ' + ' '.join('"%s"' % c if ' ' in c else c for c in cmd))
    t0 = time.time()
    with open(LOG, 'a', encoding='utf-8') as lg:
        r = subprocess.run(cmd, stdout=lg, stderr=subprocess.STDOUT)
    if r.returncode != 0:
        falla('"%s" ha fallado (codigo %d).' % (titulo, r.returncode))
    dice('   listo en %.0f s' % (time.time() - t0))


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    rehacer = '--rehacer' in sys.argv
    if not os.path.exists('motor/CMakeLists.txt'):
        falla('Ejecutalo desde la carpeta del proyecto (la que tiene motor/ y tools/).')
    dice('Sea Salt para PS Vita: conversion de tu copia original (%s)' % time.strftime('%Y-%m-%d %H:%M'))
    juego = args[0] if args else next((c for c in STEAM if os.path.exists(c + '/data.win')), None)
    if not juego or not os.path.exists(juego + '/data.win'):
        falla('No encuentro tu copia de Sea Salt. Pasa la carpeta que tiene data.win:\n   python tools/convertir.py "<carpeta del juego>"\nEl juego hay que comprarlo: https://store.steampowered.com/app/983350/')
    dice('Juego: ' + juego)
    # 1. version: una sola, comprobada por hash
    dw = juego + '/data.win'
    if os.path.getsize(dw) != DATA_WIN_BYTES or sha256(dw) != DATA_WIN_SHA256:
        falla('Tu data.win no es la version admitida (Steam, %d bytes, sha256 %s...).\nActualiza el juego en Steam y vuelve a probar. Con otra version el resultado no esta garantizado.' % (DATA_WIN_BYTES, DATA_WIN_SHA256[:12]))
    dice('Version del juego: correcta')
    # 2. herramientas de PC
    vsconv, vsaudio = herramienta('vsconv'), herramienta('vsaudio')
    if not vsconv or not vsaudio:
        falla('Faltan las herramientas de PC (build/pc). Compilalas una vez:\n   cmake -S motor -B build/pc -G Ninja\n   cmake --build build/pc\n(Necesitas CMake, Ninja, SDL2, zlib y libvorbis: ver el README.)')
    # 3. conversion (lo ya hecho no se rehace)
    out = 'work/out/vsdata'
    if rehacer and os.path.exists('work/out'):
        shutil.rmtree('work/out')
    if not os.path.exists(out + '/game.vsd'):
        corre('Convertir datos, imagenes y rutas', [vsconv, 'all', dw, juego, 'work/out'])
    else:
        dice('\n== Datos ya convertidos (usa --rehacer para repetirlos)')
    # vsconv deja ya algunos wav en snd/: el paso de sonido solo esta hecho si existe la marca que se pone al terminar vsaudio
    marca = 'work/out/audio.v2.listo'   # v2: efectos en .oga y calidad baja (los datos de antes llevaban wav grandes)
    if not os.path.exists(marca) or rehacer:
        os.makedirs(out + '/snd', exist_ok=True)
        corre('Convertir sonidos', [vsaudio, juego, out + '/snd'])
        with open(marca, 'w') as f:
            f.write('vsaudio terminado\n')
    else:
        dice('== Sonidos ya convertidos')
    if not os.path.isdir(out + '/shaders') or not os.listdir(out + '/shaders'):
        corre('Extraer shaders', [sys.executable, 'tools/shaders.py', dw, out + '/shaders'])
    else:
        dice('== Shaders ya extraidos')
    # 4. dejarlo todo listo para copiar a la consola
    sal = 'work/para_la_vita'
    dice('\n== Preparando ' + sal)
    if os.path.exists(sal):
        shutil.rmtree(sal)
    shutil.copytree(out, sal + '/vsdata')
    os.makedirs(sal + '/game')
    n = antes = despues = 0
    for f in sorted(os.listdir(juego)):
        if f.lower().endswith('.ogg'):   # musica que el juego lee suelta de su carpeta: se vuelve a comprimir (-0,1), si sale mas pequena
            org, dst = juego + '/' + f, sal + '/game/' + f
            r = subprocess.run([vsaudio, '--reogg', org, dst, '-0.1'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            if r.returncode != 0 or not os.path.exists(dst) or os.path.getsize(dst) >= os.path.getsize(org):
                shutil.copyfile(org, dst)
            antes += os.path.getsize(org); despues += os.path.getsize(dst); n += 1
    dice('   musica suelta: %d archivos, %.1f MB -> %.1f MB' % (n, antes / 1048576, despues / 1048576))
    with open(sal + '/LEEME.txt', 'w', encoding='utf-8') as f:
        f.write('''Sea Salt para PS Vita: datos listos para tu consola
==================================================
Estos archivos salen de TU copia original de Sea Salt. Son solo para ti: no los compartas.

1. Instala el VPK publico (solo el motor) en tu Vita.
2. Copia estas dos carpetas a la consola, dentro de ux0:data/seasalt/
      vsdata   ->  ux0:data/seasalt/vsdata
      game     ->  ux0:data/seasalt/game
   (por USB con VitaShell o por FTP; unos 90 MB)
3. Abre el juego.

Notas
- El VPK publico no lleva codigo traducido del juego: interpreta el juego desde estos datos. Va mas lento que
  una version personal con codigo nativo (ver el README para hacerte la tuya).
- Necesitas libshacccg.suprx en ur0:data (shaders) y la consola con homebrew.
''')
    dice('Hecho: %d carpetas listas en %s (%d musicas sueltas).' % (2, sal, n))
    dice('Copia vsdata y game a ux0:data/seasalt/ de tu Vita (mira %s/LEEME.txt).' % sal)


if __name__ == '__main__':
    main()
