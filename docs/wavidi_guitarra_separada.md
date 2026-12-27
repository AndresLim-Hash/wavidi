# Guitarra: enseñar al modelo con audio separado

27-12-2026. **Prueba pequeña superada.** El modelo afinado mejora en los tres exámenes. Lo usa WAVIDI desde la 1.1.0.

## Resultado

F1 de notas (ataque a ±50 ms y tono exacto), con el motor completo.

| Examen | Actual | Afinado, listón 0,6 |
|---|---|---|
| Guitarra dentro de las 20 canciones | 0,713 | **0,726** |
| — canciones impares | 0,710 | 0,725 |
| — canciones pares | 0,717 | 0,727 |
| Guitarrista no oído, en mezcla | 0,748 | **0,793** |
| El mismo, sin mezclar | 0,878 | **0,900** |

- En las canciones, 10 suben, 2 bajan (la 6 y la 12, 0,01 y 0,02) y 4 no cambian. De esas 4, en dos la guitarra sale de otro modelo y en las otras dos no se acierta ninguna nota, ni antes ni ahora.
- Encuentra más notas (0,665 → 0,692 en las canciones) casi sin inventar más (precisión 0,768 → 0,763).
- No es un efecto del listón: al modelo actual le da igual (de 0,629 a 0,638 en el guitarrista de elegir, con listones de 0,1 a 0,4); el afinado llega ahí a 0,680.

## Cómo se ha hecho

- 240 grabaciones de GuitarSet (guitarristas 00 a 03), la mitad con algo de ampli, mezcladas con loops reales de los packs de Splice sin guitarra y pasadas por el separador de WAVIDI.
- Guitarrista 04 para elegir el paso y el listón. Guitarrista 05 y las 20 canciones, solo para examinar. Los packs de loops tampoco se comparten.
- Parte de `guitar-gaps.pth`, 2.000 pasos, ritmo 1e-4. Con 3e-5 aprende menos (0,684 frente a 0,695 al elegir).
- La intensidad de las notas no se toca: GuitarSet no la trae.
- La dificultad de las mezclas importa: con la guitarra a un nivel normal el modelo casi no falla (0,943 frente a 0,952) y no habría nada que aprender.

## Límites

- La mejora en las canciones es modesta. Cuando el separador manda la guitarra a otra pista no hay modelo que la recupere, y eso pasa en varias de las 20.
- Las 20 canciones son de instrumentos virtuales. No hay canciones reales con sus notas anotadas para comprobarlo.
- GuitarSet es una guitarra acústica grabada en un solo sitio: el salto en mezcla del guitarrista 05 exagera lo que se notará en otras grabaciones.

## Repetirlo

En `pruebas/guitarra_separada`: `fabrica.py aprender|elegir|examen`, `entrena.py b 2000 1e-4`, `canciones.py separa`, `umbral.py` y `canciones.py resumen`. Los pesos están en `datos/guitarra_separada/pesos_b.pth` (fuera de git); `empaqueta.py b` los deja en `modelos/oido_guitarra.pt`.

Aviso: la GRU rápida de la gráfica no admite bfloat16; en ese formato el entrenamiento va unas quince veces más lento.
