#pragma once

#include "dsp/HitClassifier.h"

namespace bs
{

/**
    Clasificador de golpes con una red neuronal (perceptron de dos capas
    ocultas), entrenada fuera del plugin con decenas de miles de golpes reales
    de bateria acustica, cajas de ritmos y sintetizadores (ver
    tools/TrainClassifier.cpp y docs/DATASHEET.md). Los pesos van compilados
    dentro del plugin: funciona sin conexion y sin dependencias.

    Salidas (todas probabilidades 0..1):
      - familia: una por DrumClass (varias a la vez si suenan juntas: kick + hat)
      - "no es un golpe": eco, cola o ruido que el detector tomo por golpe
      - variante dentro de la familia (808, china, tabla, zap...)
      - origen: probabilidad de que sea electronico (frente a acustico)
    La ultima capa oculta es la "huella" del golpe: sirve para buscar el sonido
    mas parecido de la biblioteca de referencias.
*/
class NeuralClassifier
{
public:
    static constexpr int numInputs = 20 + HitFeatures::numProfileBands
                                   + HitFeatures::numTimeBands * HitFeatures::numTimeFrames + 1 + 5;

    static constexpr int notHitIndex = numDrumClasses;
    static constexpr int variantBase = numDrumClasses + 1;
    static constexpr int originIndex = variantBase + numDrumVariants;
    static constexpr int numOutputs = originIndex + 1;

    using Scores = std::array<float, numDrumClasses>;

    struct Output
    {
        Scores classes {};
        float notHit = 0.0f;
        std::array<float, numDrumVariants> variants {};   // indice = (int) DrumVariant - 1
        float electronic = 0.5f;
        std::vector<float> embedding;                    // ultima capa oculta
    };

    /** Vector de entrada (sin normalizar) a partir de los rasgos. */
    static void makeInput (const HitFeatures& f, float* out);

    /** Una red con sus pesos (la integrada o una que se esta entrenando). */
    struct Model
    {
        std::vector<int> sizes;                    // entradas, ocultas..., salidas
        std::vector<std::vector<float>> weights;   // [capa][salida * entradas + entrada]
        std::vector<std::vector<float>> biases;
        std::vector<float> mean, scale;            // normalizacion de la entrada
        float ruleWeight = 0.0f;                   // peso de las reglas al mezclar (0 = solo red)
        float knnWeight = 0.0f;                    // peso del voto de la biblioteca de referencias

        bool isValid() const   { return sizes.size() >= 2 && sizes.front() == numInputs && sizes.back() == numOutputs; }
    };

    /** La red integrada en el plugin (vacia si aun no se ha entrenado). */
    static const Model& builtIn();
    static bool isAvailable()   { return builtIn().isValid(); }

    static Output runFull (const Model& model, const float* rawInput);
    static Output analyse (const Model& model, const HitFeatures& f);
    static Output analyse (const HitFeatures& f)   { return analyse (builtIn(), f); }

    /** Solo las probabilidades de familia. */
    static Scores run (const Model& model, const float* rawInput)   { return runFull (model, rawInput).classes; }
    static Scores predict (const HitFeatures& f)                    { return analyse (f).classes; }
    static Scores predict (const Model& model, const HitFeatures& f) { return analyse (model, f).classes; }

    /** Variante mas probable de esa familia (None si ninguna llega a 0,5). */
    static DrumVariant bestVariant (const Output& o, DrumClass family);

    /** Mezcla red y reglas: media geometrica ponderada (las reglas solo matizan). */
    static Scores fuse (const Scores& net, const Scores& rules, float ruleWeight);
};

} // namespace bs
