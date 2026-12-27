# Afinar el piano con audio separado (27-12-2026)

**Estado: la segunda vuelta, al 50 %, gana en canciones y casi arregla los eléctricos. Está en WAVIDI desde la 1.2.0, solo para canciones (tras separar): `modelos/oido_piano.pt`, que es `pesos_b_50.pt`. El piano solo sigue con el modelo de serie.**

Lo que sigue hasta «Segunda vuelta» es la primera.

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

## Segunda vuelta: con pianos eléctricos
- `electricos.py` toca MIDI de MAESTRO con 7 sonidos de TimGM6mb (viene con pretty_midi) y 5 modelos propios de timbre al azar: 105 mezclas para aprender, 15 para elegir, 16 para examinar. `sf_ep2` no se usó para aprender.
- Desde los pesos de serie, 45 % de trozos con estos pianos. Previstos 2.000 pasos; un reinicio del PC lo cortó pasado el 1.750. Se usa el paso 1.250, el mejor en las mezclas de elegir.
- Proporción elegida otra vez con las canciones impares: 50 %.

| Prueba | Actual | 1.ª vuelta 50 % | 2.ª 25 % | **2.ª 50 %** | 2.ª 75 % | 2.ª 100 % |
|---|---|---|---|---|---|---|
| 20 canciones | 0,8045 | 0,8356 | 0,8203 | **0,8349** | 0,8334 | 0,8173 |
| · impares (para elegir) | 0,8184 | 0,8472 | 0,8330 | **0,8528** | 0,8507 | 0,8378 |
| · pares (para confirmar) | 0,7846 | 0,8191 | 0,8020 | **0,8094** | 0,8092 | 0,7891 |
| · precisión | 0,728 | 0,804 | 0,759 | 0,787 | 0,793 | 0,782 |
| · recuerdo | 0,898 | 0,870 | 0,893 | 0,889 | 0,878 | 0,856 |
| 26 mezclas de examen | 0,8135 | 0,8277 | – | **0,8260** | 0,8233 | 0,8173 |
| 16 con otros pianos, separadas | 0,5314 | 0,5265 | – | **0,6019** | 0,6185 | 0,6222 |
| Las mismas, sin separar | 0,9154 | 0,8999 | – | **0,9524** | 0,9643 | 0,9685 |
| Piano solo de MAESTRO, test | **0,9849** | 0,9824 | – | 0,9821 | 0,9806 | 0,9803 |
| Pianos de las canciones, aislados | 0,9345 | 0,9010 | 0,9374 | 0,9329 | 0,9262 | 0,9174 |

- Canción 13: 0,968 → 0,967 (la primera vuelta la bajaba a 0,888). Canción 16: 0,615 → 0,668; aislada sigue peor, 0,762 → 0,665.
- Canciones que bajan más de 0,01: la 4 (clavecín, 65 notas), 0,739 → 0,697; la 8, 0,839 → 0,820; la 10, 0,541 → 0,530. Suben más de 0,01 once.
- El timbre reservado, sin separar: 0,911 → 0,947 y 0,924 → 0,953. Son solo dos piezas. Separado casi no se oye (0,12 → 0,15 y 0 → 0): ahí el límite no es el piano sino lo que le llega del separador.

## Límites
Las 20 canciones son MIDI sintetizado, no grabaciones. La proporción se eligió con 10 de ellas, y las mismas 20 sirvieron para decidir que hacía falta la segunda vuelta: la confirmación ya no es del todo independiente. Los eléctricos de la segunda vuelta también son sintéticos.

## Guiones
`pruebas/piano_separado`: `notas.py`, `electricos.py`, `fabrica.py`, `entrena.py`, `funde.py`, `examina.py`, `canciones.py`, `aislados.py`, `reservado.py`. Datos y pesos en `datos/piano_separado` (fuera de git).
