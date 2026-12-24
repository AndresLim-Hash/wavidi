#include "dsp/NeuralClassifier.h"

namespace bs
{

namespace
{
    // Pesos generados por tools/TrainClassifier.cpp
    #include "dsp/ClassifierModel.inc"

    float safeLog2 (float v, float lo) { return std::log2 (juce::jmax (lo, v)); }
}

void NeuralClassifier::makeInput (const HitFeatures& f, float* out)
{
    int i = 0;
    out[i++] = f.sub;
    out[i++] = f.low;
    out[i++] = f.lowMid;
    out[i++] = f.mid;
    out[i++] = f.high;
    out[i++] = f.air;
    out[i++] = safeLog2 (f.centroidHz / 1000.0f, 0.02f);
    out[i++] = f.flatness;
    out[i++] = f.tonality / 40.0f;
    out[i++] = safeLog2 (f.lowPeakHz / 100.0f, 0.2f);
    out[i++] = safeLog2 (f.midPeakHz / 700.0f, 0.15f);
    out[i++] = juce::jlimit (0.0f, 2.0f, f.secondPeakRatio);
    out[i++] = std::log10 (juce::jmax (0.002f, f.decaySec));
    out[i++] = std::log10 (juce::jmax (0.0005f, f.attackSec));
    out[i++] = (float) juce::jmin (f.bursts, 6) / 3.0f;
    out[i++] = f.truncated ? 1.0f : 0.0f;
    out[i++] = juce::jlimit (-60.0f, 30.0f, f.wireNoise) / 30.0f;
    out[i++] = std::log2 (juce::jlimit (0.25f, 8.0f, f.pitchDrop));
    out[i++] = safeLog2 (f.latePeakHz / 100.0f, 0.2f);
    out[i++] = f.hiTonality / 40.0f;

    for (auto p : f.profile)
        out[i++] = juce::jlimit (-60.0f, 0.0f, p) / 60.0f;

    for (auto p : f.timeProfile)
        out[i++] = p;

    out[i++] = f.framesAvailable;

    for (auto c : f.onsetContrast)
        out[i++] = c / 30.0f;
    out[i++] = std::log10 (juce::jlimit (0.001f, 4.0f, f.gapSec));
    jassert (i == numInputs);

    // Un sample raro (silencio, DC) puede dar algun rasgo no finito: la red no
    // debe recibirlo nunca.
    for (int k = 0; k < numInputs; ++k)
        if (! std::isfinite (out[k]))
            out[k] = 0.0f;
}

const NeuralClassifier::Model& NeuralClassifier::builtIn()
{
    static const Model model = []
    {
        Model m;
        if (modelLayers <= 0)
            return m;

        m.sizes.assign (modelSizes, modelSizes + modelLayers + 1);
        m.mean.assign (modelMean, modelMean + modelSizes[0]);
        m.scale.assign (modelScale, modelScale + modelSizes[0]);
        m.ruleWeight = modelRuleWeight;
        m.knnWeight = modelKnnWeight;

        const float* w = modelWeights;
        const float* b = modelBiases;
        for (int l = 0; l < modelLayers; ++l)
        {
            const int in = modelSizes[l], out = modelSizes[l + 1];
            m.weights.emplace_back (w, w + in * out);
            m.biases.emplace_back (b, b + out);
            w += in * out;
            b += out;
        }
        return m;
    }();

    return model;
}

NeuralClassifier::Output NeuralClassifier::runFull (const Model& model, const float* rawInput)
{
    Output result;
    if (! model.isValid())
        return result;

    std::vector<float> a ((size_t) model.sizes[0]);
    for (size_t i = 0; i < a.size(); ++i)
        a[i] = juce::jlimit (-8.0f, 8.0f, (rawInput[i] - model.mean[i]) * model.scale[i]);

    const int layers = (int) model.sizes.size() - 1;
    for (int l = 0; l < layers; ++l)
    {
        const int in = model.sizes[(size_t) l], out = model.sizes[(size_t) l + 1];
        std::vector<float> next ((size_t) out);
        const auto& W = model.weights[(size_t) l];
        const auto& B = model.biases[(size_t) l];

        for (int o = 0; o < out; ++o)
        {
            float s = B[(size_t) o];
            const float* row = W.data() + (size_t) o * (size_t) in;
            for (int i = 0; i < in; ++i)
                s += row[i] * a[(size_t) i];

            if (l < layers - 1)
                next[(size_t) o] = s > 0.0f ? s : 0.01f * s;          // capas ocultas: leaky ReLU
            else
                next[(size_t) o] = 1.0f / (1.0f + std::exp (-s));     // salida: probabilidad
        }

        if (l == layers - 1)
            result.embedding = a;   // la ultima capa oculta: huella del golpe

        a = std::move (next);
    }

    for (int c = 0; c < numDrumClasses; ++c)
        result.classes[(size_t) c] = a[(size_t) c];
    result.notHit = a[(size_t) notHitIndex];
    for (int v = 0; v < numDrumVariants; ++v)
        result.variants[(size_t) v] = a[(size_t) (variantBase + v)];
    result.electronic = a[(size_t) originIndex];
    return result;
}

NeuralClassifier::Output NeuralClassifier::analyse (const Model& model, const HitFeatures& f)
{
    std::array<float, numInputs> input {};
    makeInput (f, input.data());
    return runFull (model, input.data());
}

DrumVariant NeuralClassifier::bestVariant (const Output& o, DrumClass family)
{
    DrumVariant best = DrumVariant::None;
    float bestP = 0.5f;
    for (int v = 1; v < (int) DrumVariant::Count; ++v)
        if (getVariantInfo ((DrumVariant) v).family == family && o.variants[(size_t) (v - 1)] > bestP)
        {
            bestP = o.variants[(size_t) (v - 1)];
            best = (DrumVariant) v;
        }
    return best;
}
NeuralClassifier::Scores NeuralClassifier::fuse (const Scores& net, const Scores& rules, float ruleWeight)
{
    Scores out {};
    float maxRule = 0.0f;
    for (auto r : rules)
        maxRule = juce::jmax (maxRule, r);

    for (size_t c = 0; c < out.size(); ++c)
    {
        const float r = maxRule > 0.0f ? rules[c] / maxRule : 0.0f;
        out[c] = std::pow (juce::jmax (1.0e-4f, net[c]), 1.0f - ruleWeight) * std::pow (juce::jmax (1.0e-4f, r), ruleWeight);
    }

    return out;
}

} // namespace bs
