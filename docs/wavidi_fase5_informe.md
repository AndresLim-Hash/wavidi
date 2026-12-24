# WAVIDI · Informe de la fase 5: ver la afinación

23-12-2026. Versión 0.6.0, **instalada y probada en Ableton Live 12.4.5.** Sin guardar en git.

## Cambios

- **La afinación real, dibujada sobre cada nota** en la voz, el saxo y el bajo. Blanco: sostenida. Azul: vibrato, con su velocidad. Naranja: se desliza.
- **Ataque y final marcados** en cada nota, y una ficha al pasar el ratón: nota, cents, tiempos, fuerza, vibrato, entradas, salidas, deslizamientos y enlaces.
- **Un selector con tres vistas:** lo detectado, lo que lleva dentro el MIDI fiel y lo que lleva dentro el cuantizado. Las dos últimas se leen del mismo MIDI que se arrastra al DAW.
- **Aviso de rango:** «7 notas no caben en ±2: con ±12 sí». En la vista del MIDI fiel, lo que se pierde sale en rojo.
- **Los finales de nota aciertan mucho más** en bajo y voz (tabla de abajo).
- **Un deslizamiento o un vibrato ya no se parte en tantas notas** en voz, saxo y bajo.

| Gesto nuevo | Efecto |
|---|---|
| Alt + rueda sobre las notas | Ampliar a lo alto, hasta tres semitonos |
| Arrastrar las notas | Mueve también arriba y abajo |
| «Todo» | Deshace también la ampliación a lo alto |

Capturas: `docs/capturas_fase5/`.

## Mediciones

### La curva, contra una afinación conocida

Error en cents. Un semitono son 100.

| Material | Típico, antes → ahora | El 90 % por debajo de, antes → ahora |
|---|---|---|
| Instrumentos reales resintetizados (Bach10, 8) | 6,9 → 0,1 | 16,5 → 0,5 |
| Curvas de voces reales resintetizadas (vocadito, 10) | 7,2 → 0,4 | 18,0 → 2,2 |
| Vibratos calculados (8) | 7,3 → 0,2 | 18,5 → 0,7 |

Son sonidos sintetizados, donde la verdad se conoce. En 40 grabaciones de voz, contra la anotación humana, el error típico baja de 7,7 a 3,4 cents, y parte de lo que queda es de la propia anotación, que está suavizada.

En bajo, 410 de 413 notas llevan curva, con el centro a 5 cents de la afinación del instrumento.

### Las notas

Nota entera significa que aciertan el ataque, el tono y el final. 1 es perfecto.

| Material | Solo ataque y tono | Nota entera | Canciones que suben / bajan |
|---|---|---|---|
| Bajo suelto (20) | 0,980 → 0,980 | 0,572 → 0,905 | 18 / 1 |
| Bajo separado de una canción (10) | 0,936 → 0,936 | 0,474 → 0,825 | 10 / 0 |
| Voz (40) | 0,723 → 0,726 | 0,378 → 0,532 | 37 / 3 |
| Saxo (10) | 0,920 → 0,920 | 0,787 → 0,789 | 1 / 0 |

En voz, las dos personas que anotaron las canciones coinciden entre sí en 0,64: ese es el techo realista. Se repite con `pruebas/medir_finales.py`.

### Los gestos

| Comprobación | Resultado |
|---|---|
| Vibratos calculados, de 4 a 8 Hz y de ±20 a ±150 cents | 60 de 60. Velocidad a menos del 2 %, profundidad a menos del 6 % |
| Notas sostenidas con temblor | 0 gestos falsos en 200 |
| Cantantes reales con vibrato (VocalSet, 40 tomas) | reconocido en las 40 |
| Los mismos cantando recto (40 tomas) | marca vibrato en el 8 % del tiempo. 5 tomas pasan del 20 % |
| Notas reales con vibratos y deslizamientos impuestos (28 casos cada uno) | voz 28, saxo 27, bajo 22 |

Las muestras son de [VocalSet](https://zenodo.org/records/1442513) y [vocadito](https://zenodo.org/record/5578807), las dos CC BY 4.0.

## Fallos encontrados y corregidos

- **Tirones entre notas de voz ligadas.** Cada nota empezaba 5 ms antes de acabar la anterior, y su pitch bend desafinaba el final de esa. Venía de la primera versión y se vio al dibujar el MIDI por dentro.
- **El medidor se perdía en las notas de bajo más graves** y seguía otro tono en una de cada cuatro.
- **Un deslizamiento que aflojaba a medio camino se contaba dos veces.**
- **La canción entera tardaba 21 ms en dibujarse** en la vista del cuantizado. Ahora, 2 ms.
- **Un paso de la visita guiada tapaba** lo que explicaba.
- **El arrastre al DAW podía quedarse bloqueado** hasta reiniciar Live. Apareció al probar en Live y viene de versiones anteriores. El arrastre de JUCE va en otro hilo y Windows no siempre le avisa del ratón. Ahora WAVIDI usa el suyo (`src/Arrastre.*`).
- **Los «Hz» de algunos vibratos quedaban pisados** por la propia línea.

## Validación

| Comprobación | Resultado |
|---|---|
| Lo dibujado como MIDI contra el archivo que se lleva, leído con otro programa | 70 MIDI, ninguna diferencia |
| MIDI del plugin contra el del motor | 4.020 MIDI, 12 millones de eventos, ninguna diferencia |
| La línea contra la curva, medida en los píxeles | a un cuarto de punto |
| Resultados de versiones anteriores | se abren igual |
| Dibujo de las notas con una canción de 3 min 39 s | 2 ms |
| Pruebas de las fases 3 y 4: onda, bucle, ventana, arrastre, 25 formatos, escucha, conversión completa y seis conversiones | correctas |
| Validador de Steinberg y pluginval nivel 10 | 47 de 47 y correcto |

El dibujo de la onda en 4K pasó de 16 ms en varias pasadas con otros programas ocupando el equipo. Ese código no ha cambiado, y a solas cumple tres de tres.

### En Ableton Live 12.4.5

Pantalla Full HD al 100 %, con el proyecto a 120 BPM.

| Comprobación | Resultado |
|---|---|
| Cargar, convertir, cerrar y reabrir la ventana | correcto |
| Ficha al pasar el ratón, tres vistas, aviso de rango, cambio de ±2 a ±12, escucha y ayuda | correcto |
| Mover la vista de notas arriba y abajo | correcto |
| Voz con vibrato (8 s): MIDI fiel arrastrado a Live | 7 notas y 1.221 cambios de pitch bend, idénticos a los del archivo |
| La misma, MIDI cuantizado | 7 notas idénticas, sin pitch bend |
| Voz real (16 s): MIDI fiel | 28 notas y 1.575 cambios de pitch bend, idénticos |
| Arrastre muy rápido, el que lo bloqueaba | entra a la primera |
| Guardar el proyecto, cerrar Live y reabrirlo | vuelve el resultado, la curva y el ±12 |

Lo idéntico se midió leyendo el proyecto que guardó Live.

El bloqueo del arrastre se reprodujo aparte 3 de 3 veces. Con el arreglo, 24 arrastres empezados con el botón ya suelto acaban solos en menos de 0,4 s (`AtmTests soltar`). En el mismo punto de Live, el método anterior no soltó nada y el nuevo creó la pista.

**Sin comprobar en Live:** Alt + rueda, porque la herramienta con la que manejo la pantalla no mantiene teclas pulsadas, y otros DAW.

Se prueba con `AtmTests afinacion`, `prueba_vista_midi.py`, `medir_afinacion.py` y `medir_gestos.py`.

## Límites

- **Los umbrales se eligieron con estos mismos audios**, salvo donde se dice lo contrario. Con otras grabaciones la mejora puede ser menor. Los bajos medidos son de instrumentos virtuales, no grabados.
- **En bajo, los deslizamientos largos fallan a menudo:** el modelo de notas corta la nota a mitad de camino. De los 6 casos que fallan, 3 son entradas desde abajo, donde marca la nota tarde.
- **En voz, un deslizamiento grande todavía puede salir en dos o tres notas.** La línea entre ellas es continua.
- Al acabar algunas notas de bajo, la línea hace un pequeño gancho de 20 o 30 ms: es la cuerda al apagarse.
- La guitarra, el piano y los sintes no llevan curva: suenan varias notas a la vez y este medidor solo sigue una.
- **Las conversiones ya hechas conservan sus notas y su curva.** Para mejorarlas hay que volver a convertir.
- El MIDI cuantizado sale sin pitch bend, como hasta ahora.

## Cómo está hecho

- `motor/atm/afinacion.py` mide cada 5 ms y corrige con la fase de los armónicos del propio sonido. También arregla finales, repeticiones y peldaños.
- `src/Afinacion.*` reconoce los gestos. Está en el plugin para que en la fase 6 se actualice al editar.
- `src/ui/Rollo.*` es la vista de notas. `Exportador::leer` lee el MIDI que se dibuja.
- `src/Arrastre.*` lleva los MIDI al DAW compartiendo la entrada del ratón con la ventana.

No cambian ni el identificador del plugin ni el formato de los proyectos.

## Vuelta atrás

`respaldos/{fuente,motor,plugin}-0.5.0`.

## Siguiente

La fase 6: editar notas y curvas.
