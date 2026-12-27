# WAVIDI · Otros separadores

27-12-2026. Lista para decidir. No se ha descargado ningún modelo ni ha cambiado nada en el plugin.

## Dónde está el actual

En las clasificaciones públicas de MVSEP, WAVIDI ya usa uno de los mejores (SDR en dB, más es mejor):

| Modelo | Piano | Guitarra | ¿Se puede descargar? |
|---|---|---|---|
| disband.io (primero en las dos) | 7,93 | 9,16 | no se ha encontrado |
| **BS-RoFormer SW, el de WAVIDI** | **7,80** | **9,01** | ya lo tenemos |
| X-LANCE, teclas y guitarra | 7,78 | 8,60 | sí |
| Mega de 53 pistas | 6,85 | 8,25 | sí |
| becruily, guitarra | – | 5,05 a 5,63 | sí |
| Demucs de 6 pistas | 2,23 | 5,25 | sí |

Por tanto, **cambiarlo por otro no promete mejora** en piano ni guitarra. La posibilidad está en añadir pistas que hoy no se separan: los sintes, las cuerdas y los pianos eléctricos van juntos en «otros».

Las entradas de X-LANCE y del Mega se han identificado por el nombre del archivo.

## Candidatos

| | X-LANCE | Mega de 53 pistas |
|---|---|---|
| Qué da | teclas, guitarra, sintes, orquesta y más, un modelo por pista | 53 pistas de una vez, entre ellas piano digital, órgano, cuerdas, sinte, metales, flauta y guitarras acústica y eléctrica |
| Origen | Universidad Jiao Tong de Shanghái; parte del separador que ya usa WAVIDI | ZFTurbo (MVSEP) |
| Licencia de los pesos | MIT en su ficha. Parten de los pesos SW, cuya licencia no está clara | MIT, confirmada por el autor. Avisa de que no tiene los derechos de todo el audio con que se entrenó |
| Tamaño | 204 MB por modelo; los cuatro que interesan, 818 MB | 1,37 GB |
| Memoria gráfica | sin publicar; son más pequeños que el actual | recomienda 16 GB. La del equipo tiene 12: habría que hacerlo por trozos más cortos |
| Encaje | misma familia que el actual | la herramienta instalada ya lo reconoce |

Descartados: becruily y Demucs, por debajo del actual. disband.io y los primeros puestos restantes, sin pesos localizados.

## Cómo se compararían

Con el examen de `wavidi_diagnostico_reconocimiento.md`: las 20 canciones y las mismas notas. Primero en unas canciones y luego en las otras, para no elegir por suerte.

1. X-LANCE sustituyendo a la guitarra y al piano actuales.
2. X-LANCE repartiendo «otros» en sintes y orquesta.
3. Lo mismo con el Mega.

Se daría por bueno solo si mejora las notas en las dos mitades. El SDR de por sí no cuenta.

## Fuentes

- Clasificaciones: https://mvsep.com/quality_checker/leaderboard/piano y https://mvsep.com/quality_checker/leaderboard/guitar
- X-LANCE: https://huggingface.co/chenxie95/xlance-msr-ckpt, https://github.com/ModistAndrew/xlance-msr y https://arxiv.org/abs/2602.09042
- Mega: https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/tag/v1.0.21, licencia en https://github.com/ZFTurbo/Music-Source-Separation-Training/issues/245
