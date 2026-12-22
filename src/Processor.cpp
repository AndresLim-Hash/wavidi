#include "Processor.h"
#include "Editor.h"
#include <thread>

static juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

//==============================================================================
std::shared_ptr<const Resultado> Resultado::leer (const juce::File& f)
{
    const auto v = juce::JSON::parse (f);
    if (! v.isObject() || ! v["pistas"].isArray())
        return nullptr;
    auto r = std::make_shared<Resultado>();
    auto archivo = [&v] (const char* k) { const auto s = v[k].toString(); return juce::File::isAbsolutePath (s) ? juce::File (s) : juce::File(); };
    r->fiel = archivo ("fiel");
    r->cuantizado = archivo ("cuantizado");
    r->escucha = archivo ("escucha");
    r->duracion = v["duracion"];
    r->bpm = v["bpm"];
    r->compas = juce::jmax (1, (int) v["compas"]);
    r->tempoDetectado = v["tempo_detectado"];
    r->tempoEstable = v["tempo_estable"];
    for (const auto& p : *v["pistas"].getArray())
    {
        PistaVista q { p["nombre"].toString(), (bool) p["bateria"], {} };
        if (const auto* a = p["notas"].getArray())
            for (const auto& n : *a)
                if (n.size() == 4)
                    q.notas.push_back ({ (double) n[0], (double) n[1], (int) n[2], (int) n[3] });
        r->pistas.push_back (std::move (q));
    }
    return r;
}

//==============================================================================
juce::File Conversion::raiz()
{
    const auto env = juce::SystemStats::getEnvironmentVariable ("AUDIOTOMIDI_HOME", {});
    return juce::File (juce::File::isAbsolutePath (env) ? env : u8 (ATM_RAIZ));
}

void Conversion::ponerError (const juce::String& s)
{
    const juce::ScopedLock l (cerrojo);
    fallo = s;
}

void Conversion::empezar (const juce::File& audio, const juce::String& modo, double bpm)
{
    cancelar();
    {
        const juce::ScopedLock l (cerrojo);
        fallo = {}; nota = {};
        mensaje = u8 ("Arrancando el motor");
    }
    valor = 0.0;
    const auto r = raiz();
    const auto python = r.getChildFile ("motor/venv/Scripts/python.exe");
    const auto guion = r.getChildFile ("motor/convertir.py");
    if (! python.existsAsFile() || ! guion.existsAsFile())
        return ponerError (u8 ("No encuentro el motor en ") + r.getFullPathName());

    entrada = audio;
    auto destino = audio.getParentDirectory().getChildFile ("MIDI");
    if (! destino.createDirectory().wasOk() || ! destino.hasWriteAccess())
        destino = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("AudioToMidi");
    destino.createDirectory();

    // Los datos de cada conversión se guardan aparte para poder reabrir el proyecto del DAW.
    const auto datos = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("AudioToMidi/sesiones");
    datos.createDirectory();
    const auto id = juce::Uuid().toString();
    json = datos.getChildFile (id + ".json");
    wav = datos.getChildFile (id + ".wav");

    orden = { python.getFullPathName(), guion.getFullPathName(), audio.getFullPathName(),
              "--salida", destino.getFullPathName(), "--modo", modo,
              "--json", json.getFullPathName(), "--escucha", wav.getFullPathName() };
    if (bpm > 0)
        orden.addArray ({ "--bpm", juce::String (bpm, 6) });
    startThread();
}

void Conversion::cancelar()
{
    // run() comprueba la señal entre lecturas y mata el proceso.
    stopThread (15000);
}

void Conversion::run()
{
    juce::ChildProcess proceso;
    if (! proceso.start (orden, juce::ChildProcess::wantStdOut))
        return ponerError (u8 ("No se pudo arrancar el motor."));

    // Un segundo hilo espera la señal de cancelar: la lectura del proceso es bloqueante.
    std::atomic<bool> leido { false };
    std::thread vigia ([&] { while (! leido && ! threadShouldExit()) juce::Thread::sleep (30); if (! leido) proceso.kill(); });

    bool bien = false;
    juce::MemoryOutputStream linea;
    char c = 0;
    while (proceso.readProcessOutput (&c, 1) == 1)
    {
        if (c != '\n') { linea.writeByte (c); continue; }
        const auto v = juce::JSON::parse (linea.toUTF8());
        linea.reset();
        const auto tipo = v["tipo"].toString();
        const juce::ScopedLock l (cerrojo);
        if (tipo == "progreso")       { valor = (double) v["valor"]; mensaje = v["texto"].toString(); }
        else if (tipo == "aviso")     nota = v["texto"].toString();
        else if (tipo == "error")     fallo = v["texto"].toString();
        else if (tipo == "resultado") bien = true;
    }
    leido = true;
    vigia.join();

    if (threadShouldExit())
    {
        json.deleteFile();
        wav.deleteFile();
        return;
    }
    if (bien)
    {
        valor = 1.0;
        juce::MessageManager::callAsync ([w = juce::WeakReference<Conversion> (this), f = json]
                                         { if (w != nullptr && w->alTerminar) w->alTerminar (f); });
    }
    else if (error().isEmpty())
        ponerError (u8 ("El motor se ha cerrado sin terminar. Detalles en %TEMP%\\AudioToMidi.log"));
}

//==============================================================================
Procesador::Procesador()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo())
                                       .withOutput ("Output", juce::AudioChannelSet::stereo()))
{
    formatos.registerBasicFormats();
    lectura.startThread();
    conversion.alTerminar = [this] (juce::File f) { cargarResultado (f); };
}

Procesador::~Procesador()
{
    conversion.cancelar();
    transporte.setSource (nullptr);
}

bool Procesador::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto s = b.getMainOutputChannelSet();
    return (s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo()) && b.getMainInputChannelSet() == s;
}

void Procesador::prepareToPlay (double sr, int bloque)
{
    temporal.setSize (3, juce::jmax (1, bloque));
    transporte.prepareToPlay (bloque, sr);
}

void Procesador::releaseResources() { transporte.releaseResources(); }

void Procesador::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals sinDenormales;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        audio.clear (c, 0, audio.getNumSamples());

    double bpm = 0.0;
    if (auto* p = getPlayHead())
        if (const auto pos = p->getPosition())
            bpm = pos->getBpm().orFallback (0.0);
    bpmProyecto = bpm;

    // El audio de la pista pasa intacto; la escucha se suma encima solo mientras suena.
    if (! transporte.isPlaying())
        return;
    const float m = mezcla.load();
    const float gOrig = juce::jmin (1.0f, 2.0f * (1.0f - m)), gMidi = juce::jmin (1.0f, 2.0f * m);
    const int canales = getTotalNumOutputChannels();
    for (int i = 0; i < audio.getNumSamples();)
    {
        const int n = juce::jmin (audio.getNumSamples() - i, temporal.getNumSamples());
        if (n <= 0)
            break;
        transporte.getNextAudioBlock ({ &temporal, 0, n });
        for (int c = 0; c < canales; ++c)
        {
            if (canales == 1)
            {
                audio.addFrom (c, i, temporal, 0, 0, n, 0.5f * gOrig);
                audio.addFrom (c, i, temporal, 1, 0, n, 0.5f * gOrig);
            }
            else if (c < 2)
                audio.addFrom (c, i, temporal, c, 0, n, gOrig);
            audio.addFrom (c, i, temporal, 2, 0, n, gMidi);
        }
        i += n;
    }
}

void Procesador::convertir (const juce::File& f)
{
    transporte.stop();
    ultimoAudio = f;
    conversion.empezar (f, modo, bpmProyecto.load());
}

void Procesador::cargarResultado (const juce::File& f)
{
    auto r = Resultado::leer (f);
    if (r == nullptr)
        return;
    transporte.stop();
    transporte.setSource (nullptr);
    fuente.reset();
    if (std::unique_ptr<juce::AudioFormatReader> lector { formatos.createReaderFor (r->escucha) })
    {
        const double sr = lector->sampleRate;
        fuente = std::make_unique<juce::AudioFormatReaderSource> (lector.release(), true);
        transporte.setSource (fuente.get(), 32768, &lectura, sr, 3);
    }
    jsonActual = f;
    actual = std::move (r);
}

void Procesador::getStateInformation (juce::MemoryBlock& destino)
{
    juce::ValueTree t ("AudioToMidi");
    t.setProperty ("modo", modo, nullptr);
    t.setProperty ("audio", ultimoAudio.getFullPathName(), nullptr);
    t.setProperty ("resultado", jsonActual.getFullPathName(), nullptr);
    t.setProperty ("mezcla", mezcla.load(), nullptr);
    juce::MemoryOutputStream s (destino, false);
    t.writeToStream (s);
}

void Procesador::setStateInformation (const void* datos, int n)
{
    const auto t = juce::ValueTree::readFromData (datos, (size_t) juce::jmax (0, n));
    if (! t.hasType ("AudioToMidi"))
        return;
    auto aplicar = [this, t]
    {
        auto archivo = [&t] (const char* k) { const auto s = t[k].toString(); return juce::File::isAbsolutePath (s) ? juce::File (s) : juce::File(); };
        modo = t.getProperty ("modo", "auto").toString();
        mezcla = juce::jlimit (0.0f, 1.0f, (float) t.getProperty ("mezcla", 0.5f));
        ultimoAudio = archivo ("audio");
        if (const auto f = archivo ("resultado"); f.existsAsFile())
            cargarResultado (f);
    };
    // Algunos hosts restauran el estado fuera del hilo de mensajes.
    if (juce::MessageManager::existsAndIsCurrentThread())
        aplicar();
    else
        juce::MessageManager::callAsync ([w = juce::WeakReference<Conversion> (&conversion), aplicar] { if (w != nullptr) aplicar(); });
}

juce::AudioProcessorEditor* Procesador::createEditor() { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Procesador(); }
