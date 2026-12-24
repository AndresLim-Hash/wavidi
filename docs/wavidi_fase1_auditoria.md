# WAVIDI · Fase 1 · Auditoría técnica

23-12-2026. Proyecto auditado: AudioToMidi 0.1.0. No se ha cambiado ningún archivo de código. ReAnima y apeSCape solo se han leído.

Cada dato indica su origen: **probado** (ejecutado en esta auditoría), **leído** (visto en el código) o **sin probar**.

## 1. Versión de referencia

- Git: commit `7e49e45`, etiqueta `referencia-0.1.0`. Antes no había ningún commit.
- Copia: `respaldos/referencia-0.1.0/`, con el código, el VST3 compilado, las versiones exactas de Python, los commits de las librerías y las huellas SHA-256 de los modelos.
- Los modelos (2,2 GB) no están duplicados. La copia está en el mismo disco H:, así que no protege si el disco falla.

## 2. Cómo está hecho hoy

| Pieza | Estado |
|---|---|
| Plugin | JUCE 9.0.4, C++20, VST3 y Standalone, unas 800 líneas en cuatro archivos |
| Motor | Python 3.12 y PyTorch 2.8 (CUDA) en un proceso aparte. Si falla, el DAW no se cae |
| Comunicación | Progreso por JSON; al acabar, un JSON con las notas, dos MIDI y un WAV de escucha |
| Separación | BS-RoFormer SW, 6 pistas |
| Transcripción | Transkun V2 (piano), CRNN de alta resolución (guitarra, bajo, saxo), GAME + CREPE (voz), ADTOF (batería), YourMT3+ con Basic Pitch (resto) |
| Tempo | Beat This! |
| MIDI | Tipo 1, 960 PPQ, una pista por instrumento. Lo escribe Python |
| Tamaño | Entorno de Python 7,7 GB, modelos 2,2 GB, código y pesos de terceros 1,7 GB |

MuScriptor no está instalado: su carpeta solo contiene el README, y el motor lo detecta bien y usa YourMT3+.

## 3. Funciones verificadas

| Función | Resultado |
|---|---|
| Compilación desde cero en otra carpeta | Correcta en 130 s, sin avisos del compilador |
| Validador VST3 de Steinberg, sobre el plugin instalado | 47 correctas, 0 fallos |
| pluginval, nivel 8, sin pruebas de ventana | Correcto |
| Pruebas del plugin (conversión, cancelar, estado, escucha, reapertura) | 12 de 12 |
| Tempo, cuantización y escritura MIDI con casos sintéticos | Correcto |
| Uso en Ableton Live 12.4.5 | El registro de Live muestra que cargó, y hay dos conversiones de voz terminadas esa noche |
| Arrastrar audio desde el Explorador | Implementado (leído), sin probar |
| Arrastrar MIDI al DAW | Implementado (leído), sin probar |
| Saxo, canciones comerciales, macOS | Sin probar |

### Precisión repetida hoy

F1 de tono y ataque, con ±50 ms de margen:

| Material | Piezas | Tono y ataque | También el final correcto |
|---|---|---|---|
| Piano | 5 | 0,982 | 0,741 |
| Batería | 6 | 0,862 | no aplicable |
| Guitarra | 6 | 0,839 | 0,399 |
| Voz | 8 | 0,676 | 0,361 |
| Bajo, dentro de una canción | 5 | 0,931 | 0,506 |
| Piano, dentro de una canción | 5 | 0,888 | 0,483 |
| Guitarra, dentro de una canción | 5 | 0,371 | 0,156 |

En las tres primeras canciones salen las mismas medias que en la medición anterior (bajo 0,975, piano 0,932, guitarra 0,434). Las dos canciones añadidas hoy bajan el resultado. El grupo «otros» no se ha repetido: su última medida fue de 0,47 a 0,56 dentro de canciones.

**Batería dentro de una canción: sin medida válida.** La prueba da 0,362, pero los datos no sirven: están a 16 kHz, sin los agudos de los platos, e incluyen percusión que el modelo no contempla. Con la pista de batería suelta de tres canciones, el bombo se detecta entre el 98 y el 100 %, y la caja al menos el 96 % en dos de ellas. Hace falta material a 44,1 kHz.

En la voz sola, dos anotadores humanos solo coinciden entre sí en 0,747, así que ese es el techo realista. Estas cifras son la nueva referencia: las que di antes (voz 0,70, guitarra 0,844, batería 0,859) podían venir de otra selección de piezas.

## 4. Problemas detectados

### Graves

1. **El MIDI cuantizado puede salir a un tempo equivocado (probado con tu audio).** El hook de voz dura exactamente 20 pulsos a 115 BPM, el tempo que indica su nombre. El motor detectó 88,235 BPM, compás de 2, y cuantizó sobre esa rejilla. El tempo del proyecto solo se usa si no se detecta ningún pulso, y no se puede corregir a mano. La voz sola casi no da pistas de pulso.
2. **Los glides de más de 2 semitonos se cortan (probado).** En un glide conocido de 5 semitonos, el MIDI se queda en +1,86. El motor descarta lo que pasa de ±2.
3. **El plugin no conoce la afinación continua (leído).** El motor calcula la curva de la voz, pero no la envía al plugin: solo llegan inicio, fin, tono y velocity. Tampoco llega el pedal. Sin esto no se pueden hacer las fases 5 y 6.
4. **Solo la voz tiene pitch bend (leído).** Guitarra, bajo, saxo, cuerdas y sintes salen sin bends ni vibrato. El MIDI cuantizado los pierde también en la voz.
5. **Cancelar no detiene todo el motor (probado).** El proceso de YourMT3+ siguió vivo unos 16 s usando la gráfica, con un audio corto. Con una canción larga puede durar más.

6. **Las duraciones fallan mucho más que los ataques (probado).** Al exigir también el final correcto, la guitarra baja de 0,839 a 0,399. Es un límite de los modelos, no de la interfaz, y afecta al objetivo de detectar bien las duraciones.

### Medios

7. **Una conversión nueva sobrescribe el MIDI anterior (probado).** Tus dos conversiones apuntan a los mismos archivos. Si vuelves a convertir, un proyecto guardado recibe el MIDI nuevo con los datos viejos. También chocan dos audios con el mismo nombre y distinta extensión.
8. **Los MIDI se escriben junto al audio (probado).** En tu caso se creó una carpeta `MIDI` dentro de la librería de Splice.
9. **Las sesiones no se borran nunca (leído).** Cada una guarda un WAV de unos 16 MB por minuto en `Documentos\AudioToMidi\sesiones`.
10. **El proyecto del DAW guarda solo rutas absolutas (leído).** En otro ordenador, o si se borra la sesión, se pierde el resultado.
11. **La escucha está grabada de antemano (leído).** Mezcla todas las pistas en un canal: no permite solo ni silencio, ni oiría las ediciones. Tampoco sigue el transporte del DAW.
12. **Los instrumentos de «otros» no son fiables,** y no se pueden renombrar ni fusionar en el plugin.

13. **La batería solo distingue cinco sonidos (probado):** bombo, caja, toms, charles y platos. Congas, panderetas o shakers no se convierten, y ride y crash salen como el mismo plato. Ver `docs/wavidi_bateria_beatshuffler.md` para una mejora con la red de BeatShuffler.
14. **El bajo sale tarde en tres de cinco canciones (probado),** entre 20 y 38 ms. Falta saber si es del motor o de los sonidos sintéticos de la prueba.

### Menores

15. No hay forma de onda, edición, deshacer ni gestión de pistas.
16. Las capturas de prueba no cubren el arrastre ni la escala de la ventana.
17. Las versiones de `requirements.txt` no están fijadas. Las exactas quedan guardadas en la copia de referencia.
18. Sobran archivos: `piano.pth`, `GAME-1.0-large.zip` y `yourmt3-ps.safetensors` no los usa la conversión (unos 660 MB).
19. Las medidas de guitarra y voz usan datos de la carpeta de VocalChief: si se mueve, dejan de funcionar.

## 5. Distribución

Para uso privado no hay ningún bloqueo. Para distribuirlo o venderlo, sí:

- **ADTOF (batería)** es CC BY-NC-SA: no admite uso comercial.
- **BS-RoFormer SW (separación)** no tiene una licencia conocida para sus pesos. Es la pieza de la que depende todo el modo canción.
- **MuScriptor** es CC BY-NC.
- **JUCE** exige AGPLv3 o licencia comercial. ReAnima ya se distribuye como AGPLv3.
- La ruta del motor está grabada al compilar (`H:\Proyectos de IA\AudioToMidi`). En otro PC no funciona sin definir una variable.
- El instalador rondaría los 10 GB antes de comprimir o recortar, y se ha probado solo con una NVIDIA de 12 GB.

Conviene decidir pronto si WAVIDI será privado o público, porque obliga a sustituir dos modelos y a medir de nuevo.

## 6. Lenguaje visual de la familia

ReAnima y apeSCape comparten:

- **Color:** fondo `#0c0e12`, paneles en degradado `#1c2029` → `#151820`, bordes `#2b313d`, zonas de dibujo `#08090c`, texto `#e6eaf1` y `#8b94a6`.
- **Un color por función:** azul `#3fc8ff` sonido, naranja `#ff9a3c` envolventes, verde `#7be08a` modulación, violeta `#b79bff` efectos y voz.
- **Tipografía:** Segoe UI, títulos en mayúsculas con espaciado.
- **Marca:** nombre en blanco con una parte en azul y «BLACKPANDA» debajo.
- **Estructura:** cabecera, vista grande arriba, paneles con barra de color al lado del título. El lienzo es fijo y se escala entero.
- **Ayuda:** explicación en cada control y visita guiada.

| Componente | Origen | Reutilizable |
|---|---|---|
| Tema, botones, listas, paneles | `apeSCape/src/ui/Look.h` | Sí, casi directo |
| Visita guiada y ayuda | `apeSCape/src/ui/Guide.h` | Sí |
| Medidores | `apeSCape/src/ui/Views.h` | Sí |
| Modo día y tamaño mínimo de letra | `Reanima/Source/Look.h` | Sí, como referencia |
| Forma de onda | `Reanima/Source/WaveformView` | Solo la idea: está atada al sintetizador y no muestra estéreo |

AudioToMidi ya usa los colores, pero no los paneles, la marca, la ayuda ni la escala. Copiaré los componentes a WAVIDI para no crear una dependencia entre proyectos.

## 7. Cambio de nombre

| Elemento | Hoy | Propuesta | Consecuencia |
|---|---|---|---|
| Nombre visible y archivo | AudioToMidi | WAVIDI | Hay que quitar el `.vst3` viejo: dos archivos con el mismo identificador chocan |
| Código VST3 | `Bpnd` / `Atmd` | **No cambiarlo** | Tus sets de Live deberían seguir encontrando el plugin (se probará) |
| Bundle ID | `com.blackpanda.audiotomidi` | `com.blackpanda.wavidi` | Solo importa en macOS |
| Estado guardado | `AudioToMidi` | Leer el viejo y escribir el nuevo | Se conservan los proyectos |
| Datos en Documentos | `AudioToMidi` | `Blackpanda/WAVIDI` | Las sesiones viejas se siguen leyendo donde están |
| Variable y ruta del motor | `AUDIOTOMIDI_HOME` | Aceptar las dos | Ninguna |
| Carpeta del proyecto | `AudioToMidi` | No moverla por ahora | El entorno de Python guarda rutas absolutas: habría que recrearlo |

## 8. Arquitectura propuesta

La idea central es **un único documento musical**, del que salen el dibujo, la escucha y el MIDI exportado.

1. **El motor sigue en Python y en otro proceso.** No se tocan los modelos ni los umbrales.
2. **Formato de resultado nuevo, con versión.** Añade identificador de nota, curva de afinación en el tiempo, tono exacto, pedal y mapa de tempo. Los resultados actuales se siguen leyendo.
3. **Documento en C++.** Guarda la detección original, que no cambia, y las ediciones aparte, con deshacer. Permite volver a lo detectado en cualquier momento.
4. **Exportador y cuantizador en C++.** Hoy están en Python, que no conoce las ediciones. Se comprueba que da los mismos eventos que la referencia antes de sustituirlo.
5. **Afinación:** rango de bend elegible y MPE opcional para acordes. La curva se guarda siempre completa.
6. **Escucha en tiempo real en C++,** con solo y silencio por pista.
7. **Sesiones en una carpeta propia,** con nombre único. Los datos de las notas se guardan también dentro del proyecto del DAW.
8. **Interfaz en módulos:** tema, forma de onda, vista de notas y afinación, pistas y transporte.

### Orden recomendado

Antes de dibujar encima, propongo un paso corto entre las fases 2 y 3 para corregir los problemas 1, 2, 3, 5, 7 y 8. Son fallos de datos y las fases 3 a 6 dependen de ellos.

### Criterio para no perder precisión

Cada fase repite las mediciones de la sección 3 con los mismos audios. Si alguna media baja más de 0,005, la fase no se da por terminada.

## 9. Límites de esta auditoría

- Las mediciones usan pocas piezas por instrumento y datos públicos. Sirven para comparar versiones, no como cifra comercial.
- Otro programa ocupaba la gráfica durante las pruebas, así que los tiempos de conversión de hoy no son representativos.
- No se ha abierto Ableton en esta auditoría: lo que se dice de él sale de su registro.
