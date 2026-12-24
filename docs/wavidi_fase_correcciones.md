# WAVIDI · Fase de correcciones (entre la 2 y la 3)

Contenido aprobado el 23-12-2026: la red de BeatShuffler. El resto es la propuesta de la auditoría. Terminada: resultados en `wavidi_correcciones_informe.md`.

## 1. Objetivo

Que los datos que llegan al plugin sean correctos antes de construir encima el arrastre, las vistas y la edición.

| # | Corrección | Se da por buena cuando |
|---|---|---|
| 1 | Tempo: dar prioridad al que fije el usuario o al del proyecto cuando el detectado no sea fiable | El hook de voz a 115 BPM se cuantiza a 115 con el proyecto a 115 o con el tempo escrito a mano, y las canciones con pulso claro siguen igual |
| 2 | Glides: guardar la curva completa y elegir el rango de bend | Un glide de 5 semitonos llega a +5 con un error medio menor de 0,1 |
| 3 | Enviar al plugin la curva de afinación, el tono exacto y el pedal | El plugin los lee, y los resultados antiguos se siguen abriendo |
| 4 | Cancelar: detener también los procesos hijos | No queda ningún proceso del motor 2 s después |
| 5 | Sesiones en carpeta propia y con nombre único | Dos conversiones del mismo audio no se pisan |
| 6 | Batería: nombrar los golpes con la red de BeatShuffler | Ver abajo |

## 2. Batería con BeatShuffler

- ADTOF sigue localizando los golpes. Ni sus tiempos ni sus umbrales cambian.
- La red les pone nombre: aro, palmas, charles cerrado o abierto, ride, crash y percusión, cada uno en su nota MIDI General.
- Solo cambia el nombre cuando la red está segura. Si duda, queda el nombre de hoy.
- Antes de activar la percusión se mide con material etiquetado a 44,1 kHz. Si no da buen resultado, se entrega sin percusión.
- Es bueno cuando la detección por familias no baja (0,806 en música tocada) y los nombres igualan o superan lo ya medido: ride 667 de 881, crash 79 de 136, aro 17 de 25, charles abierto 46 de 214, sin perder charles cerrados ni cajas.

## 3. Archivos afectados

`motor/convertir.py`, `motor/atm/{midi,modelos,base}.py`, `src/Processor.{h,cpp}`, `CMakeLists.txt` y las pruebas. De BeatShuffler se copian `HitClassifier`, `NeuralClassifier`, `NetCore`, `DrumTypes` y `ClassifierModel.inc`. BeatShuffler no se modifica.

## 4. Riesgos

- BeatShuffler usa JUCE 8 y WAVIDI JUCE 9: hay que comprobar que la red da los mismos números en los dos.
- El motor es Python y la red es C++: irá en un programa pequeño que el motor llama, como ya hace con YourMT3+.
- Los pesos de BeatShuffler son de uso personal: habrá que sustituirlos si WAVIDI se distribuye.
- Más notas de batería distintas: hay instrumentos que no tienen sonido en todas.

## 5. Validación

Se repiten las pruebas y mediciones de la auditoría. Ninguna media puede bajar más de 0,005.
