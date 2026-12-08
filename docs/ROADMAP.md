# Sea Salt en PS Vita: estado y pasos

Lo marcado como hecho se ha visto en PC. En la consola (08-12) se han visto el titulo y room_farm_1; por el registro pasan tambien el prologo y el mapa. Ya no se cierra al entrar en el menu.

## Hecho
- El conversor lee el juego (GameMaker Studio 2, bytecode 17) y no falta ninguna funcion.
- Titulo, prologo, mapa, tutorial con ejercito, room_harbour_1 y room_farm_1 se ven en PC.
- Las 194 salas desde la numero 5 corren unos 600 pasos con 40 criaturas, moviendose y atacando, sin cerrarse ninguna. Las mas caras de logica: room_city_3, room_woods_flamehunter_road y room_city_4.
- Codigo nativo: 4981 de 4982 scripts (la tabla de 40000 instrucciones de obj_..._id_list se interpreta: cierra el compilador de la Vita), con el mismo resultado que el interprete en la prueba de room_farm_1.
- Ejercito de 160 criaturas en room_farm_1: de 20,8 a 4,5 ms de logica por paso en PC. Estados identicos.
- Version de Vita compilada: build/vita/vsvita.vpk (7 MB, sin datos del juego, pero con su logica traducida: no compartir).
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
1. (hecho) Arranque y menu. Compilan los 29 shaders (0,4-1,2 s la primera vez; luego unos 15 ms desde `ux0:data/seasalt/shcache`). Causas del negro:
   - draw_set_font agotaba la memoria: las fuentes chinas y japonesas reservaban una ficha por cada hueco. Ahora van con indice.
   - `texture` es palabra reservada del compilador de Sony (shaders 17, 19, 20, 22): se renombra al cargar.
   - La libvitaGL instalada no comprueba errores: un shader que falla ya no se enlaza y el error sale en el registro.
2. Velocidad. Medido a 444 MHz, sin saltar dibujo, criaturas moviendose (ms por frame, meta 16,7 entre los dos):

   | Donde | fps al principio | Logica ahora | Dibujo ahora | fps ahora |
   |---|---|---|---|---|
   | Menu | 60 | 0,4 | 9 | 60 |
   | room_map | 29 | 0,4 | 11 | 60 |
   | room_farm_1, 40 criaturas | 25-30 | 7-8 | 5-6 | 60 |
   | room_farm_1, 80 | 14-19 | 9-10 | 6 | 58-60 |
   | room_farm_1, 160 | 7 | 15-17 | 8-12 | 35-42 |
   | room_city_3, 80 | 10-12 | 14-20 | 9-14 | 31-40 |

   - Sin cambiar nada del juego (huellas e imagenes iguales): sonidos sin fopen de prueba, choques por medio pixel, mascaras de 32 bits, textos fuera de pantalla, choques con evento vacio (obj_minion contra obj_minion) y tiles por bloques.
   - Recortes (motor/src/atajos.cpp; `save/sinrecortes` los quita, `VS_RECORTES=1` los pone en PC): las criaturas que siguen al jugador piensan 1 de cada 2-3 frames (el doble si estan atascadas) y repiten el movimiento; esquivan hasta 90 grados; BUDGET_MODE, el modo economico de la version de Switch (sin niebla, menos fuego, sangre y particulas).
   - El robot juega la campana hasta room_woods_horseboss (60000 frames) con y sin recortes, con menos de 1 % de diferencia de tiempo y sin cierres. Falta que lo juegue una persona.
   - Gira por todas las salas jugables en la consola con 60 criaturas (unos 4 s por sala, entrada incluida), sin cierres ni sonidos fallidos. Repetir: `save/warp.txt` con la lista de salas.

   | Salas | Primera gira (159) | Ahora (150, sin pantallas de mensajes) |
   |---|---|---|
   | 58 fps o mas | 26 | 84 |
   | 50-58 | 21 | 46 |
   | Menos de 50 | 112 | 20 |

   La primera gira salia peor de lo real: llevaba muestreo y, al saltar entre capitulos, se acumulaban controladores de sonido (ahora el salto los quita).
   - Las mas lentas ahora: room_garden_6 y room_alchemist_traps (40), room_arena_graveyard (41), room_city_8, room_city_train y room_garden_2 (42), room_farm_2 (44), room_city_3 (45). Cargas: 0,24 s de media; la peor en juego, 0,5 s (el prologo, 1,3 s).
   - Perfil por funcion: `cmake -DVS_PERFIL=ON` y `python tools/perfil.py registro build/vita/vsvita sala`. Ya sale plano: scripts del juego 15-17 %, envio a la GPU 8-12 % y el resto por debajo del 5 %.
   - Envio a la GPU: vitaGL copiaba cada lote tres veces (una por atributo); ahora una sola, a buffers en rueda (`save/sinrueda` lo quita). DRAW_SPEEDHACK no sirve: la GPU leeria memoria sin mapear.
   - Los enemigos tocan sus pasos en bucle y solo los paran al morir: al cambiar de sala se paran los bucles sin dueno (audioPurga).
   - Compilar el codigo nativo con -Os va un 10 % peor: descartado.
   - El juego no tiene tope de criaturas. Realista 30-80; extremo, unas 200. Meta: 60 fps con 80.
   - Siguiente: las 20 salas por debajo de 50, jefes, 80 criaturas en todas y probar a 500 MHz.
   - Estabilidad: fopen no es seguro entre hilos en este SDK (`__sfp_lock_acquire` vacio); arreglado con --wrap=__sfp en main_vita.cpp. Causo un cierre al arrancar. Las superficies que el juego no libera se quitan al cambiar de sala (momoSurfPurga): sin eso se cerraba tras unas 30 salas.
3. Ver que los efectos de los shaders y las luces salen como en PC, sala por sala.
4. Segun lo medido, decidir recortes visibles. Meta: 60 fps y juego completo.

## Como repetir las pruebas
- VPK personal con los datos (no compartir): `python tools/vpk_personal.py "<carpeta del juego>"`.
- Robot: `VS_BOT=1 vsrunner <vsdata> <juego> <carpeta de partida vacia> --turbo --frames 150000`.
- Sonido: `VS_GRABASON=archivo` graba lo que suena (s16 estereo 44100).
- Convertir: `build/pc/vsconv all` y despues `build/pc/vsaudio` (vsconv reescribe los wav de data.win).
- Codigo nativo: `build/pc/vsaot work/out/vsdata/game.vsd build/aot_gen 6000`, borrar los aot_NNN.cpp que sobren de antes, configurar con cmake y compilar.
- Ejercito: `VS_EJERCITO=40 vsrunner ... --det 5 --hash 100 --warp room_map 60 room_farm_1 --bench 1300 --frames 2500` (40 de cada uno de 4 tipos). Las huellas deben coincidir antes y despues de cada cambio.
- `VS_COLCHECK=1` compara cada choque con el metodo lento.
- Consola: `save/ejercito` (numero por tipo) con `save/warp.txt` y `save/guion.txt` hace lo mismo que VS_EJERCITO. `save/shaderprueba` compila una lista de shaders al arrancar.
- Caidas: `python tools/volcado.py volcado.psp2dmp build/vita/vsvita` dice en que funcion se cerro.
- LiveArea: `python tools/livearea.py` prepara los artes de motor/vita/arte. Si el juego ya estaba instalado sin artes, la Vita solo cambia el icono: hay que borrarlo e instalarlo de nuevo. Pendiente.
