// Carga el VST3 ya compilado como lo hace un DAW, sin tocar sus clases por dentro.
//   AtmHost cruzar nuevo.vst3 estado|resultado.json viejo.vst3...   un proyecto guardado con cada versión se abre en la nueva, y al revés
//   AtmHost vivir nuevo.vst3 resultado.json [segundos]              ocho a la vez: sonando, con ventanas que se abren y cierran, y guardando
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <iostream>
#include <thread>
#if JUCE_WINDOWS
 #include <windows.h>
 #include <shellapi.h>
#endif

namespace
{
int fallos = 0;
void ok (bool bien, const juce::String& que) { std::cout << (bien ? "[ok]   " : "[FALLO] ") << que.toRawUTF8() << std::endl; fallos += ! bien; }
void espera (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
#if JUCE_WINDOWS
juce::String arg (int i) { int n = 0; auto** a = CommandLineToArgvW (GetCommandLineW(), &n); juce::String s (i < n ? a[i] : L""); LocalFree (a); return s; }
#else
juce::StringArray argumentos;
juce::String arg (int i) { return argumentos[i]; }
#endif

/** El hilo que hace de tarjeta de sonido no puede esperar a los demás. */
void prioridad (bool si)
{
   #if JUCE_WINDOWS
    if (si) { SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); timeBeginPeriod (1); } else timeEndPeriod (1);
   #else
    juce::ignoreUnused (si);
   #endif
}

struct Anfitrion
{
    Anfitrion() { formatos.addFormat (std::make_unique<juce::VST3PluginFormat>()); }
    std::unique_ptr<juce::AudioPluginInstance> cargar (const juce::File& f, double sr = 44100, int n = 512)
    {
        juce::OwnedArray<juce::PluginDescription> d;
        juce::VST3PluginFormat v; v.findAllTypesForFile (d, f.getFullPathName());
        if (d.isEmpty()) return nullptr;
        ultimo = *d[0]; juce::String e;
        auto p = formatos.createPluginInstance (*d[0], sr, n, e);
        if (p != nullptr) { p->enableAllBuses(); p->prepareToPlay (sr, n); } else std::cout << e << std::endl;
        return p;
    }
    juce::AudioPluginFormatManager formatos;
    juce::PluginDescription ultimo;
};

/** Lo que el DAW guarda de un VST3 lleva dentro, en base 64, lo que escribe el plugin. */
juce::MemoryBlock envolver (const juce::MemoryBlock& dentro)
{
    juce::XmlElement x ("VST3PluginState");
    x.createNewChildElement ("IComponent")->addTextElement (dentro.toBase64Encoding());
    juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (x, m); return m;
}
juce::ValueTree abrirEstado (const juce::MemoryBlock& m)
{
    const auto x = juce::AudioProcessor::getXmlFromBinary (m.getData(), (int) m.getSize());
    juce::MemoryBlock b;
    if (x == nullptr || x->getChildByName ("IComponent") == nullptr || ! b.fromBase64Encoding (x->getChildByName ("IComponent")->getAllSubText())) return {};
    return juce::ValueTree::readFromData (b.getData(), b.getSize());
}
juce::MemoryBlock guardar (juce::AudioPluginInstance& p) { juce::MemoryBlock m; p.getStateInformation (m); return m; }
void sonar (juce::AudioPluginInstance& p, int bloques)
{
    juce::AudioBuffer<float> b (juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels(), 2), 512); juce::MidiBuffer m;
    for (int i = 0; i < bloques; ++i) { b.clear(); p.processBlock (b, m); }
}
/** En qué se diferencian dos proyectos. Solo mira lo que conocen los dos. */
juce::String diferencias (const juce::ValueTree& a, const juce::ValueTree& b)
{
    juce::StringArray s;
    for (int i = 0; i < a.getNumProperties(); ++i)
    {
        const auto n = a.getPropertyName (i);
        if (n.toString() == "bendUsado") continue;   // solo lo apuntaba la 0.3.0, cuando cambiar el pitch bend obligaba a convertir otra vez
        if (b.hasProperty (n) && ! (a[n] == b[n]) && a[n].toString() != b[n].toString()) s.add (n.toString() + " " + a[n].toString().substring (0, 40) + " / " + b[n].toString().substring (0, 40));
        else if (! b.hasProperty (n)) s.add ("falta " + n.toString());
    }
    return s.joinIntoString ("; ");
}
juce::MemoryBlock semilla (const juce::File& f)
{
    juce::MemoryBlock m;
    if (! f.hasFileExtension ("json")) { f.loadFileAsData (m); return m; }
    juce::ValueTree t ("AudioToMidi"); const auto audio = f.getSiblingFile ("escucha.wav").getFullPathName();
    t.setProperty ("modo", "cancion", nullptr); t.setProperty ("audio", audio, nullptr); t.setProperty ("audioResultado", audio, nullptr); t.setProperty ("resultado", f.getFullPathName(), nullptr);
    t.setProperty ("mezcla", 0.7f, nullptr); t.setProperty ("tempo", 75.0, nullptr); t.setProperty ("tempoUsado", 75.0, nullptr); t.setProperty ("bend", 12, nullptr);
    juce::MemoryOutputStream s (m, false); t.writeToStream (s); s.flush(); return m;
}

int cruzar (int argc)
{
    Anfitrion h; const auto inicial = envolver (semilla (juce::File (arg (3)))); const juce::File nuevo (arg (2));
    auto n0 = h.cargar (nuevo); if (n0 == nullptr) { ok (false, "carga la nueva"); return 1; }
    const auto id = h.ultimo.createIdentifierString(); const auto uid = h.ultimo.uniqueId;
    std::cout << "nueva: " << h.ultimo.name << " " << h.ultimo.version << " " << id << std::endl;
    for (int i = 4; i < argc; ++i)
    {
        const juce::File f (arg (i));
        auto viejo = h.cargar (f);
        if (viejo == nullptr) { ok (false, "carga " + f.getFullPathName()); continue; }
        const auto v = h.ultimo.name + " " + h.ultimo.version;
        ok (h.ultimo.uniqueId == uid, v + ": el mismo identificador, el DAW la reconoce");
        viejo->setStateInformation (inicial.getData(), (int) inicial.getSize()); espera (250); sonar (*viejo, 20);
        const auto e1 = guardar (*viejo); const auto t1 = abrirEstado (e1);
        auto p = h.cargar (nuevo); p->setStateInformation (e1.getData(), (int) e1.getSize()); espera (250);
        { std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorAndMakeActive()); ed->addToDesktop (0); ed->setTopLeftPosition (-4000, 0); ed->setVisible (true); espera (150); sonar (*p, 20); }
        const auto e2 = guardar (*p); const auto t2 = abrirEstado (e2); const auto d = diferencias (t1, t2);
        ok (t1.isValid() && t1["resultado"].toString().isNotEmpty() && t2.isValid() && d.isEmpty(), "un proyecto de " + v + " se abre en la nueva con todo lo suyo" + (d.isEmpty() ? juce::String() : ": " + d));
        // Volver atrás: la vieja abre lo que guardó la nueva.
        auto q = h.cargar (f); q->setStateInformation (e2.getData(), (int) e2.getSize()); espera (250); sonar (*q, 20);
        const auto t3 = abrirEstado (guardar (*q)); juce::ValueTree comun ("x");
        for (int k = 0; k < t1.getNumProperties(); ++k) comun.setProperty (t1.getPropertyName (k), t2[t1.getPropertyName (k)], nullptr);
        const auto d2 = diferencias (comun, t3); ok (d2.isEmpty(), "y lo guardado con la nueva se abre en " + v + (d2.isEmpty() ? juce::String() : ": " + d2));
    }
    return fallos;
}

int vivir()
{
    Anfitrion h; const juce::File f (arg (2)); const auto e = envolver (semilla (juce::File (arg (3)))); const int segundos = juce::jmax (5, arg (4).getIntValue());
    std::vector<std::unique_ptr<juce::AudioPluginInstance>> v;
    for (int i = 0; i < 8; ++i) { v.push_back (h.cargar (f, 48000, 256)); if (v.back() == nullptr) { ok (false, "carga"); return 1; } v.back()->setStateInformation (e.getData(), (int) e.getSize()); }
    espera (500);
    std::atomic<bool> sigue { true }; std::atomic<int> rotas { 0 }, tarde { 0 }, bloques { 0 }; std::atomic<double> peor { 0 };
    std::thread audio ([&]   // al ritmo de una tarjeta de sonido: 256 muestras cada 5,33 ms, con los ocho
    {
        prioridad (true);
        juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m; double toca = juce::Time::getMillisecondCounterHiRes();
        while (sigue)
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (auto& p : v) { b.clear(); p->processBlock (b, m); for (int s = 0; s < 256; ++s) rotas += ! std::isfinite (b.getSample (0, s)); }
            const double t = juce::Time::getMillisecondCounterHiRes() - t0; if (t > peor) peor = t; tarde += t > 256.0 / 48.0; ++bloques;
            toca += 256.0 / 48.0; const double falta = toca - juce::Time::getMillisecondCounterHiRes();
            if (falta > 1) juce::Thread::sleep ((int) falta); else if (falta < -50) toca = juce::Time::getMillisecondCounterHiRes();
        }
        prioridad (false);
    });
    juce::Random z (8); std::map<int, std::unique_ptr<juce::AudioProcessorEditor>> ventanas; int abiertas = 0, guardados = 0, cargados = 0;
    const auto fin = juce::Time::getMillisecondCounter() + (juce::uint32) segundos * 1000;
    while (juce::Time::getMillisecondCounter() < fin)
    {
        const int i = z.nextInt (8);
        if (ventanas.contains (i)) ventanas.erase (i);
        else { auto& w = ventanas[i]; w.reset (v[(size_t) i]->createEditorAndMakeActive()); w->addToDesktop (0); w->setTopLeftPosition (-4000, 0); w->setVisible (true); ++abiertas; }
        espera (20 + z.nextInt (60));
        if (z.nextInt (2) == 0) { guardar (*v[(size_t) z.nextInt (8)]); ++guardados; }
        if (z.nextInt (6) == 0) { v[(size_t) z.nextInt (8)]->setStateInformation (e.getData(), (int) e.getSize()); ++cargados; }
    }
    ventanas.clear(); sigue = false; audio.join();
    std::cout << "   " << segundos << " s, " << abiertas << " ventanas abiertas y cerradas, " << guardados << " guardados y " << cargados << " cargas de proyecto; " << bloques << " bloques de audio, el peor " << peor << " ms de 5.33 para los ocho juntos" << std::endl;
    ok (rotas == 0 && tarde == 0, "el audio no se corta (" + juce::String (tarde.load()) + " bloques tarde, " + juce::String (rotas.load()) + " muestras rotas)");
    v.clear(); espera (200); ok (true, "y se quitan los ocho sin caerse");
    return fallos;
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
   #if JUCE_WINDOWS
    juce::ignoreUnused (argv);
   #else
    for (int i = 0; i < argc; ++i) argumentos.add (juce::String::fromUTF8 (argv[i]));
   #endif
    if (argc < 4) { std::cout << "uso: AtmHost cruzar nuevo.vst3 resultado.json viejo.vst3...\n     AtmHost vivir nuevo.vst3 resultado.json [segundos]\n"; return 2; }
    const int r = arg (1) == "cruzar" ? cruzar (argc) : vivir();
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return r ? 1 : 0;
}
