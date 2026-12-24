# WAVIDI · Informe de la fase 7: experiencia de usuario

23-12-2026. Versión 0.8.0, **instalada y probada en Ableton Live 12.4.5**. Sin guardar en git.

## Qué hay de nuevo

| De la hoja de ruta | Cómo se hace |
|---|---|
| Indicadores de progreso | Una fila por paso, con su modelo, lo que ha encontrado y lo que ha tardado. La barra avanza también dentro de los pasos largos y dice cuánto falta |
| Comparar el original y el MIDI | Botones Original, Los dos y MIDI, que cambian sin parar. «Igualar volumen» hace que suenen igual de fuerte. S y M en cada pista: con S en Guitarra se oye la guitarra separada del original contra su MIDI |
| Gestión multipista | Los tres puntos de cada fila: nombre, instrumento, unir, quitar, recuperar y añadir una vacía. En Editar, pasar notas a otra pista. Todo se deshace |
| Información sobre modelos | El modelo de cada pista está en su menú. En «?», «Motor y modelos…» dice para qué sirve cada uno, si está instalado y dónde se calcula |
| Flujo completo | Recientes: las conversiones anteriores se abren con un clic, tal como se dejaron |

Capturas en `capturas_fase7/`.

**Tus correcciones ya no dependen solo del proyecto del DAW.** Se guardan solas en la carpeta de la conversión, segundo y medio después del último cambio.

También quedan resueltas las cuatro cosas pendientes de la fase 6: los números se arrastran también en vertical, la ventana recupera el teclado al volver a la pista, Esc cierra «Dudosas», y si Live deja WAVIDI vacío se recupera desde Recientes. Además, la nota suena al tocarla (se puede apagar en Más).

## Pruebas

| Comprobación | Resultado |
|---|---|
| Notas, tiempos y MIDI del motor contra la 0.7.0: voz, guitarra, bajo, piano, saxo, batería y canción | idénticos |
| MIDI del plugin contra la 0.7.0 | 444 archivos, idénticos |
| MIDI del plugin contra el de Python | 2.880 MIDI, 8,4 millones de eventos, ninguna diferencia |
| Barra de progreso | ver abajo |
| Cambiar entre Original y MIDI mientras suena | sin saltos de posición ni chasquidos |
| S y M | S: sale justo esa pista. Sin S ni M, el original sale idéntico muestra a muestra |
| Igualar volumen | 0,61 dB de diferencia como mucho |
| Pistas y notas al azar: seis conversiones, 450 cambios en cada una | datos y MIDI coinciden siempre; al deshacerlo todo se vuelve a lo detectado |
| Recientes: abrir, borrar, carpetas a medias o dañadas, sin permiso para escribir | correcto; las correcciones vuelven byte a byte |
| Recientes con 403 conversiones | 3,3 s la primera vez, sin bloquear la ventana (21 ms como mucho) |
| Papelera de Windows | con un archivo en uso no borra nada a medias y lo dice |
| Cancelar en cinco pasos distintos | para en 35 ms o menos y no deja restos |
| Sin motor | la ventana lo explica y deja reintentar |
| Sin memoria gráfica y sin disco (provocados en el motor) | el motor responde con un mensaje claro. Si solo fallan los instrumentos separados, el MIDI sale igual |
| La 0.7.0 con el motor nuevo | convierte |
| Proyecto de la 0.7.0 en la 0.8.0, y al revés | se abren. Con notas corregidas, el MIDI es idéntico; lo de las pistas, en Límites |
| Pruebas propias del motor: conversor con seis audios reales, tempo y cuantización, y 25 archivos de formatos distintos o dañados | correctas |
| Pruebas de las fases 3 a 6 | correctas, con las salvedades de abajo |
| Validador de Steinberg y pluginval nivel 10 | 47 de 47 y correcto |

### La barra

El plan pedía, a partir de la segunda conversión, ningún parón de más de 5 s y como mucho 10 puntos de diferencia con el tiempo real.

| Canción | Parón más largo | Diferencia máxima | Error del tiempo restante |
|---|---|---|---|
| Con voz, de 4 minutos (T01) | 3,0 s | 2 puntos | 6 s |
| Sin voz, de 3 minutos (T02) | 2,5 s | 7 puntos | 4 s |
| Corta, de 24 segundos | 1,1 s | 10 puntos | 5 s |

La primera medida de T02 se pasó del límite por poco (10,5 puntos). Ajusté los tiempos de partida con dos canciones de distinta duración y la repetí. Con otra tarjeta gráfica, o con el ordenador ocupado, las primeras conversiones acertarán menos hasta que aprenda.

### Salvedades

- Una prueba de velocidad de dibujo (16 ms en 4K) falló con todas las demás en marcha. A solas pasó tres de tres.
- **He cambiado dos pruebas antiguas.** Una buscaba el título del aviso al convertir, que ahora es otro. La otra exigía que el sonido coincidiera muestra a muestra: desde la segunda reproducción sale 3 muestras más tarde (0,07 ms), siempre las mismas. Es la consecuencia de quitar los chasquidos al saltar y no se oye.

### Fallos encontrados y corregidos por el camino

- Al pasar notas de una pista a otra, una curva de afinación podía acabar moviendo otra nota.
- La barra retrocedía un punto al empezar.
- Si un proyecto del DAW traía correcciones distintas de las de la carpeta, abrir otra conversión podía pisarlas. Ahora avisa.

## En Ableton Live

Con tres audios: una canción de 24 s, una batería de 16 s y una canción de 3:10.

| Comprobación | Resultado |
|---|---|
| Convertir, también cerrando la ventana a mitad y volviendo a abrirla | mismo resultado que fuera de Live |
| Cancelar | vuelve a la conversión anterior; no deja carpetas ni procesos |
| Original, Los dos y MIDI, S y M | funcionan, con el sonido en el Main |
| Nombre, instrumento, unir, quitar, recuperar, pasar notas a otra pista | correcto, y Ctrl+Z lo devuelve todo |
| Editar: seleccionar, octava, rejilla, borrar, Mayús + clic | correcto; la nota suena al tocarla |
| Teclado al volver a la pista | responde sin hacer clic antes |
| Arrastrar «MIDI fiel» y «MIDI cuantizado» al hueco vacío | un clip por pista, con todas las notas (contadas en el proyecto guardado) |
| Guardar, cerrar Live y volver a abrir | todo sigue igual |
| Batería | 116 golpes; ↑ cambia de pieza, Supr borra, Ctrl+Z devuelve |
| Canción larga | 8 pistas y 2.903 notas; ir a 2:20, oír y ver todo |
| Recientes | cambia entre las tres conversiones y conserva las correcciones |

### Fallos que salieron en Live, corregidos

- **Cambiar el nombre o el tempo.** El cuadro se abría sin el cursor en el texto, y Enter no lo aceptaba.
- **Ctrl y Mayús + clic** se perdían si la tecla se soltaba deprisa.
- **La indicación para arrastrar** no decía dónde soltar: Live solo los admite a la altura de los clips, no junto al mezclador.
- **Un globo de ayuda** se quedaba en pantalla mientras se arrastraba.
- **Quitar y recuperar una pista** devuelve lo detectado, sin tus cambios. Es lo previsto, pero no se avisaba. Ahora lo dice, y dice que Ctrl+Z sí los conserva.

Hay una prueba nueva para esto, `AtmTests flujo ... gestos`: con el código anterior falla en ocho puntos, los mismos que se vieron en Live, y ahora pasa los veinte.

Después de corregir se repitieron las pruebas con la versión instalada: las de las fases 3 a 6 (875 comprobaciones), las de esta fase, el validador de Steinberg (47 de 47), pluginval nivel 10, 444 MIDI idénticos a los de la 0.7.0 y 2.400 MIDI inventados idénticos a los de Python. Los 420 MIDI de conversiones reales se compararon justo antes del último cambio, que solo toca un texto.

### Un mensaje de Live al cerrar

En tres sesiones Live avisó de que no podía borrar su carpeta «Undo», y al abrir ofreció recuperar el proyecto. Fueron justo las tres que abrí desde la consola de pruebas. Abriendo Live de forma normal, con WAVIDI y la misma secuencia (convertir, cancelar y cerrar), no pasa: todo apunta a esa forma de abrirlo, no a WAVIDI, aunque el motivo exacto no lo sé. La carpeta ha quedado limpia.

## Sin comprobar

- En Live: arrastrar un audio desde el Explorador a WAVIDI, añadir una pista vacía, borrar desde Recientes y arrastrar notas con Ctrl pulsado. Fuera de Live funcionan.
- El disco lleno y la falta de memoria gráfica se han provocado en el motor, sin llenar de verdad el disco ni la tarjeta y sin pasar por la ventana.
- Otros DAW.

## Límites

- **Los instrumentos separados son una estimación.** Con S se puede oír algo de los demás. Sin S ni M suena siempre tu archivo, intacto.
- Dos pistas que salen de la misma separación («otros») comparten el mismo original al escucharlas, y la ventana lo dice.
- Las conversiones de un solo instrumento o anteriores a la 0.8.0 no tienen instrumentos separados: S y M actúan solo sobre el MIDI.
- Las conversiones anteriores a la 0.8.0 no guardaban dónde estaba el audio. Se abren desde Recientes, pero para volver a convertirlas hay que abrir el audio.
- Si otra conversión está ocupando el ordenador, al pulsar S o M mientras suena la posición puede moverse una décima de segundo. Salió una vez (116 ms); con el ordenador libre son entre 23 y 35 ms.
- Una canción ocupa más que antes, unos 34 MB en la de cuatro minutos del plan. Nada se borra solo.
- Si un proyecto de la 0.8.0 se abre en la 0.7.0, llegan las notas corregidas y las uniones, pero no los nombres, los instrumentos ni las pistas nuevas con sus notas. Si se guarda desde ahí, eso se pierde del proyecto.
- Con la misma conversión abierta en dos pistas del DAW, en la carpeta queda lo último que se corrija. Cada proyecto conserva lo suyo.

## Cómo está hecho

- `motor/atm/avance.py` cuenta los pasos y calcula lo que falta. `convertir.py` solo lo usa si se le pide con `--detalle` y `--separadas`: sin eso, funciona como para la 0.7.0.
- `src/Sesiones.*`: las conversiones guardadas y sus correcciones. `src/Edicion.*`: las pistas. `src/Escucha.*`: S, M y volumen.
- `src/ui/Conversion.*`, `Recientes.*`, `FichaMotor.*`, `MenuPistas.*` y `Teclas.*` (Ctrl y Mayús tal como estaban al hacer clic).
- `pruebas/FlujoTests.cpp`: `AtmTests flujo carpeta oir|ventana|gestos|recientes|convertir|cancelar|fallo ...`

Los modelos y sus ajustes no se han tocado, y el identificador del plugin es el mismo.

## Vuelta atrás

`respaldos/{fuente,motor,plugin}-0.7.0`.

## Siguiente

La fase 8: validación final, instalador y manual.
