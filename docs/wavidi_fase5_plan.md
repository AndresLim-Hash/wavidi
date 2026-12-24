# WAVIDI · Plan de la fase 5: ver la afinación

23-12-2026. Versión prevista: 0.6.0. **Hecho**, instalada y probada en Live: `wavidi_fase5_informe.md`.

## Objetivo

Que en Notas se vea lo que de verdad hace la afinación (vibratos, deslizamientos, entradas y finales) como una línea continua sobre las notas, y que se distinga lo detectado de lo que se lleva al DAW.

## Qué hay ahora

- El motor ya mide la curva de la voz y la guarda como pitch bend en el MIDI fiel, pero la ventana no la enseña.
- Medida contra afinaciones conocidas, esa curva tiene un error típico de 7 cents: el medidor (CREPE) redondea a casillas de 20 cents y añade ruido para disimularlo.
- El saxo y el bajo se convierten sin curva, aunque también se deslizan y vibran.

## Componentes

| Componente | Qué hace |
|---|---|
| Medidor (`motor/atm/afinacion.py`) | Mide cada 5 ms y corrige con la fase de los armónicos del propio sonido |
| Curva para voz, saxo y bajo | Solo donde suena una nota a la vez y la medida es fiable |
| Análisis (`src/Afinacion`) | Reconoce en la curva el vibrato (velocidad y profundidad), las entradas, las salidas, los deslizamientos y los enlaces entre notas. Está en el plugin para que en la fase 6 se actualice al editar |
| Piano roll | La nota, con su ataque y su final marcados, y encima la afinación real. Color distinto para estable, vibrato y deslizamiento |
| Qué se ve | Lo detectado, el MIDI fiel o el cuantizado. Estos dos se leen del mismo MIDI que se arrastra al DAW |
| Ficha de nota | Al pasar el ratón: nota, cents, inicio, final, duración, fuerza y lo que hace la afinación |
| Aviso de rango | Dice cuántas notas no caben en el pitch bend elegido, y con cuál caben |

## Gestos nuevos

| Gesto | Efecto |
|---|---|
| Alt + rueda sobre las notas | Ampliar a lo alto, para ver los cents |
| Arrastrar | Además de a los lados, mueve arriba y abajo si está ampliado |

## Archivos

- Nuevos: `motor/atm/afinacion.py`, `src/Afinacion.*`, `src/ui/Rollo.*`, `pruebas/AfinacionTests.cpp`, y en `pruebas/`: `medir_afinacion.py`, `medir_gestos.py`, `medir_finales.py`, `bajar_afinacion.py` y `prueba_vista_midi.py`.
- Cambian: `motor/atm/modelos.py`, `motor/atm/midi.py`, `src/Exportador.*`, `src/Editor.*`, `src/ui/Vista.*`, `src/ui/Vistas.*`, `src/Processor.cpp`, `CMakeLists.txt`.
- No cambian el identificador del plugin ni el formato del estado. Los resultados anteriores se siguen abriendo.
- Vuelta atrás: `respaldos/{fuente,motor,plugin}-0.5.0`.

## Riesgos

| Riesgo | Qué se hace |
|---|---|
| Empeorar las notas de voz al cambiar el medidor | Se repite la medida con las 40 canciones anotadas. Si baja, las notas siguen con el medidor antiguo |
| Curvas falsas en el bajo o el saxo | Solo se añade curva si coincide con la nota detectada y no hay otra nota sonando |
| Llamar vibrato a lo que no lo es | Se mide con cantantes reales con y sin vibrato |
| Que lo dibujado no sea lo exportado | La vista del MIDI se lee del propio MIDI, y una prueba compara las dos |
| Dibujo lento con miles de puntos | Se mide con una canción entera |

## Cómo se valida

1. Error de la curva en cents contra afinación conocida: instrumentos reales resintetizados (Bach10), curvas de voces reales y vibratos calculados.
2. Notas de voz: mismas canciones y misma medida que en la fase de reconocimiento.
3. Vibrato: velocidad y profundidad contra valores conocidos, y acierto con tomas reales con y sin vibrato (VocalSet).
4. Deslizamientos y enlaces: posición, tamaño y duración contra valores conocidos. Las notas sueltas no deben dar deslizamientos.
5. Lo dibujado como MIDI es, evento a evento, lo que contiene el archivo.
6. Dibujo por debajo de 16 ms y resultados de las versiones 0.2.0 a 0.5.0.
7. Todas las pruebas de las fases 3 y 4, el validador de Steinberg y pluginval nivel 10.
8. Ableton Live, con tu permiso para instalarla.

## Fuera de esta fase

Editar notas y curvas (fase 6). La guitarra, el piano y los sintes no llevan curva: suenan varias notas a la vez, y este medidor solo sigue una.
