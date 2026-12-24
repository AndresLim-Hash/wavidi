// Puente de prueba: el analizador de BeatShuffler sobre WAV, golpes en JSON y activaciones del detector en binario.
#include <juce_audio_formats/juce_audio_formats.h>
#include "dsp/DrumAnalyzer.h"
#include "dsp/OnsetNet.h"
#include <iostream>
using namespace bs;
int main (int argc, char** argv)
{
    const juce::File out { juce::String (argv[1]) };
    const juce::StringArray modes = juce::StringArray::fromTokens (argv[2], ",", "");
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    for (int i = 3; i < argc; ++i)
    {
        const juce::File f { juce::String (argv[i]) };
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr) { std::cout << "no se lee " << argv[i] << "\n"; continue; }
        auto b = std::make_shared<juce::AudioBuffer<float>> ((int) r->numChannels, (int) r->lengthInSamples);
        r->read (b.get(), 0, (int) r->lengthInSamples, 0, true, true);
        const double sr = r->sampleRate;
        std::vector<float> mono ((size_t) b->getNumSamples());
        for (int c = 0; c < b->getNumChannels(); ++c) for (int k = 0; k < b->getNumSamples(); ++k) mono[(size_t) k] += b->getSample (c, k) / (float) b->getNumChannels();
        const auto feat = OnsetNet::analyse (mono.data(), (int) mono.size(), sr);
        const auto act = OnsetNet::activations (OnsetNet::builtIn(), feat);
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("hop", feat.hop / sr);
        juce::Array<juce::var> um; for (auto t : OnsetNet::builtIn().thresholds) um.add (t);
        o->setProperty ("umbrales", um);
        for (const auto& m : modes)
        {
            Recording rec; rec.audio = b; rec.sampleRate = sr; rec.bpm = 120; rec.bars = juce::jmax (1, (int) std::ceil (b->getNumSamples() / sr / 2.0));
            AnalysisOptions op; op.separation = m == "hq" ? SeparationMode::HQ : m == "off" ? SeparationMode::Off : SeparationMode::Fast; op.continuousStems = false;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto res = DrumAnalyzer::analyze (rec, op);
            juce::Array<juce::var> a;
            for (const auto& s : res.slices)
                a.add (juce::Array<juce::var> ((double) (s.start + s.attack) / sr, (int) s.cls, s.midiNote, s.velocity, s.confidence));
            o->setProperty (m, a); o->setProperty (m + "_s", (juce::Time::getMillisecondCounterHiRes() - t0) / 1000); if (res.note.isNotEmpty()) o->setProperty (m + "_nota", res.note);
        }
        const auto base = f.getFileNameWithoutExtension();
        out.getChildFile (base + ".json").replaceWithText (juce::JSON::toString (o.get(), true));
        out.getChildFile (base + ".act").replaceWithData (act.data(), act.size() * sizeof (float));
        std::cout << base << std::endl;
    }
}
