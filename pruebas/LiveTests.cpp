// Prueba lo que va y viene de Ableton Live con un MASTER LINK simulado (mensajes OSC de verdad, por la red local).
//   AtmTests live carpeta resultado.json          (con WAVIDI_SESIONES = carpeta/sesiones; una conversión con varias pistas y batería)
#include "Comun.h"

namespace
{
using masterlink::Clip;
/** Un mensaje OSC como los del dispositivo. */
struct Osc
{
    std::string dir, tipos = ",", datos;
    static void texto (std::string& a, const std::string& t) { a += t; a.append (4 - t.size() % 4, '\0'); }
    void cuatro (juce::uint32 v) { v = juce::ByteOrder::swapIfLittleEndian (v); datos.append (reinterpret_cast<const char*> (&v), 4); }
    explicit Osc (std::string d) : dir (std::move (d)) { i (1).i (77); }
    Osc& i (int v) { tipos += 'i'; cuatro ((juce::uint32) v); return *this; }
    Osc& f (float v) { tipos += 'f'; juce::uint32 u; std::memcpy (&u, &v, 4); cuatro (u); return *this; }
    Osc& s (const std::string& v) { tipos += 's'; texto (datos, v); return *this; }
    bool dar (masterlink::Receiver& r) const { std::string m; texto (m, dir); texto (m, tipos); m += datos; return r.handle (m.data(), m.size()); }
};
/** El lado de Live: apunta las órdenes que llegan y contesta. */
struct Falso
{
    masterlink::Receiver& r;
    juce::DatagramSocket socket;
    juce::StringArray pedido;
    int clips = 0, fallaEn = -1, notas = 0, ultimo = 0;
    bool callado = false;
    explicit Falso (masterlink::Receiver& x) : r (x) { socket.bindToPort (0, "127.0.0.1"); Osc ("/ml/key").i (1).i (0).i (2741).s ("mayor").dar (r); Osc ("/ml/hello").i (socket.getBoundPort()).dar (r); }
    void atender()
    {
        Osc ("/ml/key").i (1).i (0).i (2741).s ("mayor").dar (r);
        char b[4096];
        while (socket.waitUntilReady (true, 0) == 1)
        {
            const int n = socket.read (b, sizeof b, false);
            if (n <= 0) break;
            const std::string dir (b);
            size_t p = (dir.size() / 4 + 1) * 4;
            const std::string tipos (b + p);
            p += (tipos.size() / 4 + 1) * 4;
            auto entero = [&] (size_t k) { return (int) juce::ByteOrder::bigEndianInt (b + p + 4 * k); };
            const int orden = entero (2);
            const std::string nombre (b + p + 12);
            if (dir == "/ml/do/clip")
            {
                if (orden != ultimo) { ultimo = orden; notas = 0; }
                notas += ((int) tipos.size() - 1 - 7) / 4;
                const size_t q = 3 + (nombre.size() / 4 + 1);
                if (notas < entero (q + 1)) continue;       // faltan paquetes
                pedido.add ("clip " + juce::String::fromUTF8 (nombre.c_str()) + " " + juce::String (notas));
                const bool mal = clips++ == fallaEn;
                if (! callado) Osc ("/ml/done").i (orden).i (mal ? 0 : 1).s (mal ? "No cabe" : "").dar (r);
            }
            else
            {
                pedido.add (juce::String (dir.substr (7)) + " " + juce::String::fromUTF8 (nombre.c_str()));
                if (! callado) Osc ("/ml/done").i (orden).i (1).s ("").dar (r);
            }
        }
    }
    bool hasta (std::function<bool()> f, int ms) { return esperar ([&] { atender(); return f(); }, ms); }
};
juce::File tono (const juce::File& f, double sr, int canales, double segundos)   // cada muestra dice dónde está
{
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> s = f.createOutputStream();
    const auto e = juce::WavAudioFormat().createWriterFor (s, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (canales).withBitsPerSample (24));
    juce::AudioBuffer<float> b (canales, (int) (sr * segundos));
    for (int c = 0; c < canales; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, (float) (i + 1) / (float) (b.getNumSamples() + 1) * (c == 0 ? 1.0f : -1.0f));
    e->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}
juce::AudioBuffer<float> leer (const juce::File& f)
{
    const auto l = abrirAudio (f);
    juce::AudioBuffer<float> b (l != nullptr ? (int) l->numChannels : 1, l != nullptr ? (int) l->lengthInSamples : 0);
    if (l != nullptr) l->read (&b, 0, b.getNumSamples(), 0, true, true);
    return b;
}
Clip clipDe (const juce::File& f, double a, double b) { return { Clip::Kind::Audio, "Voz ñ / 1", f.getFullPathName().toStdString(), true, a, b, 120.0, 0.0 }; }
}

/** Para las capturas de las guías: como si hubiera un MASTER LINK con un clip seleccionado. */
void fingirLive (const juce::File& audio)
{
    const auto r = masterlink::Receiver::shared();
    Osc ("/ml/key").i (1).i (0).i (2741).s ("mayor").dar (*r);
    Osc ("/ml/clip").i (1).s (audio.getFileNameWithoutExtension().toStdString()).s (audio.getFullPathName().toStdString()).i (1).f (0.0f).f (8.0f).f (96.0f).f (0.0f).dar (*r);
}

int pruebaLive (const juce::File& salida, const juce::File& json)
{
    salida.createDirectory();
    const auto clips = salida.getChildFile ("clips");
    clips.deleteRecursively();

    // El tramo.
    using Live::Estado;
    const auto audio = tono (salida.getChildFile (juce::String::fromUTF8 ("Audio ñ.wav")), 44100, 2, 4.0);
    ok (Live::estado (false, clipDe (audio, 0, 4)) == Estado::sinSenal && Live::estado (true, {}) == Estado::sinClip && Live::estado (true, { Clip::Kind::Midi }) == Estado::esMidi
        && Live::estado (true, { Clip::Kind::Audio, "x", "", true, 0, 1 }) == Estado::sinArchivo && Live::estado (true, clipDe (audio, 0, 4)) == Estado::listo, "sabe por qué no se puede");
    ok (Live::audio (clipDe (audio, 0.0, 4.0), clips).archivo == audio && ! clips.exists(), "un clip entero usa su archivo, sin copias");
    const auto a = Live::audio (clipDe (audio, 1.0, 2.5), clips);
    const auto todo = leer (audio), trozo = leer (a.archivo);
    float peor = 1.0f;
    if (trozo.getNumSamples() == 66150 && trozo.getNumChannels() == 2) { peor = 0.0f; for (int c = 0; c < 2; ++c) for (int i = 0; i < 66150; ++i) peor = juce::jmax (peor, std::abs (trozo.getSample (c, i) - todo.getSample (c, i + 44100))); }
    ok (a.error.isEmpty() && peor < 1.0e-6f, "el tramo es ese, muestra a muestra: " + a.error + juce::String (peor, 8));
    ok (Live::audio (clipDe (audio, 1.0, 2.5), clips).archivo == a.archivo && Live::audio (clipDe (audio, 1.0, 2.4), clips).archivo != a.archivo, "el mismo tramo no se copia dos veces, y otro es otro");
    const auto con = leer (Live::audio (clipDe (audio, -0.5, 5.0), clips).archivo);
    ok (con.getNumSamples() == (int) (5.5 * 44100) && con.getMagnitude (0, 22050) == 0.0f && std::abs (con.getSample (0, 22050) - todo.getSample (0, 0)) < 1.0e-6f && con.getMagnitude (22050 + 176400, 44100) == 0.0f, "el silencio que deja el clip se conserva");
    ok (Live::audio (clipDe (audio, 9.0, 12.0), clips).error.isNotEmpty() && Live::audio (clipDe (salida.getChildFile ("no.wav"), 0, 1), clips).error.isNotEmpty(), "fuera del audio, o sin archivo: error");
    ok (Live::audio (clipDe (json, 0, 1), clips).error.isNotEmpty(), "algo que no es audio: error");
    Clip t = clipDe (audio, 0, 1); t.semitones = -2.6; t.bpm = 93.5;
    ok (Live::origen (t) == Live::Origen { 93.5, -3 }, "tempo y transporte");
    t.warped = false; ok (Live::origen (t).bpm == 0.0, "sin warp manda el tempo del proyecto");
    const auto sitio = salida.getChildFile ("origen"); sitio.createDirectory();
    ok (Live::Origen { 93.5, -3 }.escribir (sitio) && Live::Origen::leer (sitio) == Live::Origen { 93.5, -3 } && ! Live::Origen::leer (salida), "se guarda con la conversión");
    sitio.getChildFile ("live.json").replaceWithText ("{\"bpm\":1e99,\"semitonos\":\"x\"}"); ok (Live::Origen::leer (sitio) == Live::Origen {}, "uno estropeado no hace daño");

    // Las notas, con una conversión de verdad copiada aparte.
    const auto copia = salida.getChildFile ("sesiones/prueba");
    copia.deleteRecursively(); json.getParentDirectory().copyDirectoryTo (copia); copia.getChildFile ("live.json").deleteFile();
    auto abrir = [&] (Procesador& p)
    {
        juce::ValueTree v ("AudioToMidi");
        v.setProperty ("resultado", copia.getChildFile ("resultado.json").getFullPathName(), nullptr); v.setProperty ("audio", salida.getChildFile ("Mi clip.wav").getFullPathName(), nullptr);
        juce::MemoryOutputStream m; v.writeToStream (m);
        p.setStateInformation (m.getData(), (int) m.getDataSize());
    };
    Procesador p;
    abrir (p);
    const auto r = p.resultado();
    if (r == nullptr) { ok (false, "hace falta una conversión"); return 1; }
    int conNotas = 0, bateria = -1; size_t total = 0;
    for (int i = 0; i < (int) r->pistas.size(); ++i) if (const auto& q = r->pistas[(size_t) i]; ! q.notas.empty()) { ++conNotas; total += q.notas.size(); if (q.bateria) bateria = i; }
    p.bpmProyecto = 90.0;
    const auto fiel = Live::envios (p.midi (false), 0);
    ok ((int) fiel.size() == conNotas && conNotas > 1, "un clip por pista con notas: " + juce::String (conNotas));
    bool enSitio = true; size_t suma = 0;
    size_t k = 0;
    for (const auto& q : r->pistas)
    {
        if (q.notas.empty()) continue;
        const auto& e = fiel[k++];
        suma += e.notas.size();
        enSitio = enSitio && e.nombre == q.nombre && std::abs (e.notas.front().start - q.notas.front().inicio * 1.5) < 0.002 && std::abs (std::remainder (e.pulsos, p.rejilla().compas)) < 1.0e-6 && e.pulsos == fiel[0].pulsos;
        for (const auto& n : e.notas) enSitio = enSitio && n.start >= 0 && n.length > 0 && n.start + n.length <= e.pulsos + 1.0e-6;
    }
    ok (enSitio && suma + 5 >= total && suma <= total, "en pulsos del proyecto (90), todas iguales de largas y con compases enteros: " + juce::String (suma) + " de " + juce::String (total));
    bool deCuarto = true;
    for (const auto& e : Live::envios (p.midi (true), 0)) for (const auto& n : e.notas) deCuarto = deCuarto && std::abs (std::remainder (n.start * 12.0, 1.0)) < 0.02;
    ok (deCuarto, "el cuantizado cae en la rejilla");
    if (bateria >= 0)
    {
        const auto igual = Live::envios (p.midi (false, bateria), 5), sube = Live::envios (p.midi (false), 5);
        ok (igual.size() == 1 && igual[0].notas.front().pitch == Live::envios (p.midi (false, bateria), 0)[0].notas.front().pitch
            && std::any_of (sube.begin(), sube.end(), [&] (const auto& e) { return e.notas.front().pitch == fiel[(size_t) (&e - sube.data())].notas.front().pitch + 5; }), "el transporte sube las notas, no la batería");
    }
    Live::Origen { 120.0, 2 }.escribir (copia);
    Procesador de;
    abrir (de);
    de.bpmProyecto = 90.0;
    ok (de.deLive() == Live::Origen { 120.0, 2 } && std::abs (Live::envios (de.midi (false), 0)[0].pulsos / fiel[0].pulsos - 120.0 / 90.0) < 0.12, "de un clip con warp, manda el tempo del clip");

    // La conversación.
    ok (p.estadoLive() == Estado::sinSenal && p.clipLive().path.empty(), "sin conectar no hay nada");
    p.enviarALive (false); ok (! p.mensajero.ocupado() && p.mensajero.error().isNotEmpty(), "sin MASTER LINK, error al momento");
    p.conectarLive();
    const auto rec = masterlink::Receiver::shared();
    Falso live (*rec);
    ok (p.estadoLive() == Estado::sinClip, "con señal y sin clip");
    p.enviarALive (false);
    ok (p.mensajero.ocupado() && live.hasta ([&] { return ! p.mensajero.ocupado(); }, 8000) && p.mensajero.bien(), "las manda todas: " + p.mensajero.texto() + " " + p.mensajero.error());
    juce::StringArray debe;
    for (const auto& e : fiel) { debe.add ("track " + e.nombre); debe.add ("clip " + e.nombre + " " + juce::String (e.notas.size())); }
    ok (live.pedido == debe, "una pista y su clip cada vez: " + live.pedido.joinIntoString (", "));
    live.pedido.clear(); const int una = bateria >= 0 ? bateria : 0;
    p.enviarALive (true, una); live.hasta ([&] { return ! p.mensajero.ocupado(); }, 8000);
    ok (p.mensajero.bien() && live.pedido.size() == 1 && live.pedido[0].startsWith ("clip "), "una sola va sin crear pista: " + live.pedido.joinIntoString (", "));
    live.pedido.clear(); live.clips = 0; live.fallaEn = 1;
    p.enviarALive (false); live.hasta ([&] { return ! p.mensajero.ocupado(); }, 8000);
    ok (! p.mensajero.bien() && p.mensajero.texto().contains ("1 de " + juce::String (conNotas)) && p.mensajero.texto().contains ("No cabe") && live.pedido.size() == 4, "si Live rechaza una, para y lo dice: " + p.mensajero.texto());
    live.callado = true; live.pedido.clear();
    p.enviarALive (false, una);
    p.enviarALive (false, una);                             // un doble clic no manda dos
    ok (live.hasta ([&] { return ! p.mensajero.ocupado(); }, Live::Mensajero::espera + 3000) && live.pedido.size() == 1 && p.mensajero.error().isNotEmpty(), "sin respuesta no se queda esperando: " + p.mensajero.error());
    { Procesador q; q.conectarLive(); abrir (q); q.enviarALive (false); }   // cerrar a medio envío
    Osc ("/ml/clip").i (1).s ("Voz").s (audio.getFullPathName().toStdString()).i (1).f (1.0f).f (2.5f).f (100.0f).f (0.0f).dar (*rec);
    live.atender();
    ok (p.estadoLive() == Estado::listo && p.clipLive().name == "Voz", "el clip seleccionado llega");

    // Los botones, en la ventana.
    auto clip = [&] (int tipo, const juce::String& nombre, const juce::File& f, float a0, float b0) { Osc ("/ml/clip").i (tipo).s (nombre.toStdString()).s (f == juce::File() ? "" : f.getFullPathName().toStdString()).i (1).f (a0).f (b0).f (100.0f).f (0.0f).dar (*rec); };
    auto ver = [&] (Editor& e, const char* nombre) { captura (e, salida.getChildFile (nombre)); };
    auto abrirVentana = [] (Procesador& x) { std::unique_ptr<juce::AudioProcessorEditor> v (x.createEditor()); v->setSize (1200, 780); v->addToDesktop (0); v->setTopLeftPosition (-3000, 0); v->setVisible (true); return v; };
    auto b = [&] (Editor& e, const char* t) -> juce::TextButton&
    {
        static juce::TextButton nada;
        for (auto* c : e.superficie().getChildren()) if (auto* x = dynamic_cast<juce::TextButton*> (c); x != nullptr && x->getButtonText() == t && (x->isVisible() || juce::String (t) == "Enviar fiel")) return *x;
        ok (false, "falta el botón " + juce::String (t)); return nada;
    };
    live.callado = false; live.fallaEn = -1; live.pedido.clear();
    {
        Procesador q; auto v = abrirVentana (q); auto& e = dynamic_cast<Editor&> (*v);
        live.hasta ([&] { return b (e, "Clip de Live").isEnabled(); }, 1500);
        ok (b (e, "Clip de Live").isEnabled() && ! b (e, "Enviar fiel").isVisible(), "al empezar, con clip: se puede convertir y no hay nada que enviar");
        ver (e, "inicio_listo.png");
        clip (2, "Notas", {}, 0, 1); live.hasta ([&] { return ! b (e, "Clip de Live").isEnabled(); }, 1500);
        ok (! b (e, "Clip de Live").isEnabled() && b (e, "Clip de Live").getTooltip().contains ("ya es MIDI"), "con un clip MIDI se apaga y lo explica");
        ver (e, "inicio_midi.png");
        clip (1, "Voz", {}, 0, 1); live.hasta ([] { return false; }, 400);
        ok (! b (e, "Clip de Live").isEnabled() && b (e, "Clip de Live").getTooltip().contains ("No se encuentra"), "sin archivo, también");
        clip (1, "Voz", audio, 9.0f, 12.0f); live.hasta ([&] { return b (e, "Clip de Live").isEnabled(); }, 1500);
        b (e, "Clip de Live").triggerClick(); live.hasta ([] { return false; }, 300);
        ok (! q.conversion.activa(), "un clip que no toca su audio no se convierte"); ver (e, "inicio_error.png");
        clip (1, "Voz", audio, 1.0f, 2.5f); live.hasta ([] { return false; }, 400);
        b (e, "Clip de Live").triggerClick(); live.hasta ([&] { return q.conversion.activa(); }, 1500);
        ok (q.conversion.activa() && q.ultimoAudio.getFileName() == "Voz.wav" && ! b (e, "Clip de Live").isEnabled(), "se convierte su tramo, y mientras tanto se apaga");
        q.conversion.cancelar();
    }
    {
        Procesador q; abrir (q); auto v = abrirVentana (q); auto& e = dynamic_cast<Editor&> (*v);
        live.hasta ([&] { return b (e, "Enviar fiel").isVisible(); }, 1500);
        ok (b (e, "Enviar fiel").isEnabled() && b (e, "Enviar cuant.").isEnabled(), "con notas y MASTER LINK salen los de enviar");
        ver (e, "enviar_antes.png"); live.pedido.clear();
        juce::StringArray debeCuant;
        for (const auto& x : Live::envios (q.midi (true), 2)) { debeCuant.add ("track " + x.nombre); debeCuant.add ("clip " + x.nombre + " " + juce::String (x.notas.size())); }
        b (e, "Enviar cuant.").triggerClick(); live.hasta ([&] { return q.mensajero.ocupado(); }, 1000);
        esperar ([] { return false; }, 250);                // sin atender: se ve a medias
        ok (! b (e, "Enviar fiel").isEnabled(), "mientras envía, no se puede repetir"); ver (e, "enviar_durante.png");
        live.hasta ([&] { return ! q.mensajero.ocupado(); }, 8000); live.hasta ([] { return false; }, 300);
        ok (q.mensajero.bien() && live.pedido == debeCuant && b (e, "Enviar fiel").isEnabled(), "llegan todas: " + live.pedido.joinIntoString (", ") + " / " + q.mensajero.texto() + q.mensajero.error() + (b (e, "Enviar fiel").isEnabled() ? "" : " apagado")); ver (e, "enviar_bien.png");
        live.clips = 0; live.fallaEn = 1; b (e, "Enviar fiel").triggerClick(); live.hasta ([&] { return q.mensajero.error().isNotEmpty(); }, 5000); live.hasta ([] { return false; }, 300);
        ver (e, "enviar_mal.png"); ok (q.mensajero.error().isNotEmpty(), "y si falla, se dice");
        // Se quita MASTER LINK: el panel vuelve a ser el de siempre.
        live.fallaEn = -1; b (e, "Enviar cuant.").triggerClick(); live.hasta ([&] { return q.mensajero.bien(); }, 8000);
        ok (q.mensajero.bien(), "y repetirlo funciona");
        ok (esperar ([&] { return ! b (e, "Enviar fiel").isVisible(); }, 15000) && ! b (e, "Clip de Live").isEnabled() && b (e, "Clip de Live").getTooltip().contains ("MASTER LINK"), "sin señal, los botones se van y el del clip dice qué falta");
        ver (e, "sin_senal.png");
        ok (! e.superficie().getChildren().isEmpty() && ! b (e, "Enviar fiel").isEnabled(), "y lo enviado antes no los deja a la vista");
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
