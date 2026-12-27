# WAVIDI 1.0.0

24-12-2026. Los números salen de pruebas hechas; lo que no se ha podido probar está dicho.

## Qué cambia respecto a la 0.9.0

- **CLAP**, además del VST3 y el programa suelto. Los tres van en el instalador de Windows.
- **Versión para Mac**: VST3, AU, CLAP y programa suelto en un `.dmg`. El motor y los modelos no van dentro: los descarga «Preparar WAVIDI» de los sitios de sus autores.
- En Mac los gestos y atajos van con Cmd, no con Ctrl.
- El reconocimiento no cambia: en los tres audios comparados salen exactamente las mismas notas.
- El identificador VST3 es el mismo, así que los proyectos guardados se abren igual.

## Windows: comprobado

| Prueba | Resultado |
|---|---|
| Todos los controles, con cuatro conversiones | 1.033 comprobaciones bien, ningún fallo |
| Recorridos de la ventana | 159 bien, ningún fallo |
| Validador de Steinberg y pluginval 10 | 47 de 47, y correcto |
| Proyectos de la 0.2.0 a la 0.9.0, en los dos sentidos | 27 de 27 |
| MIDI comparados con los del motor de Python | 2.760, ninguno distinto |
| CLAP en un anfitrión mínimo propio | abre, se dibuja, deja pasar el audio y guarda |
| Instalador en una carpeta aparte | 13 de 13: instala, actualiza la 0.9.0, abre el programa suelto, convierte y desinstala |

clap-validator: 27 o 28 pruebas pasan, según la vez, y 14 no se aplican. Una se rompe siempre: el propio validador divide por cero cuando un plugin no tiene parámetros, y lo indica como error suyo. Avisa de que acepta datos al azar como proyecto sin fallar y, algunas veces, de lentitud con sonidos casi nulos.

**En Ableton Live 12.4.5, ya instalada:** abre un proyecto anterior, avisa de que falta su conversión, vuelve a convertir y recupera las correcciones. Cambiar, deshacer, rehacer, arrastrar el MIDI, guardar y volver a abrir funcionan. Live se cierra limpio.

## Mac: comprobado en un Mac de GitHub (macOS 15, Apple Silicon)

- Compila para Apple Silicon e Intel. auval, el validador de Apple, da el AU por bueno, también después de instalar desde el `.dmg`.
- «Preparar WAVIDI» descarga y comprueba todo. Ocupa 3,1 GB.
- Convierte la canción de prueba: 834 notas en 6 pistas, frente a 837 en Windows, con el mismo tempo. Son recuentos: no se han comparado nota a nota.

### Pendiente en Mac

1. **Las pruebas de la ventana no están pasadas.** Fallaron 5 de 7 grupos. Casi todos los fallos vienen de que las pruebas pulsaban Ctrl donde en Mac es Cmd. Están corregidas, pero sin repetir: GitHub no arranca más Mac hasta resolver un pago o un límite de gasto de la cuenta. Los otros dos, al reabrir un proyecto y al moverse con la rueda y Mayús, eran pruebas que guardaban antes de que la ventana apuntara su posición, cosa que hace unas 30 veces por segundo. Sin esa espera salen igual en Windows; ahora esperan más (27-12-2026).
2. **El `.dmg` actual tiene un defecto.** «Preparar WAVIDI» muestra cinco veces «No se ha podido terminar» sin ser verdad; sigue y acaba bien. Corregido en el código, falta volver a crear el `.dmg`.
3. La ventana del programa suelto no se llegó a ver: la tapaba el permiso de micrófono de macOS.
4. No se ha probado en ningún DAW de Mac.

## Límites

- En Mac el motor solo funciona con Apple Silicon y macOS 14 o posterior, y con el procesador.
- El CLAP no se ha probado en un DAW: Live no admite CLAP.
- Ningún instalador está firmado: Windows y macOS avisan de autor desconocido.
- No se puede repartir, por las licencias de los modelos. El repositorio es privado y debe seguir así.

## Archivos

`dist/Instalar WAVIDI 1.0.0.exe` y su `.bin` van juntos. `dist/WAVIDI-1.0.0-macOS.dmg` es el de Mac. Repositorio: https://github.com/AndresLim-Hash/wavidi

Vuelta atrás: `respaldos/{fuente,motor,plugin}-0.9.0` y el instalador 0.9.0 en `dist`.
