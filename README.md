# Sea Salt para PS Vita

![Sea Salt para PS Vita](motor/vita/arte/carga.png)

Port no oficial y sin ánimo de lucro de **Sea Salt** para PS Vita. Es un motor propio que lee los archivos de **tu copia original** del juego y los ejecuta en la consola.

> **Aquí no está el juego.** Este repositorio no incluye gráficos, música, sonidos, textos ni niveles de Sea Salt. Sin una copia original comprada, no sirve para jugar.

## Descargas

En [Releases](../../releases) está el **VPK público** (solo el motor, unos 3 MB), con su huella SHA-256 en las notas. **No hay datos del juego**: los generas tú con `tools/convertir.py` a partir de tu copia original (ver "Forma rápida"). Usa siempre el VPK de la **misma versión** que tus herramientas: desde la v0.4.1 el sonido va en `.oga` y el VPK de la v0.4.0 no lo lee.

## Hace falta tu copia original

Compra el juego: [Sea Salt en Steam](https://store.steampowered.com/app/983350/). Es la versión con la que se ha hecho el port.

De tu instalación salen todos los archivos: `data.win`, los `audiogroup*.dat` y la música `.ogg`. Las herramientas los convierten **en tu PC** y el resultado es solo para **tu consola**.

## No a la piratería

- No uses este port con copias descargadas o prestadas. No se da ayuda con ellas.
- No pidas ni compartas los archivos del juego, ni los originales ni los convertidos.
- **Solo se puede compartir el VPK público** (solo el motor, ver más abajo). **No compartas tu VPK personal**: lleva los datos del juego o, aunque no los lleve, contiene la lógica del juego traducida a código de la Vita.
- No lo vendas ni cobres por instalarlo.

| Se puede compartir | No se puede compartir |
|---|---|
| El enlace a este repositorio | `data.win`, la música y cualquier archivo del juego |
| El código de este repositorio | Las carpetas `work/` y `build/` y lo que sale de `tools/convertir.py` |
| El VPK **público** (solo el motor, sin nada del juego) | Tu VPK **personal**, ni cualquier `eboot.bin` con código traducido |
| Capturas, vídeos y resultados de tus pruebas | Los datos convertidos (`vsdata`, `game`) |

Si te gusta Sea Salt, apoya a quienes lo hicieron: **YCJY Games**.

## Hecho con vibecoding

Este port está hecho con **vibecoding**. Una persona decide qué se hace, lo prueba en su consola y marca el rumbo; el código lo escribe una inteligencia artificial (Claude, de Anthropic) a partir de esas conversaciones.

Qué significa para ti:

- **El código no lo ha revisado línea a línea un programador.** Puede tener fallos raros o soluciones poco habituales.
- **Se comprueba con pruebas.** Las mejoras de velocidad se comparan con la versión anterior: mismo estado del juego, misma imagen. Los recortes que sí cambian algo se indican y se pueden quitar.
- **Se mide en una consola real**, no solo en el PC.
- **Úsalo bajo tu responsabilidad** y guarda copia de lo que te importe.

Si encuentras un fallo, cuenta qué estabas haciendo, en qué sala y qué viste. No adjuntes archivos del juego.

## Estado

**Versión v0.4.4 (alfa).** En desarrollo. Arranca, se puede pelear y recorrer el juego, pero **todavía no se ha jugado la campaña entera en la consola**: la partida más larga llegó hasta el primer jefe y varias salas más sin cierres.

Medido en una PS Vita a 444 MHz, con los plugins CapUnlocker y DMR (sin ellos no se ha probado), con la versión personal:

- El motor va a **60 fps** casi todo el tiempo. En una gira por 145 salas con **60 criaturas a la vez** (un caso extremo), 82 salas salen a 58 fps o más, 43 entre 50 y 58, 19 entre 40 y 50 y 1 por debajo de 40.
- Al entrar en algunas salas hay un tirón de 0,2 a 0,4 s.
- **Sonido:** sin cortes en las pruebas de combate (3 en una prueba larga; antes 117). El audio pesa 37,5 MB en vez de 231 gracias a una compresión agresiva, que **no se ha comprobado a oído**: si notas el sonido apagado, abre un *issue*.
- El **VPK público interpreta el juego y va más lento**: 16-30 fps con 40 criaturas peleando a la vez.
- Faltan por medir los jefes.
- **Novedades de la v0.4.4:** número y barra del oro bajo el orbe, y un panel pequeño de criaturas (cantidad y vida) arriba a la derecha; ambos se activan en el menú MODS (SELECT). Aún sin comprobar en una pelea real en la consola.

**Recortes (solo versión personal):** las criaturas que te siguen deciden su camino en uno de cada dos o tres fotogramas, los enemigos lejanos y las llamas quietas se actualizan menos, hay menos restos en el suelo y se usa el modo económico del propio juego (sin niebla, con menos fuego, sangre y partículas). Para quitarlos, crea un archivo vacío llamado `sinrecortes` en `ux0:data/seasalt/save`.

Detalles y pendientes: [docs/ROADMAP.md](docs/ROADMAP.md).

## Qué necesitas

- Sea Salt comprado e instalado en el PC.
- Una PS Vita con homebrew y `libshacccg.suprx` en `ur0:data`. Probado en el firmware 3.65.
- Para compilar en Windows: [VitaSDK](https://vitasdk.org) con vitaGL, MSYS2 (UCRT64) con CMake, Ninja, SDL2, zlib y libvorbis, y Python 3.

## Forma rápida: VPK público + tus datos

El **VPK público** lleva solo el motor: ni datos, ni código del juego traducido, ni los atajos de rendimiento. El juego se interpreta desde los datos que conviertes tú, en tu PC, a partir de **tu copia original** de Steam (la versión exacta con la que se hizo el port; se comprueba por hash).

1. Compra e instala Sea Salt en tu PC.
2. Compila las herramientas de PC una vez (ver más abajo: `cmake -S motor -B build/pc -G Ninja` y `cmake --build build/pc`).
3. Convierte tus datos. Deja todo en `work/para_la_vita/` con un `LEEME.txt`:

   ```
   python tools/convertir.py "<juego>"
   ```

4. Instala el VPK público en tu Vita con VitaShell. Si lo compilas tú: `cmake -S motor -B build/vita_publico -G Ninja -DCMAKE_TOOLCHAIN_FILE=<vitasdk>/share/vita.toolchain.cmake -DVS_PUBLICO=ON` y luego `cmake --build build/vita_publico`; sale `build/vita_publico/vsvita.vpk`.
5. Copia a la consola, dentro de `ux0:data/seasalt/`, las carpetas `vsdata` y `game` de `work/para_la_vita/` (unos 110 MB; el sonido va muy comprimido).
6. Abre el juego.

**Va más lento que la versión con código nativo**: sin ese código ni los atajos, el juego se interpreta. Medido en una Vita a 444 MHz, con 40 criaturas peleando a la vez va a 19-30 fps (con código nativo, a 60). Con pocas criaturas va mejor. Si quieres más velocidad para ti, haz tu versión personal (abajo); no la compartas.

Qué lleva el VPK público: el motor y el arte de la LiveArea (hecho para este port). Dentro del motor quedan unos 25 identificadores sueltos del juego (nombres de objetos y de scripts del menú) usados para ajustes de compatibilidad, y nada de su lógica ni de sus datos.

## Controles / Controls

![Mapa de controles de PS Vita / PS Vita control map](docs/controls.png)

Son los controles de mando que trae el juego por defecto (R ataca, △ invoca oro, ✕ interactúa, ○ vuelve, START pausa). El mapa se genera con `python -I tools/make_controls.py`.

## Menú MODS y fuentes

Pulsa **SELECT** en cualquier momento para abrir el menú MODS (otra vez SELECT o círculo para cerrarlo). Lleva:

- **Fuente / Font:** la original del juego, 4 del sistema de la Vita (negrita, normal, estrecha, con remates) y **15 fuentes libres** que van dentro del VPK (Audiowide, Bitcount Double, Handjet, Jersey 10 y 15, Micro 5, Orbitron, Pixelify Sans, Press Start 2P, Quantico, Share Tech Mono, Silkscreen, Tiny5, VT323 y Workbench). Son SIL OFL 1.1: los avisos de copyright y el texto de la licencia de cada una van en `fuentes/licencias/` del VPK y en `motor/vita/fuentes/`.
- **Tus propias fuentes:** copia archivos `.ttf` (hasta 2 MB cada uno) a `ux0:data/seasalt/fuentes/` y salen en la lista, por orden de nombre. Si quitas una, el juego vuelve a la original.
- **Tamaño del texto** y **Panel trasero** (los dos huecos de arriba del panel trasero hacen de L1 y R1).

Con el menú cerrado y todo en su valor original, el juego es idéntico (se comprueba con huellas del estado). El menú TRUCOS (SELECT + L + R) solo existe en la versión personal; el VPK público no lo lleva.

## Versión personal, con código nativo (solo para ti)

Desde la carpeta del proyecto. Cambia `<juego>` por la carpeta donde tienes instalado Sea Salt.

1. Compila las herramientas de PC:

   ```
   cmake -S motor -B build/pc -G Ninja
   cmake --build build/pc
   ```

2. Convierte los datos de tu copia (la misma conversión de la forma rápida: datos, sonido comprimido y shaders). Si ya lo hiciste, no hace falta repetirlo:

   ```
   python tools/convertir.py "<juego>"
   ```

3. Traduce la lógica a código nativo. Sin este paso va mucho más lento:

   ```
   build/pc/vsaot work/out/vsdata/game.vsd build/aot_gen 6000
   ```

4. Compila la versión de Vita, con `VITASDK` apuntando a tu VitaSDK:

   ```
   cmake -S motor -B build/vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=<vitasdk>/share/vita.toolchain.cmake
   cmake --build build/vita
   ```

5. Crea tu VPK personal e instálalo en tu Vita:

   ```
   python tools/vpk_personal.py "<juego>"
   ```

   Queda en `build/personal`. **Es solo para ti.**

La primera vez, algunos efectos tardan un poco en aparecer porque la consola los compila y los guarda.

## Derechos

- **Sea Salt**, su nombre, su logotipo y todo su contenido son de sus dueños. Este proyecto no está afiliado a YCJY Games ni a Sony, ni cuenta con su respaldo.
- `motor/third_party` contiene `stb_image` y `stb_truetype`, de Sean Barrett.
- Las 15 fuentes de `motor/vita/fuentes` son libres (**SIL Open Font License 1.1**); sus avisos de copyright y el texto de la licencia están en `motor/vita/fuentes/licencias/`.
- El arte de la LiveArea (`motor/vita/arte`) está hecho para este port y no son capturas del juego.

Si representas a los dueños del juego y quieres cambiar o retirar algo, abre un *issue*.
