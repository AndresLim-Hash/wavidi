#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

struct NotaVista { double inicio, fin; int tono, vel; };
struct PistaVista { juce::String nombre; bool bateria = false; std::vector<NotaVista> notas; };

struct Resultado
{
    juce::File origen, fiel, cuantizado, escucha;
    double duracion = 0, bpm = 0;
    int compas = 4;
    bool tempoDetectado = false, tempoEstable = false;
    std::vector<PistaVista> pistas;

    static std::shared_ptr<const Resultado> leer (const juce::File& json);
};

/** Lanza el motor de Python en otro proceso: si falla, el DAW no se entera. */
class Conversion final : private juce::Thread
{
public:
    Conversion() : juce::Thread ("AudioToMidi: motor") {}
    ~Conversion() override { cancelar(); }

    void empezar (const juce::File& audio, const juce::String& modo, double bpm);
    void cancelar();
    bool activa() const { return isThreadRunning(); }

    double progreso() const { return valor.load(); }
    juce::String texto() const   { const juce::ScopedLock l (cerrojo); return mensaje; }
    juce::String error() const   { const juce::ScopedLock l (cerrojo); return fallo; }
    juce::String aviso() const   { const juce::ScopedLock l (cerrojo); return nota; }

    /** Se llama en el hilo de mensajes cuando termina bien. */
    std::function<void (juce::File json)> alTerminar;

    static juce::File raiz();

private:
    void run() override;
    void ponerError (const juce::String&);

    juce::CriticalSection cerrojo;
    juce::String mensaje, fallo, nota;
    std::atomic<double> valor { 0.0 };
    juce::File entrada, json, wav;
    juce::StringArray orden;
    JUCE_DECLARE_WEAK_REFERENCEABLE (Conversion)
};

class Procesador final : public juce::AudioProcessor
{
public:
    Procesador();
    ~Procesador() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "AudioToMidi"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Hilo de mensajes.
    void convertir (const juce::File&);
    void cargarResultado (const juce::File& json);
    std::shared_ptr<const Resultado> resultado() const { return actual; }

    juce::AudioTransportSource transporte;
    std::atomic<float> mezcla { 0.5f };          // 0 = original, 1 = MIDI
    std::atomic<double> bpmProyecto { 0.0 };     // 0 = el host no lo informa
    juce::String modo { "auto" };
    juce::File ultimoAudio;
    Conversion conversion;

private:
    juce::TimeSliceThread lectura { "AudioToMidi: lectura" };
    juce::AudioFormatManager formatos;
    std::unique_ptr<juce::AudioFormatReaderSource> fuente;
    std::shared_ptr<const Resultado> actual;
    juce::File jsonActual;
    juce::AudioBuffer<float> temporal;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Procesador)
};
