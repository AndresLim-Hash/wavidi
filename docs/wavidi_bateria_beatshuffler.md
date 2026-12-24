# WAVIDI · Batería: qué aporta BeatShuffler

23-12-2026. BeatShuffler solo se ha leído. En WAVIDI no se ha cambiado el motor: esto es una medición y una propuesta.

Material: 60 baterías solas (unos 32 minutos). 23 de MDB Drums, con música tocada, y 37 de IDMT, acústicas, sampleadas y electrónicas. La documentación y los guiones de entrenamiento de BeatShuffler excluyen IDMT y no mencionan MDB.

## 1. Encontrar los golpes

F1 con ±50 ms:

| Material | Actual (ADTOF) | BeatShuffler, modo FAST | Fusión de los dos detectores |
|---|---|---|---|
| Música tocada (MDB) | **0,806** | 0,732 | 0,791 |
| Acústica (IDMT) | **0,942** | 0,799 | 0,933 |
| Sampleada (IDMT) | **0,971** | 0,877 | 0,969 |
| Electrónica (IDMT) | 0,871 | 0,857 | 0,905 |

- En electrónica, ajustar solo los umbrales del modelo actual ya da 0,902: la fusión casi no añade nada. Ese ajuste baja la acústica de 0,942 a 0,933.
- BeatShuffler gana en cajas tocadas (0,82 frente a 0,75), en toms (0,63 frente a 0,35, con solo 83 golpes) y en charles electrónicos (0,88 frente a 0,84).
- Los umbrales se eligieron con una mitad de las piezas y se midieron en la otra.
- El modo HQ no se ha medido aquí.

## 2. Ponerles nombre

El modelo actual dice cuándo hay un golpe y la red de BeatShuffler dice qué es:

| Sonido real | Nombre correcto |
|---|---|
| Caja | 1930 de 1934 |
| Aro | 17 de 25 |
| Charles cerrado | 1837 de 1858 |
| Charles abierto | 46 de 214 |
| Ride | 667 de 881 |
| Crash | 79 de 136 |

- Hoy todos los charles salen como cerrados y todos los platos como crash.
- Llama percusión con seguridad a 56 de 7.498 golpes (0,7 %). Algunos son aciertos: MDB tiene panderetas.
- **Sin medir:** cuántas congas, shakers o panderetas se encuentran dentro de música. En sus propias pruebas con máquinas no vistas, la red acierta el 57 % de las congas, el 80 % de los shakers y el 62 % de las panderetas, siempre que el golpe ya esté localizado.

## 3. Propuesta

1. Mantener ADTOF para localizar los golpes.
2. Añadir la red de BeatShuffler para nombrarlos: aro, charles abierto, ride y percusión, cada uno en su nota MIDI. Pesa unos 0,6 MB y no necesita la gráfica.
3. Copiar esos archivos a WAVIDI, sin crear dependencia entre proyectos.
4. Medir antes la percusión latina y los shakers con material etiquetado.

## 4. Límites

- **No resuelve la venta.** ADTOF sigue siendo necesario y no permite uso comercial. BeatShuffler se entrenó en parte con samples de licencia desconocida, y su red de separación es solo para uso personal según su propia licencia.
- **A largo plazo sí ayuda.** Sus herramientas de entrenamiento permiten hacer un detector propio con datos de licencia clara. Habría que superar las cifras de la tabla 1.

Los programas de la medición están en `pruebas/bateria_beatshuffler/`.
