# WAVIDI 1.1.0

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

## Pendiente

- No se ha instalado ni probado en Ableton Live.
- **Mac:** los guiones ya llevan el modelo nuevo, pero no se ha compilado ni hay `.dmg` de la 1.1.0. Falta que GitHub vuelva a arrancar los Mac.
- No hay canciones reales con notas anotadas para medir la mejora en tu tipo de música.

## Archivos y vuelta atrás

`dist/Instalar WAVIDI 1.1.0.exe` y su `.bin` van juntos. Para volver: el instalador 1.0.0, también en `dist`, o `respaldos/{plugin,motor}-1.0.0` (con el modelo de guitarra anterior).
