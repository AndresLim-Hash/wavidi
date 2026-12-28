// Prueba el plugin real: conversión completa, cancelación, estado, escucha y capturas de la ventana.
#include "Comun.h"
#include "../src/Arrastre.h"
#if JUCE_WINDOWS
 #include <windows.h>
 #include <shellapi.h>
#endif

int fallos = 0;

#if JUCE_WINDOWS
// argv llega en la página de códigos ANSI y pierde los acentos: se lee la línea de comandos en Unicode.
static juce::String arg (int i) { int n = 0; auto** a = CommandLineToArgvW (GetCommandLineW(), &n); juce::String s (i < n ? a[i] : L""); LocalFree (a); return s; }
#else
static juce::StringArray argumentos;
static juce::String arg (int i) { return argumentos[i]; }
#endif

int pruebaLive (const juce::File&, const juce::File&);
int pruebaEscala (const juce::File&, const juce::File&);
int pruebaAfinacion (const juce::StringArray&);
int pruebaEdicion (const juce::File& salida, const juce::String& parte, const juce::StringArray& jsons);
int pruebaFlujo (const juce::File&, const juce::String&, const juce::File&);
int pruebaControles (const juce::File&, const juce::File&);
int pruebaAguante (const juce::File&, const juce::String&, const juce::StringArray&);
int pruebaOnda (const juce::File& salida, const juce::String& parte, const juce::File& json);
int arrastrarSobre (void*, const std::vector<std::wstring>&, const std::wstring&, int, void (*)());

#if JUCE_WINDOWS
/** El arrastre hacia el DAW no se queda colgado si el botón se suelta antes de que Windows lo empiece: AtmTests soltar archivo */
static int pruebaSoltar()
{
    const juce::File f (arg (2));
    double peor = 0;
    for (int modo = 0; modo < 2; ++modo)
    {
        int llegan = 0;
        for (int i = 0; i < 12; ++i)
        {
            bool fin = false;
            const auto t = juce::Time::getMillisecondCounterHiRes();
            (modo == 0 ? Arrastre::llevarTarde : Arrastre::llevar) (f, [&fin] { fin = true; });
            llegan += esperar ([&] { return fin; }, 5000);
            peor = juce::jmax (peor, juce::Time::getMillisecondCounterHiRes() - t);
            if (! fin) break;   // seguiría escribiendo en una variable que ya no existe
        }
        ok (llegan == 12, modo == 0 ? "12 arrastres empezados con el boton ya suelto: todos terminan solos" : "con el boton suelto no se llega a empezar, y tambien avisa");
        if (llegan != 12) std::_Exit (1);
    }
    std::cout << "lo que mas ha tardado: " << juce::roundToInt (peor) << " ms" << std::endl;
    ok (peor < 1500, "y en poco tiempo");
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

/** Suelta audios como lo hace el Explorador: AtmTests arrastre carpeta audio */
static int pruebaArrastre()
{
    const juce::File salida (arg (2)), audio (arg (3));
    salida.createDirectory();
    const auto uno = salida.getChildFile (juce::String::fromUTF8 ("Canción ñ & 100% 日本.WAV")), dos = salida.getChildFile ("segundo.wav"), texto = salida.getChildFile ("notas.txt");
    audio.copyFileTo (uno); audio.copyFileTo (dos); texto.replaceWithText ("hola");
    auto ancho = [] (const juce::File& f) { return std::wstring (f.getFullPathName().toWideCharPointer()); };

    Procesador p;
    p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto& e = dynamic_cast<Editor&> (*base);
    e.setTopLeftPosition (-4000, -4000);   // fuera de la pantalla: no molesta
    e.addToDesktop (juce::ComponentPeer::windowIsTemporary);
    e.setVisible (true);
    esperar ([] { return false; }, 300);
    auto* w = e.getWindowHandle();
    static juce::String visto; static Editor* ed; ed = &e;
    auto mirar = [] { visto = ed->letrero(); };

    ok (arrastrarSobre (w, { ancho (texto) }, L"", 1, mirar) == 0 && visto.isEmpty() && ! p.conversion.activa(), "un .txt no se acepta");
    ok (arrastrarSobre (w, { ancho (uno) }, L"", 0, mirar) > 0 && visto == "Suelta para convertir" && e.letrero().isEmpty() && ! p.conversion.activa(), "al pasar un audio por encima se avisa, y al salir se quita");
    ok (arrastrarSobre (w, { ancho (uno) }, L"", 1, mirar) > 0, "Windows suelta el audio");
    ok (esperar ([&] { return p.conversion.activa(); }, 3000) && p.ultimoAudio == uno && e.letrero().isEmpty(), "y empieza a convertir, con un nombre lleno de acentos y simbolos");
    ok (arrastrarSobre (w, { ancho (texto), ancho (dos), ancho (uno) }, L"", 1, mirar) > 0 && visto.contains ("parar") && visto.contains ("segundo.wav"), "a media conversion avisa de que la parara, y de cual cogera si son varios");
    ok (esperar ([&] { return p.ultimoAudio == dos; }, 16000) && p.conversion.activa(), "coge el primer audio valido");
    p.conversion.cancelar();
    ok (arrastrarSobre (w, {}, L"file:///" + std::wstring (juce::URL::addEscapeChars (dos.getFullPathName().replaceCharacter ('\\', '/'), false, false).toWideCharPointer()), 1, mirar) > 0, "tambien vale la ruta como texto");
    ok (esperar ([&] { return p.conversion.activa(); }, 3000) && p.ultimoAudio == dos, "y tambien convierte");
    p.conversion.cancelar();
    ok (arrastrarSobre (w, {}, L"una frase cualquiera", 1, mirar) == 0 && ! p.conversion.activa(), "un texto cualquiera no se acepta");
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

#endif

/** Escribe muchos MIDI con el exportador, para que comparar_midi.py los contraste con los de Python: AtmTests exportar carpeta resultado.json... */
static int pruebaExportar (int argc)
{
    const juce::File salida (arg (2));
    salida.createDirectory();
    juce::StringArray indice;
    auto bits = [] (double x) { juce::int64 b; std::memcpy (&b, &x, 8); return juce::String (b); };
    double ms = 0; int n = 0;
    for (int k = 3; k < argc; ++k)
    {
        const auto r = Resultado::leer (juce::File (arg (k)));
        if (r == nullptr) { ok (false, "se lee cada resultado"); continue; }
        std::vector<double> tempos { 0.0, 97.5, 140.0 };
        if (r->ritmo.paso > 0) for (double f : { 0.5, 1.0, 2.0 }) tempos.push_back (60.0 / r->ritmo.paso * f);
        for (double t : tempos)
        {
            const auto g = t > 0 ? Exportador::conTempo (r->ritmo, t, r->duracion) : r->rejilla;
            for (bool c : { false, true })
                for (double proyecto : { 0.0, 128.0, 93.7 })
                    for (int bend : { 2, 12, 48 })
                        for (int pista : { -1, 0, (int) r->pistas.size() - 1 })
                        {
                            if ((c && (proyecto > 0 || bend != 2)) || (! c && t > 0 && (proyecto > 0 || bend != 2))) continue;   // ahí no influyen
                            const auto t0 = juce::Time::getMillisecondCounterHiRes();
                            juce::MemoryOutputStream m;
                            Exportador::midi (*r, g, { c, pista, proyecto, bend }).writeTo (m, 1);
                            ms = juce::jmax (ms, juce::Time::getMillisecondCounterHiRes() - t0);
                            salida.getChildFile (juce::String (n) + ".mid").replaceWithData (m.getData(), m.getDataSize());
                            indice.add (juce::StringArray { juce::String (n++), arg (k), bits (t), juce::String ((int) c), bits (proyecto), juce::String (bend), juce::String (pista) }.joinIntoString ("|"));
                        }
        }
    }
    salida.getChildFile ("indice.txt").replaceWithText (indice.joinIntoString ("\n"));
    std::cout << n << " MIDI; el que más, " << juce::String (ms, 1) << " ms" << std::endl;
    return fallos ? 1 : 0;
}

/** Solo la ventana, con conversiones ya hechas: AtmTests ventana carpeta resultado.json [resultado.json...] */
static int pruebaVentana (int argc)
{
    const juce::File salida (arg (2));
    salida.createDirectory();
    auto espera = [] (int ms) { esperar ([] { return false; }, ms); };
    for (int k = 3; k < argc; ++k)
    {
        const juce::File json (arg (k));
        const auto n = json.getParentDirectory().getFileName();
        // El estado, tal como lo guardaba la versión 0.2.0.
        juce::ValueTree t ("AudioToMidi");
        t.setProperty ("modo", k == 3 ? "cancion" : "voz", nullptr); t.setProperty ("audio", json.getSiblingFile ("escucha.wav").getFullPathName(), nullptr);
        t.setProperty ("resultado", json.getFullPathName(), nullptr); t.setProperty ("mezcla", 0.25f, nullptr); t.setProperty ("tempo", 0.0, nullptr); t.setProperty ("bend", 12, nullptr);
        juce::MemoryOutputStream m; t.writeToStream (m);
        Procesador p;
        p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
        p.setStateInformation (m.getData(), (int) m.getDataSize());
        ok (p.resultado() != nullptr && p.bend == 12 && p.mezcla == 0.25f && ! p.ajustePendiente(), "se abre un proyecto guardado con la 0.2.0");
        if (p.resultado() == nullptr) return 1;
        std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
        auto& e = dynamic_cast<Editor&> (*base);
        if (k == 3)
        {
            // Pantallas en puntos: 4K al 300 % y al 150 %, Full HD al 100 % y al 125 %, portátil pequeño.
            bool cabe = true;
            for (auto r : { juce::Rectangle<int> (1280, 720), { 2560, 1400 }, { 1920, 1040 }, { 1536, 824 }, { 1366, 728 } })
                for (int recordado : { 0, 600, 1200, 2400, 3600 })
                {
                    const int w = Editor::anchoInicial (recordado, r), h = w * 780 / 1200;
                    cabe = cabe && w >= 600 && w <= r.getWidth() && h + 40 <= r.getHeight();
                }
            ok (cabe, "la ventana se abre entera en cualquier pantalla");
            ok (Editor::anchoInicial (0, { 1920, 1040 }) == 1200 && Editor::anchoInicial (900, { 1920, 1040 }) == 900, "y donde hay sitio, a su medida o a la recordada");
            std::cout << "   en esta pantalla: " << e.getWidth() << " x " << e.getHeight() << std::endl;
        }
        e.setSize (1200, 780);
        espera (100);
        const bool varias = p.resultado()->pistas.size() > 1;
        ok (e.vistas().enNotas() != varias, "varias pistas abren Pistas; una sola abre Notas");

        auto sinPisarse = [&]
        {
            std::vector<juce::Component*> v;
            for (auto* c : e.superficie().getChildren())
                if (c->isVisible() && c != &e.guia() && dynamic_cast<Panel*> (c) == nullptr && c->getWidth() < 1200) v.push_back (c);
            bool bien = true;
            for (size_t i = 0; i < v.size(); ++i)
            {
                if (! e.superficie().getLocalBounds().contains (v[i]->getBounds())) { bien = false; std::cout << "   fuera: " << v[i]->getBounds().toString() << "\n"; }
                for (size_t j = i + 1; j < v.size(); ++j)
                    if (v[i]->getBounds().intersects (v[j]->getBounds())) { bien = false; std::cout << "   se pisan: " << v[i]->getBounds().toString() << " y " << v[j]->getBounds().toString() << "\n"; }
            }
            return bien;
        };
        ok (sinPisarse(), "ningún control se pisa ni se sale");
        p.escucha.irA (p.resultado()->duracion * 0.31); esperar ([&] { return p.picos.completo(); }, 20000); espera (120);
        captura (e, salida.getChildFile (n + "_1.png"));
        if (varias)
        {
            e.verNotas (true, -1); espera (60); ok (sinPisarse(), "tampoco en Notas");  captura (e, salida.getChildFile (n + "_2_notas.png"));
            e.vistas().pistas.alAbrir ((int) p.resultado()->pistas.size() - 1); espera (60); captura (e, salida.getChildFile (n + "_3_ultima.png"));
            ok (e.vistas().enNotas(), "pulsar una fila la abre en Notas");
            e.verNotas (false); espera (60);
        }
        {
            const auto compases = [&] { const auto& r = p.rejilla(); return r.pulsos.empty() ? 0.0 : r.bpm(); };
            const double antes = compases();
            p.bend = 2; ok (! p.ajustePendiente(), "cambiar el bend no obliga a convertir"); p.bend = 12;
            p.tempoManual = 87.5;
            if (p.resultado()->conRitmo) ok (! p.ajustePendiente() && std::abs (compases() - 87.5) < 1e-9, "cambiar el tempo se aplica al momento");
            else                         ok (p.ajustePendiente() && compases() == antes, "en un resultado viejo, cambiar el tempo pide convertir");
            p.tempoManual = 0;
            ok (compases() == antes && ! p.ajustePendiente(), "y al volver a automático queda como estaba");
        }
        {
            const auto a = p.archivoMidi (false), b = p.archivoMidi (false), una = p.archivoMidi (true, 0);
            ok (a.existsAsFile() && a == b && una.existsAsFile(), "llevar dos veces lo mismo no duplica el archivo");
            p.bpmProyecto = 131.0; const auto c = p.archivoMidi (false); p.bpmProyecto = 0.0;
            ok (c.existsAsFile() && c != a && a.existsAsFile(), "si cambia el tempo del proyecto, se escribe otro y el ya llevado no se toca");
            std::cout << "   " << a.getFileName() << " | " << una.getFileName() << " | " << c.getFileName() << std::endl;
            a.deleteFile(); una.deleteFile(); c.deleteFile();
        }

        // Tiempo de dibujo con el audio entero a la vista, que es el peor caso.
        for (auto* v : std::initializer_list<juce::Component*> { &e.vistas().pistas, &e.vistas().rollo })
        {
            e.verNotas (v == &e.vistas().rollo, -1); espera (30);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 20; ++i) { v->repaint(); v->createComponentSnapshot (v->getLocalBounds()); }
            const double ms = (juce::Time::getMillisecondCounterHiRes() - t0) / 20.0;
            std::cout << "   dibujo completo: " << juce::String (ms, 1) << " ms" << std::endl;
            ok (ms < 33.0, "redibujar la vista entera cabe en un fotograma");
        }
        e.verNotas (! varias);
        for (int w : { 900, 1800 }) { e.setSize (w, w * 780 / 1200); espera (60); captura (e, salida.getChildFile (n + "_" + juce::String (w) + ".png")); }
        ok (p.anchoVentana == 1800, "se recuerda el tamaño de la ventana");
        e.setSize (1200, 780);

        e.visita();
        bool dentro = true;
        for (int i = 0; i < e.guia().stepCount(); ++i)
        {
            e.guia().showStep (i); espera (15);
            const auto b = e.guia().bubbleArea();
            const bool bien = e.superficie().getLocalBounds().toFloat().contains (b) && (! b.intersects (e.guia().spotArea()) || e.guia().spotArea().getHeight() > 400.0f);
            if (! bien) std::cout << "   paso " << i + 1 << ": " << e.guia().step (i).title << std::endl;
            dentro = dentro && bien;
            if (k == 3) captura (e, salida.getChildFile ("guia_" + juce::String (i + 1) + ".png"));
        }
        ok (dentro && e.guia().stepCount() >= 8, "la visita se lee entera y no tapa lo que explica");
        e.guia().stop();
        if (p.puedeEditar())
        {
            bool bien = true; int n2 = 0;
            for (int sec = 0; sec < Editor::numSecciones; ++sec)
            {
                e.editar (true); e.guiaDe (sec);
                for (int i = 0; i < e.guia().stepCount(); ++i, ++n2)
                {
                    e.guia().showStep (i); espera (15);
                    const auto b = e.guia().bubbleArea();
                    const bool cabe = e.superficie().getLocalBounds().toFloat().contains (b) && (! b.intersects (e.guia().spotArea()) || e.guia().spotArea().getHeight() > 400.0f);
                    if (! cabe) std::cout << "   editando, " << e.guia().step (i).title << std::endl;
                    bien = bien && cabe;
                    if (k == 3 && (sec == Editor::secEditar || sec == Editor::secLlevar)) captura (e, salida.getChildFile ("guia_editar_" + juce::String (sec) + "_" + juce::String (i + 1) + ".png"));
                }
                e.guia().stop();
            }
            ok (bien && n2 >= 14, "la ayuda tambien se lee entera mientras se edita");
            e.editar (false);
        }
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

/** JUCE lo dice aquí cuando mata un hilo a la fuerza, que puede corromper la memoria del DAW: nunca debe pasar. */
struct Diario final : juce::Logger
{
    Diario() { setCurrentLogger (this); }
    ~Diario() override { setCurrentLogger (nullptr); }
    void logMessage (const juce::String& m) override { if (m.contains ("killing thread")) ok (false, "JUCE ha matado un hilo a la fuerza"); }
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const Diario diario;
   #if ! JUCE_WINDOWS
    for (int i = 0; i < argc; ++i) argumentos.add (juce::String::fromUTF8 (argv[i]));
   #endif
    if (argc < 3) { std::cout << "uso: AtmTests audio carpeta [modo]\n     AtmTests ventana carpeta resultado.json [...]\n     AtmTests onda carpeta [picos|bucle|ventana|larga|fotos resultado.json]\n"; return 2; }
    if (arg (1) == "ventana") return pruebaVentana (argc);
    if (arg (1) == "live") return pruebaLive (arg (2), arg (3));
    if (arg (1) == "escala") return pruebaEscala (arg (2), arg (3));
    if (arg (1) == "exportar") return pruebaExportar (argc);
   #if JUCE_WINDOWS
    if (arg (1) == "arrastre") return pruebaArrastre();
    if (arg (1) == "soltar") return pruebaSoltar();
   #endif
    if (arg (1) == "afinacion") { juce::StringArray a; for (int i = 2; i < juce::jmax (5, argc); ++i) a.add (arg (i)); return pruebaAfinacion (a); }
    if (arg (1) == "edicion") { juce::StringArray a; for (int i = 4; i < argc; ++i) a.add (arg (i)); return pruebaEdicion (arg (2), arg (3), a); }
    if (arg (1) == "aguante") { juce::StringArray a; for (int i = 4; i < argc; ++i) a.add (arg (i)); return pruebaAguante (arg (2), arg (3), a); }
    if (arg (1) == "flujo") return pruebaFlujo (arg (2), arg (3), arg (4));
    if (arg (1) == "controles") return pruebaControles (arg (2), arg (3));
    if (arg (1) == "onda") return pruebaOnda (arg (2), arg (3), arg (3) == "fotos" ? juce::File (arg (4)) : juce::File());
    const juce::File audio (arg (1)), salida (arg (2));
    salida.createDirectory();
    juce::MemoryBlock estado;
    {
        Procesador p;
        p.setPlayConfigDetails (2, 2, 48000, 512);
        p.prepareToPlay (48000, 512);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        captura (*e, salida.getChildFile ("1_vacio.png"));
        ok (p.resultado() == nullptr, "empieza sin resultado");

        p.convertir (salida.getChildFile ("no_existe.wav"));
        ok (esperar ([&] { return ! p.conversion.activa(); }, 60000) && p.conversion.error().isNotEmpty(), "un archivo inexistente da un error legible");
        esperar ([] { return false; }, 100);
        captura (*e, salida.getChildFile ("2_error.png"));

        {
            auto& ed = dynamic_cast<Editor&> (*e);
            ok (ed.isInterestedInFileDrag ({ juce::File::getCurrentWorkingDirectory().getChildFile ("a.WAV").getFullPathName() }) && ed.isInterestedInFileDrag ({ juce::File::getCurrentWorkingDirectory().getChildFile ("a.m4a").getFullPathName() }) && ! ed.isInterestedInFileDrag ({ juce::File::getCurrentWorkingDirectory().getChildFile ("a.txt").getFullPathName() }), "acepta audios y rechaza lo demás");
            ed.fileDragEnter ({ audio.getFullPathName() }, 10, 10); captura (*e, salida.getChildFile ("2_encima.png")); ed.fileDragExit ({});
        }

        p.modo = "auto";
        p.convertir (audio);
        esperar ([&] { return p.conversion.progreso() > 0.02; }, 60000);
        captura (*e, salida.getChildFile ("3_progreso.png"));
        const auto t0 = juce::Time::getMillisecondCounter();
        p.conversion.cancelar();
        ok (juce::Time::getMillisecondCounter() - t0 < 3000 && ! p.conversion.activa(), "cancelar responde en menos de 3 s");
        ok (p.conversion.error().isEmpty(), "cancelar no deja un error");

        p.modo = argc > 3 ? argv[3] : "auto";
        p.convertir (audio);
        esperar ([&] { return p.conversion.progreso() > 0.4 || p.resultado() != nullptr; }, 600000);
        esperar ([] { return false; }, 100);
        captura (*e, salida.getChildFile ("3_progreso_2.png"));
        ok (esperar ([&] { return p.resultado() != nullptr || p.conversion.error().isNotEmpty(); }, 600000) && p.resultado() != nullptr, "conversión completa");
        if (p.resultado() == nullptr) { std::cout << p.conversion.error() << "\n"; return 1; }
        ok (p.resultado()->fiel.existsAsFile() && p.resultado()->cuantizado.existsAsFile(), "los dos MIDI existen");
        ok (p.audioResultado == audio && p.resultado()->conRitmo && p.rejilla().pulsos.size() > 4, "llegan los compases");
        esperar ([] { return false; }, 200);
        captura (*e, salida.getChildFile ("4_resultado.png"));
        e->setSize (600, 390);
        esperar ([] { return false; }, 100);
        captura (*e, salida.getChildFile ("5_minimo.png"));

        // Cancelar otro audio no debe hacer pasar las notas de este por las suyas.
        e->setSize (1200, 780);
        const auto otro = salida.getChildFile ("otro audio.wav"); audio.copyFileTo (otro);
        const auto antes = p.resultado();
        p.convertir (otro); esperar ([] { return false; }, 300); p.conversion.cancelar(); esperar ([] { return false; }, 100);
        ok (p.resultado() == antes && p.audioResultado == audio && p.ultimoAudio == otro, "tras cancelar otro audio se sabe de cuál son las notas");
        captura (*e, salida.getChildFile ("6_cancelado.png"));
        dynamic_cast<Editor&> (*e).fileDragEnter ({ otro.getFullPathName() }, 10, 10); captura (*e, salida.getChildFile ("7_encima.png")); dynamic_cast<Editor&> (*e).fileDragExit ({});

        const auto dir = p.resultado()->fiel.getParentDirectory();
        ok (dir.getChildFile ("resultado.json").existsAsFile() && dir.getChildFile ("escucha.wav").existsAsFile() && dir != audio.getParentDirectory(), "la sesión está en su propia carpeta");
        if (const auto esperado = juce::SystemStats::getEnvironmentVariable ("ATM_BPM", {}).getDoubleValue(); esperado > 0)
            ok (std::abs (p.rejilla().bpm() - esperado) < 0.01, "el tempo es el correcto");
        if (p.modo == "voz")
        {
            size_t c = 0, x = 0;
            for (const auto& n : p.resultado()->pistas[0].notas) { c += ! n.curva.empty(); x += n.exacto > 0; }
            ok (c > 0 && x == p.resultado()->pistas[0].notas.size(), "llegan la curva y el tono exacto");
        }
        p.tempoManual = 97.5; p.bend = 12;

        // Escucha: suma encima del audio de la pista; parada, la pista pasa intacta.
        juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m;
        for (int i = 0; i < 512; ++i) { b.setSample (0, i, 0.25f); b.setSample (1, i, -0.25f); }
        p.processBlock (b, m);
        ok (b.getSample (0, 100) == 0.25f && b.getSample (1, 100) == -0.25f, "en reposo el audio pasa intacto");
        for (float mz : { 0.0f, 1.0f })
        {
            p.mezcla = mz;
            p.escucha.irA (0.0); p.escucha.tocar();
            float pico = 0;
            for (int k = 0; k < 400; ++k) { b.clear(); p.processBlock (b, m); pico = juce::jmax (pico, b.getMagnitude (0, 512)); if (k % 10 == 0) juce::Thread::sleep (2); }
            p.escucha.parar();
            ok (pico > 0.01f, mz == 0.0f ? "suena el original" : "suena el MIDI");
        }
        p.getStateInformation (estado);
    }
    {
        Procesador p;
        p.setStateInformation (estado.getData(), (int) estado.getSize());
        ok (p.resultado() != nullptr && p.modo == (argc > 3 ? argv[3] : "auto"), "el proyecto se reabre con su resultado");
        ok (p.tempoManual == 97.5 && p.bend == 12, "se recuerdan el tempo a mano y el bend");
        if (juce::File viejo (juce::SystemStats::getEnvironmentVariable ("ATM_VIEJO", "C:\\no")); viejo.existsAsFile())
            { const auto r = Resultado::leer (viejo); ok (r != nullptr && ! r->pistas.empty() && ! r->pistas[0].notas.empty(), "se abre un resultado de la versión anterior"); }
        const char basura[] = "basura";
        p.setStateInformation (basura, 6);
        ok (p.resultado() != nullptr, "un estado corrupto se ignora");
        // Cerrar el plugin a media conversión no debe bloquear ni fallar.
        p.convertir (audio);
        esperar ([] { return false; }, 500);
    }
    ok (true, "cerrar a media conversión");
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
