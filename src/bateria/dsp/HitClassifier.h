#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "model/DrumTypes.h"
#include <array>
#include <vector>

namespace bs
{

/** Rasgos acusticos de un golpe. */
struct HitFeatures
{
    // Reparto de energia por bandas (suman 1)
    float sub = 0, low = 0, lowMid = 0, mid = 0, high = 0, air = 0;
    float centroidHz = 0;
    float flatness = 0;       // 0 = tonal, 1 = ruido
    float tonality = 0;       // pico frente a mediana en 60 Hz - 2 kHz, en dB
    float lowPeakHz = 0;      // frecuencia dominante entre 35 y 700 Hz
    float midPeakHz = 0;      // frecuencia dominante entre 300 y 2000 Hz
    float secondPeakRatio = 0;// segundo parcial fuerte frente al primero (cencerro: dos parciales)
    float decaySec = 0;       // tiempo hasta caer 20 dB desde el pico
    float attackSec = 0;      // del inicio al pico
    int bursts = 0;           // repeticiones rapidas al principio (palmas)
    bool truncated = false;   // el siguiente golpe corto la cola
    float peak = 0;           // pico absoluto
    float wireNoise = -60;    // energia 2,5-10 kHz frente a 80 Hz-1 kHz, en dB (bordon de la caja)
    float pitchDrop = 1;      // tono grave al principio / a los ~40 ms (el kick cae mucho, el tom poco)
    float latePeakHz = 0;     // tono grave a los ~40 ms (el "cuerpo" final del kick)
    float hiTonality = 0;     // pico frente a mediana en 2-12 kHz, en dB (parciales metalicos del ride)

    /** Perfil espectral: energia en 20 bandas logaritmicas (40 Hz - 16 kHz),
        en dB respecto a la banda mas fuerte. Sirve para agrupar golpes iguales. */
    static constexpr int numProfileBands = 20;
    std::array<float, numProfileBands> profile {};

    /** Mapa espectro-temporal para la red: energia en 16 bandas (40 Hz - 16 kHz)
        en 4 momentos (ventanas de ~43 ms que empiezan a 0, 21, 50 y 110 ms), en dB
        respecto al maximo, divididos entre 60 (-1 = silencio o golpe ya cortado). */
    static constexpr int numTimeBands = 16, numTimeFrames = 4;
    std::array<float, numTimeBands * numTimeFrames> timeProfile {};
    float framesAvailable = 0;   // fraccion de momentos que caben antes del golpe siguiente

    /** Contexto del inicio: cuanta energia nueva aparece (dB, despues frente a antes)
        en 4 bandas: graves, medios, agudos y muy agudos. Un golpe real casi siempre
        anade energia en alguna; un eco o una cola, no. */
    std::array<float, 4> onsetContrast {};
    float gapSec = 1.0f;         // tiempo desde el golpe anterior
};

struct Classification
{
    DrumClass cls = DrumClass::Perc;
    float confidence = 0.0f;
    int midiNote = 36;
    std::array<float, numDrumClasses> scores {};   // puntuacion de cada tipo (sin prioridades)
};

/**
    Clasificador ligero basado en reglas difusas sobre rasgos espectrales y de
    envolvente. Rapido y sin dependencias. El modo IA (fase 6) lo complementa.
*/
class HitClassifier
{
public:
    explicit HitClassifier (double sampleRate);

    /** samplesSincePrevious: distancia al golpe anterior (o a 0 si es el primero).
        Se usa para restar la cola del golpe anterior que aun suena. */
    HitFeatures extract (const std::vector<float>& mono, juce::int64 start, juce::int64 length,
                         juce::int64 samplesSincePrevious) const;
    Classification classify (const HitFeatures& f) const;

    /** Elige el tipo a partir de puntuaciones: los sonidos principales (kick,
        caja, palmas, hats) tienen prioridad y los demas necesitan clara ventaja. */
    static Classification decide (const std::array<float, numDrumClasses>& scores, const HitFeatures& f);

    /** Nota MIDI segun el tipo y el tono (toms, congas y bongos agudos o graves). */
    static int midiNoteFor (DrumClass cls, const HitFeatures& f);

private:
    double sampleRate;
    int fftOrder;
    int fftSize;
};

} // namespace bs
