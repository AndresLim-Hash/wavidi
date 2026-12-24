# WAVIDI · Mejora del reconocimiento

23-12-2026. Cambia solo el motor. El plugin instalado (0.2.0) lo usa desde esta carpeta, así que no hay que reinstalar nada.
La copia del motor anterior está en `respaldos/motor-0.2.0`.

Todas las cifras son F1 de ataques: 1 es perfecto, y la nota debe caer a menos de 50 ms con el tono o la familia correctos.
Salvo que se diga otra cosa, los ajustes se eligieron con unas piezas y se midieron con otras.

## Corrección de una medida anterior

En la pieza «Disco» de MDB las anotaciones están corridas 1,736 s respecto al audio. Se comprobó solo con el audio, sin ningún modelo.
Con ellas en su sitio, la misma transcripción pasa de 0,532 a 0,982, y la media de las seis piezas de batería de 0,862 a 0,937.
No es una mejora del plugin: el informe de correcciones daba una cifra demasiado baja. `pruebas/medir.py` ya lo corrige.

## Qué se ha cambiado

| Parte | Cambio | Por qué |
|---|---|---|
| Voz | El tono de cada nota sale de la curva de afinación real (CREPE) en su parte central, y el ataque se adelanta 5 ms | El modelo de notas acierta dónde hay nota, pero estima peor el tono. Sus errores de tiempo grandes son más a menudo por tarde que por pronto |
| Guitarra | Se escucha tres veces (normal, un semitono más grave y más agudo) y se conservan las notas en que coinciden tres de seis lecturas | Los errores cambian de una versión a otra; las notas de verdad, no |
| Bajo | El ataque se adelanta 10 ms | El modelo marca a media subida del sonido |
| Batería | Una red propia trabaja junto a ADTOF, pone los nombres y añade la percusión. Los audios flojos se suben antes de escuchar | ADTOF solo distingue cinco familias y pierde golpes si el volumen es bajo |

## La red de batería

`motor/atm/oido.py`, 535.000 parámetros. Recibe el espectro y el estado interno de ADTOF, mira algo más de un segundo de contexto y da la probabilidad de 19 piezas cada 10 ms.

Se entrenó con 6.900 ritmos de 16 s (unas 31 horas) fabricados con material del disco:

- Ritmos: interpretaciones humanas de Groove MIDI, solo su parte de entrenamiento.
- Sonidos: baterías acústicas de StemGMD, las cajas de ritmos y los sonidos sueltos del catálogo de BeatShuffler.
- Percusión real: 76 loops. Los packs de Splice se repartieron enteros entre aprender y examinar; los 71 loops del examen son de packs que la red no ha oído.
- Restos de guitarra y voz, sala, ecualización, saturación y volumen al azar, para que se parezca a una batería separada de una canción.

Se entrenó en el procesador, sin usar la GPU. Las baterías de MDB e IDMT son solo de examen.

## Resultados

Motor anterior contra motor nuevo, con los mismos audios.

| Prueba | Antes | Ahora | |
|---|---|---|---|
| Voz, 20 canciones no usadas para ajustar | 0,712 | 0,726 | mejora en 14, empeora en 4. Dos anotadores humanos coinciden entre sí en 0,722 |
| Voz, notas enteras como salen en el MIDI (las otras 20) | 0,625 | 0,639 | mejora en 12, empeora en 6 |
| Guitarra sola, 20 grabaciones no usadas para ajustar | 0,853 | 0,861 | mejora en 15 |
| Guitarra sola, otras 90 grabaciones | 0,785 | 0,815 | alguna intervino al elegir la regla |
| Guitarra separada de 9 canciones | 0,445 | 0,478 | mejoran las 7 en que acierta algo |
| Bajo separado de 10 canciones | 0,933 | 0,936 | con margen de 25 ms: 0,526 a 0,778 |
| Batería separada de 12 mezclas a 44,1 kHz | 0,894 | 0,910 | mejora en 7, empeora en 5 |

Batería sola, ajuste elegido en una mitad y medido en la otra:

| Grupo | Antes | Ahora |
|---|---|---|
| Tocada (MDB, 23 piezas) | 0,863 | 0,884 |
| Acústica (IDMT, 14) | 0,942 | 0,938 |
| Samples (IDMT, 12) | 0,971 | 0,979 |
| Electrónica (IDMT, 11) | 0,871 | 0,910 |

El motor instalado usa el ajuste hecho con todas las piezas. Con él salen 0,891, 0,943, 0,981 y 0,915, cifras algo optimistas porque son las mismas piezas del ajuste.
La media de las seis piezas de `medir.py` va de 0,937 a 0,942. Baja «Punk» (0,934 a 0,875), por charles y platos.

Nombres exactos en las 23 piezas de MDB:

| Pieza | Golpes | Bien antes | Bien ahora | De más antes | De más ahora |
|---|---|---|---|---|---|
| Charles abierto | 250 | 62 | 205 | 9 | 104 |
| Charles cerrado | 2.352 | 2.032 | 2.083 | 489 | 281 |
| Ride | 949 | 667 | 876 | 137 | 145 |
| Crash | 153 | 77 | 100 | 246 | 60 |
| Aro | 38 | 17 | 35 | 9 | 36 |
| Caja | 2.934 | 2.069 | 2.102 | 116 | 74 |

Percusión, con loops de Splice de packs reservados (F1 con el nombre exacto):

| Instrumento | Solo, antes | Solo, ahora | Con batería, antes | Con batería, ahora |
|---|---|---|---|---|
| Shaker | 0,62 | 0,85 | 0 | 0,71 |
| Pandereta | 0,56 | 0,65 | 0,17 | 0,65 |
| Cencerro | 0,58 | 0,74 | 0,54 | 0,86 |
| Bongó | 0,68 | 0,58 | 0,33 | 0,49 |
| Conga | 0,51 | 0,50 | 0 | 0,26 |

La batería que suena debajo también mejora en los cinco casos (entre 0,02 y 0,08). De cencerro solo hay 4 loops y de bongó 7.
La red no ha oído esos loops, pero el umbral de percusión sí se eligió con ellos, así que estas cifras pueden ser algo optimistas.
En las 60 baterías sin percusión añade 102 golpes de 11.608; 73 están en una pieza de jazz tocada con escobillas, que confunde con shaker.

En 42 ritmos fabricados con sonidos que ninguna red había oído, el acierto con el nombre exacto pasa de 0,416 a 0,556.

## Validación

- Plugin real (`AtmTests`, modo guitarra): todo correcto, también cancelar, reabrir el proyecto y cerrar a media conversión.
- `prueba_conversor.py` (nueva): guitarra, voz, bajo, batería y piano pasan por el conversor que usa el plugin.
- `prueba_reconocimiento.py` (nueva) y `prueba_midi.py`: correctas.
- Canción completa de 3 min 39 s: correcta. La primera vez falló al guardar el resultado, por un tipo de número que introdujo el consenso de guitarra. Está corregido, y `prueba_conversor.py` lo vigila.
- El piano no se ha tocado.

## Limitaciones

- La conga y el bongó siguen flojos, y el güiro y la madera no se reconocen.
- Se siguen perdiendo cerca de tres de cada diez golpes de caja, sobre todo notas fantasma.
- La guitarra tarda más, porque se escucha tres veces. El tiempo no se ha medido con el equipo libre.
- Las canciones de BabySlakh están a 16 kHz y sin agudos: ahí apenas se detecta el charles, y no sirven para juzgar la batería.
- Entrenar más la red no mejoró: a partir del punto elegido los resultados se estancan. Para subir más haría falta percusión real nueva, sobre todo conga y bongó.

## Voz: qué aporta cada cambio

En las 20 canciones no usadas para ajustar, la corrección del tono lleva de 0,712 a 0,721 y el adelanto de 5 ms a 0,726.
Con 10 ms daba lo mismo (0,726), pero dejaba las notas 13 ms antes que los anotadores; con 5 ms quedan 8 ms antes y sin adelanto, 3.
El valor de 5 ms se eligió viendo estas mismas canciones. Las notas enteras de la tabla se midieron con 10 ms.

## Lo que se probó y no se aplicó

- **Votar entre varias lecturas de voz:** +0,004, dentro del ruido, y triplicaba el tiempo.
- **Votar en bajo:** empeora (0,977 a 0,972).
- **Un verificador que aprende qué notas de guitarra son buenas:** +0,002 sobre el consenso. No compensa.
- **Igualar el volumen por el espectro antes de ADTOF:** perjudica a los bombos electrónicos (0,97 a 0,77).
- **Escuchar la batería a varias velocidades:** sin cambios.
- **La red de BeatShuffler y la cola del sonido para poner nombres:** ayudaban a la primera versión de la red; con la definitiva no aportan. La de BeatShuffler se conserva por si falta el modelo propio.
