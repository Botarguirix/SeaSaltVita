# Sea Salt en PS Vita: estado y pasos

Todo lo marcado como hecho se ha visto **solo en PC**. En la consola (07-12): el programa arranca en unos 2 s, pero se quedo en negro al entrar en el menu y la consola dejo de responder al cerrarlo. La version siguiente (shaders uno a uno) esta compilada y **sin probar**.

## Hecho
- El conversor lee el juego (GameMaker Studio 2, bytecode 17) y no falta ninguna funcion.
- Titulo, prologo, mapa, tutorial con ejercito, room_harbour_1 y room_farm_1 se ven en PC.
- Las 194 salas desde la numero 5 corren unos 600 pasos con 40 criaturas, moviendose y atacando, sin cerrarse ninguna. Las mas caras de logica: room_city_3, room_woods_flamehunter_road y room_city_4.
- Codigo nativo: 4981 de 4982 scripts (la tabla de 40000 instrucciones de obj_..._id_list se interpreta: cierra el compilador de la Vita), con el mismo resultado que el interprete en la prueba de room_farm_1.
- Ejercito de 160 criaturas en room_farm_1: de 20,8 a 4,5 ms de logica por paso en PC. Estados identicos.
- Version de Vita compilada: build/vita/vsvita.vpk (7 MB, sin datos del juego).
- Campana con el robot (`VS_BOT=1`, salta paredes y sus criaturas no mueren): tutorial, puerto, bosque, granjas y ciudad hasta el alquimista, sin cierres. "Continuar" carga la partida guardada. No sustituye a jugar de verdad.
- Arreglado: tras el primer jefe la sala no terminaba (los eventos Create se saltaban en salas con room_persistent puesto durante la partida).
- Arreglado: numero + "240" es una suma (titulo de opciones del mapa); audio_sound_get_gain devuelve el volumen real.
- Sonidos: los 1063 tienen archivo, salvo uno vacio en el original. 17 musicas (sobre todo de jefes) se leen sueltas de la carpeta del juego: en la Vita van en `game/`.
- Tiles en `tiles.bin`, leidos al entrar en cada sala: game.vsd baja de 45 a 10 MB.
- Sonido convertido: de 1,2 GB a 197 MB.

## Falta en PC
1. Jugar de verdad: dificultad, resto de la campana desde el alquimista, rutas alternativas, arena y opciones.
2. Escuchar el sonido y la musica.
3. Revisar: borde horizontal en el tinte del suelo del tutorial, superficies como textura extra de un shader (posible giro vertical), marco rojo del modo ataque.
4. (hecho) Aviso "suma string+real".
5. Coste: mp_potential_step_object, colisiones entre criaturas y salas de hasta 20000 tiles.
6. Quitar del motor lo que no usa este juego (logros, bossrush, debugtour, divLuz, capaLuz) y los comentarios heredados.

## Falta en la consola
1. Probar la version con shaders uno a uno: el registro dice cual se compila (`[shader] N`) y cuanto tarda. Los globales con valor se pasan a `static` para el compilador de la Vita.
2. Medir memoria, carga y ms por frame: titulo, prologo, tutorial, room_farm_1 con 40, 80 y 160 criaturas.
3. Shaders (29) y luces.
4. Segun lo medido, decidir recortes visibles. Meta: 60 fps y juego completo.

## Como repetir las pruebas
- VPK personal con los datos (no compartir): `python tools/vpk_personal.py "<carpeta del juego>"`.
- Robot: `VS_BOT=1 vsrunner <vsdata> <juego> <carpeta de partida vacia> --turbo --frames 150000`.
- Sonido: `VS_GRABASON=archivo` graba lo que suena (s16 estereo 44100).
- Convertir: `build/pc/vsconv all` y despues `build/pc/vsaudio` (vsconv reescribe los wav de data.win).
- Codigo nativo: `build/pc/vsaot work/out/vsdata/game.vsd build/aot_gen 6000`, borrar los aot_NNN.cpp que sobren de antes, configurar con cmake y compilar.
- Ejercito: `VS_EJERCITO=40 vsrunner ... --det 5 --hash 100 --warp room_map 60 room_farm_1 --bench 1300 --frames 2500` (40 de cada uno de 4 tipos). Las huellas deben coincidir antes y despues de cada cambio.
- `VS_COLCHECK=1` compara cada choque con el metodo lento.
