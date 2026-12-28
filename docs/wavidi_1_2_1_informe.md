# WAVIDI 1.2.1

28-12-2026. Los números salen de pruebas hechas. El reconocimiento, los controles y el formato de los proyectos son los de la 1.2.0.

## Qué se arregla
Probando la 1.2.0 con el PC al 100 %, `AtmTests controles` se cerró una vez con una violación de acceso (código 139). No se ha podido repetir (dos intentos con la 1.2.0 y uno con la versión sin MASTER LINK), así que **la causa es la más probable, no una demostrada**:

- Los hilos que leen las ondas, igualan el volumen, guardan las correcciones y leen Recientes iban con prioridad baja, y al cerrar se les daba un plazo de 5 o 10 s. Si vence, JUCE los mata con `TerminateThread`, que puede dejar la memoria del programa, o del DAW, estropeada.
- Con un solo núcleo saturado, cerrar a media lectura tardaba hasta 9.972 ms: al borde del plazo.
- Ahora van con prioridad normal y se les espera sin plazo. En el mismo caso, 827 ms. Nunca se matan.

El fallo es anterior a MASTER LINK. Archivos: `src/Picos.*`, `src/Escucha.*`, `src/Sesiones.*`.

Sin tocar: cancelar una conversión sigue teniendo un plazo de 15 s (`Conversion::cancelar`), porque espera a otro programa y sin plazo podría dejar el DAW colgado.

## Pruebas nuevas
- `AtmTests onda <carpeta> hambre`: un núcleo, 24 hilos ocupados y cerrar a media lectura en menos de 5 s. El código anterior tardaba entre 8 y 10.
- Todas las pruebas fallan si JUCE mata un hilo a la fuerza.

## Comprobado en Windows
| Prueba | Resultado |
|---|---|
| Todos los controles, con cuatro conversiones | 1.033 bien |
| Edición de notas | 351 bien (209 de datos y pistas, 142 en la ventana) |
| Ondas, bucle, cursor y cierre con el PC cargado | 98 bien |
| Recorridos de la ventana | 187 bien: 186 a la primera, y la escucha al repetirla |
| Envíos a Live, simulados | 37 bien |
| Proyectos de la 0.2.0 a la 1.2.0, en los dos sentidos | 42 bien |
| Validador de Steinberg y pluginval 10 | 47 de 47, y correcto |
| Controles de canción y piano, ondas y envíos con AddressSanitizer | ningún error de memoria |

- «S y M sin parar» falló una vez con el PC al 100 % (104 ms). Alternando 1.2.1 y 1.2.0, cuatro veces cada una, pasa siempre: 35–93 ms y 23–81 ms, según la carga.
- El dibujo de la onda en 4K en menos de 16 ms pasa con el PC algo libre y falla si está cargado, igual que en la 1.2.0.
- Con AddressSanitizer, que va mucho más lento, fallaron la fluidez del dibujo en 4K y una foto hecha antes de que la fila de la onda creciera al saber que el audio es estéreo. En la versión normal no ocurre.

## Instalada y probada en Live (28-12-2026)
VST3, CLAP, programa suelto, modelos y código del motor instalados, iguales a los del instalador. En Live 12.4.5, con copias de proyectos:
- «Clip de Live» se enciende al elegir un clip de audio y lo convierte: 83 notas.
- «Enviar fiel» crea un clip con las 83 notas, del mismo tono y tiempo que el resultado; «Enviar cuant.», 78, todas en la rejilla. Cada uno en una pista nueva, sin pisar ningún clip. Leído del .als.
- Escuchar, deshacer, rehacer, guardar y reabrir: bien; el pitch bend cambiado se conserva.
- Un proyecto guardado con la 1.2.0 conserva notas, S, M, región y ajustes.
- Live cambia de proyecto y se cierra con normalidad.

## Pendiente
- Sin probar en Live con esta versión: arrastrar el MIDI (sí con la 1.2.0), clips recortados o con warp.
- El cierre a media lectura se ha probado fuera de Live, no dentro.
- Mac: sin compilar.

## Vuelta atrás
`dist/Instalar WAVIDI 1.2.0.exe` y su `.bin`, o `respaldos/plugin-1.2.0`.
