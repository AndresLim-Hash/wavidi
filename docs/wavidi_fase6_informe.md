# WAVIDI · Informe de la fase 6: editar las notas

23-12-2026. Versión 0.7.0, **instalada y probada en Ableton Live 12.4.5** el mismo día. Sin guardar en git.

## Qué hay de nuevo

Junto a Pistas y Notas hay una pestaña **Editar**. Al entrar aparece una barra debajo de las notas. Fuera de ella, las vistas funcionan como en la 0.6.0.

| De la hoja de ruta | Cómo se hace |
|---|---|
| Seleccionar y mover | Clic, Mayús + clic o un recuadro desde un hueco. Se arrastra a los lados o de semitono, con su curva |
| Cambiar duración | Arrastrando cualquiera de los extremos |
| Corregir afinación | Cents, centrar, Expresión (0 % deja la nota recta y más de 100 % aumenta el vibrato), o escribir el semitono que suena de verdad |
| Modificar timing | Libre; con Ctrl encaja en la rejilla. Las flechas mueven 10 ms. «A la rejilla» lleva las elegidas |
| Eliminar falsos positivos | «Dudosas» elige las más cortas o más flojas de lo que se diga. Nunca borra sola |
| Añadir notas | Doble clic en un hueco, con una sola pista a la vista. Toman la fuerza habitual de esa pista |
| Editar curvas | Herramienta Curva: se dibuja sobre la nota. Con Mayús, en línea recta |
| Ajustar cuantización | En «Llevar al DAW»: figura (automática, de negras a fusas, tresillos) y ajuste de 0 a 100 % |

Además: fuerza de las notas, deshacer y rehacer (hasta 500 pasos), volver a lo detectado en unas notas o en todas, y un aviso antes de convertir de nuevo si hay correcciones. En la batería, subir o bajar un golpe cambia de pieza.

Capturas en `capturas_fase6/`.

## Sincronización

Hay un solo juego de notas corregidas. De él salen el dibujo, los dos MIDI y el sonido. **Lo detectado se guarda intacto aparte** y las correcciones viajan dentro del proyecto del DAW.

La escucha también cambia: antes sonaba un audio escrito al convertir. Ahora, si hay correcciones, el plugin sintetiza el MIDI mientras suena.

## Pruebas

| Comprobación | Resultado |
|---|---|
| MIDI sin corregir nada, contra la 0.6.0 | 444 archivos, idénticos byte a byte |
| MIDI del plugin contra el de Python | 3.960 MIDI, 11,8 millones de eventos, ninguna diferencia |
| Cambios al azar sobre ocho conversiones, comparando datos y MIDI tras cada uno | sin diferencias |
| Gestos de ratón y teclado al azar en la ventana, 250 o 700 por conversión | sin errores; al deshacerlos todos se vuelve a lo detectado |
| Cada gesto, botón, orden del menú y tecla | correctos |
| Sonido sin batería, contra el del motor | se separa −73 dB o menos: el límite de un archivo de 16 bits |
| Sonido con batería | equivalente, no idéntico: el ruido de los golpes es otro |
| Corregir mientras suena | no se para ni se mueve de sitio |
| Arrastrar 5.854 notas a la vez, en una canción larga | 11 ms como mucho; 36 ms al soltar |
| Proyectos con el formato de la 0.2.0 | se abren |
| Dos conversiones completas con el motor, arrastres, y pruebas de las fases 3 a 5 | correctas, con la salvedad de abajo |
| Validador de Steinberg y pluginval nivel 10 | 47 de 47 y correcto |

**Una salvedad.** En la última pasada, con seis pruebas a la vez, el cursor de la escucha se separó 4,5 ms del sonido y el límite es 3. A solas pasó tres de tres. Ese cálculo no ha cambiado desde la 0.6.0.

Fallos encontrados y corregidos por el camino:

- Deshacer no devolvía exactamente lo mismo si una nota añadida se recortaba en el mismo paso.
- Se podían crear notas después del final del audio.
- La curva no se veía mientras se dibujaba.
- Si el DAW devolvía un estado anterior de la misma conversión, la ventana no actualizaba la región.

## En Ableton Live

Con un audio de voz de 16 segundos (28 notas) en un proyecto vacío.

| Comprobación | Resultado |
|---|---|
| Supr con una nota elegida | borra la nota; el dispositivo sigue en la pista |
| Supr y Ctrl+Z sin nada elegido ni que deshacer | no hacen nada en Live |
| Ctrl+Z, Ctrl+Y, Ctrl+A, Esc y flechas en Editar | se quedan en WAVIDI |
| Espacio y Ctrl+S con el foco en WAVIDI | arrancan, paran y guardan en Live |
| Supr en la pestaña Notas | no hace nada |
| Mover, alargar, añadir, borrar, dibujar la curva, Cents, Expresión, Fuerza y «Quitar todos los cambios» | correctos |
| Deshacer un borrado, la fuerza, la expresión, un semitono y «Quitar todos los cambios» | correcto |
| Arrastrar el MIDI fiel corregido | 28 notas y 1.469 cambios de pitch bend, idénticos a los del archivo |
| Arrastrar el cuantizado, con el ajuste al 74 % | 28 notas, idénticas a las del archivo |
| Guardar, cerrar Live y volver a abrir | vuelven las correcciones y la curva dibujada |
| Cambiar de pista y volver | conserva pestaña, selección y deshacer |
| Deshacer en Live la importación de un clip | quita el clip; WAVIDI conserva las correcciones |
| Borrar el dispositivo por error y deshacer en Live | vuelve con las correcciones |
| Cierre de Live, dos veces | limpio, sin errores en el registro de Windows |

Cuatro cosas por pulir. Ninguna daña el trabajo guardado:

- **Los números solo se cambian arrastrando a los lados.** En Live se arrastran hacia arriba y abajo, y así en WAVIDI no pasa nada.
- Al volver a la pista de WAVIDI hay que hacer un clic dentro antes de usar el teclado.
- En «Dudosas», Esc suelta la selección pero no sale: hay que pulsar «Listo».
- Si en Live se deshace la *inserción* de WAVIDI y se rehace, vuelve vacío y hay que convertir otra vez. Los MIDI de la conversión siguen en su carpeta de sesiones.

## Sin comprobar

- En Live, los gestos con Mayús o Ctrl pulsados (encajar en la rejilla al arrastrar, sumar notas a la selección, curva en línea recta). Fuera de Live sí están probados.
- En Live, editar una canción larga o una batería.
- Abrir en la 0.6.0 un proyecto guardado con la 0.7.0. Debería abrir y enseñar lo detectado, porque los datos nuevos van aparte.

## Límites

- **La afinación solo se edita donde una nota suena sola en su pista.** El pitch bend mueve todas las que suenan a la vez, así que en los acordes no se ofrece.
- Dos notas del mismo tono no pueden pisarse en MIDI. Si una movida cae sobre otra, la anterior se recorta.
- Las conversiones anteriores a la 0.3 no guardan la rejilla: hay que convertir otra vez para poder editarlas.
- El pedal del piano y la rejilla, pulso a pulso, no se editan.
- El MIDI cuantizado sigue saliendo sin pitch bend.

## Cómo está hecho

- `src/Edicion.*`: los cambios, deshacer y guardar. No depende de la ventana.
- `src/ui/RolloEditar.cpp` y `src/ui/BarraEdicion.*`: gestos y barra.
- `src/Sintesis.*`: el sonido de las notas corregidas.
- `pruebas/EdicionTests.cpp`: `AtmTests edicion carpeta datos|ventana|resto|escucha resultado.json...`

El motor de reconocimiento no se ha tocado, y el identificador del plugin es el mismo.

## Vuelta atrás

`respaldos/{fuente,motor,plugin}-0.6.0`.

## Siguiente

La fase 7: flujo de uso. Conviene incluir en ella las cuatro cosas por pulir.
