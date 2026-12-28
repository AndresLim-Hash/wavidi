# WAVIDI 1.2.0

27-12-2026. Los números salen de pruebas hechas.

## Qué cambia respecto a la 1.1.1
- **Piano dentro de una canción:** pesos nuevos (`modelos/oido_piano.pt`, 27 MB). Cómo se hicieron: `wavidi_piano_separado.md`.
- El piano solo sigue con el modelo de serie, también cuando el modo automático lo detecta.
- La pista que sale distinta al convertir otra vez conserva su S y su M, si sigue en su sitio y se llama igual.
- La guía completa explica qué vuelve al convertir otra vez.
- El identificador VST3 no cambia. Para tener el piano nuevo en un proyecto guardado hay que volver a convertir.

## Reconocimiento, con conversiones completas de las 20 canciones
| F1 de notas | 1.0.0 | 1.1.1 | 1.2.0 |
|---|---|---|---|
| **Piano** | 0,804 | 0,804 | **0,835** |
| — impares / pares | 0,818 / 0,784 | 0,818 / 0,784 | 0,853 / 0,809 |
| Guitarra | 0,712 | 0,727 | 0,727 |
| Bajo | 0,914 | 0,914 | 0,914 |
| Sintes y demás | 0,520 | 0,520 | 0,520 |

La columna 1.1.1 se midió con la 1.1.0; el motor es el mismo. Las canciones son sintetizadas y sirvieron para decidir la segunda vuelta de entrenamiento: el 0,835 puede ser algo optimista. Tres canciones bajan más de 0,01: la 4 (clavecín), la 8 y la 10.

## Comprobado en Windows
| Prueba | Resultado |
|---|---|
| Motor 1.1.1 instalado frente a este, seis conversiones | iguales el piano solo (dos audios, y uno también en automático), la guitarra sola y todas las pistas de la canción menos el piano |
| Todos los controles, con cuatro conversiones | 1.033 bien |
| Edición de notas | 317 bien |
| Recorridos de la ventana | 187 bien |
| Proyectos de la 0.2.0 a la 1.1.1, en los dos sentidos | 39 bien |
| Validador de Steinberg y pluginval 10 | 47 de 47, y correcto |
| Muestra de la prueba de Mac, frente a su referencia (mínimo 90 %) | 96,4 % de las notas, 100 % de la batería |

En la primera pasada, con el PC saturado por las conversiones, fallaron seis comprobaciones (tres de fluidez al arrastrar y tres por ondas que aún no se habían leído). Repetidas con el PC libre, pasan todas.

## Pendiente
- Mac: los guiones ya copian el modelo nuevo, sin probar.

## Instalada y probada en Live (28-12-2026)
La 1.2.0 conjunta, con MASTER LINK, en Live 12.4.5 y con un proyecto antiguo cuya carpeta de conversión ya no está:
- Avisa de que falta la carpeta. «Convertir otra vez» termina con 208, 206, 33, 213, 60 y 122 notas; vuelven las correcciones menos las de tres pistas que no encajan, y la guitarra conserva su S y el bajo su M.
- El MIDI fiel arrastrado a Live da seis clips con esas mismas notas, leídas del .als.
- Deshacer, rehacer, escuchar, guardar, cerrar y volver a abrir: bien.
- Los botones de Live salen, apagados porque ese proyecto no lleva MASTER LINK. Con él los probó la sesión de MASTER LINK: fiel 83 notas de 83, cuantizado 78 (cinco parejas caen en la misma casilla).

Una prueba automática de esta versión se cerró de golpe con el PC al 100 %: ver `wavidi_1_2_1_informe.md`.

## Vuelta atrás
`dist/Instalar WAVIDI 1.1.1.exe` y su `.bin`, o `respaldos/plugin-1.1.1`.


## Ableton Live, con MASTER LINK
WAVIDI habla con Ableton Live a través de MASTER LINK (dispositivo Max for Live, protocolo en `MasterLink/PROTOCOLO.md`).

- **Clip de Live:** convierte el clip de audio seleccionado. Si usa solo una parte de su archivo, se copia ese tramo en `Documentos\Blackpanda\WAVIDI\clips`; el original no se toca. Con warp, el MIDI fiel se escribe al tempo del clip.
- **Enviar fiel / Enviar cuant.:** crean los clips MIDI en Session, uno por pista, sin arrastrar. Sin pitch bend ni pedal: la vía no los admite.
- El transporte del clip se suma al enviar, salvo en la batería. El origen se guarda en `live.json`, junto al resultado.

Límites: 8192 notas y 4096 pulsos por clip. El cuantizado puede empezar desplazado respecto al clip si el compás detectado empieza en otro punto. Los clips van siempre a Session.

Código: `src/Live.*` y `src/link/MasterLink.*` (copia de `MasterLink/receptor`). Prueba: `AtmTests live`.

El instalador lleva el dispositivo (`herramientas_instalador/master_link`, copia de `MasterLink/instalador`): queda en la carpeta de WAVIDI y en la User Library de Live. Esa copia la comparten varios plugins: no se quita al desinstalar y solo se cambia por una más nueva. En Mac está puesto en los guiones, sin probar.
