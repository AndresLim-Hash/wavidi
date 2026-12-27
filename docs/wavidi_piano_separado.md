# Afinar el piano con audio separado (27-12-2026)

**Estado: gana en canciones, pero oye peor algunos pianos eléctricos. No está en WAVIDI.**

## Qué se hizo
- Transkun V2 (el piano actual) afinado con pianos de MAESTRO mezclados con loops reales y pasados por el separador. 155 mezclas para aprender (30 sin piano), 12 para elegir, 26 para examinar.
- Las piezas siguen el reparto de MAESTRO (train / validation / test) y los packs de loops no se comparten. BabySlakh no se usó para entrenar.
- 1.500 pasos de 4 trozos de 16 s, ritmo 5e-5, 65 min en la RTX 3060.
- Tal cual (100 %) pierde en canciones. Promediando sus pesos con los de serie, gana. La proporción se eligió con las canciones impares (50 %) y se confirmó con las pares.

## Resultados (F1, ataque a 50 ms y tono exacto)
| Prueba | Actual | 25 % | 50 % | 100 % |
|---|---|---|---|---|
| 20 canciones | 0,8045 | 0,8262 | **0,8356** | 0,7984 |
| · impares (para elegir) | 0,8184 | 0,8398 | **0,8472** | 0,8014 |
| · pares (para confirmar) | 0,7846 | 0,8065 | **0,8191** | 0,7944 |
| · precisión / recuerdo | 0,728 / 0,898 | 0,773 / 0,887 | 0,804 / 0,870 | 0,819 / 0,779 |
| 26 mezclas de examen | 0,8135 | 0,8247 | 0,8277 | 0,8283 |
| Las mismas, sin separar | 0,9800 | 0,9796 | 0,9786 | 0,9782 |
| Piano solo de MAESTRO, test (13) | 0,9849 | – | 0,9824 | 0,9816 |
| Pianos de las 20 canciones, aislados | **0,9345** | 0,9220 | 0,9010 | – |

## El problema
Todo lo aprendido es piano de concierto, y el modelo empieza a callar los que suenan distinto:
- Canción 16 (Electric Piano 2), aislada: 0,762 → 0,540 (25 %) → 0,199 (50 %).
- Canción 13 (Electric Piano 1): aislada 0,970 → 0,817 (50 %); en la canción 0,968 → 0,888 (50 %) → 0,492 (100 %).
- No les pasa a todos: la 6 (Electric Piano 1) mejora, 0,871 → 0,919 en la canción.

Usar los pesos nuevos solo tras separar dejaría intacto el piano solo, pero una canción con uno de esos eléctricos podría empeorar.

## Siguiente paso posible
Segunda vuelta añadiendo pianos eléctricos sintetizados a partir de los MIDI de MAESTRO, para que no los olvide.

## Límites
Las 20 canciones son MIDI sintetizado, no grabaciones. La proporción se eligió con 10 de ellas.

## Guiones
`pruebas/piano_separado`: `notas.py`, `fabrica.py`, `entrena.py`, `funde.py`, `examina.py`, `canciones.py`, `aislados.py`. Datos y pesos en `datos/piano_separado` (fuera de git).
