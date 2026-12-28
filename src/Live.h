// Ableton Live a través de MASTER LINK: convertir el clip de audio seleccionado y devolverle las notas como clips MIDI.
#pragma once
#include "Musica.h"
#include "link/MasterLink.h"
#include <functional>

namespace Live
{
/** De qué clip salió una conversión. Va junto al resultado, en live.json, y con él se abre y se borra. */
struct Origen
{
    double bpm = 0.0;                                       // el tempo del original según su warp: así caen las notas donde suena el clip. 0 = sin warp, manda el del proyecto
    int semitonos = 0;                                      // lo que lo transporta Live; se suma al enviar, no a lo que se ve
    bool operator== (const Origen&) const = default;
    static std::optional<Origen> leer (const juce::File& carpeta);
    bool escribir (const juce::File& carpeta) const;
};

/** Si se puede convertir lo que hay seleccionado y, si no, por qué. */
enum class Estado { sinSenal, sinClip, esMidi, sinArchivo, listo };
Estado estado (bool viva, const masterlink::Clip&);
Origen origen (const masterlink::Clip&);

/** El audio que suena en el clip: su archivo, si lo usa entero, o una copia de ese tramo dentro de «carpeta». */
struct Audio { juce::File archivo; juce::String error; };
Audio audio (const masterlink::Clip&, const juce::File& carpeta);
juce::File carpetaClips();

/** Un clip MIDI para Live. Tiempos en pulsos. */
struct Envio
{
    juce::String nombre;                                    // el de su pista
    double pulsos = 0.0;
    std::vector<masterlink::Note> notas;
};
/** Un clip por pista con notas, tal como están en ese MIDI. Sin pitch bend ni pedal: Live no los admite por esta vía. */
std::vector<Envio> envios (const juce::MidiFile&, int semitonos);

/** Manda los clips de uno en uno y espera la respuesta de cada orden. Varios van a pistas nuevas, una por clip; uno solo, a la pista MIDI seleccionada
    o a una nueva. Todo en el hilo de mensajes. */
class Mensajero final : private juce::Timer
{
public:
    /** Cómo se habla con Live. Las órdenes devuelven su número, o 0 si no hay con quién. */
    struct Linea
    {
        std::function<int (const juce::String&)> pista;
        std::function<int (const juce::String&, const Envio&)> clip;
        std::function<masterlink::Answer()> respuesta;
        std::function<int (int tonica, int mascara)> tonalidad;
    };
    explicit Mensajero (Linea l) : linea (std::move (l)) {}
    ~Mensajero() override { stopTimer(); }

    void enviar (const juce::String& titulo, std::vector<Envio>, const juce::String& seccion = {});   // la sección va al final del nombre de cada clip
    void tonalidad (int tonica, int mascara, const juce::String& nombre);   // la escala del proyecto
    bool ocupado() const { return isTimerRunning(); }
    bool bien() const { return ! ocupado() && fallo.isEmpty() && hechos > 0; }
    juce::String error() const { return fallo; }
    juce::String texto() const;                             // qué hace o cómo ha acabado; vacío si no se ha pedido nada
    void olvidar() { if (! ocupado()) { hechos = 0; fallo = {}; escala = {}; } }
    static constexpr int espera = 6000;                     // milisegundos sin respuesta antes de darlo por perdido

private:
    void timerCallback() override;
    void pedir();
    void acabar (const juce::String& error);
    Linea linea;
    juce::String titulo, fallo, sufijo;
    juce::String escala;                                    // la que se está poniendo; vacía si lo último han sido clips
    std::vector<Envio> cola;
    size_t hechos = 0;
    bool enPista = false;                                   // esperando a que exista la pista del siguiente
    int orden = 0;
    juce::uint32 desde = 0;
};
}
