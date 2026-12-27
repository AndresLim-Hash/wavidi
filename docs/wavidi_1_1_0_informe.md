# WAVIDI 1.1.0 y 1.1.1

27-12-2026. Los números salen de pruebas hechas.

## Qué cambia respecto a la 1.0.0

- **Modelo de guitarra nuevo** (`modelos/oido_guitarra.pt`, 39 MB): el anterior, afinado con guitarras pasadas por el separador, con el listón de ataque en 0,6 en vez de 0,3. Cómo se hizo: `wavidi_guitarra_separada.md`.
- Se usa con la guitarra de una canción y con la guitarra sola.
- El resto del reconocimiento, los controles, la ventana y el identificador VST3 no cambian. Los proyectos guardados conservan su conversión; para tener la guitarra nueva hay que volver a convertir.

## Reconocimiento, con conversiones completas de las 20 canciones

| F1 de notas | 1.0.0 | 1.1.0 |
|---|---|---|
| **Guitarra** | 0,712 | **0,727** |
| — impares / pares | 0,691 / 0,739 | 0,713 / 0,744 |
| Piano | 0,804 | 0,804 |
| Bajo | 0,914 | 0,914 |
| Sintes y demás | 0,520 | 0,520 |

El reparto en mitades es distinto del de `wavidi_guitarra_separada.md`: aquí van todas las canciones, y allí solo las que tienen guitarra.

## Comprobado en Windows

| Prueba | Resultado |
|---|---|
| Todos los controles, con cuatro conversiones | 1.033 bien, ningún fallo |
| Recorridos de la ventana | 159 bien, ningún fallo |
| Validador de Steinberg y pluginval 10 | 47 de 47, y correcto |
| Proyectos de la 0.2.0 a la 1.0.0, en los dos sentidos | 33 bien, ningún fallo |
| MIDI inventados, comparados con los del motor de Python | 2.400, ninguno distinto |
| MIDI exportados, comparados con los de la 0.7.0 | 444, ninguno distinto |
| Instalador en una carpeta aparte | actualiza la 1.0.0, convierte sin permiso de escritura con las mismas notas que el proyecto, y se desinstala |

La prueba de la ficha del motor falla si WAVIDI encuentra el motor 1.0.0, porque no trae el modelo nuevo; con el de la 1.1.0 pasa. El instalador cambia las dos cosas a la vez.

## Instalada y probada en Ableton Live (27-12-2026)

Live 12.4.5, con una copia de un proyecto guardado con la 1.0.0 cuya carpeta de conversión ya no existe.

- Instalador real: código 0, sin reiniciar. VST3, CLAP, programa y modelo instalados, idénticos a los compilados.
- El proyecto antiguo abre y WAVIDI avisa de la carpeta que falta. «Convertir otra vez» termina bien: 854 notas en 6 pistas, las mismas que el motor fuera de Live.
- Cambiar el pitch bend, deshacer y rehacer: bien. La escucha arranca y para, con señal en el medidor de la pista.
- MIDI fiel arrastrado a los clips: 6 clips con 208, 218, 33, 211, 62 y 122 notas, iguales a las de WAVIDI (leído del .als).
- Guardar, cerrar Live y reabrir: vuelven la conversión, la región y el pitch bend. Live cierra limpio.
- No probado en Live: arrastrar audio desde el Explorador y mover notas con Ctrl.

## 1.1.1: las correcciones, al convertir otra vez

Si falta la carpeta de una conversión y se convierte otra vez el mismo audio, las correcciones eran todo o nada: bastaba con que la guitarra saliera distinta para perder las de todas las pistas. Ahora vuelven las de las pistas que salen igual y WAVIDI dice cuáles no.

- Las pistas que se pasaron notas entre sí van juntas: si una no encaja, ninguna de ellas las recupera. Así no quedan notas repetidas ni perdidas.
- El proyecto guarda además una huella de cada pista, para reconocerla aunque salga en otro orden. En los proyectos anteriores no está: se reconocen por su puesto y su número de notas, y si cambia el número de pistas no se recupera nada.
- Abrir un proyecto que conserva su carpeta funciona como antes: ese camino no se ha tocado.

Pruebas: recorridos de la ventana 184 bien (25 nuevos, con 400 casos de datos dañados); edición 209, más 142 de ratón y teclado con tres canciones; 1.033 controles; proyectos cruzados con las versiones 0.2.0 a 1.0.0, 33.

**Instalada y probada en Live 12.4.5 (27-12-2026)**, con el proyecto de la 1.0.0 que las perdía. Instalador: código 0, sin reiniciar; plugin, CLAP, programa y modelo idénticos a los compilados.

- Tras «Convertir otra vez», WAVIDI dice «Vuelven las correcciones, menos las de Lead: ha salido distinta» (la guitarra, con el nombre que se le había puesto). En el .als guardado, las de las otras pistas son idénticas a las originales, también las notas pasadas de Piano 2 a teclas y de Bajo a Guitarra 2.
- Deshacer y rehacer, bien. Al arrastrar el MIDI llegan 5 clips con 208, 250, 213, 60 y 122 notas, las que muestra WAVIDI. Guardar y reabrir lo conserva todo y Live cierra limpio.
- En la 1.1.1, el S y el M de una pista que ha salido distinta tampoco vuelven; los de las demás, sí.

Con el binario final, proyectos cruzados con las versiones 0.2.0 a 1.1.0: 36 bien. En la copia instalada: validador de Steinberg, 47 de 47; pluginval al nivel 10, superado.

## Después de la 1.1.1 (en el código, sin instalar)

- La pista que sale distinta conserva también su S y su M, si sigue en su sitio y se llama igual.
- La guía completa explica qué vuelve al convertir otra vez.
- Pruebas: ventana 187, edición 317 con tres canciones, controles 1.033, versiones 0.2.0 a 1.0.0, 33. Todo bien.

## Pendiente

- **Piano dentro de una canción:** es la mayor mejora que queda por intentar (0,804 en la canción, 0,935 aislado). El modelo, Transkun, trae su código de entrenamiento. En `datos/asap` hay 62 minutos de piano real, pero sin sus notas: faltan los MIDI de MAESTRO.
- **Mac:** los guiones ya llevan el modelo nuevo, pero no se ha compilado ni hay `.dmg` de la 1.1.1. Falta que GitHub vuelva a arrancar los Mac.
- No hay canciones reales con notas anotadas para medir la mejora en tu tipo de música.

## Archivos y vuelta atrás

`dist/Instalar WAVIDI 1.1.1.exe` y su `.bin` van juntos. Para volver: los instaladores 1.1.0 y 1.0.0, también en `dist`, o `respaldos/{plugin,motor}-1.0.0` (con el modelo de guitarra anterior).
