# WAVIDI · Informe de la fase 4: ver el audio

23-12-2026. Versión 0.5.0, **instalada y probada en Ableton Live 12.4.5.** Sin guardar en git.

## Cambios

- **La onda real del audio, encima de sus notas**, con los compases arriba. En estéreo, L y R por separado; si los dos lados son iguales, uno solo. También en Notas.
- **Zoom hasta ver cada muestra** (antes, medio segundo como mucho). De cerca, los números pasan de compases a tiempo.
- **Regiones en bucle.** Arrastrar sobre la onda o los números marca una región, que se repite sin cortes. Se guarda con el proyecto.
- **Cursor a 60 imágenes por segundo**, en el punto que suena.
- **El resumen de arriba** enseña la onda entera, no las notas.
- **Los audios flojos se amplían a lo alto** hasta verse bien. El nivel real lo dicen las marcas de dB y el «×» junto al nombre.
- **Tempo del piano libre corregido.** El caso de los 461 BPM da ahora 158. Mediciones en `wavidi_fase4_plan.md`.

| Gesto | Efecto |
|---|---|
| Arrastrar en la onda o en los números | Marcar una región |
| Arrastrar un borde | Ajustarla. Con Ctrl, encaja en los pulsos |
| Dos clics dentro | Verla a pantalla completa |
| Clic dentro / fuera | Escuchar desde ahí / además, quitarla |
| Pulsar «Original» | Onda grande o pequeña |
| Rueda sobre «Original», o Alt + rueda en la onda | Altura de la onda |
| Rueda, y arrastrar en las notas | Como antes: zoom y desplazarse |

Capturas: `docs/capturas_fase4/`. La 5 es la señal de prueba (un golpe solo en L, otro solo en R y otro en los dos) y la 6, el plugin dentro de Live.

## Cómo está hecho

- `src/Picos.*` lee el audio en otro hilo y guarda el mínimo, el máximo y la energía de cada trozo, a ocho escalas. De cerca se leen las muestras del archivo. No se lee nada hasta que se abre la ventana.
- `src/Escucha.*` es el reproductor. El salto del bucle se hace muestra a muestra antes del búfer, y lo leído para una región anterior nunca llega a sonar.
- `src/ui/Onda.*` y `src/ui/Vista.*` son la fila nueva y lo común de las vistas.

El identificador del plugin no cambia. Los proyectos de versiones anteriores se abren igual.

## Fallos encontrados y corregidos

**La onda y la escucha de los archivos mono salían 3 dB más bajas que el original.** FFmpeg reparte la señal entre los dos lados. Venía de la primera versión y solo se vio al comparar la onda con el archivo. Se corrige en el audio que se ve y se oye; los modelos reciben lo mismo que antes, para no alterar el reconocimiento.

Los dos siguientes salieron al probar en Live. También venían de antes, y están corregidos en la 0.5.0 instalada:

- **Al pulsar «parar», la ventana se congelaba alrededor de un segundo** y el sonido se cortaba en seco. JUCE espera a que el hilo de audio confirme la parada, y WAVIDI dejaba de llamarlo justo entonces. Ahora no espera a nadie (0,02 ms) y baja a cero en 256 muestras.
- **El original y el MIDI a la vez podían saturar** (+0,31 dB con el piano). Se sumaban los dos a todo volumen. Ahora el deslizador los reparte y la suma nunca pasa de 0 dB. A cambio, con el deslizador en el centro la escucha suena 6 dB más baja que antes.

## Validación

| Comprobación | Resultado |
|---|---|
| Columnas de la onda contra las muestras del archivo, a 12 escalas | 95.867 columnas, ninguna distinta, ningún pico perdido |
| El audio de la onda contra el original, en 10 formatos (`prueba_escucha.py`) | mismo nivel (a 0,003 dB) y misma posición. WAV estéreo de 44,1 kHz: idéntico |
| Un golpe en un solo lado, medido en los píxeles | solo en su carril y a 1 píxel de su sitio |
| Región en bucle, a 44,1 kHz | exacta, sin una muestra de más ni de menos |
| Cambios de región mientras suena, a 44,1, 48 y 96 kHz | nunca suena nada de la anterior |
| Cursor contra lo que sale por el plugin | a 0,07 ms como mucho |
| Una hora de audio | se lee en 1 a 2 s sin congelar la ventana |
| Dibujo de la fila en 4K, de una hora a 5 ms a la vista | entre 4 y 15 ms |
| Gestos con el ratón simulado, guardar y reabrir la región, cerrar la ventana mientras suena | correcto |
| Audio de 7 ms, audio mono y audio borrado | correcto |
| Pruebas de la fase 3: ventana, arrastre, conversión completa, 420 MIDI contra Python y seis conversiones | correctas |
| Validador de Steinberg y pluginval nivel 10 | 47 de 47 y correcto |

### En Ableton Live, con el ratón

| Comprobación | Resultado |
|---|---|
| Cargar, convertir un piano estéreo y ver la onda | correcto, 158 BPM |
| Marcar, alargar por el borde, dos clics, clic dentro, quitar con el botón | correcto |
| Zoom hasta las muestras, onda grande, altura con la rueda sobre el nombre, cambiar el tamaño | correcto |
| Cerrar la ventana mientras suena | el bucle sigue |
| Arrancar y parar Live con el bucle sonando | no se altera |
| Guardar el proyecto y reabrirlo, también tras cerrar Live | vuelven la región, el tempo, las notas y la mezcla, y no suena solo |
| La salida grabada en otra pista (22 s, 10 vueltas) contra el audio (`comparar_grabacion.py`) | sin deriva ni huecos en los empalmes. La medida detecta una sola muestra perdida |

La grabación se hizo antes de corregir la parada; el bucle no ha cambiado y las pruebas automáticas se repitieron después.

En una pasada con cinco pruebas a la vez y la gráfica ocupada, un dibujo de la ventana tardó 40 ms y no cumplió el límite. Repetida seis veces, lo normal son 4 a 9 ms.

Se prueba con `AtmTests onda carpeta`, `prueba_escucha.py` y `medir_pulsos.py`.

## Límites

- **Sin confirmar en Live:** Ctrl al ajustar un borde y Alt + rueda. La herramienta con la que pruebo no mantiene la tecla pulsada. Los dos funcionan en las pruebas automáticas.
- Sin probar: arrastrar un audio desde el Explorador de Windows a WAVIDI dentro de Live.
- El cursor no descuenta el retardo de la tarjeta de sonido: el plugin no lo conoce.
- Si la región empieza o acaba a mitad de una onda, puede oírse un clic al repetirse. No se suaviza a propósito: suena justo lo marcado.
- Al cambiar de región mientras suena hay un hueco de pocos milisegundos, como ya pasaba al saltar a otro punto.
- Con menos de medio segundo a la vista, «Seguir» no mueve la vista.
- **Las conversiones ya hechas conservan su tempo y su nivel en mono.** Para corregirlos hay que volver a convertir.
- La región solo sirve para escuchar: exportar o editar solo ese tramo es de la fase 6.

## Vuelta atrás

`respaldos/{fuente,motor,plugin}-0.4.0`.

## Siguiente

Fase 5: la afinación continua (vibratos, portamentos y pitch bend).
