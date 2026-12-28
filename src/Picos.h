// Picos reales del audio, para dibujar la onda a cualquier escala.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

/** Un WAV o un FLAC; nullptr si no se puede leer. */
std::unique_ptr<juce::AudioFormatReader> abrirAudio (const juce::File&);

/** Lee un audio en otro hilo y guarda, por canal y a varias escalas, el mínimo, el máximo y la energía de cada trozo.
    De cerca no se usan: se leen las muestras del archivo. Todo lo público es del hilo de mensajes. */
class Picos final : private juce::Thread
{
public:
    static constexpr int base = 64, salto = 4, niveles = 8;    // trozos de 64, 256… 1.048.576 muestras
    struct Columna { float bajo = 0, alto = 0, energia = 0; bool hay = false; };

    Picos() : juce::Thread ("WAVIDI: onda") {}
    ~Picos() override { stopThread(); }            // sin plazo: al pasarlo, JUCE mata el hilo a la fuerza y puede corromper la memoria del DAW

    void abrir (const juce::File&);                // solo lo apunta: abrir un proyecto con muchas copias del plugin no lee nada
    void empezar();                                // lo lee, si no se había leído ya
    bool leyendo() const { return isThreadRunning(); }
    bool abierto() const { return datos != nullptr; }
    bool completo() const { return datos != nullptr && datos->hechas.load (std::memory_order_acquire) >= datos->total; }
    float hecho() const { return datos == nullptr ? 0.0f : (float) ((double) datos->hechas.load() / (double) datos->total); }
    double frecuencia() const { return datos ? datos->sr : 0.0; }
    juce::int64 total() const { return datos ? datos->total : 0; }
    /** L y R llevan el mismo sonido, en lo leído hasta ahora. */
    bool iguales() const { return datos == nullptr || datos->iguales.load(); }
    float maximo() const { return datos ? datos->maximo.load() : 0.0f; }

    /** Una columna por elemento de «c», cada una de «paso» muestras, a partir de «desde». canal: 0, 1, o -1 para los dos juntos. */
    void columnas (int canal, double desde, double paso, std::vector<Columna>& c);
    /** Las muestras tal como están en el archivo; nullptr si no se pueden leer. Vale hasta la siguiente llamada. */
    const float* muestras (int canal, juce::int64 desde, int n);

private:
    struct Punto { juce::int16 bajo, alto; juce::uint16 energia; };
    struct Datos
    {
        juce::int64 total = 0;
        double sr = 44100.0;
        std::vector<Punto> nivel[2][niveles];      // el hilo escribe por delante de «hechas»; la ventana solo lee por detrás
        std::atomic<juce::int64> hechas { 0 };
        std::atomic<bool> iguales { true };
        std::atomic<float> maximo { 0.0f };
    };
    void run() override;

    juce::File archivo;
    std::shared_ptr<Datos> datos;
    bool empezado = false;
    std::unique_ptr<juce::AudioFormatReader> lector;           // el de las muestras sueltas; el hilo abre el suyo
    juce::AudioBuffer<float> cerca;
    juce::int64 cercaDesde = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Picos)
};
