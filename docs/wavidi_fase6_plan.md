# WAVIDI · Plan de la fase 6: editar las notas

23-12-2026. Versión prevista: 0.7.0. **Hecho**, instalado y probado en Live: `wavidi_fase6_informe.md`.

## Objetivo

Corregir dentro de WAVIDI lo que la conversión haya hecho mal, sin salir al DAW, y que lo que se ve, lo que se oye y el MIDI que se arrastra sean siempre lo mismo.

## Qué hay ahora

- La vista Notas es de solo lectura. Arrastrar sobre ella la desplaza y un clic mueve la escucha.
- El dibujo, los avisos y los dos MIDI salen del mismo resultado en memoria. Basta con cambiar ese resultado para que todos cambien a la vez.
- **La escucha es la excepción.** El sonido del MIDI es un audio que escribe el motor al convertir, así que tras editar seguiría sonando lo antiguo.
- El proyecto del DAW guarda solo la ruta del resultado. Las correcciones necesitan un sitio propio.
- En las conversiones de prueba hay de 18 a 837 notas. En la de voz, 3 de sus 28 notas tienen la afinación más cerca de otro semitono que del escrito: es el tipo de corrección que hará falta.

## Decisiones

| Decisión | Por qué |
|---|---|
| **Lo detectado no se toca nunca.** Las correcciones se guardan aparte y se puede volver al original entero o por notas | Un error al editar no obliga a convertir otra vez |
| **Las correcciones viajan en el proyecto del DAW**, comprimidas | Al duplicar la pista o abrir una versión antigua del proyecto, cada una conserva las suyas. La canción de prueba entera, con todas sus notas, ocupa 31 KB |
| **Se edita una sola versión de las notas**, la que ahora se llama «Lo detectado». El fiel y el cuantizado se calculan de ella | Con dos versiones editables, podrían contradecirse |
| **Editar se enciende con un botón.** Apagado, todo funciona como en la 0.6.0 | Al desplazarse por una canción densa sería fácil mover una nota sin querer |
| **Por defecto se mueve libre; con Ctrl encaja en la rejilla** | Los tiempos son los reales del audio, y Ctrl ya hace eso al marcar una región |

## Componentes

| Componente | Qué hace |
|---|---|
| Edición (`src/Edicion`) | Aplica cada cambio, deshace, rehace y se guarda. Sin nada de ventana, para probarla a fondo |
| Barra de edición | Aparece debajo de las notas al pulsar Editar: herramienta, deshacer, rehacer, borrar, ajustar y cuántas notas hay elegidas |
| Notas | Elegir una o varias, mover, cambiar el principio o el final, borrar y añadir. En la batería, mover en vertical cambia de pieza |
| Afinación | Mover un semitono, afinar en cents, centrar, reducir o aumentar vibratos y desvíos, dibujar la curva a mano, quitarla y encajar la nota en el semitono que suena de verdad |
| Falsos positivos | Elige las notas más cortas o más flojas de lo que digas, para revisarlas y borrarlas. Nunca borra por su cuenta |
| Cuantización | División (automática, negra, corchea, semicorchea, fusa y tresillos) y fuerza de 0 a 100 %. En automática y al 100 %, el MIDI es idéntico al de ahora |
| Escucha | El sonido del MIDI se rehace dentro del plugin, solo en el trozo que cambia |
| Aspecto | Las notas cambiadas llevan una marca, y su posición original queda dibujada tenue debajo |

Añado algo que la hoja de ruta no nombra: cambiar la fuerza de las notas elegidas. Sin eso, una nota añadida no se podría igualar a las demás.

## Gestos nuevos, solo con Editar encendido

| Gesto | Efecto |
|---|---|
| Clic en una nota; con Mayús, sumar o quitar | Elegir |
| Arrastrar desde un hueco | Elegir las que queden dentro del recuadro |
| Arrastrar una nota | Moverla en el tiempo o de semitono, con su curva |
| Arrastrar un borde | Cambiar el principio o el final |
| Alt + arrastrar en vertical | Cambiar la nota escrita y dejar la afinación donde sonaba |
| Doble clic en un hueco | Añadir una nota |
| Supr | Borrar las elegidas |
| Ctrl+Z, Ctrl+Y, Ctrl+A, Esc | Deshacer, rehacer, elegir todas, soltar la selección |
| Flechas | Semitono arriba o abajo, o un paso a los lados |
| Botón central, o Mayús + rueda | Desplazarse |
| Herramienta Curva: arrastrar sobre una nota | Dibujar su afinación |

Todo lo del teclado tendrá también botón. Las teclas son las mismas que en el editor de ReAnima; deshacer y rehacer con botón, como en apeSCape.

## Archivos

- Nuevos: `src/Edicion.*`, `src/Sintesis.*` (el sonido de la escucha), `src/ui/BarraEdicion.*`, `pruebas/EdicionTests.cpp`.
- Cambian: `src/Musica.h`, `src/Processor.*`, `src/Exportador.*`, `src/Escucha.*`, `src/Editor.*`, `src/ui/Rollo.*`, `src/ui/Vistas.*`, `src/ui/Guia.h` y `CMakeLists.txt`.
- El motor de reconocimiento no se toca: la precisión de la conversión no puede cambiar.
- El identificador del plugin y el formato del proyecto siguen igual, con datos añadidos. Si se vuelve a la 0.6.0, el proyecto se abre y enseña lo detectado, sin las correcciones.
- Vuelta atrás: `respaldos/{fuente,motor,plugin}-0.6.0`, ya hecha.

## Riesgos

| Riesgo | Qué se hace |
|---|---|
| Pulsar Supr o Ctrl+Z y que lo reciba el DAW: Live podría borrar el dispositivo | La ventana toma el teclado al pulsar en las notas y se queda esas teclas aunque no haya nada elegido. Se prueba en Live antes de darlo por bueno |
| Que el deshacer de Live devuelva a WAVIDI un estado anterior | Se comprueba en Live qué hace y que no se pierdan correcciones |
| Perder las correcciones al convertir otra vez | Si hay cambios, pregunta antes |
| Que una nota movida pise a otra del mismo tono: el MIDI no admite dos a la vez | La vista enseña el recorte que hará el MIDI |
| Que la escucha nueva no suene como la del motor | Se comparan las dos sin editar nada. En la batería el ruido no será idéntico, solo equivalente |
| Lentitud en canciones largas | Mientras se arrastra solo se redibuja lo movido, y al soltar se recalcula solo esa pista. Se mide |
| Resultados de versiones antiguas sin rejilla guardada | Editar queda apagado y se explica: hay que convertir otra vez |

## Orden de trabajo

1. Edición y guardado, con sus pruebas y sin ventana.
2. Elegir, mover, alargar, borrar y añadir, con deshacer.
3. Escucha al día.
4. Afinación y dibujo de curvas.
5. Cuantización y falsos positivos.
6. Ayuda, visita guiada, validación e informe.

Cada paso se compila y se prueba antes de empezar el siguiente.

## Cómo se valida

1. **Sin editar nada:** los dos MIDI son idénticos, byte a byte, a los de la 0.6.0 con voz, saxo, bajo y canción completa.
2. **Sincronización:** miles de cambios al azar. Tras cada uno, lo dibujado, los datos y el MIDI leído de vuelta tienen que coincidir.
3. **Deshacer:** deshacerlo todo devuelve exactamente lo detectado; rehacerlo todo, exactamente lo editado.
4. **Guardar:** al cerrar y abrir, mismas notas y mismo MIDI. También se abren proyectos de la 0.2.0 a la 0.6.0.
5. **Escucha:** sin editar, igual que la del motor. Tras mover una nota, se mide que suena donde y como debe, y que el resto no cambia.
6. **Ventana:** cada gesto de la tabla con ratón y teclado simulados, y capturas.
7. **Velocidad:** menos de 16 ms al arrastrar y menos de 50 ms al soltar, con una canción larga.
8. Todas las pruebas de las fases 3 a 5, el validador de Steinberg y pluginval nivel 10.
9. Ableton Live, con tu permiso para instalarla: teclas, deshacer, guardar y abrir, y arrastrar un MIDI editado comparado con lo que recibe Live.

## Fuera de esta fase

- Oír la nota al moverla, comparar por instrumentos y gestionar pistas (crear, unir, silenciar): fase 7.
- Corregir la rejilla a mano, pulso a pulso.
- Editar el pedal del piano.
