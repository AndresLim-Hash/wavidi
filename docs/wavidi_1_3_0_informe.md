# WAVIDI 1.3.0

28-12-2026. Tres funciones nuevas con MASTER LINK, aprobadas sobre la maqueta de `docs/maquetas_1_3_0`.

## Qué hay de nuevo
- **Escala** (Editar): marca en rojo y elige las notas que no están en la escala de Live. «Llevar a la escala» mueve las elegidas a la más cercana, con su curva, en un solo paso de deshacer. Apagado, con el motivo, sin MASTER LINK, con la escala de Live apagada o en la batería. Si cambia la escala en Live, se eligen las de la nueva.
- **Tonalidad** (Tempo y afinación): la mayor o menor que mejor encaja con las notas; entre interrogaciones si no está clara. «A Live» la pone como escala del proyecto y enseña el error si Live la rechaza.
- **Nombres**: `Canción - Sección - audio - pista - fiel.mid`. En los clips enviados la sección va al final; las pistas conservan su nombre. Con un solo instrumento, el clip lleva el nombre del audio, como antes, y la sección. Sección = escena que suena o, si no suena ninguna, el último localizador antes del cursor.
- El clip transportado en Live se compara, y se calcula su tonalidad, tal como suena allí.
- El instalador lleva el MASTER LINK del 28-12 11:19 y el receptor vuelve a ser idéntico al común.

Código: `src/Tonalidad.*` (nuevo), `Live`, `Processor`, `Editor`, `ui/BarraEdicion`, `ui/Rollo*`. No cambian identificadores, parámetros ni lo que se guarda en los proyectos.

## La tonalidad, medida
`pruebas/tonalidad/medir.py`: 234 interpretaciones de piano (MAESTRO) con la tonalidad en el título, con las notas de su MIDI, no con conversiones de WAVIDI. Perfiles de Albrecht y Shanahan: acierta el 82 %; el 87 % de las que da por claras (3 de cada 4). Krumhansl: 66 %. Temperley: 71 %. No hay medida con música moderna ni con canciones convertidas.

## Pruebas
- Escala, tonalidad y nombres con un MASTER LINK simulado (`AtmTests escala`): 48 bien.
- Todos los controles, con deshacer, rehacer, guardar y cargar: 1.048 bien.
- Órdenes a Live simuladas: 37. Edición: 209 y la ventana. Recorridos: 187. Proyectos de versiones anteriores: 42.
- Steinberg 47/47; pluginval 10 correcto; sin errores de memoria (AddressSanitizer: escala, Live y controles de la voz).
- Con otro proyecto ocupando el procesador al 100 % fallaron dos medidas: el tiempo de arrastre de notas (repetido alternando con la versión anterior, igual: 12-15 ms) y el cierre de una conversión, que agotó sus 15 s (repetido, bien).
