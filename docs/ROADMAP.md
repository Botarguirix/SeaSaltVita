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
5. Visto al jugar (no impide jugar): el sonido se entrecorta y la seleccion del apostol va muy lenta. Lista de pruebas: docs/PRUEBAS_CONSOLA.md.
   - Sonido: ahora se mezcla por adelantado en un hilo aparte (unos 90 ms de retardo). Probado en la consola: seguia cortandose, con 14-19 ogg a la vez y casi todas las mezclas lentas.
   - Recorte nuevo (sin probar): de los ogg en bucle solo se descomprimen los mas fuertes (2 del mismo sonido, 6 en total) y la mezcla va al cuarto nucleo. El registro dice `[sonido]` cada 10 s.
   - Con eso seguia cortandose (15 ogg, 31 ms de media). Ahora los efectos de hasta 14 s van en wav a media frecuencia (ogg: de 227 a 160) y hay un tope de 8 ogg a la vez. VPK seasalt_07 (se instala en VitaShell: la instalacion remota da error -4). Probado: seguia igual; con 1 ogg la mezcla tarda 3 ms, con 8 unos 40 (el ogg es lo caro).
   - Ahora los ogg se descomprimen en 2 hilos aparte (nucleos 3 y 2), por adelantado (~190 ms): el mezclador solo suma. En PC suena bien; en la consola, sin probar.

## Tirones (09-12)
- Causa de los tirones al aparecer sangre, barras de jefe y explosiones (70-115 ms en la Vita, 15 ms en PC): cada shader se compilaba la primera vez que se usaba, en pleno juego. Ahora se calientan de uno en uno al arrancar (calentarShaders; en PC con `VS_CALENTAR=1`). Huellas iguales; en PC, la misma partida del robot pasa de varios tirones a uno. Visto en la consola (09-12, saltos de sala con 15 criaturas por tipo): los 29 shaders se calientan en el menu (~15 ms cada uno) y en 16 salas (harbour_2/3, hunterboss, fireboss, wharfmaster, forest_1, mob_new y las de market) no sale ningun [tiron]; el registro anterior tenia unos 60 de ~60 ms en las salas de market. No se vio una muerte de cazador en la consola: los saltos no garantizan combate.
- Las salas con enemigos siguen en 43-55 fps (logica 13-19 ms): el coste esta en mp_potential_step_object y el Step de obj_minion (70 % de la logica en PC).
- Probado y descartado (09-12): recorte adaptable (las criaturas que siguen al jugador piensan 1 frame menos de cada pocos si la logica pasa de 11,5 ms). En la consola, 10 salas de market/forest: fps iguales dentro del ruido (43->41, 44->47, 46->50) y la logica sigue en 13-14 ms. Esas criaturas no son lo que mas pesa en la Vita: falta un perfil por funcion en esas salas (`-DVS_PERFIL=ON`).
- Perfil por funcion en la consola (09-12, 60 criaturas, room_mob_new y room_market_7; `build/vita_perfil`): plano. Codigo del juego (Game::call, mayormente scripts traducidos) 17-18 %; colisiones por mascara (chocaBits+filaBits+bbox) ~9 %; position_meeting (solo en mob_new) ~10 %; movimiento (paso/mp_potential_step_object) ~8 %; vmCallFnSlow 5 %; dibujo (draw+flush) ~5 %. En PC, sin recortes, el Step de las criaturas es ~70 % de la logica y mp_potential_step_object la mitad de eso. Ninguna linea pasa del 10 %: bajar de 14 a 11 ms pide varias mejoras pequenas o recortes de juego (menos criaturas a la vez).
- Probado y descartado (09-12): usar la rejilla de colisiones desde 12 instancias en vez de 32 (position_meeting hace ~350 llamadas por frame en room_mob_new, casi todas contra obj_wall (25) y obj_out_of_bounds (8)). Huellas iguales en 40000 frames de la campana del robot, pero en la consola 48,7 fps de media en 10 salas frente a 49,1: nada. `VS_POSMSTAT=1` (PC) cuenta esas llamadas por objetivo.
- Conclusion: las mejoras exactas pequenas ya no mueven los fps medidos. Para llegar a 60 fps con 60-80 criaturas hacen falta recortes de juego (menos criaturas pensando o activas a la vez), y es mas rentable jugar la campana entera en la consola antes de seguir.
- Partida real en la consola (10-12, harbour_3 a harbour_6, primer jefe incluido): 0 tirones, sin cierres de Sea Salt. fps 46-51 en el puerto y 42-49 en el jefe de escopeta, con la espera de GPU en 6-12 ms: ahi el limite es el dibujo, no la logica de las criaturas.
- Dibujo en room_harbour_4 (`save/profdibujo`, 40 criaturas, 09-12): 6,4-8,9 ms por frame en CPU. Lo mayor: dibujo por defecto 3-3,4 ms (335-400 instancias, casi todas las 268 obj_water_tile, ~8 us cada una), eventos Draw 1,2-1,5, gui 0,7 (3,3 al entrar), tiles 0,4. Quitar el Draw de obj_shader_controller y obj_blood_surface (`save/sindibujo`) no cambio nada: 54 fps y 12,3 ms de render en las 4 pruebas. Idea sin probar: dibujar el agua (tiles quietos, solo animan) con menos trabajo por instancia.
- Corregido (09-12 tarde): los 3,3 ms de "dibujo por defecto" de `save/profdibujo` eran sobre todo el coste de sus cronometros (~8 us por instancia, 400 instancias). El perfil por funcion en harbour_4 (46000 muestras) dice: scripts del juego 16,5 %, mp_grid_path ~12 %, colisiones ~7 %, dibujo (Game::draw) ~5 %, spriteDirecto 0,9 %. Las casillas de agua no son el problema.
- mp_grid_path (solo con recortes): la busqueda desde la meta ahora para al alcanzar a la criatura que pregunta y sigue donde se quedo si otra esta mas lejos (`VS_BFSCOMPLETO=1`: como antes). Huellas iguales en 40000 frames de la campana del robot con recortes. En la consola, sin cambio medible: harbour_4 54 fps igual; 10 salas de market 48,7 fps de media frente a 49,1. Se queda (exacto y mas barato) pero no mueve los fps.
- EXPLICADO (15-12): el motor va a 60 fps fijos. `[ritmo]` (nuevo, cada 5 s en el registro) cuenta los frames por duracion: en menu, mapa y harbour_4 salen 300 frames en 5,0 s (todos <=17,5 ms), con la pelea de 40 criaturas ~5 % de frames de 20-25 ms. Los "54 fps" de [perf] son la media de toda la sala: la arrastran pocos frames enormes al entrar (157 ms en harbour_4, 117 ms el mapa, ~1 s del menu al mapa). Quitar todo el dibujo (`save/dibujo_sin`: tiles defecto eventos part gui) tampoco cambia esa media: 55 fps. Lo que queda por trabajar son esos tirones de entrada de sala y los tramos de pelea con muchas criaturas, no el dibujo.
- VPK publico probado (15-12): instalacion limpia en la Vita, con el ID SEAS00002 al lado de la normal y sin datos dentro (`-DVITA_TITLEID=SEAS00002`): `app install` del agente la instala (2,3 MB; el error -4 era con el VPK de 336 MB), arranca, lee vsdata y game de ux0:data/seasalt, calienta los shaders y recorre mapa y harbour_4 (16-30 fps con 40 criaturas: interpretado). Hay que borrar la burbuja de prueba a mano (el agente no desinstala).
- Conversor en clon limpio (tools/convertir.py): encontro dos fallos, ya corregidos: rutas relativas con barras que Windows no abre (ahora absolutas) y el paso de sonido que se saltaba porque vsconv ya deja wav en snd/ (ahora una marca work/out/audio.listo). game.vsd, gms2.bin, paths.bin, tiles.bin, 180 texturas y 116 shaders salen identicos byte a byte a los de trabajo.
- MODS y fuentes (15-12, guias 10 y 14 de _VitaComun): el menu de Momodora estaba muerto en Sea Salt (nadie llamaba a `cheatsInput`, ni en PC ni en Vita; en la Vita `cheatPause` estaba fijo en false). Ahora SELECT abre MODS en los dos, el juego se pausa con el menu abierto y MODS solo trae Fuente, Tamano del texto y Panel trasero (Idioma saldra con la traduccion; Botones, HUD y Logros son de otros juegos). TRUCOS (SELECT+L+R) solo trae Ir a sala y Rendimiento y no existe en el VPK publico (`-DVS_PUBLICO`). Fuentes: original, 4 del sistema y una por cada .ttf de ux0:data/seasalt/fuentes/ y de fuentes/ del VPK (las 15 libres SIL OFL de _VitaComun con sus licencias; ~1,8 MB); tamano por altura de mayusculas y ancho de la "n"; `mods.ini` acepta font=0-99. Huellas iguales en 40000 frames. Visto en la Vita con el VPK publico instalado como SEAS00002 (SELECT por el agente: `input submit` con {"events":[{"at_us":0,"buttons":["SELECT"]},...]}): menu a 60 fps y la fuente Bitcount Double dibujada. Sin ver: TRUCOS en la Vita, con la fuente original en la Vita, el efecto de las TTF en dialogos largos.
- Pendiente de MODS: Idioma (lang/es.txt y herramienta que saque los textos con huellas, con tu revision), trucos propios de Sea Salt (el modo dios busca a "player_wyatt" y no sirve), modos nuevos.
- Audio comprimido (16-12): de 231 MB a 37,5 MB (84 % menos). Los 886 efectos (158 MB de wav) pasan a Ogg `.oga` (calidad 0,1; de 1 a 14 s a media frecuencia) que el motor descomprime UNA vez al cargarlos y suenan como wav (sin coste al mezclar); las 160 musicas y ambientes (73 MB, 90 kbps) a calidad -0,1 en streaming; los menores de 12 KB se quedan en wav. La musica suelta de la carpeta del juego baja de 25 a 11,4 MB (`vsaudio --reogg`). Con tools/convertir.py los datos para la consola pasan de 316 a ~109 MB. PC: 877 efectos cargan sin errores y los niveles de sonido son equivalentes. Texturas (12 MB en disco, 60 MB en memoria, DXT+LZ4) y tiles.bin (35 MB) no se tocan. `save/oga_prueba` (Vita) descomprime los .oga de ux0:data/seasalt/pruebas/oga y anota tiempos. Calidad a oido: sin comprobar.
- Cortes de sonido ARREGLADOS en la Vita (16-12): con el audio comprimido aun habia 117 cortes por prueba (mezclas de hasta 0,8 s) al entrar en una sala: el hilo de mezcla estaba en el nucleo 3 con el cargador de efectos (que ahora descomprime muchos .oga) y los descompresores de musica. Mezcla de vuelta al nucleo 1 con mas prioridad, cargador de efectos con menos. Misma prueba (mapa y harbour_4 con 40 criaturas), dos pasadas: **3 cortes** (antes 117), peor mezcla 65-83 ms (antes 839), media 7-9 ms (antes 21); 0 errores de sonido; 60 fps iguales. Queda por ver a oido y en partida larga.
- (superado por lo anterior) Sin explicar: en harbour_4 el "render" es 12,3 ms con solo 32 llamadas de dibujo y la logica 3 ms (54 fps). Puede incluir esperas de GPU/vsync dentro de vglSwapBuffers. Siguiente prueba: medir la espera real con una GPU mas libre (quitar partes del dibujo hasta que cambie) o mirar vglSwapBuffers.
- Instalar en la consola con el agente: `fs upload --overwrite` sobre ux0:app/SEAS00001/eboot.bin dice "verificada" pero puede dejar el archivo viejo. Funciona: `fs move` del original a pruebas/, subir con nombre nuevo a la misma carpeta y `fs move` a eboot.bin; comprobar el hash bajandolo.
- Los volcados psp2core de ux0:data desde el 10-12 son de otro juego (FTL: hilos FTLVita/ftlpsp_vita) que usa esta misma consola; el aviso [cuelgue] de Sea Salt los cuenta todos.
- Shaders sueltos en la consola (ux0:data/seasalt/shaders, 14-12): son los 29 de work/out/vsdata/shaders pasados por `tools/shaders_vita.py ... c` (sin comentarios; rayStrength de los shaders 7-12 reescrita, equivalente) mas 40/41/42 = copias de prueba del shader 7 en modos c/b/a. El motor usa esos archivos en vez de los del VPK. `VS_SHLOG=1` (PC) cuenta shader_set por sala y objeto.
- Nota de pruebas remotas: tras mover un archivo con el agente, subirlo otra vez con el mismo nombre puede no escribirse (paso con savedata.ini). Subir con nombre nuevo y `fs move`; comprobar el tamano con `fs list`.
- Queda: el menu del apostol (texto con borde, ~9 dibujos por texto) y las salas por debajo de 50.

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
