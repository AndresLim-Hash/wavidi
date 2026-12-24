# WAVIDI, fase 2: identidad visual (propuesta)

23-12-2026. **Aprobada: organización A y marca 2.** El resultado está en `docs/wavidi_fase2_informe.md`.
Maquetas: `docs/maquetas_fase2/` y el lienzo https://claude.ai/artifact/HiNyPRGpddTjWy65Lw76br (privado).

Las notas, las ondas y la curva de la voz salen de conversiones reales del motor. El estéreo de la canción es un reparto de sus pistas sueltas, porque la mezcla de prueba es mono. El reparto de volumen de los medidores y la posición de reproducción son de muestra.

## Objetivo

Que AudioToMidi pase a ser WAVIDI, con el lenguaje visual de ReAnima y apeSCape, sin perder ninguna función.

## Qué hay que elegir

| | Organización | A favor | En contra |
|---|---|---|---|
| **A (recomendada)** | Una fila por instrumento | Se lee una canción de seis pistas de un vistazo. Con un solo instrumento, se abre la vista Notas y ocupa todo | Cada fila es baja: para el detalle hay que ir a Notas |
| B | Onda y notas juntas arriba, paneles abajo, como apeSCape | Todo a la vista, con volumen por pista | Las pistas se pisan; hay que ir eligiendo una |
| C | Lienzo grande con la onda detrás | El máximo espacio para las notas | Las pistas se tapan entre sí, y el tempo queda escondido en un botón |

Marca: 1 (WAV en blanco, IDI en azul), 2 (las íes son notas) o 3 (la V es una onda). Recomiendo la 1: se lee bien a tamaño real y colorea letras como apeSCape. La 3 pierde la V en pequeño.

## Componentes

- Tema, botones, listas, paneles y medidores: copiados de `apeSCape/src/ui/Look.h` y `Views.h`.
- Ayuda en cada control y visita guiada: de `apeSCape/src/ui/Guide.h`.
- Nuevos: vista por pistas, vista general, pantalla de inicio y pantalla de conversión.
- Color fijo por instrumento: voz violeta, guitarra naranja, piano verde, bajo rosa, batería amarillo, otros gris. El azul queda para el sonido original y los controles.
- Lienzo fijo de 1200 × 780 que se escala entero, como apeSCape.

## Archivos

- `src/Editor.*` se parte en `src/ui/` (tema, pistas, paneles, ayuda, ventana).
- `src/Processor.*`: nombre visible y lectura del estado viejo.
- `CMakeLists.txt`: nombre del producto. **Los códigos `Bpnd` / `Atmd` no cambian.**
- El motor no cambia lo que transcribe. Al construirla hizo falta que el resultado incluyera los pulsos, para numerar los compases.

## Qué no entra

| Elemento de las maquetas | Fase |
|---|---|
| Guardar, y cambiar tempo o bend sin convertir otra vez | 3 |
| Onda estéreo | 4 |
| Vista Notas con la afinación real | 5 |
| Deshacer, rehacer y editar | 6 |
| Silenciar o aislar una pista (M y S) | Con la escucha en tiempo real, sin fecha |

Hasta que funcionen, esos controles no aparecerán en el plugin: no habrá botones muertos. La vista Notas mostrará el piano roll actual.

## Riesgos

- **Cambiar el nombre del archivo.** Si quedan `AudioToMidi.vst3` y `WAVIDI.vst3`, chocan por tener el mismo identificador. Hay que retirar el viejo al instalar, con tu permiso.
- **Sets de Live ya guardados.** Deberían abrir igual al no cambiar el identificador, pero hay que comprobarlo dentro de Live.
- **Fluidez con miles de notas.** La canción de prueba tiene 6.694: se medirá el tiempo de dibujo.
- **Letra pequeña.** El tamaño mínimo se comprobará con la ventana al 75 %.

## Validación

1. `AtmTests`, el validador de Steinberg y pluginval sin errores.
2. Capturas reales del plugin junto a las maquetas, al 75, 100 y 150 %.
3. Estado guardado con la 0.2.0 abierto en la versión nueva.
4. Tiempo de dibujo con la canción de 6.694 notas.
5. Las mediciones de precisión no cambian, porque el motor no se toca; se repite una para confirmarlo.
6. Prueba a mano en Ableton: abrir, soltar audio, arrastrar el MIDI y recuperar un set.
