// En los inicios que da ADTOF, que familia dice la red de BeatShuffler.
#include <juce_audio_formats/juce_audio_formats.h>
#include "dsp/HitClassifier.h"
#include "dsp/NeuralClassifier.h"
#include <iostream>
using namespace bs;
int main (int argc, char** argv)
{
    const juce::File root { juce::String (argv[1]) }; juce::AudioFormatManager fm; fm.registerBasicFormats();
    for (const auto& f : root.getChildFile ("wav").findChildFiles (juce::File::findFiles, false, "*.wav"))
    {
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        juce::AudioBuffer<float> b ((int) r->numChannels, (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, true);
        const double sr = r->sampleRate; std::vector<float> m ((size_t) b.getNumSamples());
        for (int c = 0; c < b.getNumChannels(); ++c) for (size_t k = 0; k < m.size(); ++k) m[k] += b.getSample (c, (int) k) / (float) b.getNumChannels();
        juce::StringArray l; root.getChildFile ("ons/" + f.getFileNameWithoutExtension() + ".txt").readLines (l); l.removeEmptyStrings();
        std::vector<juce::int64> st;
        const int w = (int) (0.002 * sr);
        auto e = [&] (juce::int64 a) { double s = 1e-9; for (juce::int64 k = juce::jmax<juce::int64> (0, a); k < juce::jmin<juce::int64> ((juce::int64) m.size(), a + w); ++k) { const double d = k > 0 ? m[(size_t) k] - m[(size_t) k - 1] : 0; s += d * d; } return s; };
        for (const auto& x : l)
        {
            const auto t = (juce::int64) (x.getDoubleValue() * sr); juce::int64 best = t; double v = -1;
            for (auto a = t - (juce::int64) (0.02 * sr); a <= t + (juce::int64) (0.025 * sr); a += w / 4) { const double q = std::log (e (a) + 1e-7) - std::log (e (a - w) + 1e-7) + 0.3 * std::log (e (a) + 1e-7); if (v < 0 && best == t) v = -1e9; if (q > v) { v = q; best = a; } }
            st.push_back (juce::jmax<juce::int64> (0, best - (juce::int64) (0.001 * sr)));
        }
        HitClassifier hc (sr); juce::String out; const auto& model = NeuralClassifier::builtIn();
        for (size_t i = 0; i < st.size(); ++i)
        {
            const auto end = i + 1 < st.size() ? juce::jmax (st[i] + (juce::int64) (0.02 * sr), st[i + 1]) : juce::jmin<juce::int64> ((juce::int64) m.size(), st[i] + (juce::int64) sr);
            const auto h = hc.extract (m, st[i], juce::jmin<juce::int64> (end, (juce::int64) m.size()) - st[i], i ? juce::jmax<juce::int64> (1, st[i] - st[i - 1]) : st[i]);
            const auto o = NeuralClassifier::analyse (model, h);
            out << l[(int) i]; for (float s : o.classes) out << " " << juce::String (s, 4); out << " " << juce::String (o.notHit, 4) << "\n";
        }
        root.getChildFile ("nom/" + f.getFileNameWithoutExtension() + ".txt").replaceWithText (out);
    }
}
