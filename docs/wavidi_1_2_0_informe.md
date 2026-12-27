# WAVIDI 1.2.0

WAVIDI habla con Ableton Live a través de MASTER LINK (dispositivo Max for Live, protocolo en `MasterLink/PROTOCOLO.md`).

- **Clip de Live:** convierte el clip de audio seleccionado. Si usa solo una parte de su archivo, se copia ese tramo en `Documentos\Blackpanda\WAVIDI\clips`; el original no se toca. Con warp, el MIDI fiel se escribe al tempo del clip.
- **Enviar fiel / Enviar cuant.:** crean los clips MIDI en Session, uno por pista, sin arrastrar. Sin pitch bend ni pedal: la vía no los admite.
- El transporte del clip se suma al enviar, salvo en la batería. El origen se guarda en `live.json`, junto al resultado.
- Una pista que sale distinta al convertir otra vez conserva su S y su M (hecho tras la 1.1.1).

Límites: 8192 notas y 4096 pulsos por clip. El cuantizado puede empezar desplazado respecto al clip si el compás detectado empieza en otro punto. Los clips van siempre a Session.

Código: `src/Live.*` y `src/link/MasterLink.*` (copia de `MasterLink/receptor`). Prueba: `AtmTests live`.
