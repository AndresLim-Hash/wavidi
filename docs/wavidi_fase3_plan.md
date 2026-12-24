# WAVIDI, fase 3: importar y exportar (plan)

23-12-2026.

## Objetivo

Que el audio entre y el MIDI salga arrastrando, y que lo que llega al DAW sea exactamente lo que se ve.

## Cambios

| Hoy (0.3.0) | Fase 3 |
|---|---|
| Se arrastran dos MIDI, siempre con todas las pistas | Además, cada pista por separado, fiel o cuantizada |
| Cambiar el tempo o el pitch bend obliga a convertir otra vez | Se aplica al momento |
| El MIDI fiel se escribe al tempo que tenía el proyecto al convertir | Se escribe al tempo que tenga al arrastrar |
| Un clic en la ficha abre la carpeta | Un clic la guarda donde se elija, como en ReAnima |
| Si se sueltan varios archivos, se coge el primero sin decir nada | Se avisa |
| Soltar un audio a media conversión la cancela sin avisar | El letrero lo dice antes de soltar |
| Diez formatos de audio | Todo lo que lee el FFmpeg incluido y se haya probado, también el sonido de un vídeo |

## Componentes y archivos

- `src/Exportador.*` (nuevo): rejilla con tempo escrito a mano, cuantización y escritura del MIDI. Es la base de la fase 6: el MIDI saldrá de las notas editadas.
- `src/Processor.*`: tempo y bend aplicados al resultado; archivos para arrastrar.
- `src/Editor.*`, `src/ui/Vistas.*`: fichas por pista, guardar, avisos.
- `motor/convertir.py`: guarda los pulsos detectados y más decimales. La transcripción no se toca.
- El motor sigue escribiendo sus dos MIDI: sirven de referencia y para usarlo por consola.

## Riesgos y dependencias

- **Que el exportador nuevo no dé lo mismo que el actual.** Se comparan evento por evento antes de sustituirlo.
- **Que Live trate mal los acentos, el pitch bend o las multipistas.** Solo se sabe probándolo en Live.
- **Conversiones anteriores:** no guardan los pulsos detectados. En ellas, cambiar el tempo seguirá pidiendo convertir otra vez.
- **Identificador, estado guardado y formato del resultado:** se amplían sin quitar nada.

## Validación

1. Mismos eventos que el escritor de Python con conversiones reales de todos los instrumentos, con varios tempos y rangos de bend.
2. Arrastre por el mecanismo real de Windows (OLE), en las dos direcciones.
3. Un archivo real de cada formato admitido.
4. `AtmTests`, validador de Steinberg y pluginval.
5. Proyectos guardados con la 0.2.0 y la 0.3.0.
6. En Ableton Live: soltar audio, llevar una pista y varias, fiel y cuantizado, y comprobar nombres, tiempos y pitch bend.
