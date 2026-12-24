# WAVIDI · Informe de la fase de correcciones

23-12-2026. Versión 0.2.0. El identificador VST3 no ha cambiado.

> Corrección posterior: la cifra de batería de este informe (0,862) es demasiado baja. En una de las seis piezas las anotaciones estaban corridas; bien colocadas da 0,937. Ver `wavidi_reconocimiento.md`.

## Cambios

| Corrección | Antes | Ahora |
|---|---|---|
| Tempo | Hook de 115 BPM detectado a 88 | 115. Orden: escrito a mano, nombre del archivo confirmado, pulso claro, proyecto, pulsos dudosos |
| Primer compás | Con el primer pulso en 0,01 s, el MIDI cuantizado empezaba un compás tarde | Empieza en su sitio |
| Glides | Uno de 5 semitonos llegaba a 1,86 | El plugin recibe la curva completa. En el MIDI llega a +5 con rango ±12 o mayor (error medio 0,07) |
| Datos del plugin | Solo notas | También curva, tono exacto, pedal y programa. Los resultados antiguos se siguen abriendo |
| Cancelar | Quedaba un proceso unos 16 s | De 4 procesos a 0 en 1,5 s |
| Archivos | Pisaba la conversión anterior y escribía junto al audio | Carpeta propia en `Documentos/AudioToMidi/sesiones`, con fecha y nombre. En la línea de comandos, numera |
| Batería | Charles siempre cerrado y platos siempre crash | La red de BeatShuffler distingue aro, palmas, charles cerrado o abierto, ride y crash |
| FFmpeg | La librería lo arrancaba para probarlo y falló una vez con el equipo cargado | Se usa directamente el incluido |

En la ventana hay un botón nuevo con el tempo y el rango del pitch bend.

## Decisiones

- **El bend sigue en ±2 por defecto.** Las cuatro voces reales medidas se salen de ±2 en algún portamento, pero solo entre el 1 y el 5 % del tiempo. Con un rango mayor, un instrumento a ±2 perdería casi toda la expresión.
- **La percusión se decide por pista, no por golpe.** Golpe a golpe acertaba entre el 11 y el 22 % en conga, bongó, shaker y pandereta dentro de una mezcla. Solo se renombra si más de la mitad de los toms o charles de la pista son percusión.

## Percusión medida con loops de Splice

La etiqueta es el nombre del archivo, y los ataques de referencia son aproximados.

| Loop solo | Golpes con el nombre exacto |
|---|---|
| Bongó | 220 de 246 |
| Pandereta | 311 de 478 |
| Conga | 245 de 433 |
| Shaker | 188 de 448 |
| Cencerro | 27 de 117 |

En las 60 baterías de control no se inventa percusión. Mezclada con una batería, casi nunca se reconoce. De güiro, triángulo y timbal había un solo loop de cada uno, y no se reconoció ninguno.

## Validación

- Precisión (F1 de ataques), igual que la referencia: piano 0,982, guitarra 0,839, voz 0,676 y batería 0,862.
- La primera medición de batería dio 0,815. La prueba contaba como error los nombres más finos; ahora agrupa lo estimado por familias, igual que ya hacía con la referencia, y da 0,862 pieza a pieza.
- Nombres de batería, contra las 23 piezas de MDB: ride 667 de 881, crash 79 de 136, aro 17 de 25, charles abierto 46 de 214, charles cerrado 1834 de 1855 y caja 1930 de 1934.
- La red de BeatShuffler da los mismos números con JUCE 8 y JUCE 9 (1.408 golpes, diferencia 0).
- Validador de Steinberg 47/0 y pluginval nivel 8 sin interfaz, correcto. `AtmTests` correcto con el hook de voz de 115 BPM.
- Mezclas, igual que la referencia: bajo 0,931, piano 0,888 y guitarra 0,371.
- El programa de cada prueba está en `pruebas/correcciones/`.

## Pendiente

- El charles abierto se reconoce una de cada cinco veces.
- El tempo del nombre necesita que la duración o el pulso lo confirmen. Sin nombre, ni pulso, ni proyecto, se usa 120.
- Cambiar el tempo o el bend obliga a convertir otra vez. Se resolverá con el exportador en C++ previsto en la Fase 3.
- Las sesiones no se borran solas.
- Sin probar a mano: el botón nuevo dentro de Ableton y el arrastre.
