# WAVIDI · Plan de la fase 4: ver el audio

23-12-2026. Versión prevista: 0.5.0.

## Objetivo

Ver el audio real encima de las notas, acercarse hasta la muestra, moverse por él, escucharlo con el cursor en su sitio, marcar una región y oírla en bucle. En estéreo si el audio lo es.

La colocación es la de la maqueta aprobada en la fase 2: una fila «Original» sobre las pistas y la onda completa en el resumen de arriba.

## Componentes

| Componente | Qué hace |
|---|---|
| `Picos` | Lee el audio convertido en otro hilo y guarda, por canal y a varias escalas, el máximo, el mínimo y la energía de cada trozo. De cerca se leen las muestras del archivo |
| `Escucha` | El reproductor. Añade la región y el bucle sin cortes; el resto se comporta igual que ahora |
| `Onda` | La fila «Original»: L y R, o un solo canal si es mono. Se amplía con un clic en su nombre |
| Región | Se marca arrastrando sobre la onda o sobre los números de compás. Se ajusta por los bordes. Se ve en todas las filas |
| Resumen | Pasa a dibujar la onda entera |

## Gestos

| Gesto | Efecto |
|---|---|
| Rueda | Acercar y alejar donde está el ratón (como ahora) |
| Mayús + rueda, o rueda horizontal | Desplazarse (como ahora) |
| Arrastrar en las notas | Desplazarse (como ahora) |
| Arrastrar en la onda o en los números | Marcar una región |
| Arrastrar un borde de la región | Ajustarla |
| Ctrl al marcar o ajustar | Encajar en los pulsos |
| Doble clic en la región | Verla entera |
| Clic | Escuchar desde ahí. Fuera de la región, además la quita |
| Alt + rueda sobre la onda | Ampliar la altura de la onda, para audios flojos |

## Archivos

- Nuevos: `src/Picos.*`, `src/Escucha.*`, `src/ui/Onda.*`.
- Cambian: `src/Processor.*`, `src/Editor.*`, `src/ui/Vistas.*`, `pruebas/HostTests.cpp`, `CMakeLists.txt`.
- El motor no cambia en esta fase. El identificador del plugin y el estado guardado siguen siendo compatibles.
- Vuelta atrás: `respaldos/{fuente,motor,plugin}-0.4.0`.

## Riesgos

| Riesgo | Qué se hace |
|---|---|
| Bloquear el DAW al leer un audio largo | Lectura en otro hilo, que se puede parar en cualquier momento |
| Dibujo lento con zoom | Se mide el tiempo de dibujo a varias escalas y en 4K |
| Un corte o clic al repetir el bucle | El salto se hace muestra a muestra dentro del lector, antes del búfer |
| Romper lo que ya funciona | Se repiten todas las pruebas de la fase 3 |
| Que la onda «parezca» y no sea | Se compara lo dibujado con las muestras del archivo |

## Cómo se valida

1. Cada columna dibujada contiene el máximo y el mínimo reales de sus muestras, a todas las escalas.
2. El archivo del que sale la onda es el audio original, muestra a muestra.
3. L y R no se cruzan: un tono solo en un lado aparece solo en ese lado.
4. El sonido de la región en bucle es idéntico a repetir ese trozo del archivo, sin muestras de más ni de menos.
5. El cursor está donde suena el audio, con un error medido.
6. Dibujo por debajo de 16 ms y lectura de una canción de 3:38 medida.
7. Resultados de las versiones 0.2.0 a 0.4.0, sin escucha, mono, muy cortos y de una hora.
8. Validador de Steinberg, pluginval nivel 10 y las pruebas de la fase 3.
9. Ableton Live, con tu permiso para instalarla.

## Fuera de esta fase

La curva de afinación (fase 5) y editar notas o exportar solo la región (fase 6).

## Estado a 23-12-2026

**Hecho y medido: el tempo del piano libre.** `limpiar_pulsos` en `motor/atm/midi.py`; se mide con `pruebas/medir_pulsos.py` y se prueba en `pruebas/prueba_midi.py`. El piano de prueba pasa de 461 a 158 BPM, con las mismas notas. El motor instalado ya lo usa.

| | Sin limpieza | Con limpieza |
|---|---|---|
| 50 pianos: tempo correcto | 0,86 | 0,92 |
| 50 pianos: acierto de pulsos (F) | 0,813 | 0,826 |
| 72 guitarras: tempo correcto (vale el doble o la mitad) | 0,750 | 0,847 |

El detector se entrenó con esos pianos: las cifras absolutas son optimistas; la comparación sigue valiendo.

**La onda:** terminada. El resto está en `wavidi_fase4_informe.md`.
