# WAVIDI · Plan de la fase 8: validación y distribución

23-12-2026. Versión prevista: 0.9.0, siguiendo la serie. Pasará a 1.0.0 cuando tú la des por buena.

## Objetivo

Que WAVIDI se pueda instalar en un ordenador limpio con un solo archivo, con su manual, y saber con medidas hasta dónde llega: precisión, estabilidad, memoria y tiempos.

## Qué hay ahora

Medido hoy:

- **Solo funciona en este ordenador.** El plugin lleva grabada la ruta `H:\Proyectos de IA\AudioToMidi`, y el entorno de Python también.
- **Se puede sacar de aquí.** Una copia recortada en otro disco, en una carpeta con espacios y eñe, convierte una canción con las mismas 837 notas y sin abrir nada de `H:`.
- **Un modelo no arrancaba en la copia.** YourMT3+ exige que exista su archivo original de 535 MB aunque no lo use. Basta un archivo vacío con ese nombre.
- **Tamaño:** 7,0 GB instalado y unos 3,4 GB comprimido (estimado con una muestra). Se quitan los archivos que solo sirven para compilar y los modelos que no se usan.
- **El motor escribe en su propia carpeta** lo que aprende de los tiempos. En `Archivos de programa` no podría.
- **Sin tarjeta NVIDIA funciona, pero muy lento:** 5 minutos para una canción de 24 segundos en este procesador, frente a unos 45 segundos con la RTX 3060. Cambian unas pocas notas.
- Los hermanos se instalan en `VST3\Blackpanda`; WAVIDI está suelto en `VST3`.

## Qué se hace

### 1. Motor en cualquier carpeta

- El plugin busca el motor, por este orden: la variable `WAVIDI_HOME`, la carpeta que apuntó el instalador y la carpeta de desarrollo. Si no lo encuentra, dice qué hacer.
- Los tiempos aprendidos pasan a `AppData\Local\Blackpanda\WAVIDI`.
- Si la tarjeta gráfica no sirve para estos modelos, se usa el procesador en vez de fallar.

### 2. Validación

- **Precisión:** motor de referencia (0.1.0) contra el actual, con las mismas grabaciones.
- **Estabilidad:** muchas conversiones seguidas, abrir y cerrar la ventana cientos de veces, varios WAVIDI a la vez, cambios al azar, audio de una hora, y una compilación especial que detecta errores de memoria.
- **Rendimiento:** memoria y procesador en reposo y al sonar; memoria principal, memoria gráfica y tiempo de las conversiones.
- **Compatibilidad:** validador de Steinberg, pluginval nivel 10 con varias semillas, y proyectos guardados con versiones anteriores.

### 3. Manuales

Guía rápida y guía completa en PDF, con el mismo método que Reanima y BeatShuffler. Se abren desde «?».

### 4. Instalador

`Instalar WAVIDI 0.9.0.exe`, con Inno Setup, como el de BeatShuffler. Incluye todo: no descarga nada. Deja elegir la carpeta del motor, guarda una copia del plugin anterior y se puede desinstalar. Tus conversiones no se borran.

## Archivos afectados

- **Plugin:** `src/Processor.*`, `src/Editor.cpp`, `src/ui/FichaMotor.*`, `src/ui/Guia.h`, `CMakeLists.txt`.
- **Motor:** `motor/convertir.py`, `motor/atm/base.py`, `motor/atm/avance.py`, `motor/yourmt3.py`. No cambian los modelos ni sus ajustes.
- **Nuevos:** `empaquetar.ps1`, `herramientas_instalador/`, `docs/manual/`, `LICENCIAS_TERCEROS.md`, `pruebas/AguanteTests.cpp`.
- **No cambian** el identificador del plugin ni el nombre del estado.
- **Vuelta atrás:** `respaldos/{fuente,motor,plugin}-0.8.0`.

## Riesgos

| Riesgo | Qué se hace |
|---|---|
| Recortar de más y que falte algo en otro ordenador | Cada modo se convierte con la copia instalada, vigilando que no se abra nada de `H:` |
| Que tocar el motor cambie las notas | Se comparan nota a nota con las de la 0.8.0 |
| Cambiar de carpeta el plugin | Live lo reconoce por su identificador, no por la carpeta. Se comprueba con un proyecto guardado |
| Dos copias del plugin a la vez | El instalador retira la suelta después de guardarla |
| Un instalador muy grande | Se parte en varios archivos si hace falta |
| Licencias | Uso personal: ADTOF no permite uso comercial y la separación no tiene licencia clara. El instalador lo dice y **no se debe repartir** |

## Cómo se valida

1. Las mismas notas y los mismos MIDI que la 0.8.0 en voz, guitarra, bajo, piano, saxo, batería y canción.
2. La precisión no baja respecto a la referencia en ningún instrumento; si baja en alguno, se dice.
3. Ningún cierre ni error de memoria, y la memoria no crece al repetir.
4. Instalado en una carpeta aislada, con la de desarrollo fuera de su alcance, convierte en todos los modos.
5. Desinstalar no deja restos ni toca tus conversiones.
6. Todas las pruebas de las fases 3 a 7, el validador de Steinberg y pluginval.
7. Ableton Live, con tu permiso para instalarla.

## Fuera de esta fase

- Versión para Mac: los modelos y PyTorch para Mac son otra instalación, y no se puede probar aquí.
- Distribución pública o venta: exige sustituir dos modelos y volver a medir.
- Firma digital del instalador: hace falta un certificado de pago. Windows avisará de que el autor es desconocido.
- Un segundo DAW: solo hay Ableton Live en este ordenador.
