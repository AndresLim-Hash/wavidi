// Prueba el recorrido completo: convertir viendo los pasos, comparar de oído, ordenar las pistas y volver a lo reciente.
//   AtmTests flujo carpeta oir|ventana|gestos resultado.json      AtmTests flujo carpeta convertir audio
//   AtmTests flujo carpeta recientes carpeta_con_conversiones   (con WAVIDI_SESIONES = carpeta/sesiones)
//   AtmTests flujo carpeta cancelar audio                       (con WAVIDI_SESIONES = una carpeta vacía)
//   AtmTests flujo carpeta guardar|guardar_todo resultado.json   AtmTests flujo carpeta abrir proyecto.estado
//   AtmTests flujo carpeta capturas carpeta_con_conversiones    (las de las guías; con WAVIDI_SESIONES = carpeta/sesiones)
//   AtmTests flujo carpeta sitios                                (dónde busca el motor y las guías)
//   AtmTests flujo carpeta falta|avisos resultado.json         (con WAVIDI_SESIONES = carpeta/sesiones; una canción de cinco pistas)
//   AtmTests flujo carpeta fallo audio                          (con WAVIDI_HOME = una carpeta sin motor)
#include "Comun.h"

void mandarTeclas (void* ventana, const std::string& texto);
void ponerTecla (int tecla, bool pulsada);
extern const int teclaCtrl, teclaMayus;
void fingirLive (const juce::File& audio);

namespace
{
using juce::int64;
void esperaMs (int ms) { esperar ([] { return false; }, ms); }
juce::MemoryBlock estadoCon (const juce::File& json)
{
    juce::ValueTree t ("AudioToMidi");
    t.setProperty ("resultado", json.getFullPathName(), nullptr); t.setProperty ("audio", json.getSiblingFile ("escucha.wav").getFullPathName(), nullptr);
    juce::MemoryOutputStream m; t.writeToStream (m);
    return m.getMemoryBlock();
}
juce::AudioBuffer<float> leer (const juce::File& f, int canales)
{
    const auto l = abrirAudio (f);
    if (l == nullptr) return {};
    juce::AudioBuffer<float> b (canales, (int) l->lengthInSamples);
    l->read (&b, 0, b.getNumSamples(), 0, true, true);
    return b;
}

//==============================================================================
/** Que se oiga exactamente lo que dicen S y M. */
int oir (const juce::File& json)
{
    Procesador p;
    p.setPlayConfigDetails (2, 2, 44100, 512); p.prepareToPlay (44100, 512);
    const auto e = estadoCon (json);
    p.setStateInformation (e.getData(), (int) e.getSize());
    const auto r = p.resultado();
    if (r == nullptr || r->separadas.empty() || ! r->escucha.existsAsFile()) { ok (false, "hace falta una conversion con los instrumentos separados y su audio"); return 1; }
    const auto todo = leer (r->escucha, 3);
    const int n = todo.getNumSamples(), pistas = (int) r->pistas.size();
    const double sr = abrirAudio (r->escucha)->sampleRate;
    std::map<juce::String, juce::AudioBuffer<float>> sueltas;
    for (const auto& [k, s] : r->separadas) { sueltas[k] = leer (s.archivo, 2); sueltas[k].applyGain (s.ganancia); }

    // Lo que da el bucle con esas pistas, entero y a trozos de tamaños distintos.
    auto hacer = [&] (const Oidas& o, const Resultado& actual)
    {
        Bucle b (std::unique_ptr<juce::AudioFormatReader> (new juce::AudioSubsectionReader (abrirAudio (r->escucha).release(), 0, n, true)));
        std::shared_ptr<const Sonidos> s = Escucha::preparar (*p.detectado(), actual, o, sr, [] (const juce::File& f) { return std::shared_ptr<juce::AudioFormatReader> (abrirAudio (f)); });
        b.sustituir (s, std::make_shared<const Sintesis> (*p.detectado(), sr));
        b.setNextReadPosition (b.estrenar (0, 0, 0));
        juce::AudioBuffer<float> x (3, n); juce::Random z (5);
        for (int i = 0; i < n;) { const int m = juce::jmin (n - i, 1 + z.nextInt (9000)); b.getNextAudioBlock ({ &x, i, m }); i += m; }
        return x;
    };
    auto distancia = [&] (const juce::AudioBuffer<float>& a, const std::function<float (int, int)>& f, int desde, int hasta)
    { float peor = 0; for (int c = desde; c < hasta; ++c) for (int i = 0; i < n; ++i) peor = juce::jmax (peor, std::abs (a.getSample (c, i) - f (c, i))); return peor; };

    { const auto x = hacer ({}, *r); ok (distancia (x, [&] (int c, int i) { return todo.getSample (c, i); }, 0, 3) == 0.0f, "sin S ni M sale el archivo, muestra a muestra: el original y el MIDI"); }
    { Oidas o; for (int i = 0; i < pistas; ++i) o.solas.insert (i); const auto x = hacer (o, *r); ok (distancia (x, [&] (int c, int i) { return todo.getSample (c, i); }, 0, 2) == 0.0f, "con todas solas, el original tambien es el archivo"); }
    bool solas = true, mudas = true, midi = true;
    juce::String cuales;
    for (int i = 0; i < pistas; ++i)
    {
        const auto& q = r->pistas[(size_t) i];
        auto suma = [&] (int c, int k) { float s = 0; for (const auto& j : q.separadas) s += sueltas.at (j).getSample (c, k); return s; };
        const auto a = hacer ({ { i }, {} }, *r);
        const float d = distancia (a, [&] (int c, int k) { return suma (c, k); }, 0, 2);
        solas = solas && d < 1.0e-6f && ! q.separadas.isEmpty();
        // El MIDI: solo esa pista. Se compara con el de un resultado que no tiene ninguna otra.
        auto una = *r; for (int k = 0; k < pistas; ++k) if (k != i) una.pistas[(size_t) k].notas.clear();
        const Sintesis s (una, sr);
        std::vector<float> y ((size_t) n); s.sumar (y.data(), 0, n);
        double cruzado = 0, propio = 0, ajeno = 0;
        for (int k = 0; k < n; ++k) { const double u = a.getSample (2, k), w = y[(size_t) k]; cruzado += u * w; propio += u * u; ajeno += w * w; }
        const double parecido = cruzado / juce::jmax (1.0e-12, std::sqrt (propio * ajeno));
        midi = midi && parecido > 0.999999;
        // Muda: al original se le quita, salvo que lo comparta con otra que sí suena.
        bool comparte = false; for (int k = 0; k < pistas; ++k) if (k != i) for (const auto& j : q.separadas) comparte = comparte || r->pistas[(size_t) k].separadas.contains (j);
        const auto m = hacer ({ {}, { i } }, *r);
        mudas = mudas && distancia (m, [&] (int c, int k) { return todo.getSample (c, k) - (comparte ? 0.0f : suma (c, k)); }, 0, 2) < 1.0e-6f;
        cuales << " " << q.nombre << (comparte ? " (comparte)" : "");
    }
    ok (solas, "con S suena exactamente lo separado de esa pista:" + cuales);
    ok (midi, "y en el MIDI, solo sus notas");
    ok (mudas, "con M se le quita justo eso al original, y si lo comparte con otra que suena, se queda");
    {
        // Las partes, sumadas, tienen que parecerse mucho al original: si no, S engañaría.
        double resto = 0, entero = 0;
        for (int i = 0; i < n; ++i) { float s = 0; for (const auto& [k, b] : sueltas) s += b.getSample (0, i); const float d = todo.getSample (0, i) - s; resto += d * d; entero += todo.getSample (0, i) * todo.getSample (0, i); }
        std::cout << "   lo que no va en ninguna pista: " << juce::String (10.0 * std::log10 (resto / entero), 1) << " dB respecto al original" << std::endl;
    }

    // Volumen igualado: se mide lo que de verdad sale del plugin.
    struct Medida { double original, midi; float pico; };
    auto medir = [&] (const Oidas& o)
    {
        const auto x = hacer (o, *r);
        const auto g = Igualador::calcular ({ r->escucha, p.detectado(), r, o }, [] { return false; });
        auto fuerza = [&] (int c, int cuantos, float ganancia)
        {
            juce::AudioBuffer<float> b (cuantos, n);
            for (int k = 0; k < cuantos; ++k) b.copyFrom (k, 0, x, c + k, 0, n);
            b.applyGain (ganancia);
            // La norma: trozos de 400 ms, sin contar los silencios.
            const int t = (int) (0.4 * sr); std::vector<double> v;
            for (int i = 0; i + t <= n; i += t / 4) { const float* ps[2] { b.getReadPointer (0, i), b.getReadPointer (cuantos - 1, i) }; v.push_back (Igualador::energia (ps, cuantos, t, sr) * (cuantos == 1 ? 2.0 : 1.0)); }
            auto media = [&] (double puerta) { double s = 0; int m = 0; for (double q : v) if (q > puerta) { s += q; ++m; } return m > 0 ? s / m : 0.0; };
            const double abs = std::pow (10.0, (-70.0 + 0.691) / 10.0);
            return -0.691 + 10.0 * std::log10 (juce::jmax (1.0e-12, media (juce::jmax (abs, media (abs) * 0.1))));
        };
        return Medida { fuerza (0, 2, g.original), fuerza (2, 1, g.midi), juce::jmax (x.getMagnitude (0, 0, n) * g.original, x.getMagnitude (1, 0, n) * g.original, x.getMagnitude (2, 0, n) * g.midi) };
    };
    double peor = 0; float pico = 0; juce::String lista;
    for (int i = -1; i < pistas; ++i)
    {
        const auto m = medir (i < 0 ? Oidas {} : Oidas { { i }, {} });
        lista << (i < 0 ? juce::String ("Todo") : r->pistas[(size_t) i].nombre) << " " << juce::String (m.original, 1) << "/" << juce::String (m.midi, 1) << "  ";
        peor = juce::jmax (peor, std::abs (m.original - m.midi)); pico = juce::jmax (pico, m.pico);
    }
    std::cout << "   LUFS original/MIDI: " << lista << std::endl;
    ok (peor < 1.0, "igualados, original y MIDI se llevan menos de 1 dB (" + juce::String (peor, 2) + ")");
    ok (pico <= 1.0f, "y ninguno satura (pico " + juce::String (pico, 3) + ")");

    // En marcha, como en un DAW: cambiar de uno a otro no para, no salta y no chasquea.
    for (const double salida : { 44100.0, 48000.0 })
    {
        // Un original y un MIDI que son una línea plana: cualquier escalón se ve.
        const auto f = json.getSiblingFile ("plano_" + juce::String ((int) salida) + ".wav");
        {
            juce::WavAudioFormat w; f.deleteFile();
            std::unique_ptr<juce::OutputStream> s = std::make_unique<juce::FileOutputStream> (f);
            const auto es = w.createWriterFor (s, juce::AudioFormatWriterOptions().withSampleRate (44100).withNumChannels (3).withBitsPerSample (16));
            juce::AudioBuffer<float> b (3, 44100 * 8); for (int i = 0; i < b.getNumSamples(); ++i) { b.setSample (0, i, 0.6f); b.setSample (1, i, 0.6f); b.setSample (2, i, -0.4f); }
            es->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        Procesador q; q.setPlayConfigDetails (2, 2, salida, 512); q.prepareToPlay (salida, 512);
        q.escucha.igualar (false); q.escucha.abrir (f); q.mezcla = 0.0f;
        juce::AudioBuffer<float> x (2, 512); juce::MidiBuffer mm;
        q.escucha.tocar();
        float antes = 0, salto = 0; bool llega = true; int k = 0; double pos = 0, vuelve = 0;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (const float m : { 0.0f, 1.0f, 0.0f, 0.5f, 1.0f, 0.5f, 0.0f })
        {
            q.mezcla = m;
            for (int j = 0; j < 24; ++j, ++k)
            {
                while (juce::Time::getMillisecondCounterHiRes() - t0 < k * 512e3 / salida) juce::Thread::sleep (1);
                x.clear(); q.processBlock (x, mm);
                for (int i = 0; i < 512; ++i) { const float v = x.getSample (0, i); if (k > 12) salto = juce::jmax (salto, std::abs (v - antes)); antes = v; }
                const double ahora = q.escucha.posicion(); if (k > 12) vuelve = juce::jmax (vuelve, pos - ahora); pos = ahora;
            }
            llega = llega && std::abs (antes - (0.6f * (1.0f - m) - 0.4f * m)) < 0.002f;
        }
        ok (llega && q.escucha.sonando(), juce::String (salida / 1000.0, 1) + " kHz: Original, Los dos y MIDI cambian sin parar");
        ok (salto < 0.004f && vuelve <= 0.0, "   sin chasquido (el mayor escalon, " + juce::String (salto, 4) + " de 1,0 posible) y sin moverse de sitio");
        q.escucha.abrir ({}); f.deleteFile();
    }
    {
        // S en marcha sobre la canción: sigue por donde iba y vuelve a oírse enseguida. Donde más suena: un silencio de la canción no es un corte.
        double fuerte = 1.0; float cuanto = 0; for (int i = (int) sr; i + 8 * (int) sr < n; i += (int) sr / 2) if (const float v = todo.getRMSLevel (0, i, 3 * (int) sr); v > cuanto) { cuanto = v; fuerte = i / sr; }
        p.escucha.igualar (false); p.mezcla = 0.0f; p.escucha.irA (fuerte); p.escucha.tocar();
        juce::AudioBuffer<float> x (2, 512); juce::MidiBuffer mm; int k = 0; double tarda = 0, desvio = 0; float pico2 = 0;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto suena = [&] (int bloques, bool mide)
        {
            int callados = 0; bool ya = false;
            for (int j = 0; j < bloques; ++j, ++k)
            {
                while (juce::Time::getMillisecondCounterHiRes() - t0 < k * 512e3 / 44100.0) juce::Thread::sleep (1);
                x.clear(); p.processBlock (x, mm); pico2 = juce::jmax (pico2, x.getMagnitude (0, 512));
                if (! ya) { if (x.getMagnitude (0, 512) < 1.0e-5f) ++callados; else ya = true; }
            }
            if (mide) tarda = juce::jmax (tarda, callados * 512e3 / 44100.0);
        };
        suena (60, false);
        for (int i = 0; i < pistas; ++i)
        {
            const double a = p.escucha.posicion();
            p.oir ({ {}, { i } }); suena (30, true);
            const double b = p.escucha.posicion(), debia = a + 30 * 512 / 44100.0;
            desvio = juce::jmax (desvio, std::abs (b - debia));
        }
        ok (tarda < 100.0 && desvio < 0.1 && p.escucha.sonando(), "S y M sin parar: vuelve a oirse en " + juce::String (tarda, 0) + " ms como mucho y se mueve " + juce::String (desvio * 1000.0, 0) + " ms");
        p.escucha.parar(); suena (4, false);
        x.clear(); p.processBlock (x, mm); const float callada = x.getMagnitude (0, 512);
        p.escucha.probar (r->pistas[0].notas[0], r->pistas[0].bateria); x.clear(); p.processBlock (x, mm); p.processBlock (x, mm);
        ok (callada == 0.0f && x.getMagnitude (0, 512) > 0.01f, "la nota que se toca suena con la escucha parada");
        suena (90, false); x.clear(); p.processBlock (x, mm); ok (x.getMagnitude (0, 512) == 0.0f, "y se acaba sola");
        p.escucha.tocar(); suena (20, false); p.escucha.probar (r->pistas[0].notas[0], false); p.escucha.parar(); suena (6, false); x.clear(); p.processBlock (x, mm);
        ok (x.getMagnitude (0, 512) == 0.0f, "con la escucha en marcha, no");
    }
    {
        p.oir ({ { 1 }, { 0, 2 } }); p.escucha.igualar (true); p.probarNotas = false; p.mezcla = 1.0f;
        juce::MemoryBlock g; p.getStateInformation (g);
        Procesador q; q.prepareToPlay (44100, 512); q.setStateInformation (g.getData(), (int) g.getSize());
        ok (q.loOido() == p.loOido() && q.escucha.igualando() && ! q.probarNotas && q.mezcla == 1.0f, "S, M, el volumen igualado y lo demas se guardan con el proyecto");
        Procesador v; v.setStateInformation (e.getData(), (int) e.getSize());
        ok (v.loOido() == Oidas {} && ! v.escucha.igualando(), "un proyecto de antes suena como sonaba"); Procesador nuevo; ok (nuevo.escucha.igualando(), "y uno nuevo empieza con el volumen igualado");
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

//==============================================================================
bool sinPisarse (Editor& e)
{
    std::vector<juce::Component*> v;
    for (auto* c : e.superficie().getChildren())
        if (c->isVisible() && c != &e.guia() && dynamic_cast<Panel*> (c) == nullptr && c->getWidth() < 1200) v.push_back (c);
    bool bien = true;
    for (size_t i = 0; i < v.size(); ++i)
        for (size_t j = i + 1; j < v.size(); ++j)
            if (v[i]->getBounds().intersects (v[j]->getBounds())) { bien = false; std::cout << "   se pisan: " << v[i]->getBounds().toString() << " y " << v[j]->getBounds().toString() << "\n"; }
    return bien;
}
juce::StringArray lineas (const juce::PopupMenu& m, bool soloVivas = false)
{
    juce::StringArray s;
    for (juce::PopupMenu::MenuItemIterator i (m); i.next();) if (i.getItem().text.isNotEmpty() && (! soloVivas || i.getItem().isEnabled)) s.add (i.getItem().text);
    return s;
}

int ventana (const juce::File& salida, const juce::File& json)
{
    Procesador p;
    p.setPlayConfigDetails (2, 2, 44100, 512); p.prepareToPlay (44100, 512);
    const auto est = estadoCon (json);
    p.setStateInformation (est.getData(), (int) est.getSize());
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto& e = dynamic_cast<Editor&> (*base);
    e.addToDesktop (0); e.setTopLeftPosition (-3000, 0); e.setVisible (true);
    e.setSize (1200, 780);
    auto& filas = e.vistas().pistas;
    const int n = (int) p.resultado()->pistas.size();
    ok (esperar ([&] { return p.leerOndas() == (int) p.resultado()->separadas.size(); }, 30000), "se leen las ondas de los " + juce::String ((int) p.resultado()->separadas.size()) + " instrumentos separados");
    esperaMs (100);
    p.escucha.irA (p.resultado()->duracion * 0.3); e.tramo().poner (p.resultado()->duracion * 0.2, 12.0); esperaMs (80);
    captura (e, salida.getChildFile ("1_pistas.png"), 1.5f);
    ok (sinPisarse (e) && e.textoOidas().isEmpty(), "nada se pisa y, si suena todo, no se dice nada");

    // S y M con el ratón.
    filas.oir (0, true)->triggerClick(); esperaMs (60);
    ok (p.loOido() == Oidas { { 0 }, {} } && filas.oir (0, true)->getToggleState(), "S deja sola esa pista");
    ok (e.textoOidas().contains (p.resultado()->pistas[0].nombre) && e.vistas().onda.instrumento() == p.resultado()->pistas[0].separadas[0], "se dice arriba, y la onda pasa a ser la suya: " + e.textoOidas());
    captura (e, salida.getChildFile ("2_sola.png"), 1.5f);
    filas.oir (1, true)->triggerClick(); esperaMs (40);
    ok (p.loOido().solas == std::set<int> { 1 }, "S en otra cambia a esa");
    ok (Pistas::pulsar (p.loOido(), 0, true, true).solas == std::set<int> { 0, 1 }, "y con Ctrl se suman");
    for (int i = 0; i < n; ++i) { p.oir ({ { i }, {} }); std::cout << "   " << e.textoOidas() << std::endl; }
    p.oir ({ { 1 }, {} }); filas.oir (1, true)->triggerClick(); esperaMs (40);
    ok (p.loOido() == Oidas {} && e.vistas().onda.instrumento().isEmpty(), "pulsarla otra vez lo deja como estaba");
    filas.oir (n - 1, false)->triggerClick(); esperaMs (60);
    ok (p.loOido() == Oidas { {}, { n - 1 } }, "M la calla: " + e.textoOidas());
    captura (e, salida.getChildFile ("3_muda.png"), 1.5f);
    filas.oir (n - 1, false)->triggerClick(); esperaMs (40);

    // Rendimiento de las filas con las siluetas.
    {
        e.tramo().poner (0, e.tramo().duracion); juce::Image im (juce::Image::ARGB, 1800, 1170, true); double mejor = 1e9;
        for (int k = 0; k < 12; ++k) { juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (1.5f)); const auto t = juce::Time::getMillisecondCounterHiRes(); e.paintEntireComponent (g, true); mejor = juce::jmin (mejor, juce::Time::getMillisecondCounterHiRes() - t); }
        ok (mejor < 16.0, "la ventana entera, con las ondas, se dibuja en " + juce::String (mejor, 1) + " ms");
        captura (e, salida.getChildFile ("4_todo.png"), 1.5f);
    }

    // El menú de una pista.
    const auto nombre = [&] (int i) { return p.resultado()->pistas[(size_t) i].nombre; };
    const auto l = lineas (e.menuPista (0));
    std::cout << "   menu: " << l.joinIntoString (" | ") << std::endl;
    ok (l.contains ("Unir con") && l.contains ("Quitar pista") && l[l.size() - 1].startsWith ("Transcrita con"), "el menu ofrece lo que se puede hacer y dice con que se ha transcrito");
    ok (! lineas (e.menuPista (0), true).contains ("Volver a lo detectado"), "sin cambios no hay a que volver");
    const auto antes = p.resultado();
    e.renombrar (0, juce::String::fromUTF8 ("  Guitarra de Ángel  ")); esperaMs (50);
    ok (nombre (0) == juce::String::fromUTF8 ("Guitarra de Ángel") && filas.ficha (0, false)->getTitle().startsWith (nombre (0)), "se cambia el nombre, tambien en sus fichas");
    ok (p.archivoMidi (false, 0).getFileName().contains (nombre (0)), "y en el archivo: " + p.archivoMidi (false, 0).getFileName());
    e.ordenPista (1, MenuPistas::instrumento + 9); esperaMs (30);
    ok (nombre (1) == juce::String::fromUTF8 ("Violín"), "al cambiar el instrumento, cambia tambien el nombre si nadie se lo habia puesto");
    const int notas0 = (int) antes->pistas[0].notas.size(), notas2 = (int) antes->pistas[2].notas.size();
    e.ordenPista (2, MenuPistas::unir); esperaMs (50);
    ok (p.resultado()->pistas[2].quitada && (int) p.resultado()->pistas[0].notas.size() <= notas0 + notas2 && (int) p.resultado()->pistas[0].notas.size() > notas0 && filas.fila (2).isEmpty(), "unir lleva las notas y la fila desaparece");
    captura (e, salida.getChildFile ("5_unidas.png"), 1.5f);
    ok (MenuPistas::avisoQuitar (p, 3).contains (juce::String::fromUTF8 ("menú")) && MenuPistas::avisoQuitar (p, 0).contains ("como se detect") && MenuPistas::avisoQuitar (p, 1).contains ("como se detect"),
        "al quitar una con cambios se avisa de que recuperarla no los trae: " + MenuPistas::avisoQuitar (p, 0));
    {
        const auto v = p.resultado();
        e.ordenPista (0, MenuPistas::quitar); esperaMs (50); captura (e, salida.getChildFile ("10_aviso_quitar.png"), 1.5f);
        e.ordenPista (0, MenuPistas::recuperar + 0); esperaMs (50); const auto vuelta = p.resultado();
        e.ordenPista (-1, MenuPistas::deshacer); e.ordenPista (-1, MenuPistas::deshacer); esperaMs (50);
        ok (vuelta->pistas[0].notas.size() < v->pistas[0].notas.size() && p.resultado()->pistas[0].notas == v->pistas[0].notas, "recuperar trae lo detectado, y deshacer, lo que habia");
    }
    e.ordenPista (3, MenuPistas::quitar); esperaMs (50);
    ok (p.resultado()->visibles() == n - 2 && lineas (e.menuPista (0)).contains ("Recuperar pista"), "quitar una la saca, y se puede recuperar");
    captura (e, salida.getChildFile ("6_quitada.png"), 1.5f);
    ok (p.midi (false).getNumTracks() - 1 == n - 2, "y ya no va en el MIDI");
    e.ordenPista (-1, MenuPistas::anadir + 1); esperaMs (50);
    ok ((int) p.resultado()->pistas.size() == n + 1 && nombre (n).startsWith ("Piano") && filas.fila (n).getHeight() >= 42, "una nueva sale al final: " + nombre (n));
    ok (MenuPistas::avisoQuitar (p, n).contains (Theme::u8 ("Ctrl+Z")) && ! MenuPistas::avisoQuitar (p, n).contains ("recupera"), "si la habia anadido el usuario, solo vuelve deshaciendo");
    ok (! filas.ficha (n, false)->isEnabled() && filas.ficha (0, false)->isEnabled(), "sin notas no se puede llevar");
    e.keyPressed (juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)); esperaMs (20);
    ok ((int) p.resultado()->pistas.size() == n, "Ctrl+Z la deshace");
    e.keyPressed (juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)); esperaMs (20);
    ok ((int) p.resultado()->pistas.size() == n + 1, "y Ctrl+Y la rehace");

    // Pasar notas a otra pista, desde Editar.
    e.editar (true); e.verNotas (true, 0); esperaMs (50);
    auto& rollo = e.vistas().rollo; auto& barra = e.vistas().barra;
    Eleccion s; for (int k = 0; k < 10; ++k) s.insert ({ 0, p.resultado()->pistas[0].notas[(size_t) k].id });
    rollo.elegir (s); esperaMs (20);
    std::cout << "   destinos: " << lineas (MenuPistas::destinos (p, s)).joinIntoString (" | ") << std::endl;
    barra.orden (MenuPistas::unir + n); esperaMs (40);
    ok (p.resultado()->pistas[(size_t) n].notas.size() == 10 && rollo.elegidas().empty(), "las notas elegidas pasan a la nueva, y al dejar de verse dejan de estar elegidas: " + barra.estado());
    captura (e, salida.getChildFile ("7_pasadas.png"), 1.5f);
    e.verNotas (true, -1); s.clear(); for (int k = 0; k < 5; ++k) s.insert ({ 0, p.resultado()->pistas[0].notas[(size_t) k].id });
    rollo.elegir (s); barra.orden (MenuPistas::unir + n); esperaMs (30);
    ok (rollo.elegidas().size() == 5 && rollo.elegidas().begin()->pista == n, "si se siguen viendo, siguen elegidas");
    ok (sinPisarse (e), "nada se pisa en Editar");
    e.verNotas (true, n); esperaMs (30); captura (e, salida.getChildFile ("8_nueva.png"), 1.5f);
    barra.buscarDudosas (true); ok (barra.buscando() && rollo.tecla (juce::KeyPress (juce::KeyPress::escapeKey)) && ! barra.buscando(), "Esc cierra Dudosas");
    // Quitar la que se está mirando.
    e.editar (false); e.verNotas (false); e.ordenPista (n, MenuPistas::quitar); esperaMs (30); e.verNotas (true); esperaMs (250);
    ok (e.tramo().pista == -1, "al quitar la que se miraba, se ven todas");
    // Y con todo eso, el proyecto se reabre igual.
    juce::MemoryBlock g; p.getStateInformation (g);
    {
        Procesador q; q.setStateInformation (g.getData(), (int) g.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> b2 (q.createEditor()); auto& e2 = dynamic_cast<Editor&> (*b2);
        e2.setSize (1200, 780); esperaMs (60); captura (e2, salida.getChildFile ("9_reabierto.png"), 1.5f);
        ok (q.resultado()->visibles() == p.resultado()->visibles() && e2.vistas().enNotas() == e.vistas().enNotas() && e2.tramo().pista == e.tramo().pista, "al reabrir, las pistas estan como se dejaron, y se ve lo mismo: " + juce::String (q.resultado()->visibles()) + "/" + juce::String (p.resultado()->visibles()) + " " + juce::String ((int) e2.vistas().enNotas()) + "/" + juce::String ((int) e.vistas().enNotas()) + " " + juce::String (e2.tramo().pista) + "/" + juce::String (e.tramo().pista));
    }
    while (p.deshacer()) {}
    esperaMs (50);
    ok (p.resultado() == p.detectado() && p.resultado()->visibles() == n, "deshacerlo todo devuelve lo detectado");
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

//==============================================================================
/** Una conversión de verdad, mirando la pantalla mientras tanto. */
int convertir (const juce::File& salida, const juce::File& audio)
{
    Procesador p;
    p.setPlayConfigDetails (2, 2, 44100, 512); p.prepareToPlay (44100, 512);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto& e = dynamic_cast<Editor&> (*base);
    e.setSize (1200, 780);
    p.convertir (audio);
    juce::String anterior; int fotos = 0; double atras = 0, ultimo = 0; bool ordenadas = true;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    while (p.conversion.activa() && juce::Time::getMillisecondCounterHiRes() - t0 < 280000)
    {
        esperaMs (50);
        const double v = p.conversion.progreso(); atras = juce::jmax (atras, ultimo - v); ultimo = v;
        juce::String ahora; bool espera = false;
        for (const auto& f : p.conversion.filas()) { ahora << f.id << (int) f.estado << " "; if (f.estado == Conversion::Fila::espera) espera = true; else if (espera) ordenadas = false; }
        if (ahora != anterior && p.conversion.activa()) { anterior = ahora; esperaMs (700); captura (e, salida.getChildFile ("conv_" + juce::String (++fotos).paddedLeft ('0', 2) + ".png"), 1.5f); std::cout << "   " << juce::roundToInt (v * 100) << " % " << ahora << " " << PantallaConversion::cuantoQueda (p.conversion.quedan()) << std::endl; }
    }
    esperaMs (300);
    ok (p.resultado() != nullptr && p.conversion.error().isEmpty(), "termina y se ve " + p.conversion.error());
    ok (atras <= 0.0 && ordenadas && fotos > 3, "la barra nunca va hacia atras y los pasos se hacen en el orden que se ve");
    if (p.resultado() == nullptr) return 1;
    const auto filas = p.conversion.filas(); int notas = 0, vistas = 0;
    for (const auto& f : filas) for (const auto& q : f.pistas) notas += q.second;
    for (const auto& q : p.resultado()->pistas) vistas += (int) q.notas.size();
    bool modelos = true; for (const auto& q : p.resultado()->pistas) modelos = modelos && q.modelo.isNotEmpty();
    ok (notas == vistas && std::all_of (filas.begin(), filas.end(), [] (const auto& f) { return f.estado == Conversion::Fila::hecha; }), "las notas de la tabla son las que se ven (" + juce::String (notas) + ")");
    ok (modelos && p.resultado()->equipo.isNotEmpty(), "se sabe con que se ha hecho cada pista, y en " + p.resultado()->equipo);
    esperaMs (300); captura (e, salida.getChildFile ("conv_fin.png"), 1.5f);
    std::cout << "SESION " << p.resultado()->escucha.getParentDirectory().getFullPathName() << std::endl;
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
}

namespace
{
/** Un clic de verdad sobre lo que haya en ese punto. */
void clic (juce::Component& raiz, juce::Point<int> p)
{
    auto* c = raiz.getComponentAt (p);
    if (c == nullptr) return;
    const auto q = c->getLocalPoint (&raiz, p).toFloat();
    const auto t = juce::Time::getCurrentTime();
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), q, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, t, q, t, 1, false);
    c->mouseDown (e); c->mouseUp (e);
}
juce::MemoryBlock bytesDe (const juce::MidiFile& f) { juce::MemoryOutputStream m; f.writeTo (m, 1); return m.getMemoryBlock(); }

int recientes (const juce::File& salida, const juce::File& hechas)
{
    const auto casa = Sesiones::carpeta();
    if (casa != salida.getChildFile ("sesiones")) { ok (false, "falta WAVIDI_SESIONES: aqui no se tocan las de verdad"); return 1; }
    casa.deleteRecursively(); casa.createDirectory();
    juce::File basura = salida.getChildFile ("papelera"); basura.deleteRecursively(); basura.createDirectory();
    // La de Windows, una vez: con un archivo en uso no se lleva nada, y sin él se la lleva entera.
    {
        const auto deVerdad = Sesiones::papelera;
        const auto c = casa.getChildFile ("2020-01-01 000000 prueba de WAVIDI"); c.getChildFile ("separadas").createDirectory();
        for (auto* n : { "a.txt", "resultado.json", "separadas/bajo.flac", "z.txt" }) c.getChildFile (n).replaceWithText ("prueba");
        Sesion x; x.carpeta = c;
        { juce::FileInputStream en (c.getChildFile ("separadas/bajo.flac")); ok (en.openedOk() && ! Sesiones::aPapelera (x) && c.getNumberOfChildFiles (juce::File::findFiles) == 3 && c.getChildFile ("separadas/bajo.flac").existsAsFile(), "si algo esta en uso, no se borra a medias"); }
        ok (Sesiones::aPapelera (x) && ! c.exists(), "la papelera de Windows se la lleva");
        juce::ignoreUnused (deVerdad);
    }
    Sesiones::papelera = [&] (const juce::File& f) { return f.moveFileTo (basura.getChildFile (f.getFileName())); };
    const std::pair<const char*, const char*> copias[] { { "r_cancion", "2026-12-23 144600 cancion" }, { "r_voz", "2026-12-23 144500 voz" }, { "r_piano", "2026-12-22 221000 piano nocturno" }, { "r_bateria", "2025-12-21 190200 groove 92 bpm" } };
    for (const auto& [de, a] : copias) hechas.getChildFile (de).copyDirectoryTo (casa.getChildFile (juce::String::fromUTF8 (a)));
    // Lo que puede haber de más.
    casa.getChildFile ("2026-12-23 150000 a medias").createDirectory();
    casa.getChildFile ("2026-12-23 150100 rota").createDirectory(); casa.getChildFile ("2026-12-23 150100 rota/resultado.json").replaceWithText ("{\"pistas\": [ {\"nom");
    casa.getChildFile ("2026-12-23 144500 voz/sesion.json").replaceWithText ("esto no es json");
    casa.getChildFile ("suelto.txt").replaceWithText ("hola");
    casa.getChildFile (juce::String::fromUTF8 ("otra cosa ñ")).createDirectory();

    Sesiones s; s.mirar();
    const bool leidas = esperar ([&] { return s.version() > 0 && ! s.mirando(); }, 20000);
    ok (leidas && s.lista().size() == 4, "salen las cuatro terminadas, y no las carpetas a medias, rotas o ajenas (" + juce::String ((int) s.lista().size()) + ")");
    const auto l = s.lista();
    juce::StringArray nombres; for (const auto& x : l) nombres.add (x.audio.getFileName() + " | " + Recientes::cuando (x.cuando, juce::Time (2026, 11, 23, 16, 0)) + " | " + Recientes::resumen (x) + " | " + Recientes::tamano (x.ocupa));
    std::cout << "   " << nombres.joinIntoString ("\n   ") << std::endl;
    ok (l[0].audio.getFileName() == "cancion" && l[1].audio.getFileName() == "voz" && l[3].cuando.getYear() == 2025, "la ultima, primero");
    ok (std::all_of (l.begin(), l.end(), [] (const auto& x) { return x.carpeta.getChildFile ("sesion.json").existsAsFile() && x.ocupa > 1000; }), "a las antiguas se les escribe la ficha");
    ok (Recientes::cuando (juce::Time (2026, 11, 22, 23, 59), juce::Time (2026, 11, 23, 0, 1)) == "ayer, 23:59" && Recientes::cuando (juce::Time (2025, 0, 3, 9, 5), juce::Time (2026, 11, 23, 0, 1)) == "3 ene 2025"
        && Recientes::cuando (juce::Time (2026, 2, 28, 9, 5), juce::Time (2026, 2, 30, 1, 0)) == "28 mar, 9:05", "las fechas se dicen bien, tambien con el cambio de hora");

    Procesador p; p.setPlayConfigDetails (2, 2, 44100, 512); p.prepareToPlay (44100, 512);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); auto& e = dynamic_cast<Editor&> (*base);
    e.setSize (1200, 780);
    auto& r = e.reciente();
    ok (esperar ([&] { return r.cuantas() == 4 && r.isVisible(); }, 10000), "la pantalla de inicio las ensena"); esperaMs (60);
    captura (e, salida.getChildFile ("1_inicio.png"), 1.5f); ok (sinPisarse (e), "sin pisar nada");
    clic (r, r.fila (0).getCentre() + juce::Point<int> (0, 24)); esperaMs (80);
    ok (p.resultado() != nullptr && p.carpetaActual() == l[0].carpeta && e.hoja() == Editor::Hoja::ninguna && ! r.isVisible(), "un clic abre la primera");
    ok (p.ultimoAudio.getFileName() == "cancion" && ! p.ultimoAudio.existsAsFile(), "con su nombre");

    // Se corrige, y sin guardar el proyecto del DAW se recupera.
    const auto dat = l[0].carpeta.getChildFile ("correcciones.dat");
    e.renombrar (1, "Teclas"); e.ordenPista (4, MenuPistas::quitar);
    { Eleccion x; for (int i = 0; i < 12; ++i) x.insert ({ 0, p.resultado()->pistas[0].notas[(size_t) i].id }); p.editar (Editar::mover (*p.resultado(), x, 0.0, 2)); }
    p.tempoManual = 75.0; p.bend = 12; p.apuntar();
    ok (! dat.existsAsFile() && esperar ([&] { return dat.existsAsFile(); }, 4000), "las correcciones se guardan solas un momento despues");
    esperaMs (150);
    const auto quedo = p.resultado(); const auto fiel = bytesDe (p.midi (false));
    std::cout << "   ocupan " << dat.getSize() << " bytes" << std::endl;
    e.verHoja (Editor::Hoja::recientes);
    ok (esperar ([&] { return r.cuantas() == 4 && r.dame (0).cambios == 12; }, 5000) && Recientes::cambios (r.dame (0)) == "12 con cambios" && Recientes::resumen (r.dame (0)).startsWith ("5 pistas"), "y la lista lo dice"); esperaMs (60);
    captura (e, salida.getChildFile ("2_hoja.png"), 1.5f); ok (sinPisarse (e), "sin pisar nada");
    const auto derecha = [&] (int i) { return juce::Point<int> (r.fila (i).getRight() - 20, r.fila (i).getCentreY() + 24); };
    clic (r, derecha (0)); esperaMs (50); ok (l[0].carpeta.isDirectory(), "la que esta abierta no se puede borrar");
    clic (r, r.fila (1).getCentre() + juce::Point<int> (0, 24)); esperaMs (80);
    ok (p.carpetaActual() == l[1].carpeta && p.resultado() == p.detectado() && p.tempoManual == 0.0 && p.bend == 2 && e.vistas().enNotas(), "se abre otra, sin arrastrar nada de la anterior");
    e.verHoja (Editor::Hoja::recientes); esperaMs (50);
    {
        Procesador q; q.prepareToPlay (44100, 512);
        ok (q.abrir (*Sesion::leer (l[0].carpeta)) && bytesDe (q.midi (false)) == fiel && q.resultado()->pistas[1].nombre == "Teclas" && q.resultado()->pistas[4].quitada && q.tempoManual == 75.0 && q.bend == 12, "desde otra pista vuelve tal como se dejo, byte a byte");
        ok (q.edicion().cuantas() == 12 && q.porDeshacer().isEmpty(), "con sus notas marcadas");
        // Un proyecto del DAW manda sobre lo que haya en la carpeta, y abrirlo no la toca.
        juce::MemoryBlock est; q.getStateInformation (est);
        q.restaurarTodo(); ok (q.guardado() && ! dat.existsAsFile() && Sesion::leer (l[0].carpeta)->cambios == 0, "quitar los cambios tambien se guarda");
        const auto antes = l[0].carpeta.getChildFile ("sesion.json").getLastModificationTime();
        Procesador d; d.prepareToPlay (44100, 512); d.setStateInformation (est.getData(), (int) est.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> b2 (d.createEditor()); esperaMs (1900);
        ok (bytesDe (d.midi (false)) == fiel && ! dat.existsAsFile() && l[0].carpeta.getChildFile ("sesion.json").getLastModificationTime() == antes, "un proyecto del DAW trae sus propias correcciones, y abrirlo no toca la carpeta");
        // Al dejarla: si la carpeta no tiene nada, se guardan ahí; si tiene otras, no se pisan.
        ok (d.aSalvo() && dat.existsAsFile() && d.aSalvo(), "al abrir otra, las del proyecto se guardan en su carpeta");
        { Eleccion x; x.insert ({ 0, q.resultado()->pistas[0].notas[3].id }); q.editar (Editar::mover (*q.resultado(), x, 0.0, 1)); }
        ok (q.guardado() && d.carpetaActual() == q.carpetaActual() && ! d.aSalvo() && Sesion::correcciones (l[0].carpeta).isEquivalentTo (Sesion::correcciones (*q.detectado(), *q.resultado())), "si la carpeta tiene otras, avisa y no las pisa");
    }
    // Borrar.
    ok (esperar ([&] { return r.isVisible() && r.cuantas() == 4; }, 3000), "sigue la lista");
    e.borrarSesion (l[2]);
    ok (! l[2].carpeta.exists() && basura.getChildFile (l[2].carpeta.getFileName()).isDirectory() && esperar ([&] { return r.cuantas() == 3; }, 5000), "borrar la manda a la papelera y sale de la lista");
    Sesiones::papelera = [] (const juce::File&) { return false; };
    e.borrarSesion (l[3]); esperaMs (100); captura (e, salida.getChildFile ("3_no_se_puede.png"), 1.5f);
    ok (l[3].carpeta.isDirectory() && esperar ([&] { return r.cuantas() == 3; }, 3000), "si no se puede, sigue ahi y se dice");
    { Sesion falsa; falsa.carpeta = salida; ok (! Sesiones::aPapelera (falsa), "nunca se borra una carpeta que no sea una conversion"); }
    { auto x = l[3]; x.carpeta.getChildFile ("resultado.json").replaceWithText ("roto"); e.abrirSesion (x); esperaMs (60); ok (p.carpetaActual() == l[1].carpeta, "si esta danada, no se pierde lo que habia"); }
    e.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)); esperaMs (30); ok (e.hoja() == Editor::Hoja::ninguna && e.vistas().isVisible(), "Esc cierra la hoja");
    e.verHoja (Editor::Hoja::motor); esperaMs (50); captura (e, salida.getChildFile ("4_motor.png"), 1.5f);
    ok (sinPisarse (e) && std::all_of (e.motor().dame().begin(), e.motor().dame().end(), [] (const auto& m) { return m.esta; }), "la ficha del motor encuentra todos los modelos");
    e.verHoja (Editor::Hoja::ninguna);

    // Sin permiso para escribir.
    {
        const auto c = l[1].carpeta; p.editar (Editar::borrar (*p.resultado(), { { 0, 0 } })); ok (p.guardado(), "se guarda");
        const auto f = c.getChildFile ("correcciones.dat"); f.setReadOnly (true); c.getChildFile ("sesion.json").setReadOnly (true);
        const auto estaba = f.getSize(); p.editar (Editar::borrar (*p.resultado(), { { 0, 1 }, { 0, 2 }, { 0, 3 } }));
        ok (! p.guardado() && f.getSize() == estaba, "si no se puede escribir, se sabe y no se estropea lo que habia");
        e.abrirSesion (l[0]); esperaMs (60); auto* aviso = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent()); ok (p.carpetaActual() == c && aviso != nullptr && aviso->getNumButtons() == 2, "y antes de abrir otra, avisa"); if (aviso != nullptr) captura (*aviso, salida.getChildFile ("6_aviso.png"), 1.5f);
        if (auto* m = juce::Component::getCurrentlyModalComponent()) m->exitModalState (0);
        esperaMs (60); ok (p.carpetaActual() == c && p.resultado()->pistas[0].notas.size() + 4 == p.detectado()->pistas[0].notas.size(), "cancelar no pierde nada");
        f.setReadOnly (false); c.getChildFile ("sesion.json").setReadOnly (false); p.apuntar(); ok (p.guardado(), "y en cuanto se puede, se guarda");
    }
    // Cientos.
    {
        const auto uno = l[1].resultado().loadFileAsString();
        for (int i = 0; i < 400; ++i) { const auto c = casa.getChildFile ("2024-01-01 " + juce::String (100000 + i) + " tema " + juce::String (i)); c.createDirectory(); c.getChildFile ("resultado.json").replaceWithText (uno); }
        for (int vez = 0; vez < 2; ++vez)
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes(); double peor = 0, ultimo = t0;
            e.verHoja (Editor::Hoja::recientes);
            esperar ([&] { const auto t = juce::Time::getMillisecondCounterHiRes(); peor = juce::jmax (peor, t - ultimo); ultimo = t; return r.cuantas() >= 402; }, 30000);
            std::cout << "   " << r.cuantas() << " conversiones: " << (vez == 0 ? "la primera vez " : "despues ") << juce::roundToInt (juce::Time::getMillisecondCounterHiRes() - t0) << " ms, y la ventana nunca espera mas de " << juce::roundToInt (peor) << " ms" << std::endl;
            ok (r.cuantas() >= 402 && peor < 150.0, "cientos no la atascan"); e.verHoja (Editor::Hoja::ninguna);
        }
        e.verHoja (Editor::Hoja::recientes); esperaMs (50); captura (e, salida.getChildFile ("5_cientos.png"), 1.5f);
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

/** Lo que falló en Live: escribir en los cuadros, los clics con Ctrl o Mayús y las explicaciones que se quedaban. */
int gestos (const juce::File& salida, const juce::File& json)
{
    Procesador p;
    p.setPlayConfigDetails (2, 2, 44100, 512); p.prepareToPlay (44100, 512);
    const auto est = estadoCon (json);
    p.setStateInformation (est.getData(), (int) est.getSize());
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto& e = dynamic_cast<Editor&> (*base);
    e.addToDesktop (0); e.setTopLeftPosition (-3000, 0); e.setVisible (true);
    e.setSize (1200, 780); esperaMs (100);
    using K = juce::KeyPress; using M = juce::ModifierKeys;
    const auto nombre = [&] { return p.resultado()->pistas[0].nombre; };
    const auto cuadro = [] { return dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent()); };
    const auto cerrado = [&] { return esperar ([&] { return cuadro() == nullptr; }, 1500); };

    // Cuadros: se escribe nada más abrirlos, y Intro y Esc los atiende el campo.
    const auto antes = nombre();
    e.ordenPista (0, MenuPistas::nombre); esperaMs (150);
    auto* d = cuadro(); ok (d != nullptr, "se abre el cuadro del nombre");
    if (d == nullptr) return 1;
    auto* campo = d->getTextEditor ("texto");
    ok (juce::Component::getCurrentlyFocusedComponent() == campo && campo->getHighlightedText() == antes, "se abre con el campo listo y el nombre elegido");
    captura (*d, salida.getChildFile ("1_nombre.png"), 1.5f);
    mandarTeclas (d->getWindowHandle(), "Lead 2"); esperaMs (80);
    ok (campo->getText() == "Lead 2", "lo que se escribe sustituye al nombre: " + campo->getText());
    ok (campo->keyPressed (K (K::returnKey, M(), '\r')) && cerrado(), "Intro lo atiende el campo y lo cierra");
    ok (nombre() == "Lead 2", "y la pista se llama asi");
    e.ordenPista (0, MenuPistas::nombre); esperaMs (150);
    if ((d = cuadro()) != nullptr) { mandarTeclas (d->getWindowHandle(), "Otro\r"); ok (cerrado() && nombre() == "Otro", "tambien con mensajes de Windows, de una vez"); }
    e.ordenPista (0, MenuPistas::nombre); esperaMs (150);
    if ((d = cuadro()) != nullptr) { mandarTeclas (d->getWindowHandle(), "No"); esperaMs (60); ok (d->getTextEditor ("texto")->keyPressed (K (K::escapeKey, M(), 27)) && cerrado() && nombre() == "Otro", "Esc lo cierra sin cambiar nada"); }
    e.pedirTempo(); esperaMs (150);
    if ((d = cuadro()) != nullptr) { mandarTeclas (d->getWindowHandle(), "a98,5\r"); const bool c = cerrado(); ok (c && std::abs (p.tempoManual - 98.5) < 1.0e-9, "el tempo se escribe igual, y solo admite numeros: " + juce::String (p.tempoManual)); }
    e.ordenPista (0, MenuPistas::nombre); esperaMs (150);
    if ((d = cuadro()) != nullptr) { d->getButton (0)->triggerClick(); ok (cerrado(), "y los botones siguen funcionando"); }

    // Clics con Ctrl o Mayús, aunque la tecla ya esté suelta cuando se atienden.
    auto& filas = e.vistas().pistas;
    const auto pulsa = [&] (int pista, int mods, int tecla)
    {
       #if ! JUCE_WINDOWS
        mods |= tecla == teclaCtrl ? (int) M::commandModifier : tecla == teclaMayus ? (int) M::shiftModifier : 0;   // lo de soltarla antes es cosa de Windows
       #endif
        auto* b = filas.oir (pista, true); const auto t = juce::Time::getCurrentTime(); const auto q = b->getLocalBounds().getCentre().toFloat();
        const auto suceso = [&] (int m) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), q, M (m), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, b, b, t, q, t, 1, false); };
        juce::MouseListener& raton = *b; ponerTecla (tecla, true); raton.mouseDown (suceso (M::leftButtonModifier | mods)); ponerTecla (tecla, false);
        b->triggerClick(); esperaMs (60);
    };
    using Solas = std::set<int>;
    p.oir ({}); pulsa (0, 0, 0); ok (p.loOido().solas == Solas { 0 }, "S sola");
    pulsa (1, 0, 0); ok (p.loOido().solas == Solas { 1 }, "otra S cambia a esa");
    pulsa (0, M::commandModifier, 0); ok (p.loOido().solas == Solas { 0, 1 }, "con Ctrl se suma");
    pulsa (2, 0, teclaCtrl); ok (p.loOido().solas == Solas { 0, 1, 2 }, "con Ctrl ya suelto al atenderla, tambien");
    pulsa (3, 0, teclaMayus); ok (p.loOido().solas == Solas { 0, 1, 2, 3 }, "y con Mayus");
    pulsa (4, 0, 0); ok (p.loOido().solas == Solas { 4 }, "el siguiente clic normal no arrastra el Ctrl de antes"); p.oir ({});

    e.editar (true); e.verNotas (true, 0); esperaMs (60);
    {
        auto& rollo = e.vistas().rollo; const auto& notas = p.resultado()->pistas[0].notas;
        std::vector<int> cuales;
        const auto donde = [&] (int k) { return rollo.caja (notas[(size_t) k]).getCentre(); };
        const auto pica = [&] (int k, int tecla)
        {
            int mods = M::leftButtonModifier;
           #if ! JUCE_WINDOWS
            mods |= tecla == teclaMayus ? (int) M::shiftModifier : 0;
           #endif
            const auto q = donde (k); const auto t = juce::Time::getCurrentTime();
            const juce::MouseEvent s (juce::Desktop::getInstance().getMainMouseSource(), q, M (mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &rollo, &rollo, t, q, t, 1, false);
            ponerTecla (tecla, true); rollo.mouseDown (s); ponerTecla (tecla, false); rollo.mouseUp (s); esperaMs (20);
        };
        // Tres que se vean y no tengan otra encima.
        for (int k = 0; k < (int) notas.size() && cuales.size() < 3; ++k)
            if (rollo.getLocalBounds().toFloat().withTrimmedLeft ((float) rollo.margen()).reduced (4.0f).contains (donde (k)))
            {
                rollo.elegir ({}); pica (k, 0);
                if (rollo.elegidas() == Eleccion { { 0, notas[(size_t) k].id } }) cuales.push_back (k);
            }
        ok (cuales.size() == 3, "hay tres notas a la vista para pulsarlas");
        if (cuales.size() == 3)
        {
            pica (cuales[0], 0); pica (cuales[1], 0); ok (rollo.elegidas().size() == 1, "un clic elige una nota");
            pica (cuales[2], teclaMayus); ok (rollo.elegidas().size() == 2, "con Mayus, ya suelta al atenderlo, se anade otra");
            pica (cuales[2], teclaMayus); ok (rollo.elegidas().size() == 1, "y otra vez la quita");
        }
    }

    // Las explicaciones, solo con el ratón encima de verdad.
    {
        auto* f = filas.ficha (0, false); const auto r = f->getScreenBounds().toFloat();
        ok (Editor::Ayudas::encima (*f, r.getCentre()) && ! Editor::Ayudas::encima (*f, r.getTopRight() + juce::Point<float> (300.0f, -200.0f)), "una explicacion solo sale con el raton encima, no despues de llevarse el MIDI fuera");
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

/** Las imágenes de docs/manual, con el sitio de cada control en controles.json para poner las marcas numeradas encima. */
int capturas (const juce::File& salida, const juce::File& hechas)
{
    const auto casa = Sesiones::carpeta();
    if (casa != salida.getChildFile ("sesiones")) { ok (false, "falta WAVIDI_SESIONES: aqui no se tocan las de verdad"); return 1; }
    casa.deleteRecursively(); casa.createDirectory();
    const std::pair<const char*, const char*> copias[] { { "r_cancion", "2026-12-23 184600 Maqueta 3" }, { "r_voz", "2026-12-23 171500 Voz estribillo" }, { "r_piano", "2026-12-22 221000 Piano nocturno" }, { "r_bateria", "2026-12-21 190200 Groove 92" } };
    for (const auto& [de, a] : copias) hechas.getChildFile (de).copyDirectoryTo (casa.getChildFile (a));
    Sesiones s; s.mirar();
    if (! esperar ([&] { return s.version() > 0 && ! s.mirando(); }, 20000) || s.lista().size() != 4) { ok (false, "faltan conversiones"); return 1; }
    const auto l = s.lista();
    Procesador p; p.setPlayConfigDetails (2, 2, 44100, 512); p.prepareToPlay (44100, 512);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); auto& e = dynamic_cast<Editor&> (*base);
    e.addToDesktop (0); e.setTopLeftPosition (-3000, 0); e.setVisible (true); e.setSize (1200, 780);
    const auto foto = [&] (const char* n) { fingirLive (l[1].carpeta.getChildFile ("escucha.wav")); esperaMs (400); captura (e, salida.getChildFile (juce::String (n) + ".png"), 1.5f); };
    juce::DynamicObject::Ptr todo (new juce::DynamicObject());
    const auto apunta = [&] (const juce::String& vista, const juce::Component& de, juce::Point<int> desde)
    {
        for (auto* c : de.getChildren())
        {
            auto* b = dynamic_cast<const juce::Button*> (c);
            const auto n = b != nullptr && b->getButtonText().isNotEmpty() ? b->getButtonText() : c->getTitle().isNotEmpty() ? c->getTitle() : c->getName();
            if (! c->isVisible() || n.isEmpty()) continue;
            const auto r = c->getBounds() + desde;
            todo->setProperty (juce::Identifier ((vista + "." + n).replaceCharacters (" ", "_")), juce::Array<juce::var> { r.getX(), r.getY(), r.getWidth(), r.getHeight() });
        }
    };
    ok (esperar ([&] { return e.reciente().cuantas() == 4 && e.reciente().isVisible(); }, 10000), "la pantalla de inicio");
    foto ("inicio");

    // Con el audio en su sitio, como lo tendría quien lo acaba de convertir.
    const auto abre = [&] (const Sesion& x, const char* n) { const auto f = salida.getChildFile (n); x.carpeta.getChildFile ("escucha.wav").copyFileTo (f); e.abrirSesion (x); p.ultimoAudio = p.audioResultado = f; };
    abre (l[0], "Maqueta 3.wav"); auto& v = e.vistas(); auto& t = e.tramo();
    esperar ([&] { return p.leerOndas() >= (int) p.detectado()->separadas.size(); }, 20000); esperaMs (200);
    t.poner (0.0, 13.0); p.escucha.irA (3.2);
    foto ("pistas"); apunta ("p", e.superficie(), {}); apunta ("f", v.pistas, v.getPosition() + v.pistas.getPosition());
    p.escucha.marcar ({ 4.8, 8.0 }); t.region = p.escucha.region(); v.regionNueva(); p.oir ({ { 0 }, {} }); e.verNotas (false);
    foto ("solo"); p.escucha.marcar ({}); t.region = {}; v.regionNueva(); p.oir ({});
    e.verHoja (Editor::Hoja::recientes); foto ("recientes");
    e.verHoja (Editor::Hoja::motor); foto ("motor"); e.verHoja (Editor::Hoja::ninguna);
    e.verNotas (true, -1); t.poner (0.0, 10.0); foto ("notas");
    const int bateria = (int) p.resultado()->pistas.size() - 1; e.verNotas (true, bateria); t.poner (0.0, 6.4); foto ("bateria");
    e.verNotas (true, bateria - 1); e.editar (true); t.poner (0.0, 4.0); v.barra.buscarDudosas (true); v.barra.cortas.poner (120); v.barra.cortas.alMover (120); foto ("dudosas"); v.barra.buscarDudosas (false); e.editar (false);
    e.verNotas (true, 0); e.editar (true); t.poner (0.0, 13.0); foto ("escala"); v.barra.verEscala (true); foto ("escala"); ok (v.barra.enEscala(), "la escala"); v.barra.verEscala (false); e.editar (false);

    abre (l[1], "Voz estribillo.wav"); esperar ([&] { return p.picos.completo(); }, 10000);
    e.verNotas (true, 0); t.poner (9.0, 5.0); foto ("voz");
    e.editar (true); esperaMs (60);
    const auto& notas = p.resultado()->pistas[0].notas;
    const auto n = std::max_element (notas.begin(), notas.end(), [] (const auto& a, const auto& b) { const auto w = [] (const auto& x) { return x.inicio > 9.5 && x.fin < 13.5 ? x.fin - x.inicio : 0.0; }; return w (a) < w (b); });
    v.rollo.elegir ({ { 0, n->id } }); foto ("editar"); apunta ("e", v.barra, v.getPosition() + v.barra.getPosition());
    p.editar (Editar::mover (*p.resultado(), { { 0, n->id } }, 0.0, 2)); e.verNotas (true, 0); e.editar (true); v.rollo.elegir ({ { 0, n->id } }); foto ("movida");
    ok (salida.getChildFile ("controles.json").replaceWithText (juce::JSON::toString (juce::var (todo.get()))), "el sitio de cada control");
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

int fallo (const juce::File& salida, const juce::File& audio)
{
    Procesador p; p.prepareToPlay (44100, 512);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); auto& e = dynamic_cast<Editor&> (*base);
    e.setSize (1200, 780);
    p.convertir (audio); esperar ([&] { return ! p.conversion.activa(); }, 20000); esperaMs (100);
    std::cout << "   " << p.conversion.error() << std::endl;
    captura (e, salida.getChildFile ("fallo.png"), 1.5f);
    ok (p.conversion.error().isNotEmpty() && p.resultado() == nullptr && sinPisarse (e), "si algo falla, se dice y se puede reintentar");
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
int cancelar (const juce::File& salida, const juce::File& audio)
{
    Procesador p; p.prepareToPlay (44100, 512);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); auto& e = dynamic_cast<Editor&> (*base); e.setSize (1200, 780);
    const auto solo = juce::SystemStats::getEnvironmentVariable ("PASO", {});
    for (const juce::String paso : { "preparar", "separar", "guitarra", "otro", "bajo" })
    {
        if (solo.isNotEmpty() && paso != solo) continue;
        p.convertir (audio);
        const bool llega = esperar ([&] { if (! p.conversion.activa()) return true; for (const auto& f : p.conversion.filas()) if (f.id == paso && f.estado == Conversion::Fila::ahora) return true; return false; }, 280000) && p.conversion.activa();   // con la tarjeta ocupada por otro programa, cada paso tarda minutos
        if (! llega) std::cout << "   no ha llegado a " << paso << ": " << p.conversion.error() << std::endl;
        esperaMs (400);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        p.conversion.cancelar();
        const bool para = esperar ([&] { return ! p.conversion.activa(); }, 5000);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0; esperaMs (300);
        ok (llega && para && p.conversion.error().isEmpty() && p.resultado() == nullptr && Sesiones::carpeta().getNumberOfChildFiles (juce::File::findDirectories) == 0 && e.hoja() == Editor::Hoja::ninguna,
            "cancelar en " + paso + " para en " + juce::String (juce::roundToInt (ms)) + " ms y no deja nada");
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    juce::ignoreUnused (salida);
    return fallos ? 1 : 0;
}

//==============================================================================
/** El proyecto del DAW pide una conversión que ya no está, o que ha cambiado de sitio. */
int falta (const juce::File& salida, const juce::File& json)
{
    const auto casa = Sesiones::carpeta();
    if (casa != salida.getChildFile ("sesiones")) { ok (false, "falta WAVIDI_SESIONES: aqui no se tocan las de verdad"); return 1; }
    casa.deleteRecursively(); casa.createDirectory();
    const auto suya = casa.getChildFile ("2026-12-23 174355 cancion"), lejos = salida.getChildFile ("apartada"), audio = salida.getChildFile ("cancion.wav"), otro = salida.getChildFile ("otro.wav");
    lejos.deleteRecursively(); json.getParentDirectory().copyDirectoryTo (suya);
    json.getSiblingFile ("escucha.wav").copyFileTo (audio); audio.copyFileTo (otro);
    // Las rutas de dentro son las de otro ordenador, y el audio, los MIDI y los instrumentos están al lado.
    {
        auto v = juce::JSON::parse (json); auto* o = v.getDynamicObject();
        o->setProperty ("escucha", "C:\\Users\\Otra persona\\Documents\\sesiones\\x\\escucha.wav");
        suya.getChildFile ("fiel.mid").replaceWithText ("MThd"); o->setProperty ("fiel", "/Users/otra/sesiones/x/fiel.mid"); o->setProperty ("cuantizado", "C:\\no esta\\nada.mid");
        suya.getChildFile ("resultado.json").replaceWithText (juce::JSON::toString (v, true));
    }
    const auto poner = [] (Procesador& p, const juce::MemoryBlock& m) { p.setPlayConfigDetails (2, 2, 44100, 512); p.setStateInformation (m.getData(), (int) m.getSize()); esperaMs (60); };
    const auto sacar = [] (Procesador& p) { juce::MemoryBlock m; p.getStateInformation (m); return m; };
    const auto arbol = [] (const juce::MemoryBlock& m) { return juce::ValueTree::readFromData (m.getData(), m.getSize()); };
    const auto con = [&] (juce::ValueTree t, const char* k, const juce::var& v) { t.setProperty (k, v, nullptr); juce::MemoryOutputStream m; t.writeToStream (m); return m.getMemoryBlock(); };

    // Un proyecto con de todo: notas movidas, una pista con otro nombre, otra quitada, una nueva con notas, una sola y una región.
    juce::MemoryBlock proyecto, notas;
    {
        Procesador p; poner (p, estadoCon (suya.getChildFile ("resultado.json")));
        if (p.resultado() == nullptr || p.resultado()->pistas.size() < 5) { ok (false, "hace falta una cancion con cinco pistas"); return 1; }
        ok (p.resultado()->escucha == suya.getChildFile ("escucha.wav") && p.resultado()->fiel == suya.getChildFile ("fiel.mid") && p.escucha.hay(), "una carpeta traida de otro ordenador suena con lo que tiene al lado");
        ok (p.resultado()->cuantizado.getFileName().endsWith ("nada.mid") && ! p.resultado()->cuantizado.isAChildOf (suya), "y lo que no esta al lado conserva su ruta");
        p.ultimoAudio = p.audioResultado = audio;
        Eleccion x; for (int i = 0; i < 9; ++i) x.insert ({ 0, p.resultado()->pistas[0].notas[(size_t) i * 2].id });
        p.editar (Editar::mover (*p.resultado(), x, 0.01, 1)); p.editar (Editar::renombrar (*p.resultado(), 1, "Teclas")); p.editar (Editar::quitar (*p.resultado(), 4));
        p.editar (Editar::crear (*p.resultado(), "Flauta", 73, false)); p.oir ({ { 1 }, { 2 } }); p.escucha.marcar ({ 2.0, 4.0 });
        p.guardado(); proyecto = sacar (p); notas = bytesDe (p.midi (false));
    }
    const auto antes = arbol (proyecto);
    ok (antes.hasProperty ("correcciones") && antes.getChildWithName ("PISTAS").getNumChildren() == 3 && antes.hasProperty ("solas") && antes.hasProperty ("regionHasta"), "el proyecto lleva las correcciones");
    const auto igual = [&] (Procesador& p) { return p.resultado() != nullptr && bytesDe (p.midi (false)) == notas && p.loOido() == Oidas { { 1 }, { 2 } } && p.escucha.region() == juce::Range<double> (2.0, 4.0); };

    // Sin su carpeta: se dice, y guardar el proyecto no pierde nada.
    ok (suya.moveFileTo (lejos) && ! suya.exists(), "se aparta la carpeta");
    juce::MemoryBlock vuelta;
    {
        Procesador p; poner (p, proyecto);
        ok (p.resultado() == nullptr && p.falta() == suya && p.faltaCorregida(), "sin la carpeta, se sabe cual falta");
        vuelta = sacar (p);
        juce::String mal; const auto t = arbol (vuelta);
        for (int i = 0; i < antes.getNumProperties(); ++i) if (const auto n = antes.getPropertyName (i); ! (t[n] == antes[n])) mal << n.toString() << " ";
        ok (mal.isEmpty() && t.getChildWithName ("PISTAS").isEquivalentTo (antes.getChildWithName ("PISTAS")), "al guardar el proyecto otra vez va todo lo que traia" + (mal.isEmpty() ? juce::String() : ": cambia " + mal));
        Procesador q; poner (q, vuelta); ok (arbol (sacar (q)).isEquivalentTo (t), "y otra vez mas, igual");
        std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); auto& e = dynamic_cast<Editor&> (*base); e.setSize (1200, 780); esperaMs (120);
        captura (e, salida.getChildFile ("1_falta.png"), 1.5f); ok (sinPisarse (e), "la ventana lo cuenta sin pisar nada");
        const auto boton = [&base] { juce::String s; std::function<void (juce::Component&)> f = [&] (juce::Component& c) { if (auto* b = dynamic_cast<juce::TextButton*> (&c); b != nullptr && b->isShowing() == false && b->isVisible() && (b->getButtonText().startsWith ("Convertir otra") || b->getButtonText().startsWith ("Abrir audio"))) s << b->getButtonText() << "|"; for (auto* h : c.getChildren()) f (*h); }; f (*base); return s; };
        ok (boton().contains ("Convertir otra vez"), "y ofrece convertirlo otra vez");
        p.ultimoAudio = salida.getChildFile ("no esta.wav"); base.reset(); base.reset (p.createEditor()); base->setSize (1200, 780); esperaMs (120); captura (*base, salida.getChildFile ("2_falta_sin_audio.png"), 1.5f);
        ok (! boton().contains ("Convertir otra vez"), "salvo que tampoco este el audio");
    }
    // La carpeta vuelve: todo como estaba, también desde el proyecto guardado sin ella.
    {
        lejos.copyDirectoryTo (suya);
        Procesador p; poner (p, vuelta); ok (igual (p) && p.falta() == juce::File(), "al devolver la carpeta vuelve todo: notas, pistas, S y M y region");
        // Con el usuario de otro ordenador en la ruta.
        for (auto* r : { "C:\\Users\\Otra persona\\Documents\\Blackpanda\\WAVIDI\\sesiones\\2026-12-23 174355 cancion\\resultado.json", "/Users/otra/Documents/Blackpanda/WAVIDI/sesiones/2026-12-23 174355 cancion/resultado.json" })
        { Procesador q; poner (q, con (arbol (vuelta), "resultado", juce::String (r))); ok (igual (q) && q.carpetaActual() == suya, "y se encuentra aunque la ruta sea de otro ordenador"); }
        for (auto* r : { "..\\resultado.json", "C:\\..\\resultado.json", "resultado.json", "\\\\\\", "C:\\nada\\C:\\resultado.json", "/" })
        { Procesador q; poner (q, con (arbol (vuelta), "resultado", juce::String (r))); ok (q.resultado() == nullptr, "una ruta rara no abre nada: " + juce::String (r)); }
        suya.deleteRecursively();
    }
    // Se convierte otra vez.
    const auto nueva = casa.getChildFile ("2026-12-24 100000 cancion"); lejos.copyDirectoryTo (nueva);
    const auto acaba = [&] (Procesador& p, const juce::File& a, const juce::File& donde) { p.ultimoAudio = a; p.conversion.alTerminar (donde.getChildFile ("resultado.json")); esperaMs (60); };
    {
        Procesador p; poner (p, vuelta); acaba (p, audio, nueva);
        ok (p.resultado() != nullptr && bytesDe (p.midi (false)) == notas && p.loOido().solas == std::set<int> { 1 } && p.conversion.aviso().isEmpty(), "al convertir el mismo audio vuelven las correcciones");
        const auto t = arbol (sacar (p)); ok (t["resultado"].toString() == nueva.getChildFile ("resultado.json").getFullPathName() && t["correcciones"] == antes["correcciones"], "y el proyecto ya apunta a la nueva");
        ok (nueva.getChildFile ("correcciones.dat").existsAsFile() && p.deshacer() && ! p.edicion().hayCambios(), "se guardan junto a ella, y Deshacer las quita");
    }
    nueva.getChildFile ("correcciones.dat").deleteFile();
    {
        Procesador p; poner (p, vuelta); acaba (p, otro, nueva);
        ok (! p.edicion().hayCambios() && p.conversion.aviso().isNotEmpty() && ! arbol (sacar (p)).hasProperty ("correcciones"), "con otro audio no se ponen, y se dice: " + p.conversion.aviso());
        std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); base->setSize (1200, 780); esperaMs (120); captura (*base, salida.getChildFile ("3_no_encajan.png"), 1.5f);
    }
    {
        Procesador p; poner (p, vuelta); p.modo = "piano"; acaba (p, audio, nueva); ok (! p.edicion().hayCambios() && p.conversion.aviso().isNotEmpty(), "ni con otro «Que suena»");
    }
    // Sale distinta solo alguna pista: las demás recuperan lo suyo.
    {
        const auto bueno = juce::JSON::parse (nueva.getChildFile ("resultado.json")); const auto textoBueno = juce::JSON::toString (bueno, true);
        const auto escribe = [&] (const std::function<void (juce::Array<juce::var>&)>& f) { auto v = juce::JSON::parse (textoBueno); f (*v["pistas"].getArray()); nueva.getChildFile ("resultado.json").replaceWithText (juce::JSON::toString (v, true)); nueva.getChildFile ("correcciones.dat").deleteFile(); };
        const auto unaMenos = [] (juce::var& p) { p["notas"].getArray()->removeLast(); if (auto* x = p["exactos"].getArray()) x->removeLast(); if (auto* x = p["curvas"].getArray(); x != nullptr && x->size() > p["notas"].size()) x->removeLast(); };
        const auto mover1 = [] (juce::var& p) { auto& n = p["notas"].getArray()->getReference (3); n.getArray()->set (1, (double) n[1] + 0.05); };
        const auto sinHuellas = [&] (const juce::MemoryBlock& m) { auto x = arbol (m); x.removeProperty ("huellas", nullptr); juce::MemoryOutputStream o; x.writeToStream (o); return o.getMemoryBlock(); };
        std::shared_ptr<const Resultado> todo;
        { escribe ([] (auto&) {}); Procesador p; poner (p, vuelta); acaba (p, audio, nueva); todo = p.resultado(); ok (p.edicion().hayCambios() && p.conversion.aviso().isEmpty(), "si sale igual, vuelve todo"); }
        const auto igualPista = [] (const PistaVista& x, const PistaVista& y) { return x.notas == y.notas && x.rasgos() == y.rasgos(); };
        ok (arbol (vuelta)["huellas"].toString().isNotEmpty(), "el proyecto guarda la huella de cada pista, tambien sin su carpeta");

        for (const bool antiguo : { false, true })
        {
            const juce::String de = antiguo ? " (proyecto de antes, sin huellas)" : "";
            escribe ([&] (auto& ps) { unaMenos (ps.getReference (0)); });
            Procesador q; poner (q, antiguo ? sinHuellas (vuelta) : vuelta); acaba (q, audio, nueva);
            const auto r = q.resultado(), d = q.detectado();
            bool bien = r != nullptr && r->pistas.size() == todo->pistas.size();
            for (size_t i = 1; bien && i < r->pistas.size(); ++i) bien = igualPista (r->pistas[i], todo->pistas[i]);
            ok (bien && igualPista (r->pistas[0], d->pistas[0]), "cambia una pista: las otras recuperan lo suyo y esa se queda como ha salido" + de);
            ok (q.conversion.aviso().contains (d->pistas[0].nombre) && q.conversion.aviso().startsWith ("Vuelven"), "y se dice cual: " + q.conversion.aviso());
            ok (q.loOido() == Oidas { { 1 }, { 2 } } && q.escucha.region() == juce::Range<double> (2.0, 4.0), "con S, M y region" + de);
            const auto m = bytesDe (q.midi (false));
            { Procesador z; poner (z, sacar (q)); ok (z.resultado() != nullptr && bytesDe (z.midi (false)) == m, "guardar y abrir lo conserva" + de); }
            ok (q.deshacer() && ! q.edicion().hayCambios() && q.rehacer() && bytesDe (q.midi (false)) == m, "se deshace y se rehace de una vez" + de);
            if (! antiguo) { std::unique_ptr<juce::AudioProcessorEditor> base (q.createEditor()); base->setSize (1200, 780); esperaMs (120); captura (*base, salida.getChildFile ("3_una_no_encaja.png"), 1.5f); ok (sinPisarse (dynamic_cast<Editor&> (*base)), "el aviso cabe"); }
        }
        for (const bool antiguo : { false, true })
        {
            escribe ([&] (auto& ps) { unaMenos (ps.getReference (0)); });
            const auto sola = con (arbol (vuelta), "solas", "0");
            Procesador q; poner (q, antiguo ? sinHuellas (sola) : sola); acaba (q, audio, nueva);
            ok (q.loOido() == Oidas { { 0 }, { 2 } }, "la que sale distinta conserva su S");
        }
        {
            escribe ([&] (auto& ps) { unaMenos (ps.getReference (0)); ps.getReference (0).getDynamicObject()->setProperty ("nombre", "Voz"); });
            Procesador q; poner (q, con (arbol (vuelta), "solas", "0")); acaba (q, audio, nueva);
            ok (q.loOido() == Oidas { {}, { 2 } }, "salvo que en su sitio haya ahora otro instrumento");
        }
        {
            escribe ([&] (auto& ps) { mover1 (ps.getReference (0)); });
            Procesador q; poner (q, vuelta); acaba (q, audio, nueva);
            ok (q.resultado() != nullptr && igualPista (q.resultado()->pistas[0], q.detectado()->pistas[0]) && igualPista (q.resultado()->pistas[1], todo->pistas[1]) && q.conversion.aviso().isNotEmpty(), "con las mismas notas en numero pero otras, la huella lo nota");
        }
        // Notas pasadas de una pista a otra.
        juce::MemoryBlock pasadas; std::shared_ptr<const Resultado> conPasadas; int cuantasPasadas = -1;
        {
            escribe ([] (auto&) {}); Procesador p; poner (p, estadoCon (nueva.getChildFile ("resultado.json"))); p.ultimoAudio = p.audioResultado = audio;
            Eleccion x; for (int i = 0; i < 6; ++i) x.insert ({ 0, p.resultado()->pistas[0].notas[(size_t) i * 3].id });
            p.editar (Editar::pasar (p.edicion(), x, 1)); p.editar (Editar::renombrar (*p.resultado(), 4, "Contrabajo")); p.editar (Editar::crear (*p.resultado(), "Flauta", 73, false));
            Eleccion y; for (int i = 0; i < 4; ++i) y.insert ({ 2, p.resultado()->pistas[2].notas[(size_t) i * 2].id });
            p.editar (Editar::pasar (p.edicion(), y, (int) p.resultado()->pistas.size() - 1));
            conPasadas = p.resultado(); cuantasPasadas = p.edicion().cuantas(); auto s = arbol (sacar (p)); s.setProperty ("resultado", suya.getChildFile ("resultado.json").getFullPathName(), nullptr); juce::MemoryOutputStream o; s.writeToStream (o); pasadas = o.getMemoryBlock();
        }
        for (const bool antiguo : { false, true })
        {
            escribe ([&] (auto& ps) { unaMenos (ps.getReference (0)); });
            Procesador q; poner (q, antiguo ? sinHuellas (pasadas) : pasadas); acaba (q, audio, nueva);
            const auto r = q.resultado(), d = q.detectado();
            ok (r != nullptr && r->pistas.size() == 7 && igualPista (r->pistas[0], d->pistas[0]) && igualPista (r->pistas[1], d->pistas[1]), "las que se pasaron notas van juntas: ni repetidas ni perdidas");
            ok (r->pistas.size() == 7 && r->pistas[4].nombre == "Contrabajo" && igualPista (r->pistas[2], conPasadas->pistas[2]) && igualPista (r->pistas[6], conPasadas->pistas[6]), "y la creada vuelve con las notas que se llevo");
            ok (q.conversion.aviso().contains ("2 pistas"), q.conversion.aviso());
        }
        {
            escribe ([&] (auto& ps) { ps.swap (0, 3); ps.swap (1, 2); });
            Procesador q; poner (q, pasadas); acaba (q, audio, nueva);
            const auto r = q.resultado(); const int a[] { 3, 2, 1, 0, 4, 5, 6 };
            bool bien = r != nullptr && r->pistas.size() == 7 && q.conversion.aviso().isEmpty();
            for (size_t i = 0; bien && i < 7; ++i)
            {
                const auto &x = r->pistas[(size_t) a[i]], &y = conPasadas->pistas[i];
                bien = x.nombre == y.nombre && x.notas.size() == y.notas.size();
                for (size_t k = 0; bien && k < x.notas.size(); ++k) bien = x.notas[k].inicio == y.notas[k].inicio && x.notas[k].tono == y.notas[k].tono;
            }
            ok (bien, "si salen en otro orden, cada una va a la suya, con las notas pasadas");
            ok (q.edicion().cuantas() == cuantasPasadas, "y las pasadas siguen sabiendo de donde vienen (" + juce::String (cuantasPasadas) + " cambiadas)");
            escribe ([&] (auto& ps) { ps.remove (2); });
            Procesador z; poner (z, pasadas); acaba (z, audio, nueva);
            ok (z.resultado() != nullptr && z.resultado()->pistas.size() == 5 && z.resultado()->pistas[3].nombre == "Contrabajo" && igualPista (z.resultado()->pistas[0], conPasadas->pistas[0]), "si falta una, las demas vuelven y la creada con sus notas no: " + z.conversion.aviso());
            Procesador w; poner (w, sinHuellas (pasadas)); acaba (w, audio, nueva);
            ok (w.resultado() != nullptr && ! w.edicion().hayCambios() && w.conversion.aviso().contains ("no encajan"), "sin huellas y con otro numero de pistas no se arriesga");
        }
        {
            escribe ([&] (auto& ps) { for (auto& x : ps) mover1 (x); });
            Procesador q; poner (q, [&] { auto x = arbol (vuelta); x.removeChild (x.getChildWithName ("PISTAS"), nullptr); return con (x, "division", 0); }()); acaba (q, audio, nueva);
            ok (q.resultado() != nullptr && ! q.edicion().hayCambios() && q.conversion.aviso().contains ("no encajan"), "si no encaja ninguna, se dice y no se toca nada");
        }
        // Datos dañados: ni se cae ni deja nada raro.
        {
            escribe ([&] (auto& ps) { unaMenos (ps.getReference (0)); });
            juce::Random z (7); int raros = 0;
            const auto r = Resultado::leer (nueva.getChildFile ("resultado.json")); const auto s = arbol (pasadas); const auto bueno2 = *s["correcciones"].getBinaryData();
            for (int k = 0; k < 400; ++k)
            {
                auto b = bueno2; auto ps = s.getChildWithName ("PISTAS").createCopy(); auto h = s["huellas"].toString();
                juce::MemoryInputStream mi (b, false); juce::GZIPDecompressorInputStream g (mi); juce::MemoryBlock crudo; { juce::MemoryOutputStream o (crudo, false); o.writeFromInputStream (g, -1); }
                for (int j = 0; j <= z.nextInt (3); ++j) crudo[z.nextInt (z.nextBool() ? 40 : (int) crudo.getSize())] = (char) z.nextInt (256);
                if (z.nextInt (4) == 0) crudo.setSize ((size_t) z.nextInt ((int) crudo.getSize()));
                b.reset(); { juce::MemoryOutputStream o (b, false); juce::GZIPCompressorOutputStream c (o, 6); c.write (crudo.getData(), crudo.getSize()); }
                if (z.nextInt (3) == 0) ps.getChild (z.nextInt (ps.getNumChildren())).setProperty ("i", z.nextInt (80) - 5, nullptr);
                if (z.nextInt (3) == 0) h = h.substring (z.nextInt (h.length()));
                if (z.nextInt (3) == 0) h = {};
                Edicion e; e.nuevo (r); e.cargarLoQueEncaje (b, ps, h);
                for (const auto& p : e.actual()->pistas) for (size_t i = 0; i < p.notas.size(); ++i) { const auto& n = p.notas[i]; if (! (n.fin > n.inicio) || n.tono < 0 || n.vel < 1 || (i > 0 && n.inicio < p.notas[i - 1].inicio)) ++raros; }
                if (e.hayCambios()) { e.deshacer(); if (e.hayCambios()) ++raros; }
            }
            ok (raros == 0, "400 veces con los datos danados: nada raro" + (raros ? ": " + juce::String (raros) : juce::String()));
        }
        nueva.getChildFile ("correcciones.dat").deleteFile(); nueva.getChildFile ("resultado.json").replaceWithText (textoBueno);
    }
    // Lo que se abra después no hereda nada, y una instancia con algo abierto no se queda a medias.
    {
        Procesador p; poner (p, vuelta); const auto s = Sesion::leer (nueva); ok (s && p.abrir (*s) && p.falta() == juce::File() && ! arbol (sacar (p)).hasProperty ("correcciones"), "abrir otra de Recientes olvida la que faltaba");
        const auto r = p.resultado(); poner (p, vuelta); ok (p.resultado() == r && p.falta() == juce::File(), "con una abierta, un estado sin su carpeta no la quita");
        Procesador q; poner (q, vuelta); poner (q, con (juce::ValueTree ("AudioToMidi"), "modo", "voz")); ok (q.falta() == juce::File() && arbol (sacar (q))["resultado"].toString().isEmpty(), "un proyecto sin conversion no es que le falte");
    }
    // Está la carpeta, pero su resultado no se entiende.
    {
        suya.createDirectory(); suya.getChildFile ("resultado.json").replaceWithText ("{\"pistas\": [ {\"nom");
        Procesador p; poner (p, proyecto); ok (p.resultado() == nullptr && p.falta() == suya && arbol (sacar (p))["correcciones"] == antes["correcciones"], "si esta danada, tampoco se pierden las correcciones");
        std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); base->setSize (1200, 780); esperaMs (120); captura (*base, salida.getChildFile ("4_danada.png"), 1.5f);
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

/** Que el DAW sepa que tiene algo que guardar: cuando cambia lo que va en el proyecto, y solo entonces. */
int avisos (const juce::File& salida, const juce::File& json)
{
    const auto casa = Sesiones::carpeta();
    if (casa != salida.getChildFile ("sesiones")) { ok (false, "falta WAVIDI_SESIONES: aqui no se tocan las de verdad"); return 1; }
    casa.deleteRecursively(); casa.createDirectory();
    const auto suya = casa.getChildFile ("2026-12-24 100000 cancion"); json.getParentDirectory().copyDirectoryTo (suya);
    struct Daw final : juce::AudioProcessorListener
    {
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override { veces += d.nonParameterStateChanged; }
        int veces = 0;
    } daw;
    Procesador p; p.setPlayConfigDetails (2, 2, 44100, 512); p.prepareToPlay (44100, 512); p.addListener (&daw);
    const auto cuenta = [&daw] (const std::function<void()>& f) { daw.veces = 0; f(); esperaMs (120); return daw.veces; };
    const auto sacar = [&p] { juce::MemoryBlock m; p.getStateInformation (m); return m; };
    const auto avisa = [&] (const juce::String& que, const std::function<void()>& f)
    {
        const auto antes = sacar(); const int n = cuenta (f); const bool cambia = sacar() != antes;
        ok (cambia && n >= 1 && n <= 3, que + " (" + juce::String (n) + (cambia ? ")" : "; y el proyecto no cambia)"));
    };
    const auto calla = [&] (const juce::String& que, const std::function<void()>& f) { const int n = cuenta (f); ok (n == 0, que + ": no avisa"); };

    avisa ("termina una conversion, sin ventana", [&] { p.ultimoAudio = suya.getChildFile ("escucha.wav"); p.conversion.alTerminar (suya.getChildFile ("resultado.json")); });
    if (p.resultado() == nullptr) return 1;
    std::unique_ptr<juce::AudioProcessorEditor> base;
    calla ("abrir la ventana", [&] { base.reset (p.createEditor()); base->setSize (1200, 780); });
    auto& e = dynamic_cast<Editor&> (*base);
    const auto busca = [&base] (const juce::String& nombre)
    {
        juce::Component* hay = nullptr;
        std::function<void (juce::Component&)> f = [&] (juce::Component& c)
        {
            auto* b = dynamic_cast<juce::Button*> (&c);
            if (hay == nullptr && c.isVisible() && (c.getTitle() == nombre || (b != nullptr && b->getButtonText() == nombre))) hay = &c;
            for (auto* h : c.getChildren()) f (*h);
        };
        f (*base);
        if (hay == nullptr) ok (false, "no se encuentra " + nombre);
        return hay;
    };
    const auto lista = [&] (const juce::String& n, int id) { if (auto* c = dynamic_cast<juce::ComboBox*> (busca (n))) c->setSelectedId (id, juce::sendNotificationSync); };
    const auto boton = [&] (const juce::String& n) { if (auto* b = dynamic_cast<juce::Button*> (busca (n))) b->triggerClick(); };
    avisa ("otro instrumento en «Que suena»", [&] { lista (juce::String::fromUTF8 ("Qué suena"), 3); });
    avisa ("otro pitch bend", [&] { boton (juce::String::fromUTF8 ("±12")); });
    p.bpmProyecto = 98.0; esperaMs (120);
    avisa ("el tempo del proyecto", [&] { lista ("Tempo", 2); });
    avisa ("otra vez el automatico", [&] { lista ("Tempo", 1); });
    avisa ("otra rejilla", [&] { lista ("Rejilla del MIDI cuantizado", 3); });
    avisa ("solo el original", [&] { boton ("Original"); });
    avisa ("la mezcla, sin arrastrar", [&] { if (auto* m = dynamic_cast<juce::Slider*> (busca ("Mezcla entre original y MIDI"))) m->setValue (0.3, juce::sendNotificationSync); });
    avisa ("igualar volumen", [&] { boton ("Igualar volumen"); });
    calla ("marcar una region, mientras se arrastra", [&] { e.tramo().region = { 2.0, 4.0 }; e.tramo().alMarcar (false); });
    avisa ("marcar una region, al soltar", [&] { e.tramo().region = { 2.0, 4.0 }; e.tramo().alMarcar (true); });
    calla ("poner el cursor dentro de la region", [&] { e.tramo().alPulsar (3.0); });
    avisa ("poner el cursor fuera, que la quita", [&] { e.tramo().alPulsar (6.0); });
    e.tramo().region = { 2.0, 4.0 }; e.tramo().alMarcar (true); esperaMs (120);
    avisa ("quitarla con su boton", [&] { boton (juce::String::fromUTF8 ("Quitar la región")); });
    avisa ("corregir una nota", [&] { p.editar (Editar::mover (*p.resultado(), { { 0, p.resultado()->pistas[0].notas[0].id } }, 0.0, 1)); });
    avisa ("deshacer", [&] { p.deshacer(); });
    avisa ("escuchar una sola pista", [&] { p.oir ({ { 0 }, {} }); });
    calla ("escuchar y parar", [&] { p.escucha.tocar(); esperaMs (100); p.escucha.parar(); });
    calla ("mirar las notas y editar", [&] { e.verNotas (true, 0); e.editar (true); esperaMs (60); e.editar (false); e.verNotas (false); });
    calla ("sacar un MIDI", [&] { p.archivoMidi (false); });
    const auto guardado = sacar();
    avisa ("abrir otra de Recientes", [&] { p.bend = 48; const auto s = Sesion::leer (suya); if (s) p.abrir (*s); });
    calla ("cargar el proyecto", [&] { p.setStateInformation (guardado.getData(), (int) guardado.getSize()); });
    calla ("guardar el proyecto", [&] { sacar(); });
    calla ("cerrar la ventana", [&] { base.reset(); });
    p.removeListener (&daw);
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

int estado (const juce::File& salida, const juce::String& orden, const juce::File& que)
{
    // La misma prueba compilada con la 0.7.0 y con la 0.8.0, para pasar proyectos de una a otra.
    Procesador p; p.prepareToPlay (44100, 512);
    const auto escribir = [&] (const juce::String& n) { juce::MemoryOutputStream m; p.midi (false).writeTo (m, 1); p.midi (true).writeTo (m, 1); salida.getChildFile (n + ".mid").replaceWithData (m.getData(), m.getDataSize()); };
    if (orden.startsWith ("guardar"))
    {
        juce::ValueTree t ("AudioToMidi");
        t.setProperty ("modo", "cancion", nullptr); t.setProperty ("audio", que.getSiblingFile ("escucha.wav").getFullPathName(), nullptr); t.setProperty ("audioResultado", t["audio"], nullptr);
        t.setProperty ("resultado", que.getFullPathName(), nullptr); t.setProperty ("bend", 12, nullptr); t.setProperty ("tempo", 75.0, nullptr); t.setProperty ("mezcla", 0.7, nullptr);
        juce::MemoryOutputStream s; t.writeToStream (s); p.setStateInformation (s.getData(), (int) s.getDataSize()); esperaMs (200);
        Eleccion x; for (int i = 0; i < 9; ++i) x.insert ({ 0, p.resultado()->pistas[0].notas[(size_t) i * 2].id });
        p.editar (Editar::mover (*p.resultado(), x, 0.01, 1));
        if (orden == "guardar_todo") { p.editar (Editar::renombrar (*p.resultado(), 1, "Teclas")); p.editar (Editar::quitar (*p.resultado(), 4)); }
        if (orden == "guardar_uni") { p.editar (Editar::unir (p.edicion(), 2, 1)); p.editar (Editar::crear (*p.resultado(), "Flauta", 73, false)); Eleccion y; for (int i = 0; i < 5; ++i) y.insert ({ 3, p.resultado()->pistas[3].notas[(size_t) i].id }); p.editar (Editar::pasar (p.edicion(), y, 6)); }
        juce::MemoryBlock b; p.getStateInformation (b); salida.getChildFile (orden + ".estado").replaceWithData (b.getData(), b.getSize());
        escribir (orden);
    }
    else
    {
        juce::MemoryBlock b; que.loadFileAsData (b); p.setStateInformation (b.getData(), (int) b.getSize()); esperaMs (300);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); esperaMs (200);
        escribir (orden);
        // Y se puede seguir trabajando y volver a guardar.
        p.editar (Editar::borrar (*p.resultado(), { { 0, p.resultado()->pistas[0].notas[0].id } }));
        juce::MemoryBlock c; p.getStateInformation (c); salida.getChildFile (orden + ".estado").replaceWithData (c.getData(), c.getSize());
    }
    std::cout << orden << ": " << (p.resultado() != nullptr ? (int) p.resultado()->pistas.size() : -1) << " pistas, " << p.edicion().cuantas() << " notas con cambios, bend " << p.bend << ", tempo " << p.tempoManual << ", mezcla " << p.mezcla.load() << std::endl;
    if (p.resultado() != nullptr) for (const auto& q : p.resultado()->pistas) std::cout << "   " << q.nombre << " " << q.notas.size() << std::endl;
    return p.resultado() != nullptr ? 0 : 1;
}
}

int pruebaFlujo (const juce::File& salida, const juce::String& parte, const juce::File& que)
{
    salida.createDirectory();
    if (parte == "recientes") return recientes (salida, que);
    if (parte == "fallo") return fallo (salida, que);
    if (parte == "falta") return falta (salida, que);
    if (parte == "avisos") return avisos (salida, que);
    if (parte == "cancelar") return cancelar (salida, que);
    if (parte.startsWith ("guardar") || parte.startsWith ("abrir")) return estado (salida, parte, que);
    if (parte == "oir") return oir (que);
    if (parte == "sitios")   // dónde busca las cosas esta copia
    {
        const auto r = Conversion::raiz();
        std::cout << "motor: " << r.getFullPathName().toRawUTF8() << (Conversion::hayMotor (r) ? " (esta)" : " (no esta)") << "\ntiempos: " << Conversion::tiempos().getFullPathName().toRawUTF8()
                  << "\nguias: " << Editor::guiaPdf (false).getFullPathName().toRawUTF8() << " | " << Editor::guiaPdf (true).getFullPathName().toRawUTF8() << std::endl;
        return 0;
    }
    if (parte == "ventana") return ventana (salida, que);
    if (parte == "gestos") return gestos (salida, que);
    if (parte == "capturas") return capturas (salida, que);
    return convertir (salida, que);
}
