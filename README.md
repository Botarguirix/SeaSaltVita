# Sea Salt para PS Vita

![Sea Salt para PS Vita](motor/vita/arte/carga.png)

Port no oficial y sin ánimo de lucro de **Sea Salt** para PS Vita. Es un motor propio que lee los archivos de **tu copia original** del juego y los ejecuta en la consola.

> **Aquí no está el juego.** Este repositorio no incluye gráficos, música, sonidos, textos ni niveles de Sea Salt. Sin una copia original comprada, no sirve para jugar.

## Hace falta tu copia original

Compra el juego: [Sea Salt en Steam](https://store.steampowered.com/app/983350/). Es la versión con la que se ha hecho el port.

De tu instalación salen todos los archivos: `data.win`, los `audiogroup*.dat` y la música `.ogg`. Las herramientas los convierten **en tu PC** y el resultado es solo para **tu consola**.

## No a la piratería

- No uses este port con copias descargadas o prestadas. No se da ayuda con ellas.
- No pidas ni compartas los archivos del juego, ni los originales ni los convertidos.
- **No compartas ningún VPK ya compilado.** El personal lleva los datos del juego. El otro, aunque no lleve datos, contiene la lógica del juego traducida a código de la Vita.
- No lo vendas ni cobres por instalarlo.

| Se puede compartir | No se puede compartir |
|---|---|
| El enlace a este repositorio | `data.win`, la música y cualquier archivo del juego |
| El código de este repositorio | Las carpetas `work/` y `build/` |
| Capturas, vídeos y resultados de tus pruebas | Cualquier `.vpk` o `eboot.bin` compilado |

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

En desarrollo. Arranca, muestra el título y el mapa, y se puede pelear. **Todavía no se ha jugado entero en la consola.**

| Dónde | fps en la consola |
|---|---|
| Título y mapa | 60 |
| Granja, 40 criaturas | 60 |
| Granja, 80 criaturas | 58-60 |
| Granja, 160 criaturas | 35-42 |
| Ciudad, 80 criaturas | 31-40, con algún tirón |

Medido a 444 MHz con los recortes activados, en una consola con los plugins CapUnlocker y DMR. Sin ellos no se ha probado. Faltan por medir los jefes.

**Recortes:** las criaturas que te siguen deciden su camino en uno de cada dos o tres fotogramas, y se usa el modo económico del propio juego (sin niebla, con menos fuego, sangre y partículas). Para quitarlos, crea un archivo vacío llamado `sinrecortes` en `ux0:data/seasalt/save`.

Detalles y pendientes: [docs/ROADMAP.md](docs/ROADMAP.md).

## Qué necesitas

- Sea Salt comprado e instalado en el PC.
- Una PS Vita con homebrew y `libshacccg.suprx` en `ur0:data`. Probado en el firmware 3.65.
- Para compilar en Windows: [VitaSDK](https://vitasdk.org) con vitaGL, MSYS2 (UCRT64) con CMake, Ninja, SDL2, zlib y libvorbis, y Python 3.

## Cómo se prepara

Desde la carpeta del proyecto. Cambia `<juego>` por la carpeta donde tienes instalado Sea Salt.

1. Compila las herramientas de PC:

   ```
   cmake -S motor -B build/pc -G Ninja
   cmake --build build/pc
   ```

2. Convierte los datos de tu copia:

   ```
   build/pc/vsconv all "<juego>/data.win" "<juego>" work/out
   build/pc/vsaudio "<juego>" work/out/vsdata/snd
   python tools/shaders.py "<juego>/data.win" work/out/vsdata/shaders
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
- **El arte de la LiveArea** (`motor/vita/arte` y `motor/vita/sce_sys`) es de Botarguirix, autor del port. No lo reutilices sin su permiso.
- `motor/third_party` contiene `stb_image` y `stb_truetype`, de Sean Barrett.

Si representas a los dueños del juego y quieres cambiar o retirar algo, abre un *issue*.
