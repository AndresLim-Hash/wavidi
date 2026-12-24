# WAVIDI · Informe de la fase 3: importar y exportar

23-12-2026. Versión 0.4.0, **instalada** en `C:\Program Files\Common Files\VST3\WAVIDI.vst3` y probada en Ableton Live 12.4.5. **Sin guardar en git.**

## Cambios

- **Cada instrumento por separado.** Cada fila de Pistas tiene dos fichas, «Fiel» y «Cuant.», que se arrastran al DAW. En Notas, al elegir una pista, aparecen también arriba.
- **Tempo y pitch bend al momento.** Ya no hay que volver a convertir al cambiarlos.
- **MIDI fiel al tempo del proyecto** en el momento de arrastrar, no al que tenía al convertir.
- **Un clic en una ficha** la guarda donde se elija. Antes abría la carpeta.
- **Un MIDI ya llevado no se modifica nunca.** Si algo cambia, se escribe otro archivo. Si no cambia nada, se reutiliza.
- **25 formatos de entrada** (antes 10), también el sonido de un vídeo.
- **Avisos antes de soltar:** si se va a parar la conversión en curso y, con varios archivos, cuál se usará.
- **Errores claros:** «Este archivo no tiene sonido» y «Puede estar dañado o en un formato que no se admite», en vez del texto técnico de FFmpeg. Un fallo interno ya no enseña su mensaje en inglés: va al registro.
- **Todas las pistas acaban a la vez**, en un final de compás, para que los clips se puedan poner en bucle sin desfasarse.
- **La ventana se abre entera en cualquier pantalla.**

Capturas reales del plugin: `docs/capturas_fase3/`.

## Cómo está hecho

El MIDI lo escribe ahora el plugin (`src/Exportador.*`) a partir de las notas guardadas. Es la base de la fase 6: saldrá lo que se haya editado. El motor sigue escribiendo sus dos archivos, que sirven de referencia y para usarlo por consola.

En el motor cambió lo que se guarda (pulsos detectados y tiempos sin redondear), el final de las pistas, el audio de la escucha y los textos de error. La transcripción no se tocó.

## Fallos encontrados y corregidos al probar

| Fallo | Corrección |
|---|---|
| Una nota de la voz salía una semicorchea antes en el MIDI del plugin que en el del motor. Empezaba justo entre dos semicorcheas y el resultado se guardaba con 6 decimales | Los tiempos se guardan sin redondear |
| 19 valores de pitch bend de 904 eventos se desviaban un paso de 8.192 por el mismo motivo (inaudible) | La misma |

Y estos solo aparecieron al probar en Live:

| Fallo | Corrección |
|---|---|
| **Toda batería o canción con platillos crash o ride fallaba al final de la conversión.** Venía de la 0.2.0: el sonido con que la escucha imita esos golpes era más corto que ellos. Ninguna prueba pedía la escucha con platillos | Sonido más largo. Además, un fallo en la escucha ya no tira el MIDI, y `prueba_conversor.py` pide siempre la escucha e incluye una batería con platillos |
| En una pantalla 4K con la escala al 300 %, la ventana no cabía: salía cortada por abajo y con franjas negras. Venía de la 0.3.0 | Se ajusta a la pantalla, como ReAnima |
| Live corta cada clip en su última nota: un instrumento que callaba antes daba un clip de 11 compases y los demás de 12, y en bucle se desfasaban | Todas las pistas acaban en el mismo compás, también al llevarse una sola. Live no hace caso a la marca de fin de pista, así que se repite ahí el apagado de la última nota, que ni suena ni se ve |
| El texto invitaba a soltar el MIDI «en una pista». Con varias pistas, Live descarta sin avisar la que cae en una de audio, como la de WAVIDI: en la prueba se perdió un instrumento | Los textos dicen que se suelte en la zona vacía, y por qué |
| Al arrastrar una ficha se iluminaba la de al lado y salía su explicación | Solo se ilumina la que se arrastra |
| Al convertir otro audio, el panel de tempo seguía diciendo «Detectado» del anterior | Dice «Se detecta al final de la conversión» |

## Validación

| Comprobación | Resultado |
|---|---|
| MIDI del plugin contra el del motor en la misma conversión (7 conversiones, 14 archivos) | idénticos |
| Exportador contra el código de Python, con conversiones reales y varios tempos y bends | 420 MIDI, 179.800 eventos, ninguno distinto |
| Lo mismo con 48 resultados inventados para ponerlo difícil (notas pisadas, tresillos, pulsos irregulares, curvas extremas) | 2.880 MIDI, 9.023.473 eventos, ninguno distinto |
| Tiempo de escribir un MIDI | entre 2 y 3 ms como mucho en los reales y 38 ms en los inventados, con otras pruebas a la vez |
| Soltar audio con el mecanismo real de Windows (OLE) y el objeto que arrastra el Explorador | correcto, con acentos y símbolos en el nombre |
| Un archivo real de cada formato (`prueba_formatos.py`) | 25 de 25 |
| Vídeo sin sonido, archivo roto y archivo vacío | mensaje claro en los tres |
| `AtmTests` completo con una voz | todo correcto |
| Prueba de la ventana: canción de 6.694 notas, canción de 24 s y voz, con resultados de la 0.2.0, la 0.3.0 y la 0.4.0 | todo correcto |
| Validador de Steinberg y pluginval nivel 10, sobre el plugin instalado | 47 de 47 y correcto |
| `prueba_conversor.py` (platillos, batería, guitarra, piano, voz y bajo) y `prueba_midi.py` | correctos |

### En Ableton Live 12.4.5

Con el ratón, en proyectos nuevos que no se guardaron. Lo marcado con * se comprobó con la primera compilación de la 0.4.0 y no se repitió con la definitiva.

| Prueba | Resultado |
|---|---|
| Cargar WAVIDI en una pista de audio | carga; la ventana sale entera |
| Cambiar el tamaño de la ventana * | correcto |
| Abrir un audio con el diálogo | correcto |
| Soltar un audio desde el navegador de Live * | convierte |
| Cerrar la ventana a media conversión | la conversión sigue |
| Llevar un instrumento a la Sesión | crea su pista, con el clip nombrado y de 12 compases, como los demás |
| Llevar las seis pistas a la Sesión, en fiel * | seis pistas alineadas, con sus nombres |
| Llevar las seis al Arreglo, en cuantizado | seis clips de 16 compases, todos iguales |
| Aceptar el tempo que ofrece Live * | pone 150 BPM solo en lo que duran los clips |
| Pitch bend de la voz * | llega al clip |
| Guardar con un clic y arrastrar justo después * | correcto; en otros plugins, esto cerraba Live |
| Escucha | suena por la pista |
| Duplicar la pista de WAVIDI | la copia conserva el audio, las pistas y el tempo |

## Límites

- Las conversiones hechas con la 0.3.0 o anteriores no guardan los pulsos detectados. En ellas, cambiar el tempo sigue pidiendo convertir otra vez. El pitch bend sí cambia al momento.
- **Tempo en piano muy libre (corregido el 23-12-2026, después de esta fase):** el piano de prueba daba 461 BPM; ahora da 158, con las mismas notas. En una interpretación tan libre sigue siendo un tempo aproximado. Medición en `docs/wavidi_fase4_plan.md`.
- Al llevar varias pistas, Live nombra los clips, pero las pistas se llaman «6 MIDI», «7 MIDI»…
- El MIDI fiel usa el tempo que marca el proyecto en el cursor. Si el proyecto cambia de tempo, solo coincide con el audio en ese tramo.
- En AAC suelto, MP2, WMA y AVI el audio queda desplazado entre 10 y 43 ms por el propio formato. Con WAV, FLAC, MP3, M4A y MP4 el desfase es cero.

## Sin probar

- **Arrastrar un audio desde el Explorador hasta WAVIDI dentro de Live.** El control de pantalla no permite arrastrar desde el Explorador. Fuera de Live funciona con el mismo mecanismo de Windows, y dentro de Live funciona desde su navegador.
- Guardar un proyecto de Live, cerrarlo y volver a abrirlo. Duplicar la pista usa los mismos datos, pero no es lo mismo.
- Otros DAW.

## Volver atrás

- Plugin 0.3.0 compilado: `respaldos/plugin-0.3.0`.
- Código anterior: `respaldos/fuente-0.3.0`. Motor anterior: `respaldos/motor-0.3.0`.
