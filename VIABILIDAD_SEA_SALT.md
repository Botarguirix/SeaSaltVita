# Sea Salt en PS Vita: viabilidad

Fecha: 2026-12-07. Steam: app 983350, build 4354337. Análisis de archivos en PC; el juego aún no arranca en un motor propio.

## Veredicto: posible y buen candidato, pero hay que ampliar el motor antes de poder medirlo

| Dato | Valor |
|---|---|
| Motor | GameMaker Studio 2.0, formato 17, en bytecode (VM): la lógica se puede convertir |
| Código | 4982 entradas, 1566 KiB |
| Imagen | Vista de 480x270 en 185 de las 199 salas: encaja casi exacta, a doble tamaño, en la pantalla de 960x544 |
| Texturas | Unos 59 MiB en DXT5 para todo el juego: no deberían ser un problema |
| Velocidad | 60 pasos por segundo |
| Salas | 199, incluidas versiones antiguas y de prueba; media de 170 objetos y máximo de 1215 |
| Audio | 1063 sonidos, unos 1236 MiB sin comprimir |
| Mando | El juego ya admite mando |
| Protección | Sin señales de protección en el ejecutable y sin extensiones |

## Qué falta

1. **Formato de GameMaker Studio 2.** El conversor probado, hecho para la versión 1.x, se detiene al leer las texturas. Hay que
   adaptar la lectura de datos y añadir las capas y cámaras, que son nuevas en esta versión.
2. **Funciones.** El juego usa 297 integradas y faltan al menos 119. De esas, 27 son de Xbox o Switch y bastan sustitutos.
   Las importantes: búsqueda de caminos (`mp_grid_*`, `path_*`), cámaras, capas y texturas para shaders.
3. **Audio.** Hay que comprimirlo y leer la música por partes.

## Riesgos

| Riesgo | Por qué |
|---|---|
| CPU: ejércitos de criaturas (el principal) | Muchas criaturas y aldeanos a la vez, buscando camino y comprobando choques. El código contiene 177 llamadas a `collision_line`, 156 a `place_meeting` y 131 a `instance_nearest` |
| GPU: efectos | 29 shaders (niebla, rayos de luz, agua, desenfoque, ondas) y 24 puntos donde se activan. La resolución de 480x270 ayuda mucho |
| Objetos de decorado | `room_farm_2` tiene 1156 hierbas rompibles y el puerto unas 467 baldosas de agua, todas como objetos |

## Prueba decisiva

Adaptar el conversor, arrancar `room_harbour_1` en PC y medir en la Vita esa sala y `room_farm_2` con un ejército grande.

Los datos del juego no se reparten: hacen falta los de una copia propia.
