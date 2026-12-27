# Uso y licencias

WAVIDI es para uso personal y no comercial. Lleva modelos cuyas licencias no permiten venderlo, y uno cuya licencia no está clara: no distribuyas el programa ni su instalador.

## Programa

- **JUCE 9** (Raw Material Software Limited): GNU AGPL v3. https://github.com/juce-framework/JUCE
- **VST3 SDK** (incluido en JUCE). VST es una marca registrada de Steinberg Media Technologies GmbH.

## Modelos

- **Separación de instrumentos:** BS-RoFormer SW, 6 pistas. Los pesos no tienen una licencia clara en origen. El programa que los usa, bs-roformer-infer (OpenMIRLab), es MIT.
- **Voz:** GAME 1.0 (Team OpenVPI), MIT. La afinación, con CREPE por medio de torchcrepe, MIT.
- **Piano:** Transkun V2 (Y. Yan), MIT. El que se usa dentro de una canción se ha afinado con piezas de MAESTRO (C. Hawthorne y otros; CC BY-NC-SA 4.0, solo para uso no comercial) mezcladas con loops de colecciones de Splice de uso personal.
- **Guitarra, bajo y saxo:** hf_midi_transcription (X. Riley, D. Edwards y S. Dixon), MIT según el paquete. Usa piano_transcription_inference (Q. Kong). El de guitarra se ha afinado con grabaciones de GuitarSet (Q. Xi, R. Bittner, J. Pauwels, X. Ye y J. P. Bello; CC BY 4.0) mezcladas con loops de colecciones de Splice de uso personal.
- **Batería:** ADTOF (M. Zehren, M. Alunno y P. Bientinesi, 2023), CC BY-NC-SA 4.0, solo para uso no comercial. Los nombres de los golpes los pone una red propia, entrenada con colecciones del usuario, y la red de BeatShuffler: solo para uso personal.
- **Otros instrumentos:** YourMT3+ (S. Chang y otros, 2024), Apache 2.0. Basic Pitch (Spotify), Apache 2.0.
- **Tempo:** Beat This! (F. Foscarin, J. Schlüter y G. Widmer, 2024), MIT.

## Motor

- **Python 3.12:** licencia de la Python Software Foundation.
- **PyTorch 2.8 y torchaudio:** BSD de 3 cláusulas. Incluyen bibliotecas CUDA de NVIDIA, con sus propias condiciones de redistribución.
- **Bibliotecas de Visual C++** (Microsoft): redistribuibles según las condiciones de Visual Studio.
- **FFmpeg** (en imageio-ffmpeg): GNU GPL v3 en la compilación incluida. https://ffmpeg.org
- **soxr:** GNU LGPL 2.1 o posterior.
- **NumPy, SciPy, scikit-learn, Numba, librosa, soundfile, mido, pretty_midi, PyTorch Lightning, Hugging Face Transformers y los demás paquetes de Python:** MIT, BSD, ISC, Apache 2.0, MPL 2.0 o PSF. Cada uno conserva su texto en `motor\venv\Lib\site-packages`, en la carpeta que acaba en `.dist-info`.
