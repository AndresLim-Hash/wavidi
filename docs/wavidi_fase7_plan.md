# WAVIDI · Plan de la fase 7: experiencia de usuario

23-12-2026. Versión prevista: 0.8.0. **Aprobado, hecho, instalado y probado en Live** el mismo día: ver `wavidi_fase7_informe.md`.

## Objetivo

Que el recorrido completo (importar, analizar, convertir, ver, escuchar, corregir y llevar al DAW) se haga sin dudas: saber qué está pasando y cuánto falta, comprobar de oído si cada instrumento está bien, y ordenar las pistas antes de llevárselas.

## Qué hay ahora

Medido hoy con una canción de 4 minutos y 6 pistas:

- **La barra de progreso se queda parada** 39 s al separar, 48 s en la voz y 33 s en el bajo. Llega a ir 20 puntos por delante o por detrás del tiempo real. No dice cuánto falta.
- **La comparación es solo del conjunto**: un mando mezcla el original entero con todo el MIDI. No se puede oír la guitarra contra su MIDI.
- **No se ve qué modelo ha hecho cada pista.** Solo está en el README.
- **Las pistas no se pueden gestionar.** Si el motor reparte un piano en «Piano» y «Piano 2», no hay forma de unirlos dentro de WAVIDI.
- **Las conversiones se acumulan sin que se vea.** Esa canción ocupa 64 MB y no hay lista para recuperar una ni para borrarla.
- Quedan las cuatro cosas por pulir de la fase 6.

## Qué cambia

Maquetas en `maquetas_fase7/`. Están montadas sobre capturas reales, con ondas y nombres de ejemplo; la distribución aprobada en la fase 2 no cambia.

### 1. Analizar y convertir (`1_convirtiendo.png`)

- Una fila por paso: instrumento, modelo que lo transcribe, notas encontradas y tiempo.
- Al terminar la separación se ve qué instrumentos ha encontrado, antes de transcribirlos.
- La barra avanza también dentro de los pasos largos.
- Tiempo restante, calculado con lo que tardaron las conversiones anteriores en este ordenador. En la primera no se muestra.
- Si falla, un botón para reintentar y otro para ver el detalle.

Soltar un audio lo sigue convirtiendo al momento, como ahora.

### 2. Comparar (`2_pistas_y_comparar.png`)

- Botones **Original**, **Los dos** y **MIDI**: cambian al instante, sin parar ni moverse de sitio. El mando de mezcla sigue debajo.
- **Igualar volumen**, para que no parezca mejor lo que suena más fuerte.
- **S y M en cada pista**: con S en Guitarra se oye la guitarra separada del original contra su MIDI.
- La onda de cada instrumento, tenue, detrás de sus notas.

Para esto el motor guarda los instrumentos que ya separa y que hoy tira. En la canción medida son **34 MB más** y menos de 5 s.

### 3. Pistas

- Cambiar el nombre y el instrumento, unir dos, quitar una y crear una vacía.
- En Editar, pasar las notas elegidas a otra pista.
- Todo se puede deshacer, se guarda en el proyecto y lo detectado sigue intacto.

S y M solo afectan a lo que se oye. Para que una pista no vaya en el MIDI, se quita.

### 4. Modelos e instrumentos

- En el menú de cada pista, con qué modelo se ha transcrito.
- En la ayuda, una ficha del motor: modelos instalados, para qué sirve cada uno, y si usa la tarjeta gráfica o el procesador.

No habrá «porcentaje de confianza»: los modelos no dan uno fiable y sería inventarlo.

### 5. Recientes (`3_inicio_recientes.png`)

- Lista de conversiones con sus pistas, lo que ocupan y si tienen cambios. Un clic las abre con sus correcciones.
- Las correcciones se guardan también junto a la conversión, así que ya no dependen solo del proyecto del DAW.
- Borrar una la manda a la papelera y siempre pregunta: un proyecto del DAW puede estar usándola. Nunca se borra nada solo.

### 6. Por pulir

| Pendiente | Solución |
|---|---|
| Los números solo cambian arrastrando a los lados | También arriba y abajo, como en Live |
| Tras volver a la pista hay que hacer un clic antes de usar el teclado | La ventana lo recupera sola, si Live lo permite |
| Esc no cierra «Dudosas» | La cierra |
| Deshacer y rehacer la inserción en Live deja WAVIDI vacío | Se recupera desde Recientes, con las correcciones |
| No se oye la nota al moverla | Suena al pulsarla o cambiarla de tono; se puede apagar |

## Archivos

- **Motor**: `convertir.py` y `atm/modelos.py` (avisos de avance, nombre del modelo y guardar los instrumentos). No cambian los modelos ni sus ajustes.
- **Nuevos**: `src/Pistas.*` (orden, nombres, uniones), `src/Sesiones.*` (recientes), `src/ui/Conversion.*` (pantalla de progreso), `src/ui/Recientes.*` y `pruebas/FlujoTests.cpp`.
- **Cambian**: `src/Escucha.*`, `src/Sintesis.*`, `src/Edicion.*`, `src/Exportador.*`, `src/Processor.*`, `src/Editor.*`, `src/ui/Vistas.*`, `src/ui/BarraEdicion.*`, `src/ui/Guia.h` y `CMakeLists.txt`.
- **No cambian** el identificador del plugin ni el nombre del estado.
- **Vuelta atrás**: antes de empezar se copian `respaldos/{fuente,motor,plugin}-0.7.0`.

## Riesgos

| Riesgo | Qué se hace |
|---|---|
| Que tocar el motor cambie las notas | Los avisos solo cuentan trozos ya procesados. Se comparan los resultados nota a nota con los de ahora |
| La 0.7.0 instalada usa este mismo motor | Lo nuevo solo se activa si el plugin lo pide. Se prueba que la 0.7.0 sigue convirtiendo |
| Los instrumentos separados no suman exactamente el original | Sin S ni M suena siempre el archivo original, intacto |
| Varias pistas pueden salir de la misma separación («otros») | Se dice al escucharlas: el original de esa pista lo comparten las dos |
| Un audio de un solo instrumento, o una conversión antigua, no tiene separación | S y M actúan sobre el MIDI, y se explica |
| Leer seis audios a la vez mientras suena | Se mide que no haya cortes ni esperas en la ventana |
| Unir pistas puede hacer chocar notas del mismo tono o curvas de afinación | Las mismas reglas que al editar: se recorta la anterior y se avisa si se pierde pitch bend |
| Abrir en la 0.7.0 un proyecto de la 0.8.0 | Lo nuevo va aparte. La 0.7.0 debe abrirlo e ignorarlo, y se prueba |

## Orden de trabajo

1. Motor: avance, modelo de cada pista e instrumentos separados.
2. Pantalla de conversión y tiempo restante.
3. Escucha: comparar, igualar volumen, S y M, ondas por pista.
4. Gestión de pistas.
5. Recientes, copia de las correcciones y cosas por pulir.
6. Ayuda, visita guiada, validación e informe.

Cada paso se compila y se prueba antes de empezar el siguiente.

## Cómo se valida

1. **Precisión:** mismas notas, tiempos y MIDI que la 0.7.0 con los mismos audios de voz, guitarra, bajo, piano, saxo, batería y canción completa.
2. **Progreso:** en una canción entera, ningún parón de más de 5 s y como mucho 10 puntos de diferencia con el tiempo real a partir de la segunda conversión.
3. **Comparar:** al cambiar entre Original y MIDI no hay chasquido ni salto. Con S, lo que suena es exactamente esa pista. Sin S ni M, el original sale idéntico.
4. **Volumen igualado:** diferencia medida entre los dos menor de 1 dB.
5. **Pistas:** miles de cambios al azar comparando dibujo, datos y MIDI. Deshacerlo todo devuelve lo detectado.
6. **Guardar:** cerrar y abrir conserva nombres, uniones, S y M. Se abren proyectos de la 0.2.0 a la 0.7.0.
7. **Recientes:** abrir, borrar a la papelera, carpetas a medias, sin permisos o con cientos de conversiones.
8. **Fallos:** cancelar en cada paso, quedarse sin memoria gráfica, sin disco o sin motor.
9. Todas las pruebas de las fases 3 a 6, el validador de Steinberg y pluginval nivel 10.
10. Ableton Live, con tu permiso para instalarla: el recorrido completo con una canción, incluidos los gestos con Mayús y Ctrl y la batería, que quedaron sin probar en la fase 6.

## Fuera de esta fase

- Convertir otra vez una sola pista con otro especialista (por ejemplo, tratar «Órgano» como piano). Guardar los instrumentos separados lo hace posible más adelante.
- Convertir varios audios en cola.
- Corregir la rejilla pulso a pulso y editar el pedal.
- Instalador y manual: fase 8.
