// Aguante: repetir mucho lo mismo y mirar que no crezca la memoria, ni se caiga, ni salga un sonido roto.
//   AtmTests aguante carpeta abrir|varios|bloques|estados resultado.json...
//   AtmTests aguante carpeta seguidas|alavez audio...                   (con WAVIDI_SESIONES = una carpeta de pruebas; usan el motor)
#include "Comun.h"

struct Recursos { double memoriaMB; int asas, graficos, ventanas; };
Recursos recursosDelProceso();   // ArrastreWindows.cpp

namespace
{
juce::MemoryBlock estadoCon (const juce::File& json)
{
    juce::ValueTree t ("AudioToMidi");
    t.setProperty ("resultado", json.getFullPathName(), nullptr); t.setProperty ("audio", json.getSiblingFile ("escucha.wav").getFullPathName(), nullptr);
    t.setProperty ("audioResultado", t["audio"], nullptr);
    juce::MemoryOutputStream m; t.writeToStream (m);
    return m.getMemoryBlock();
}
void poner (Procesador& p, const juce::MemoryBlock& m) { p.setStateInformation (m.getData(), (int) m.getSize()); }
void espera (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
juce::String n1 (double x) { return juce::String (x, 1); }

/** Abrir y cerrar la ventana, y el plugin entero, muchas veces. */
void abrir (const juce::StringArray& jsons, int veces)
{
    for (const bool todo : { false, true })
    {
        Procesador fijo; fijo.prepareToPlay (44100, 512);
        poner (fijo, estadoCon (juce::File (jsons[0])));
        Recursos antes {}; double ta = 0;
        for (int i = 0; i < veces; ++i)
        {
            std::unique_ptr<Procesador> nuevo;
            if (todo) { nuevo = std::make_unique<Procesador>(); nuevo->prepareToPlay (44100, 512); poner (*nuevo, estadoCon (juce::File (jsons[i % jsons.size()]))); }
            auto& p = todo ? *nuevo : fijo;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            e->addToDesktop (0); e->setVisible (true);
            ta = juce::jmax (ta, i > 5 ? juce::Time::getMillisecondCounterHiRes() - t0 : 0.0);
            espera (15);
            if (i % 3 == 0) { p.escucha.tocar(); juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; for (int k = 0; k < 8; ++k) { b.clear(); p.processBlock (b, m); } }
            e = nullptr;
            if (i % 3 == 0) p.escucha.parar();
            if (i == veces / 3) { espera (200); antes = recursosDelProceso(); }
        }
        espera (300);
        const auto d = recursosDelProceso();
        ok (d.memoriaMB - antes.memoriaMB < 25 && d.asas - antes.asas < 20 && d.graficos - antes.graficos < 20 && d.ventanas - antes.ventanas < 10,
            juce::String (todo ? "poner y quitar el plugin " : "abrir y cerrar la ventana ") + juce::String (veces) + " veces: de " + n1 (antes.memoriaMB) + " a " + n1 (d.memoriaMB) + " MB, asas "
                + juce::String (antes.asas) + " a " + juce::String (d.asas) + ", graficos " + juce::String (antes.graficos) + " a " + juce::String (d.graficos) + ", ventanas " + juce::String (antes.ventanas) + " a " + juce::String (d.ventanas) + ". Abrir, " + n1 (ta) + " ms como mucho");
    }
}

/** Lo que cuesta tener WAVIDI puesto en varias pistas, en reposo y sonando, mientras el DAW guarda. */
void varios (const juce::StringArray& jsons)
{
    const auto vacio = recursosDelProceso();
    std::vector<std::unique_ptr<Procesador>> v;
    for (int i = 0; i < 16; ++i) { v.push_back (std::make_unique<Procesador>()); v.back()->prepareToPlay (48000, 256); }
    const auto sin = recursosDelProceso();
    for (int i = 0; i < 16; ++i) poner (*v[(size_t) i], estadoCon (juce::File (jsons[i % jsons.size()])));
    espera (1500);
    const auto con = recursosDelProceso();
    std::cout << "   16 a la vez: " << n1 ((sin.memoriaMB - vacio.memoriaMB) / 16) << " MB cada uno vacio, " << n1 ((con.memoriaMB - vacio.memoriaMB) / 16) << " MB con una conversion" << std::endl;
    const auto cuesta = [&] (int bloques, double& peor)
    {
        juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m; double suma = 0; peor = 0;
        for (int k = 0; k < bloques; ++k)
        {
            for (auto& p : v)
            {
                b.clear(); const auto t0 = juce::Time::getHighResolutionTicks();
                p->processBlock (b, m);
                const double t = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0); suma += t; peor = juce::jmax (peor, t);
            }
            juce::Thread::sleep (3);
        }
        return 100.0 * suma / (bloques * 16.0) / (256.0 / 48000.0);   // % de un nucleo por instancia
    };
    double peor = 0;
    const double quieto = cuesta (300, peor);
    std::cout << "   en reposo: " << juce::String (quieto, 3) << " % de un nucleo por instancia; el bloque mas lento, " << juce::String (peor * 1000, 3) << " ms de " << juce::String (256e3 / 48000, 2) << std::endl;
    ok (quieto < 0.5, "en reposo casi no gasta");
    for (auto& p : v) { p->mezcla = 0.5f; p->escucha.tocar(); }
    std::atomic<bool> sigue { true }; std::atomic<int> guardados { 0 };
    std::thread daw ([&] { while (sigue) for (auto& p : v) { juce::MemoryBlock m; p->getStateInformation (m); ++guardados; } });   // hay hosts que piden el estado fuera del hilo de mensajes
    juce::Thread::sleep (100);
    const double suena = cuesta (1200, peor);
    sigue = false; daw.join();
    std::cout << "   sonando y guardando a la vez (" << guardados.load() << " veces): " << juce::String (suena, 2) << " % de un nucleo por instancia; el bloque mas lento, " << juce::String (peor * 1000, 2) << " ms" << std::endl;
    ok (suena < 5.0, "16 sonando a la vez no ahogan al DAW");
    for (auto& p : v) p->escucha.parar();
    v.clear(); espera (200);
    ok (recursosDelProceso().memoriaMB - vacio.memoriaMB < 60, "al quitarlos se devuelve la memoria");
}

/** Cualquier frecuencia y tamaño de bloque, cambiando en marcha: ni ruido roto ni memoria pisada. */
void bloques (const juce::StringArray& jsons)
{
    juce::Random z (8);
    int malos = 0, bloquesHechos = 0; float maximo = 0;
    for (const auto& j : jsons)
    {
        Procesador p; poner (p, estadoCon (juce::File (j)));
        for (const double sr : { 8000.0, 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        {
            const int tope = std::array { 1, 16, 64, 511, 1024, 4096, 8192 }[(size_t) z.nextInt (7)];
            const int canales = 1 + z.nextInt (2);
            p.setPlayConfigDetails (canales, canales, sr, tope); p.prepareToPlay (sr, tope);
            p.escucha.irA (z.nextDouble() * 10.0); p.escucha.tocar();
            for (int k = 0; k < 160; ++k, ++bloquesHechos)
            {
                const int n = z.nextInt (4) == 0 ? tope : z.nextInt (tope + 1);
                juce::HeapBlock<float> hb ((size_t) (canales * (tope + 16)));   // con margen marcado: si se escribe fuera, se ve
                std::vector<float*> c; for (int i = 0; i < canales; ++i) c.push_back (hb.get() + i * (tope + 16));
                for (int i = 0; i < canales * (tope + 16); ++i) hb[i] = 0.125f;
                juce::AudioBuffer<float> b (c.data(), canales, n); juce::MidiBuffer m;
                p.processBlock (b, m);
                for (int i = 0; i < canales; ++i)
                {
                    for (int s = 0; s < n; ++s) { if (! std::isfinite (c[(size_t) i][s])) ++malos; maximo = juce::jmax (maximo, std::abs (c[(size_t) i][s])); }
                    for (int s = n; s < tope + 16; ++s) if (c[(size_t) i][s] != 0.125f) ++malos;
                }
                if (z.nextInt (12) == 0) p.mezcla = z.nextFloat();
                if (z.nextInt (20) == 0) p.escucha.irA (z.nextDouble() * 20.0);
                if (z.nextInt (30) == 0) p.oir ({ z.nextBool() ? std::set<int> { z.nextInt (4) } : std::set<int> {}, z.nextBool() ? std::set<int> { z.nextInt (4) } : std::set<int> {} });
                if (z.nextInt (40) == 0) { p.escucha.parar(); p.escucha.tocar(); }
                if (z.nextInt (10) == 0) espera (1);
            }
            p.escucha.parar(); p.releaseResources();
        }
    }
    ok (malos == 0 && maximo < 4.0f, juce::String (bloquesHechos) + " bloques de 0 a 8192 muestras entre 8 y 192 kHz: " + juce::String (malos) + " muestras rotas, maximo " + juce::String (maximo, 2));
}

/** Proyectos dañados: el DAW puede entregar cualquier cosa. */
void estados (const juce::StringArray& jsons)
{
    juce::Random z (8);
    int hechos = 0, rotas = 0; double peor = 0;
    for (const auto& j : jsons)
    {
        Procesador bueno; poner (bueno, estadoCon (juce::File (j)));
        bueno.oir ({ { 0 }, { 1 } });
        juce::MemoryBlock sano; bueno.getStateInformation (sano);
        Procesador p; p.prepareToPlay (44100, 512);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        for (int i = 0; i < 400; ++i, ++hechos)
        {
            juce::MemoryBlock m (sano);
            auto* d = static_cast<juce::uint8*> (m.getData());
            const int que = i % 4;
            if (que == 0) m.setSize ((size_t) z.nextInt ((int) sano.getSize() + 1));                                        // cortado
            else if (que == 1) for (int k = 1 + z.nextInt (12); --k >= 0;) d[z.nextInt ((int) m.getSize())] = (juce::uint8) z.nextInt (256);   // con bytes cambiados
            else if (que == 2) { m.setSize ((size_t) (1 + z.nextInt (3000))); d = static_cast<juce::uint8*> (m.getData()); for (size_t k = 0; k < m.getSize(); ++k) d[k] = (juce::uint8) z.nextInt (256); }   // ruido
            else                                                                                                          // con valores imposibles
            {
                auto t = juce::ValueTree::readFromData (m.getData(), m.getSize());
                const auto n = t.getPropertyName (z.nextInt (juce::jmax (1, t.getNumProperties())));
                const juce::var raros[] { -1.0e30, 1.0e30, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), "", "C:\\no\\existe.json", juce::String::repeatedString ("a", 5000), -7, true, juce::var (sano) };
                t.setProperty (n, raros[z.nextInt (10)], nullptr);
                juce::MemoryOutputStream s; t.writeToStream (s); m = s.getMemoryBlock();
            }
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            poner (p, m); espera (1);
            juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer mm; p.escucha.tocar();
            for (int k = 0; k < 3; ++k) { b.clear(); p.processBlock (b, mm); for (int s = 0; s < 512; ++s) rotas += ! std::isfinite (b.getSample (0, s)) || std::abs (b.getSample (0, s)) > 4.0f; }
            p.escucha.parar();
            if (p.resultado() != nullptr && i % 5 == 0) { p.midi (true); p.midi (false); }
            juce::MemoryBlock otra; p.getStateInformation (otra);
            peor = juce::jmax (peor, juce::Time::getMillisecondCounterHiRes() - t0);
        }
        poner (p, sano); espera (50);
        juce::MemoryBlock vuelta; p.getStateInformation (vuelta);
        ok (p.resultado() != nullptr && vuelta.getSize() > 0 && p.midi (true).getNumTracks() == bueno.midi (true).getNumTracks(), "tras los estados dañados, uno bueno se abre bien");
    }
    ok (rotas == 0, juce::String (hechos) + " estados dañados sin caerse y sin ruido; el que mas tardo, " + n1 (peor) + " ms");
}

/** Convertir muchas veces seguidas con el mismo plugin, y varios a la vez. */
void seguidas (const juce::StringArray& audios, int veces)
{
    Procesador p; p.prepareToPlay (44100, 512);
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); e->addToDesktop (0); e->setVisible (true);
    Recursos antes {}; std::map<juce::String, juce::MemoryBlock> primera; int distintas = 0, malas = 0;
    for (int i = 0; i < veces; ++i)
    {
        const juce::File a (audios[i % audios.size()]);
        const auto anterior = p.detectado();
        p.convertir (a);
        esperar ([&] { return ! p.conversion.activa() && (p.detectado() != anterior || p.conversion.error().isNotEmpty()); }, 300000);
        if (p.conversion.error().isNotEmpty() || p.resultado() == nullptr) { ++malas; std::cout << "   " << p.conversion.error() << std::endl; continue; }
        juce::MemoryOutputStream s; p.midi (false).writeTo (s, 1); p.midi (true).writeTo (s, 1);
        const auto h = s.getMemoryBlock();
        if (! primera.contains (a.getFileName())) primera[a.getFileName()] = h; else if (primera[a.getFileName()] != h) ++distintas;
        espera (100);
        if (i == audios.size()) antes = recursosDelProceso();
    }
    const auto d = recursosDelProceso();
    ok (malas == 0 && distintas == 0 && d.memoriaMB - antes.memoriaMB < 40 && d.asas - antes.asas < 20, juce::String (veces) + " conversiones seguidas: " + juce::String (malas) + " fallidas, " + juce::String (distintas)
        + " con otro MIDI, memoria del plugin de " + n1 (antes.memoriaMB) + " a " + n1 (d.memoriaMB) + " MB, asas " + juce::String (antes.asas) + " a " + juce::String (d.asas));
}

void alaVez (const juce::StringArray& audios)
{
    std::vector<std::unique_ptr<Procesador>> v;
    for (const auto& a : audios) { v.push_back (std::make_unique<Procesador>()); v.back()->prepareToPlay (44100, 512); v.back()->convertir (juce::File (a)); }
    const bool fin = esperar ([&] { return std::none_of (v.begin(), v.end(), [] (auto& p) { return p->conversion.activa() || (p->resultado() == nullptr && p->conversion.error().isEmpty()); }); }, 400000);
    int bien = 0; for (auto& p : v) { bien += p->resultado() != nullptr; if (p->conversion.error().isNotEmpty()) std::cout << "   " << p->conversion.error() << std::endl; }
    ok (fin && bien == (int) v.size(), juce::String (bien) + " de " + juce::String ((int) v.size()) + " conversiones a la vez terminan bien");
}
}

int pruebaAguante (const juce::File& salida, const juce::String& parte, const juce::StringArray& que)
{
    salida.createDirectory();
    if (juce::SystemStats::getEnvironmentVariable ("WAVIDI_SESIONES", {}).isEmpty()) { ok (false, "falta WAVIDI_SESIONES: aqui no se tocan las de verdad"); return 1; }
    const int veces = juce::SystemStats::getEnvironmentVariable ("VECES", "0").getIntValue();
    if (parte == "abrir") abrir (que, veces > 0 ? veces : 300);
    if (parte == "varios") varios (que);
    if (parte == "bloques") bloques (que);
    if (parte == "estados") estados (que);
    if (parte == "seguidas") seguidas (que, veces > 0 ? veces : 12);
    if (parte == "alavez") alaVez (que);
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
