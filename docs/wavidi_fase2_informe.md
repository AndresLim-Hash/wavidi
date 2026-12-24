# WAVIDI · Informe de la fase 2: identidad visual

23-12-2026. Versión 0.3.0, compilada, probada e **instalada** en `C:\Program Files\Common Files\VST3\WAVIDI.vst3` (AudioToMidi se retiró). **Sin guardar en git.**
Elección del usuario: organización A (por pistas) y marca 2 (las íes son notas).

## Cambios

- **Nombre.** El plugin y la aplicación se llaman WAVIDI. El identificador VST3 es el mismo (`ABCDEF019182FAEB42706E6441746D64`), y el estado guardado conserva su nombre interno.
- **Ventana nueva** de 1200 × 780 que se escala entera, de la mitad al triple, y recuerda su tamaño.
- **Pistas:** una fila por instrumento, cada uno con su color. Pulsar una fila la abre en Notas.
- **Notas:** el piano roll en grande, de todas las pistas o de una. La batería muestra el nombre de cada golpe. Con un solo instrumento se abre directamente.
- **Franja «Todo el audio»:** resumen con el tramo visible y el punto de escucha.
- **Compases numerados** en las dos vistas. Si el audio no tiene pulso claro, minutos y segundos.
- **Inicio, conversión y error** con pantalla propia. La conversión enseña los pasos hechos y el actual.
- **Tempo:** automático, el del proyecto o escrito a mano, con una frase que dice de dónde sale. Si cambias el tempo o el pitch bend, avisa de que hay que volver a convertir.
- **Escucha** con medidores reales.
- **Ayuda:** explicación en cada control, un «?» por sección y visita guiada de nueve pasos.
- Las conversiones nuevas se guardan en `Documentos/Blackpanda/WAVIDI/sesiones`.

Capturas reales del plugin: `docs/capturas_fase2/`.

## Fallos encontrados y corregidos al probar

| Fallo | Corrección |
|---|---|
| Al cancelar un audio nuevo se veía su nombre con las notas del anterior | Un aviso dice de qué audio son las notas |
| Convertir dos veces la misma voz podía cambiar alguna nota de semitono. Ya pasaba en la 0.2.0: el medidor de afinación añade un ruido al azar | Semilla fija: la misma voz da siempre el mismo MIDI |
| La ayuda de una sección borraba los textos de los paneles | Los textos quedan debajo de la ayuda |
| Al pasar un archivo por encima, dos textos se pisaban | Fondo casi opaco mientras se arrastra |
| Las propiedades del archivo en Windows decían «AudioToMidi 0.2.0» | `CMakeLists.txt` regenera la etiqueta al cambiar de versión o de nombre |

## Cambios en el motor

La propuesta decía que el motor no se tocaba. Al final hubo dos cambios pequeños:

1. El resultado incluye los pulsos y el desfase del primer compás, para numerar los compases. Comprobado escribiendo la misma voz con y sin el cambio: los dos MIDI son idénticos byte a byte.
2. La semilla fija de la voz.

La 0.2.0 usa el mismo motor, así que también los tendría si se vuelve a ella.

## Validación

| Comprobación | Resultado |
|---|---|
| `AtmTests` con 24 s de canción y con una voz | todo correcto |
| Prueba de la ventana con la canción de 6.694 notas y con una voz | todo correcto: nada se pisa ni se sale, y la visita se lee entera |
| Validador de Steinberg, sobre el plugin instalado | 47 de 47 |
| pluginval, nivel 10, con ventana, sobre el plugin instalado | correcto |
| Estado y resultado con el formato de la 0.2.0 | se abren |
| `prueba_conversor.py` y `prueba_midi.py` | correctos |
| Redibujar entera la canción de 6.694 notas | de 3 a 8 ms según la carga del equipo (un fotograma son 33 ms) |
| Tamaños 50, 75, 100 y 150 % | revisados en captura |
| Precisión de la voz con las mismas diez canciones | 0,723 (antes 0,724; la diferencia está dentro del ruido del medidor) |
| Precisión de la voz con ocho semillas distintas (ocho canciones) | entre 0,703 y 0,709; la elegida da 0,708 |

## Diferencias con la maqueta

- Los nombres de nota siguen a Live y a ReAnima (do central = Do3). Las maquetas mostraban una octava más.
- No hay botones de Guardar, deshacer, silenciar pistas, onda ni afinación real: llegan en sus fases.
- Al 50 % la letra pequeña cuesta de leer. Al 75 % se lee.

## Sin probar

- **Dentro de Ableton Live.** Faltan abrirlo, soltar un audio, arrastrar los MIDI a una pista y abrir un proyecto guardado con AudioToMidi. El arrastre usa el mismo código que la 0.2.0, pero no se puede comprobar sin un DAW delante.
- El tiempo real de conversión: el equipo estaba ocupado con otros trabajos.

## Volver atrás

- Plugin 0.2.0 compilado: `respaldos/plugin-0.2.0` (el que estaba instalado). Para volver, quitar `WAVIDI.vst3` y copiar ese `AudioToMidi.vst3` en su lugar.
- Código anterior: `respaldos/fuente-0.2.0`. Motor anterior: `respaldos/motor-0.2.0`.
