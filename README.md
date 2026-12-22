# AudioToMidi

Plugin VST3 (y aplicación independiente) que convierte audio en MIDI con modelos locales en la GPU. Uso privado, no comercial.

- `src/`: plugin JUCE. Lanza el motor en otro proceso, así que un fallo del motor no afecta al DAW.
- `motor/`: motor en Python. También funciona por consola: `motor\venv\Scripts\python motor\convertir.py cancion.mp3 --modo auto`
- `modelos/`, `vendor/`, `datos/`, `external/`: pesos, código de los modelos, bases de prueba y JUCE (fuera de git).
- `pruebas/`: `medir.py` (precisión), `prueba_midi.py` (tempo, cuantización y escritura) y `HostTests.cpp` (plugin real).
- `build.bat`: compila. `instalar_muscriptor.bat`: descarga MuScriptor cuando la licencia está aceptada.

El plugin busca el motor en esta carpeta. Si se mueve, define la variable `AUDIOTOMIDI_HOME` con la ruta nueva.

| Instrumento | Modelo | Licencia |
|---|---|---|
| Piano | Transkun V2 | MIT |
| Guitarra, bajo, saxo | hf_midi_transcription (Riley, Edwards y Dixon) | MIT según el paquete |
| Voz | GAME 1.0 large, con CREPE para el pitch bend | MIT |
| Batería | ADTOF (PyTorch) | CC BY-NC-SA 4.0 |
| Resto de instrumentos | YourMT3+ (YPTF.MoE+Multi) y Basic Pitch, fusionados | Apache 2.0 |
| Resto de instrumentos (opcional, lo sustituye si se instala) | MuScriptor large | CC BY-NC 4.0 y condiciones propias |
| Separación | BS-RoFormer SW, 6 pistas | sin licencia clara en origen |
| Tempo | Beat This! | MIT |
