# WAVIDI · Dónde falla el reconocimiento

27-12-2026, motor de la 1.0.0. Solo se ha medido: no cambian ni el plugin ni el motor.

F1 de ataques: 1 es perfecto. La nota debe caer a menos de 50 ms, con el tono exacto (en batería, la familia).

## Resultado

**La mayor pérdida está en la separación, no en la transcripción.** Los mismos instrumentos, en las mismas canciones:

| Instrumento | Notas | Dentro de la canción | Ya aislado | Se pierde |
|---|---|---|---|---|
| Piano | 5.284 | 0,804 | 0,935 | 0,131 |
| Guitarra | 4.920 | 0,712 | 0,849 | 0,137 |
| Bajo | 2.196 | 0,914 | 0,975 | 0,061 |
| Sintes, cuerdas y vientos | 1.030 | 0,520 | 0,618 | 0,098 |

Cuanto peor sale separado un instrumento, más notas se pierden (piano, guitarra y bajo, 54 casos):

| Calidad de la separación (SI-SDR) | Casos | Pérdida media |
|---|---|---|
| más de 10 dB | 14 | 0,02 |
| de 5 a 10 dB | 19 | 0,09 |
| de 0 a 5 dB | 11 | 0,21 |
| menos de 0 dB | 10 | 0,29 |

Instrumentos solos, grabados de verdad y a calidad completa:

| Instrumento | Grabaciones | F1 | |
|---|---|---|---|
| Piano | 4 | 0,989 | sin margen que buscar |
| Guitarra, solos | 15 | 0,891 | |
| Batería | 12 | 0,891 | la caja encuentra el 71 % de los golpes; el bombo, el 99 % |
| Voz | 12 | 0,735 | dos personas anotando coinciden entre sí en 0,722 (medido antes, en otras 20) |
| Voz sobre una canción | 12 | 0,737 | separarla no le cuesta nada |

## Qué se falla

- **Piano en canción:** encuentra el 90 % de las notas, pero una de cada cuatro que escribe sobra. De las que sobran, el 35 % son de otro instrumento y el 15 % son la octava.
- **Guitarra en canción:** encuentra el 66 %. Otro 7 % sale en la pista del piano o de los sintes, y el 26 % no sale. Peor, las notas muy cortas (47 %) y las flojas (30 %).
- **Sintes, cuerdas y vientos:** lo más flojo, también aislado. Parte notas largas, une repetidas y duda en la octava.
- **Bajo:** casi todo lo perdido es de una canción con un segundo bajo muy agudo, que sale como guitarra.
- **Caja:** los golpes fuertes salen (del 93 al 100 %); de los flojos, algo más de la mitad.
- **Pista de voz sin cantante:** 110 notas en 6 de 20 canciones. Las dos con más notas llevan coros o voces de sinte.

## Lo que se ha probado y no compensa

| Idea | Resultado |
|---|---|
| Quitar notas repetidas en dos pistas | acertando siempre, la media sube de 0,738 a 0,750. Las dos reglas probadas empeoran |
| Quitar las notas flojas | igual o peor |
| Separar con más solape (de 2 a 6) | piano 0,755 a 0,748, guitarra 0,703 a 0,692, y tarda el triple. 7 canciones |
| Promediar dos separaciones | igual |
| Quitar las pistas «Piano 2» y «Guitarra 2» | empeora: la guitarra baja de 0,712 a 0,641 |
| Repartir perfectamente las notas entre pistas | el techo es 0,769: tampoco bastaría |

## Qué merece la pena

1. **Comparar otros separadores** con este mismo examen. *Hecho el 27-12-2026: ninguno gana (`wavidi_separadores.md`).* Es lo más rápido y ataca la pérdida mayor. Hay que descargar modelos y mirar sus licencias. Sin garantía: el actual es bueno, y puede que ninguno gane.
2. **Entrenar guitarra y piano con sonido ya separado**, para que toleren los restos de otros instrumentos. Es lo que más podría dar y lo más caro: muchas horas de GPU y fabricar canciones.
3. **Caja floja**, ampliando la red de batería propia. Mejora menor, pero se nota en baterías tocadas.

Voz y piano solo no se tocarían.

## Cómo se ha medido, y sus límites

- 20 canciones de BabySlakh, 60 s de cada una, por el motor real. «Aislado» es la suma de las pistas originales de ese instrumento.
- Son canciones **hechas con instrumentos virtuales y a 16 kHz**. No hay grabaciones reales de grupo con sus notas anotadas, así que en tu música las cifras serán otras.
- A 16 kHz no se puede juzgar la batería: sale 0,553, pero faltan los agudos de los platos. Las grabaciones reales pasan de 0,891 a 0,827 con ese recorte. Piano, guitarra y voz no cambian.
- YourMT3+, el modelo de sintes, se entrenó con Slakh, de donde salen estas canciones. Sus cifras son probablemente optimistas.
- El bajo, y algunos órganos y sintes, suenan una octava por debajo de lo escrito: está corregido.
- Se han descartado 27 pistas cuyo tono escrito no es el que domina en el audio, con una regla que no mira al motor. Su familia no se puntúa en esa canción. Por eso de sintes quedan solo 6 canciones; sin descartar nada, con 17 canciones, salía parecido (0,484 y 0,609).
- La voz va sobre una canción ajena, no sobre su acompañamiento.

## Repetirlo

Desde `pruebas/diagnostico`, con el Python del motor: `refs.py`, `convierte.py 0 1`, `fiables.py`, `analiza.py`. Las demás tablas: `sueltos.py`, `sueltos_ver.py`, `margen.py`, `segundas.py` y `separa_mas.py`. Los datos quedan en `datos/diagnostico`.
