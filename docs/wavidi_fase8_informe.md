# WAVIDI · Informe de la fase 8: validación y distribución

24-12-2026. Versión 0.9.0. **Instalada y probada en Ableton Live**: cambios, deshacer, rehacer, guardar, cerrar y volver a abrir. Sin guardar en git.

## Qué hay de nuevo

| De la hoja de ruta | Resultado |
|---|---|
| Instalador | `dist/Instalar WAVIDI 0.9.0.exe` y su `.bin`: 3,7 GB. Lleva todo y no descarga nada |
| Documentación | Guía rápida (6 páginas) y Guía completa (14), en PDF. Se abren desde «?» |
| Deshacer y rehacer | Ahora valen para todos los ajustes, no solo para las notas. Dos flechas nuevas en la cabecera, y Ctrl+Z y Ctrl+Y en cualquier pestaña |
| Guardar con el proyecto | Se guarda todo, también la pestaña, la ampliación y el sitio por donde ibas |
| Precisión contra la referencia | Medida con las mismas grabaciones. Ningún material empeora de media |
| Estabilidad, memoria y rendimiento | Medidos. Han salido cinco fallos importantes, corregidos |
| Compatibilidad VST3 | Validadores correctos. Los proyectos de las ocho versiones anteriores se abren en esta, y al revés |

El motor ya no depende de la carpeta `H:\Proyectos de IA\AudioToMidi`: funciona donde lo ponga el instalador.

## Precisión

Motor 0.1.0, el de referencia, contra el actual. Es F1, donde 1,000 es perfecto. «Ataque y tono» cuenta que la nota empiece donde debe y sea la que es; «nota entera» pide además que acabe donde debe.

| Material | Piezas | Ataque y tono, antes | Ahora | Nota entera, antes | Ahora | Mejoran / empeoran |
|---|---|---|---|---|---|---|
| Voz | 20 | 0,685 | 0,720 | 0,364 | 0,520 | 19 / 0 |
| Guitarra | 20 | 0,844 | 0,866 | 0,500 | 0,527 | 15 / 4 |
| Batería | 23 | 0,879 | 0,899 | no aplicable | | 13 / 9 |
| Piano | 5 | 0,982 | 0,982 | 0,741 | 0,741 | sin cambios |
| Guitarra dentro de una canción | 5 | 0,371 | 0,413 | 0,156 | 0,178 | 3 / 0 |
| Piano dentro de una canción | 5 | 0,888 | 0,888 | 0,483 | 0,483 | sin cambios |
| Bajo dentro de una canción | 5 | 0,931 | 0,933 | 0,506 | 0,821 | 1 / 0 |

Cómo leerla:

- **Que ningún material empeore de media no quiere decir que ninguna grabación empeore.** Pasa en 4 de guitarra y 9 de batería.
- **Algunos ajustes se eligieron con parte de estas mismas piezas**, sobre todo en voz y batería. Con música distinta la mejora puede ser menor.
- **Con 5 piezas la muestra es pequeña.** Sirve para ver que nada se ha roto, no para presumir de un porcentaje.
- **La guitarra dentro de una mezcla sigue siendo lo más flojo**, y el final de las notas, menos fiable que el principio.
- No hay medida propia de saxo ni de sintes, cuerdas y vientos en esta comparación.

Las notas son idénticas a las de la 0.8.0 en los ocho modos probados: canción, voz, piano, guitarra, bajo, batería, saxo y otros.

## Pruebas

| Comprobación | Resultado |
|---|---|
| Abrir y cerrar la ventana 700 veces | de 108,6 a 109,0 MB. Tarda 38 ms como mucho |
| Poner y quitar el plugin 700 veces | de 111,2 a 112,3 MB. Sin restos de Windows (identificadores, ventanas, gráficos) |
| 16 WAVIDI a la vez | 0,6 MB más cada uno con una conversión. En reposo gasta el 0,003 % de un núcleo cada uno; sonando, el 0,13 % |
| 8 a la vez en un DAW de prueba, 60 s | 437 ventanas, 441 guardados y 150 cargas de proyecto: ningún corte. El bloque más lento, 0,17 ms de los 5,33 disponibles |
| 5.120 bloques de audio de 0 a 8.192 muestras, de 8 a 192 kHz | ninguna muestra rota |
| 1.600 proyectos dañados a propósito | no se cae ni hace ruido (antes sí: ver abajo) |
| Detector de errores de memoria de Visual Studio, en todas las pruebas | ningún error |
| 12 conversiones seguidas | ninguna falla, siempre el mismo MIDI y sin crecer la memoria |
| 3 conversiones a la vez | terminan bien |
| Cancelar en cinco pasos distintos | para en menos de 0,2 s y no deja nada |
| Una hora de audio | canción de varios instrumentos: 54 minutos (con otras pruebas a la vez), 11 pistas, 68.031 notas. Usa 21 GB de memoria y 5 GB de la tarjeta gráfica. El plugin la abre sin problemas |
| Tarjeta gráfica que aparece pero no sirve (simulada) | sigue con el procesador |
| Validador de Steinberg | 47 de 47 |
| pluginval nivel 10, cuatro pasadas con semillas distintas | correcto |
| Proyectos de la 0.1.0 a la 0.8.0 en la 0.9.0, y al revés | se abren con todo lo suyo, también con notas corregidas y pistas cambiadas (0.7.0 y 0.8.0) |
| MIDI del plugin contra la 0.7.0 | 444 archivos idénticos |
| MIDI del plugin contra el de Python | 3.600 MIDI, 8,6 millones de eventos, ninguna diferencia |
| Pruebas de las fases 3 a 7 y las propias del motor | correctas |
| Cada control de la ventana, uno por uno, con canción, voz, piano y batería | 1.033 comprobaciones correctas. Detalle en «Revisión de todos los controles» |

### El instalador

Probado aislado: en una carpeta aparte, sin tocar los VST3 del sistema ni el registro. La prueba queda en `pruebas/instalador.ps1`.

| Comprobación | Resultado |
|---|---|
| Elegir una carpeta con cosas ajenas | se niega y no toca nada |
| Instalar sobre una 0.8.0 suelta | la guarda, la retira y pone la nueva en su sitio, en unos 4 minutos |
| Instalar encima de sí mismo | queda igual, sin restos de la versión anterior |
| Convertir en los ocho modos sin poder escribir en su carpeta y vigilando los archivos que abre | las mismas notas y los mismos MIDI que la 0.8.0, y nada de `H:` |
| Encontrar el motor por el registro, y si esa carpeta ya no existe | correcto en los dos casos |
| Desinstalar | quita lo suyo; no toca un archivo ajeno, los demás plugins ni la copia de la versión anterior |

## Revisión de todos los controles

La prueba nueva (`AtmTests controles`) usa cada control como lo haría una persona y comprueba cinco cosas: que cambia algo, que el DAW se entera, que Ctrl+Z lo devuelve en un paso, que Ctrl+Y lo repite, y que el proyecto guardado se abre igual en otra ventana, con el mismo MIDI y el mismo dibujo. En la canción son 82 cambios y 15 formas de mirar.

- **Se deshace todo lo que cambia el resultado o la escucha**: qué suena, tempo, pitch bend, rejilla, ajuste, mezcla, igualar volumen, región, S y M, seguir, qué se ve, límites de Dudosas, pistas y notas. Hasta 500 pasos.
- **No se deshace, a propósito**: moverse por la ventana, ampliar o cambiar su tamaño (se guarda, pero no es un cambio), ni convertir, abrir o borrar una conversión. Las anteriores siguen en Recientes.
- **Al volver a convertir**, el historial de las notas empieza de cero y el de los ajustes continúa.
- **El historial no se guarda con el proyecto**: al abrirlo está todo como lo dejaste, pero sin pasos que deshacer.
- **El Ctrl+Z de Live es aparte.** Con la ventana de WAVIDI delante manda el de WAVIDI.
- **Código sin uso quitado**: siete funciones del plugin y, en el motor, todo lo de MuScriptor, que ya no se usaba. Las notas salen idénticas en los ocho modos.

## En Ableton Live 12.4.5

Con la versión instalada y un proyecto hecho con la 0.8.0. Lo guardado se ha comparado leyendo el archivo de Live, no a ojo.

| Comprobación | Resultado |
|---|---|
| Abrir un proyecto cuya conversión ya no existe | dice qué carpeta falta; al guardar no se pierde ninguna corrección |
| «Convertir otra vez» | vuelven los nombres de las pistas, la pista quitada y las 27 notas con cambios |
| Cambiar algo en WAVIDI | Live marca el proyecto como modificado |
| Ctrl+S con la ventana de WAVIDI delante | guarda |
| 13 cambios seguidos: pitch bend, igualar volumen, mezcla (dos), seguir, S, M, tempo, qué suena, rejilla, ajuste, región y borrar una nota | los 13 quedan en el archivo |
| Ctrl+Z 13 veces y guardar | idéntico al punto de partida, salvo la pestaña abierta |
| Ctrl+Y 13 veces y guardar | idéntico a los 13 cambios |
| Cerrar Live y volver a abrir el proyecto | vuelve todo: ajustes, S y M, región, notas corregidas, pestaña y zoom |
| Flechas de deshacer y rehacer de la cabecera | funcionan y dicen qué han deshecho o rehecho |
| Barra espaciadora justo después de tocar WAVIDI | Live arranca y para |
| Cambiar solo el pitch bend y pedir un proyecto nuevo | Live pregunta si guardar; con «Sí», es lo único que cambia en el archivo |
| Arrastrar «MIDI fiel» a un hueco con un gesto rápido | caen las 5 pistas en su fila, con los nombres corregidos |
| Cerrar Live con WAVIDI cargado | termina limpio, sin fallos registrados |

Al abrir la ventana de WAVIDI, Live marca el proyecto como modificado aunque no se toque nada. Es cosa de Live: hace lo mismo con Opalize, de otro fabricante, y WAVIDI no le avisa de nada al abrirse.

**El ordenador se bloqueó durante el primer intento** (24-12, sobre las 11:13) y hubo que apagarlo con el botón. No se sabe la causa. Windows no guardó ningún fallo de Live ni de WAVIDI, y la misma secuencia pasa fuera de Live. El controlador de la tarjeta gráfica lleva fallando en este equipo desde el 14 de septiembre, antes de que existiera WAVIDI, y en ese momento otro entrenamiento la tenía ocupada. No está probado que fuera eso. Al repetir los mismos pasos no volvió a pasar.

## Fallos encontrados y corregidos

1. **Un audio con batería de más de 10 minutos y 55 segundos no se podía convertir**, desde la primera versión. Fallaba al final, después de haber hecho todo lo demás. La red de batería lo procesaba de una vez y la tarjeta gráfica tiene un máximo. Ahora va por trozos que se solapan. Por debajo de diez minutos el cálculo es el de siempre; por encima, trocear cambia en torno al 1 % de los golpes.
2. **En «Archivos de programa» la conversión no terminaba nunca.** Una librería (Numba) quería guardar archivos en la carpeta del motor. Sin permiso, en Windows no da error: se queda intentándolo sin fin. Ahora los guarda en la carpeta del usuario. Solo se ve con el motor instalado, y habría inutilizado el instalador.
3. **Un proyecto dañado podía cerrar el DAW**, si traía un número de pista negativo o un tempo absurdo.
4. **En un Windows recién instalado el motor no habría arrancado**: faltaban las bibliotecas de Visual C++ de Microsoft. Van en el instalador.
5. **Elegir «el tempo del proyecto» hacía fallar la conversión si pasaba de 400.** Live llega a 999.

6. **Live no se enteraba de los cambios hechos en WAVIDI.** Podías cerrar el proyecto sin que preguntara si querías guardar, y perderlos.
7. **Si la carpeta de una conversión faltaba o se había movido, el proyecto perdía las correcciones.** Ahora la busca, avisa y, si no aparece, las conserva para cuando vuelvas a convertir.
8. **La lista de tempos y la rejilla de compases se quedaban con lo anterior** al cambiar de conversión o de ajuste.
9. **El botón de quitar la región seguía a la vista** después de quitarla pulsando fuera.
10. **Cancelar una conversión podía dejar restos** en tu carpeta de conversiones, si el motor estaba escribiendo un archivo en ese momento. Imitando ese caso, quedaban en 11 de 12 cancelaciones; ahora, en ninguna.

Además, si al ordenador le falta memoria ahora lo dice en vez de «error interno», y si un audio es demasiado largo para ella avisa antes de empezar. También he corregido una prueba que daba un fallo falso con canciones que empiezan en silencio.

## Límites

- **Solo está probada en este ordenador**: Windows 10, RTX 3060 y Ableton Live 12.4.5. Ni un Windows recién instalado, ni otra tarjeta, ni otro DAW.
- **Sin tarjeta NVIDIA es muy lenta.** Una canción de 24 segundos tardó unos 5 minutos en este procesador, y cambian unas pocas notas.
- **Un audio de una hora tarda casi una hora**, sobre todo por la voz, los sintes y el bajo.
- **La duración depende de la memoria.** Con varios instrumentos, unos 10 minutos con 8 GB, 35 con 16 GB y casi hora y media con 32 GB. Son cálculos a partir de lo medido con una hora en este ordenador, que tiene 32 GB.
- **No se puede repartir.** El modelo de batería prohíbe el uso comercial y el de separación no tiene una licencia clara. Está en `LICENCIAS_TERCEROS.md`.
- **Windows avisará de que el autor es desconocido**: firmar el instalador exige un certificado de pago.
- No hay versión para Mac (la hay desde la 1.0.0).
- **El instalador ocupa 7,5 GB**, porque lleva los modelos y todo lo necesario para la tarjeta gráfica.

## Qué falta

1. Dos gestos que solo puedes probar tú: arrastrar un audio desde el Explorador y mover notas con Ctrl.
2. Hecho: es la 1.0.0 (`wavidi_1_0_0_informe.md`).

## Vuelta atrás

`respaldos/{fuente,motor,plugin}-0.8.0`. El instalador guarda además el plugin que hubiera en `AppData\Local\Blackpanda\WAVIDI\copia_anterior`.
