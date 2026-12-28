# WAVIDI

(Hasta la versión 0.2.0 se llamaba AudioToMidi. La carpeta, el objetivo de compilación y los códigos internos conservan ese nombre para que los proyectos guardados sigan abriendo.)

Plugin (VST3 y CLAP; en Mac, también AU) y programa suelto que convierten audio en MIDI con modelos locales. Uso privado, no comercial: el repositorio y sus instaladores no se comparten.

- `src/`: plugin JUCE. Lanza el motor en otro proceso, así que un fallo del motor no afecta al DAW. `src/ui/` tiene el tema, la ayuda, las vistas y las fichas que se arrastran; `src/Editor.*`, la ventana; `src/Exportador.*` escribe el MIDI que sale del plugin a partir de las notas guardadas; `src/Edicion.*` guarda las correcciones sin tocar lo detectado, `src/Sintesis.*` las hace sonar y `src/Sesiones.*` guarda cada conversión con sus correcciones.
- `motor/`: motor en Python. También funciona por consola: `motor\venv\Scripts\python motor\convertir.py cancion.mp3 --modo auto`
- `modelos/`, `vendor/`, `datos/`, `external/`: pesos, código de los modelos, bases de prueba y JUCE (fuera de git).
- `pruebas/`: `medir.py` (precisión), `prueba_reconocimiento.py` (consenso, percusión y casos límite), `prueba_midi.py` (tempo, cuantización y escritura), `prueba_formatos.py` (un archivo real de cada formato admitido), `comparar_midi.py` (el MIDI del plugin contra el del motor, evento por evento) y `HostTests.cpp` (plugin real). `AtmTests ventana carpeta resultado.json` prueba solo la ventana con una conversión ya hecha, `AtmTests edicion carpeta datos|ventana|resto|escucha resultado.json...` prueba la edición de notas, `AtmTests flujo carpeta oir|ventana|gestos|recientes|convertir|cancelar|fallo ...` prueba el recorrido completo (con `WAVIDI_SESIONES` apuntando a una carpeta de pruebas, para no tocar las conversiones de verdad), `AtmTests arrastre carpeta audio.wav` suelta audios como el Explorador y `AtmTests exportar carpeta resultado.json...` escribe los MIDI para `comparar_midi.py`. Si se cambia la cuantización o la escritura, hay que cambiarla en `motor/atm/midi.py` y en `src/Exportador.cpp`, y pasar `comparar_midi.py`.
- `AtmTests controles carpeta resultado.json` (con `WAVIDI_SESIONES=carpeta/sesiones`) usa todos los controles de la ventana uno por uno: cambian algo, Ctrl+Z lo devuelve, Ctrl+Y lo repite, el DAW se entera, y el proyecto guardado se abre igual y se dibuja igual en otra ventana.
- `AtmTests live carpeta resultado.json` (con `WAVIDI_SESIONES=carpeta/sesiones`) prueba «Clip de Live» y «Enviar a Live» con un MASTER LINK simulado: el tramo del clip, las notas en pulsos, los botones y los fallos. `src/link/MasterLink.*` es una copia de `MasterLink/receptor`: se arregla allí y se vuelve a copiar.
- `AtmTests escala carpeta resultado.json` prueba lo mismo con la escala de Live, la tonalidad y los nombres. `pruebas/tonalidad/medir.py` mide cuánto acierta la tonalidad.
- `python pruebas/cancelar_ocupado.py carpeta audio.wav` cancela con un motor de mentira cuyo archivo tarda en soltarse: no debe quedar nada.
- `AtmTests aguante carpeta abrir|varios|bloques|estados resultado.json...` y `aguante carpeta seguidas|alavez audio...` buscan fugas, cortes y cierres (`VECES` cambia cuántas). `AtmHost cruzar|vivir` carga el VST3 compilado como lo hace un DAW: proyectos de versiones anteriores, y ocho a la vez. `comparar_referencia.py` mide la precisión de dos motores con las mismas grabaciones. `instalador.ps1` prueba el instalador aislado.
- `docs/manual/`: Guía rápida y Guía completa. `python docs/manual/construir.py` hace los PDF; las imágenes salen de `AtmTests flujo carpeta capturas`.
- `empaquetar.ps1`: construye `dist/Instalar WAVIDI x.y.z.exe` y su `.bin` con lo que hay en `herramientas_instalador/` (unos 7 minutos, después de `build.bat`). `build_asan.bat`: compila las pruebas con el detector de errores de memoria de Visual Studio.
- `build.bat`: compila. El resultado queda en `build/AudioToMidi_artefacts/Release/`, en `VST3`, `CLAP` y `Standalone`.
- `build_mac.sh`: en un Mac, compila, prueba y crea `dist/WAVIDI-x.y.z-macOS.dmg`. GitHub lo hace en un Mac suyo al lanzar a mano «macOS» en Actions: instala el resultado, prepara el motor y compara una conversión con la de Windows (`pruebas/muestra`, `pruebas/comparar_notas.py`).
- `herramientas_mac/preparar.sh`: es «Preparar WAVIDI». En Mac el motor no va en el instalador: se descarga de los sitios de sus autores, con versiones y huellas fijas. Solo Apple Silicon y con el procesador. Al cambiar una librería o un modelo, hay que cambiarlo también aquí.

El plugin busca el motor, por este orden, en la variable `WAVIDI_HOME` (`AUDIOTOMIDI_HOME` también vale), en la carpeta que apuntó el instalador (`Software\Blackpanda\WAVIDI`, valor `Motor`, del registro; en Mac, `~/Library/Application Support/Blackpanda/WAVIDI`) y en esta carpeta. Las conversiones se guardan en `Documentos/Blackpanda/WAVIDI/sesiones`; los MIDI que se arrastran al DAW, en la subcarpeta `llevados` de cada una. En cada carpeta están también los instrumentos separados (`separadas/`), una ficha (`sesion.json`) y tus correcciones (`correcciones.dat`). En `%LOCALAPPDATA%\Blackpanda\WAVIDI` están lo que tarda cada paso en este ordenador (`tiempos.json`, para calcular lo que falta), lo que compila Numba (`numba/`) y el plugin que había antes de la última instalación (`copia_anterior/`); los dos primeros se pueden borrar.

El motor no puede escribir en su propia carpeta: instalado está en `Archivos de programa`. Si una librería nueva guarda algo junto a su código, hay que mandarlo a otro sitio en `motor/atm/base.py`.

WAVIDI y la antigua AudioToMidi tienen el mismo identificador: solo puede haber una instalada.

| Instrumento | Modelo | Licencia |
|---|---|---|
| Piano | Transkun V2; dentro de una canción, con pesos afinados aquí con MAESTRO pasado por el separador (`modelos/oido_piano.pt`, `docs/wavidi_piano_separado.md`) | MIT el original; MAESTRO, CC BY-NC-SA 4.0 |
| Guitarra, bajo, saxo | hf_midi_transcription (Riley, Edwards y Dixon); el de guitarra, afinado aquí con GuitarSet pasado por el separador (`modelos/oido_guitarra.pt`, `docs/wavidi_guitarra_separada.md`) | MIT según el paquete |
| Voz | GAME 1.0 large, con CREPE para el pitch bend | MIT |
| Batería | ADTOF (PyTorch) junto con una red propia (`motor/atm/oido.py`, pesos en `modelos/oido_bateria.pt`) que nombra las piezas y añade la percusión | CC BY-NC-SA 4.0 la de ADTOF; la propia, uso personal |
| Resto de instrumentos | YourMT3+ (YPTF.MoE+Multi) y Basic Pitch, fusionados | Apache 2.0 |
| Separación | BS-RoFormer SW, 6 pistas | sin licencia clara en origen |
| Tempo | Beat This! | MIT |
| Nombres de los golpes si falta la red propia | Red de BeatShuffler (`src/bateria`, compilada en `motor/bin`) | Uso personal |
