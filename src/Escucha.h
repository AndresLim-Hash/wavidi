// Reproductor de la escucha: el audio convertido y el MIDI sintetizado, con una región que se repite sin cortes.
#pragma once
#include "Sintesis.h"
#include <set>

/** Qué pistas se oyen: con alguna sola, las solas; si no, todas menos las mudas. */
struct Oidas
{
    std::set<int> solas, mudas;
    bool operator== (const Oidas&) const = default;
    bool seOye (int pista) const { return solas.empty() ? ! mudas.contains (pista) : solas.contains (pista); }
};

/** Lo que se oye en vez de lo que hay escrito en el archivo. No se modifica: cada cambio estrena otro. */
struct Sonidos
{
    struct Fuente { std::shared_ptr<juce::AudioFormatReader> lector; float ganancia; };   // un instrumento separado del original
    std::shared_ptr<const Sintesis> midi;                      // nullptr: el que está escrito
    std::vector<Fuente> fuentes;                               // vacío: el original entero, tal cual
    bool restar = false;                                       // al original se le quitan; si no, ocupan su lugar
};

/** Lee el audio y, si hay región, vuelve a su principio muestra a muestra.

    Entre este lector y el altavoz hay un búfer que lee por adelantado. Para que nunca suene lo que leyó para una región o una
    posición anteriores, cada cambio estrena una «época»: un tramo nuevo de posiciones, a 2^40 muestras del anterior. */
class Bucle final : public juce::PositionableAudioSource
{
public:
    explicit Bucle (std::unique_ptr<juce::AudioFormatReader> l) : lector (std::move (l)) {}

    /** Hilo de mensajes. Desde «real» y repitiendo [a, b) si b > a. Devuelve la posición que hay que darle al búfer. */
    juce::int64 estrenar (juce::int64 real, juce::int64 a, juce::int64 b);
    juce::int64 real (juce::int64 virtuales) const;            // la muestra del archivo que corresponde a esa posición
    static juce::int64 epocaDe (juce::int64 virtuales) { return virtuales >> bits; }
    /** nullptr: el archivo tal cual. Con «escrito», el MIDI que lleva el archivo, el sintetizado sale a su mismo volumen. */
    void sustituir (std::shared_ptr<const Sonidos> nuevos, std::shared_ptr<const Sintesis> escrito);
    juce::int64 largo() const { return lector->lengthInSamples; }
    double frecuencia() const { return lector->sampleRate; }

    void prepareToPlay (int, double) override {}
    void releaseResources() override {}
    void getNextAudioBlock (const juce::AudioSourceChannelInfo&) override;
    void setNextReadPosition (juce::int64 p) override { siguiente = p; }
    juce::int64 getNextReadPosition() const override { return siguiente; }
    juce::int64 getTotalLength() const override;               // de la época actual: dónde se acaba. Con región, nunca
    bool isLooping() const override { return false; }

private:
    static constexpr int bits = 40, epocas = 1024, guardadas = 64;
    struct Region { std::atomic<juce::int64> a { 0 }, b { 0 }; };
    const Region& regionDe (juce::int64 virtuales) const { return regiones[(size_t) (epocaDe (virtuales) % guardadas)]; }
    void componer (juce::AudioBuffer<float>&, int donde, int n, juce::int64 real);
    std::unique_ptr<juce::AudioFormatReader> lector;
    juce::SpinLock cerrojo;                                    // entre la ventana y el hilo que lee; el de audio no lo toca
    std::shared_ptr<const Sonidos> sonidos;
    std::shared_ptr<const Sintesis> delArchivo;
    float volumen = -1.0f;                                     // solo del hilo que lee; negativo, sin medir
    juce::AudioBuffer<float> aparte;                           // también solo suyo
    std::array<Region, guardadas> regiones;
    std::atomic<juce::int64> epoca { 0 }, siguiente { 0 };
};

/** Pasa de donde estaba el altavoz a lo que empieza a sonar en unos milisegundos. Es un reparto entre los dos: nunca sale más de lo que entra. */
struct Fundido
{
    float queda = 0.0f, desde = 0.0f, ultimo = 0.0f;
    void corte() { desde = ultimo; queda = 1.0f; }
    void pasar (float* y, int n, float baja)
    {
        for (int i = 0; i < n && queda != 0.0f; ++i)
        {
            y[i] += queda * (desde - y[i]);
            queda = queda < 1.0e-5f ? 0.0f : queda * baja;
        }
        if (n > 0) ultimo = y[n - 1];
    }
};

/** Entre el búfer y el altavoz. Tras un salto espera callado a que haya audio leído y entra con un fundido: ni chasquidos ni trozos sueltos.
    Con «suena» en falso se calla igual de suave y no avanza. */
class SinCortes final : public juce::PositionableAudioSource
{
public:
    SinCortes (juce::BufferingAudioSource& b, const std::atomic<bool>& s) : bufer (b), suena (s) {}
    void prepareToPlay (int n, double sr) override { bufer.prepareToPlay (n, sr); }
    void releaseResources() override { bufer.releaseResources(); }
    void getNextAudioBlock (const juce::AudioSourceChannelInfo&) override;
    void setNextReadPosition (juce::int64 p) override { bufer.setNextReadPosition (p); }
    juce::int64 getNextReadPosition() const override { return bufer.getNextReadPosition(); }
    juce::int64 getTotalLength() const override { return bufer.getTotalLength(); }
    bool isLooping() const override { return bufer.isLooping(); }

private:
    static constexpr int delante = 4096;                       // lo que ha de haber leído para volver a empezar
    static constexpr float baja = 0.989f;                      // 2 ms
    juce::BufferingAudioSource& bufer;
    const std::atomic<bool>& suena;
    juce::int64 epoca = -1;                                    // la que sonaba en el bloque anterior; -1, nada
    Fundido fundido[3];
};

/** Mide en otro hilo cuánto hay que tocar el volumen del original y del MIDI para que suenen igual de fuertes. El MIDI solo sube hasta donde
    cabe sin saturar; el resto lo baja el original, que nunca sube. */
class Igualador final : private juce::Thread
{
public:
    struct Receta { juce::File audio; std::shared_ptr<const Resultado> detectado, actual; Oidas oidas; };
    struct Ganancias { float original = 1.0f, midi = 1.0f; };
    Igualador() : juce::Thread ("WAVIDI: volumen") {}
    ~Igualador() override { ++turno; stopThread (10000); }
    void medir (const Receta&);                                // hilo de mensajes; lo ya medido sale al momento
    void olvidar();                                            // otro audio
    Ganancias dame() const { return { original.load(), midi.load() }; }
    bool midiendo() const { return pendientes.load() > 0; }
    static Ganancias calcular (const Receta&, const std::function<bool()>& parar);
    /** La media de los cuadrados tras el filtro K de la norma ITU-R BS.1770, sumando los canales. */
    static double energia (const float* const* canales, int cuantos, int n, double sr);

private:
    void run() override;
    juce::CriticalSection cerrojo;                             // de lo que sigue
    Receta pendiente;
    std::vector<std::pair<Receta, Ganancias>> medidas;
    std::atomic<int> turno { 0 }, pendientes { 0 };
    std::atomic<float> original { 1.0f }, midi { 1.0f };
};

class Escucha final
{
public:
    Escucha() { hilo.startThread(); }
    ~Escucha() { abrir ({}); }

    // Hilo de mensajes. Todo en segundos del audio.
    void abrir (const juce::File& wav);                        // si no se puede leer, se queda vacía. Quita la región
    /** Lo que ha de sonar. Las notas detectadas ya están en el archivo; cualquier otra cosa se hace sobre la marcha. */
    void poner (const std::shared_ptr<const Resultado>& detectado, const std::shared_ptr<const Resultado>& actual, const Oidas& = {});
    using Lector = std::function<std::shared_ptr<juce::AudioFormatReader> (const juce::File&)>;
    static std::shared_ptr<const Sonidos> preparar (const Resultado& detectado, const Resultado& actual, const Oidas&, double sr, const Lector&);
    /** Los instrumentos separados con los que se hace el original de esas pistas. Ninguno: suena entero. */
    static juce::StringArray separadas (const Resultado&, const Oidas&, bool& restar);
    void igualar (bool);
    bool igualando() const { return igual; }
    bool midiendo() const { return igual && igualador.midiendo(); }
    Igualador::Ganancias ganancias() const { return igual ? igualador.dame() : Igualador::Ganancias {}; }   // también desde el hilo de audio
    /** Una nota suelta, para oír la que se está tocando. Con la escucha en marcha no hace falta y no suena. */
    void probar (const NotaVista&, bool bateria);

    bool hay() const { return bucle != nullptr; }
    double duracion() const { return bucle ? (double) bucle->largo() / bucle->frecuencia() : 0.0; }
    bool sonando() const { return tocando && transporte.isPlaying(); }
    void tocar();                                              // desde donde esté; con región, dentro de ella
    void parar() { tocando = false; }                          // sin esperar: el siguiente bloque baja a cero y se calla
    void irA (double segundos);                                // fuera de la región, además la quita
    double posicion() const;
    void marcar (juce::Range<double>);                         // vacía la quita
    juce::Range<double> region() const { return marcada; }
    static constexpr double minima = 0.002;

    // Audio.
    void preparar (double sr, int bloque);
    void soltar() { transporte.releaseResources(); }
    bool bloque (juce::AudioBuffer<float>&, int n);            // false: no hay nada que sumar
    void sumarPrueba (juce::AudioBuffer<float>&, int desde, int n);

private:
    void saltar (juce::int64 real);
    juce::TimeSliceThread hilo { "WAVIDI: lectura" };
    std::unique_ptr<Bucle> bucle;
    std::unique_ptr<juce::BufferingAudioSource> bufer;
    std::unique_ptr<SinCortes> sinCortes;
    juce::AudioTransportSource transporte;
    juce::Range<double> marcada;
    juce::File archivo;
    std::shared_ptr<const Resultado> original, suenan;         // lo detectado, que es lo que hay en el archivo, y lo de ahora
    Oidas oidas;
    bool medido = false;                                       // al bucle ya se le ha dicho qué MIDI lleva el archivo
    std::map<juce::String, std::shared_ptr<juce::AudioFormatReader>> lectores;   // de los separados: se abren una vez y solo los usa el hilo que lee
    Igualador igualador;
    std::atomic<bool> igual { false };
    // AudioTransportSource::stop() deja la ventana esperando hasta un segundo a que conteste el audio, así que no se usa: el transporte
    // solo se para al final del archivo y quien manda es «tocando».
    std::atomic<bool> tocando { false };
    bool sonaba = false;                                       // solo del hilo de audio
    std::atomic<double> srSalida { 0.0 }, marcaMs { 0.0 };     // cuándo empezó el último bloque…
    std::atomic<juce::int64> marca { 0 };                      // …y por dónde iba: entre bloques, el cursor sigue avanzando
    juce::SpinLock cerrojoPrueba;                              // de las tres siguientes; el de audio no espera
    std::shared_ptr<const Sintesis> prueba;
    juce::int64 pruebaVa = 0;
    Fundido fundidoPrueba;                                     // solo del hilo de audio
    std::atomic<bool> hayPrueba { false };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Escucha)
};
