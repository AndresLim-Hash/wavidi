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
    bool callado = false, rechaza = false;
    int modo = 1, tonica = 0, mascara = 2741;
    void tono() { Osc ("/ml/key").i (modo).i (tonica).i (mascara).s (mascara == 2741 ? "mayor" : mascara == 1453 ? "menor" : "rara").dar (r); }
    explicit Falso (masterlink::Receiver& x) : r (x) { socket.bindToPort (0, "127.0.0.1"); tono(); Osc ("/ml/hello").i (socket.getBoundPort()).dar (r); }
    void atender()
    {
        tono();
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
            if (dir == "/ml/do/key")
            {
                pedido.add ("key " + juce::String (entero (3)) + " " + juce::String (entero (4)));
                if (! rechaza && ! callado) { modo = 1; tonica = entero (3); mascara = entero (4); }
                if (! callado) Osc ("/ml/done").i (orden).i (rechaza ? 0 : 1).s (rechaza ? "Live no tiene esa escala" : "").dar (r);
                continue;
            }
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

/** La escala, la tonalidad y los nombres.   AtmTests escala carpeta resultado.json   (una canción con batería) */
int pruebaEscala (const juce::File& salida, const juce::File& json)
{
    salida.createDirectory();
    // Las cuentas.
    const Escala sol { 7, Escala::mayor }, nada;
    { juce::String dentro; for (int i = 0; i < 12; ++i) if (sol.contiene (i)) dentro << i << " "; ok (dentro == "0 2 4 6 7 9 11 ", "Sol mayor lleva fa sostenido: " + dentro); }
    ok (nada.contiene (61) && ! nada.hay() && nada.nombre().isEmpty(), "sin escala no hay nada fuera");
    ok (sol.nombre() == "Sol mayor" && Escala { 10, Escala::mayor }.nombre() == "Sib mayor" && Escala { 8, Escala::menor }.nombre() == "Sol# menor" && Escala { 2, 1709, "x" }.nombre() == "Re x", "los nombres");
    auto pieza = [] (std::vector<int> tonos, bool bateria = false)
    {
        Resultado r; r.pistas.emplace_back(); auto& p = r.pistas[0]; p.nombre = "Piano"; p.bateria = bateria;
        for (int t : tonos) { NotaVista n { 0.5 * (double) p.notas.size(), 0.5 * (double) p.notas.size() + 0.4, t, 90 }; n.id = (int) p.notas.size(); p.notas.push_back (n); }
        return r;
    };
    bool todas = true;
    for (int k = 0; k < 12; ++k)
    {
        const auto M = Tonalidad::calcular (pieza ({ 60 + k, 64 + k, 67 + k, 65 + k, 69 + k, 72 + k, 67 + k, 71 + k, 74 + k, 60 + k, 64 + k, 67 + k, 60 + k })), m = Tonalidad::calcular (pieza ({ 60 + k, 63 + k, 67 + k, 65 + k, 68 + k, 72 + k, 67 + k, 71 + k, 74 + k, 60 + k, 63 + k, 67 + k, 60 + k }));
        todas = todas && M.escala == Escala { k, Escala::mayor } && M.clara && m.escala == Escala { k, Escala::menor };
    }
    ok (todas, "una cadencia en cada una de las 24 tonalidades");
    ok (Tonalidad::calcular (pieza ({ 60, 64, 67, 65, 69, 72, 67, 71, 74, 60, 64, 67, 60 }), 2).escala == Escala { 2, Escala::mayor }, "cuenta el transporte del clip");
    ok (! Tonalidad::calcular (pieza ({ 60, 64, 67 })).escala.hay() && ! Tonalidad::calcular (pieza ({ 60, 60, 60, 60, 60, 60, 60, 60, 60, 60 })).escala.hay() && ! Tonalidad::calcular ({}).escala.hay()
        && ! Tonalidad::calcular (pieza ({ 60, 64, 67, 65, 69, 72, 67, 71, 74, 60, 64, 67, 60 }, true)).escala.hay(), "con muy pocas notas, una sola, ninguna o batería: no dice nada");
    { std::vector<int> c; for (int i = 0; i < 36; ++i) c.push_back (48 + i); ok (! Tonalidad::calcular (pieza (c)).clara, "una escala cromática no está clara"); }

    {
        auto r = pieza ({ 60, 61, 63, 66, 127, 0 });
        std::vector<AfinacionPista> a (1); a[0].centro = { 0, 0.3f, -0.2f, 0, 0, 0 };
        r.pistas[0].notas[1].curva = { { 0.5, 0.2 }, { 0.9, 0.4 } }; r.pistas[0].notas[1].exacto = 61.3f;
        const Escala doM { 0, Escala::mayor };
        Eleccion e; for (int i = 0; i < 6; ++i) e.insert ({ 0, i });
        const auto fuera = Editar::fueraDeEscala (r, -1, doM);
        ok (fuera == Eleccion { { 0, 1 }, { 0, 2 }, { 0, 3 } }, "fuera de Do mayor: do#, re# y fa#");
        const auto c = Editar::aEscala (r, e, a, doM);
        ok (c.size() == 3 && c[0].despues->tono == 62 && c[1].despues->tono == 62 && c[2].despues->tono == 65, "a la más cercana, hacia donde se desvía, y si no, abajo; las de dentro no se tocan");
        ok (c[0].despues->curva == r.pistas[0].notas[1].curva && std::abs (c[0].despues->exacto - 62.3f) < 1.0e-4f && c[0].despues->inicio == 0.5 && c[0].despues->vel == 90, "la curva y lo demás van con ella");
        const auto t = Editar::aEscala (r, { { 0, 4 }, { 0, 5 } }, a, { 1, 1 });
        ok (t.size() == 2 && t[0].despues->tono == 121 && t[1].despues->tono == 1, "en los extremos del teclado no se sale");
        ok (Editar::aEscala (r, e, a, {}).empty() && Editar::fueraDeEscala (r, -1, { 0, 4095 }).empty() && Editar::fueraDeEscala (pieza ({ 61, 63 }, true), -1, doM).empty(), "ni sin escala, ni en la cromática, ni en la batería");
        ok (Editar::fueraDeEscala (r, 0, doM, 1) != fuera, "y con el clip transportado se compara lo que suena");
    }

    // En la ventana, con un MASTER LINK simulado.
    const auto copia = salida.getChildFile ("sesiones/prueba");
    copia.deleteRecursively(); json.getParentDirectory().copyDirectoryTo (copia);
    for (const char* f : { "live.json", "correcciones.json", "correcciones.xml" }) copia.getChildFile (f).deleteFile();
    copia.getChildFile ("llevados").deleteRecursively();
    juce::ValueTree v ("AudioToMidi");
    v.setProperty ("resultado", copia.getChildFile ("resultado.json").getFullPathName(), nullptr); v.setProperty ("audio", salida.getChildFile ("Mi audio.wav").getFullPathName(), nullptr);
    juce::MemoryOutputStream mm; v.writeToStream (mm);
    Procesador p; p.setStateInformation (mm.getData(), (int) mm.getDataSize());
    if (p.resultado() == nullptr) { ok (false, "hace falta una conversión"); return 1; }
    int bateria = -1, melodica = -1;
    for (int i = 0; i < (int) p.resultado()->pistas.size(); ++i) { const auto& q = p.resultado()->pistas[(size_t) i]; if (q.bateria) bateria = i; else if (melodica < 0 && ! Editar::fueraDeEscala (*p.resultado(), i, { 0, Escala::mayor }).empty()) melodica = i; }
    ok (melodica >= 0, "hay una pista con notas fuera de Do mayor");
    if (melodica < 0) return 1;
    const auto solo = p.archivoMidi (false, melodica).getFileName();
    ok (solo == "Mi audio - " + p.resultado()->pistas[(size_t) melodica].nombre + " - fiel.mid", "sin MASTER LINK, el nombre de siempre: " + solo);
    std::unique_ptr<juce::AudioProcessorEditor> w (p.createEditor()); w->setSize (1200, 780); w->addToDesktop (0); w->setTopLeftPosition (-3000, 0); w->setVisible (true);
    auto& e = dynamic_cast<Editor&> (*w);
    auto& barra = e.vistas().barra; auto& rollo = e.vistas().rollo;
    auto boton = [&] () -> juce::TextButton& { static juce::TextButton no; for (auto* c : e.superficie().getChildren()) if (auto* x = dynamic_cast<juce::TextButton*> (c); x != nullptr && x->getTitle() == "Poner la tonalidad en Live") return *x; return no; };
    e.verNotas (true, melodica); e.editar (true); esperar ([] { return false; }, 200);
    ok (! barra.escala.isEnabled() && barra.escala.getTooltip().contains ("MASTER LINK") && ! boton().isVisible(), "sin MASTER LINK: Escala apagado, explica por qué, y no hay botón A Live");
    barra.verEscala (true); ok (! barra.enEscala(), "ni se puede abrir");
    captura (e, salida.getChildFile ("1_sin_live.png"));

    const auto rec = masterlink::Receiver::shared();
    Falso live (*rec);
    live.modo = 0; live.hasta ([&] { return boton().isVisible(); }, 1500); live.hasta ([] { return false; }, 300);
    ok (! barra.escala.isEnabled() && barra.escala.getTooltip().contains ("apagada"), "con el modo Escala apagado, tampoco, y lo dice");
    live.modo = 1; live.hasta ([&] { return barra.escala.isEnabled(); }, 1500);
    ok (barra.escala.isEnabled() && barra.escala.getTooltip().contains ("Do mayor"), "al encenderlo en Live, se enciende");
    const auto antes = p.resultado();
    barra.escala.onClick(); live.hasta ([] { return false; }, 200);
    const auto fuera = Editar::fueraDeEscala (*p.resultado(), melodica, { 0, Escala::mayor });
    ok (barra.enEscala() && rollo.elegidas() == fuera && p.resultado() == antes && p.porDeshacer().isEmpty(), "abrirlo elige las " + juce::String ((int) fuera.size()) + " de fuera y no cambia nada: " + barra.estado());
    captura (e, salida.getChildFile ("2_escala.png"));
    { auto x = fuera; x.erase (x.begin()); rollo.elegir (x); live.hasta ([] { return false; }, 300); ok (rollo.elegidas() == x, "quitar una de la elección se respeta: " + barra.estado()); }
    const auto dejada = *Editar::buscar (*p.resultado(), *fuera.begin());
    barra.llevar.onClick(); live.hasta ([] { return false; }, 200);
    const auto quedan = Editar::fueraDeEscala (*p.resultado(), melodica, { 0, Escala::mayor });
    ok (quedan == Eleccion { *fuera.begin() } && Editar::buscar (*p.resultado(), *fuera.begin())->tono == dejada.tono, "van todas menos la que se ha quitado: " + barra.estado());
    ok (p.detectado() == antes, "lo detectado no se toca");
    captura (e, salida.getChildFile ("3_llevadas.png"));
    e.deshacer (false); live.hasta ([] { return false; }, 200);
    ok (p.porDeshacer().isEmpty() && Editar::fueraDeEscala (*p.resultado(), melodica, { 0, Escala::mayor }) == fuera, "un solo Ctrl+Z las devuelve todas");
    e.deshacer (true); live.hasta ([] { return false; }, 200);
    {
        juce::MemoryBlock m; p.getStateInformation (m); Procesador q; q.setStateInformation (m.getData(), (int) m.getSize());
        ok (q.resultado() != nullptr && Editar::fueraDeEscala (*q.resultado(), melodica, { 0, Escala::mayor }) == quedan, "y se guarda con el proyecto");
    }
    live.tonica = 6; live.hasta ([&] { return barra.estado().contains ("fuera"); }, 800); live.hasta ([] { return false; }, 300);
    ok (barra.enEscala() && rollo.elegidas() == Editar::fueraDeEscala (*p.resultado(), melodica, { 6, Escala::mayor }), "si cambia la escala en Live, se eligen las de la nueva");
    live.modo = 0; live.hasta ([&] { return ! barra.enEscala(); }, 1500);
    ok (! barra.enEscala() && ! barra.escala.isEnabled(), "si se apaga en Live, se cierra solo");
    live.modo = 1; live.tonica = 0; live.hasta ([&] { return barra.escala.isEnabled(); }, 1500);
    barra.verEscala (true); rollo.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)); ok (! barra.enEscala(), "Esc lo cierra");
    barra.buscarDudosas (true); barra.verEscala (true); ok (barra.enEscala() && ! barra.cortas.isVisible(), "de Dudosas a Escala"); barra.listo.onClick(); ok (! barra.buscando() && barra.notas.isVisible() && barra.escala.isVisible(), "Listo vuelve a las herramientas");
    if (bateria >= 0) { e.verNotas (true, bateria); e.editar (true); live.hasta ([] { return false; }, 300); ok (! barra.escala.isEnabled() && barra.escala.getTooltip().contains (juce::String::fromUTF8 ("batería")), "en la batería no se puede"); }

    // La tonalidad.
    const auto suya = p.tonalidad().escala;
    live.pedido.clear(); live.rechaza = true;
    ok (suya.hay() && boton().isEnabled(), "la tonalidad: " + suya.nombre() + (p.tonalidad().clara ? "" : " (no clara)"));
    boton().onClick(); live.hasta ([&] { return ! p.mensajero.ocupado(); }, 3000); live.hasta ([] { return false; }, 300);
    ok (p.mensajero.error() == "Live no tiene esa escala" && live.tonica == 0, "si Live la rechaza, se dice"); captura (e, salida.getChildFile ("4_rechazada.png"));
    live.rechaza = false; live.pedido.clear(); boton().onClick(); boton().onClick();
    live.hasta ([&] { return ! p.mensajero.ocupado(); }, 3000); live.hasta ([] { return false; }, 400);
    ok (live.pedido == juce::StringArray ("key " + juce::String (suya.tonica) + " " + juce::String (suya.mascara)) && p.mensajero.bien() && p.escalaLive() == suya, "la pone, una sola vez: " + live.pedido.joinIntoString (", ") + " / " + p.mensajero.texto());
    ok (! boton().isEnabled() && boton().getTooltip().contains (juce::String::fromUTF8 ("ya está")), "y ya no hace falta"); captura (e, salida.getChildFile ("5_puesta.png"));
    live.tonica = (suya.tonica + 1) % 12; live.callado = true; live.hasta ([&] { return boton().isEnabled(); }, 1500); boton().onClick();
    p.enviarALive (false); ok (live.hasta ([&] { return ! p.mensajero.ocupado(); }, Live::Mensajero::espera + 2000) && p.mensajero.error().isNotEmpty(), "sin respuesta no se queda esperando: " + p.mensajero.error());
    live.callado = false;

    // Los nombres.
    const auto pista = p.resultado()->pistas[(size_t) melodica].nombre;
    auto nombre = [&] (int cual) { live.atender(); return p.archivoMidi (false, cual).getFileName(); };
    auto cancion = [&] (const char* n) { Osc ("/ml/song").s (n).s ("").dar (*rec); };
    auto escena = [&] (int i, const char* n) { Osc ("/ml/scene").i (i).s (n).dar (*rec); };
    cancion (""); escena (-1, "");
    ok (nombre (melodica) == "Mi audio - " + pista + " - fiel (2).mid", "un proyecto sin guardar: el nombre de siempre, y otro número porque las notas han cambiado");
    cancion ("Mi canci\xc3\xb3n / 1"); escena (2, "Estribillo");
    ok (nombre (melodica) == juce::String::fromUTF8 ("Mi canción  1 - Estribillo - Mi audio - ") + pista + " - fiel.mid", "canción y escena: " + nombre (melodica));
    ok (nombre (-1) == juce::String::fromUTF8 ("Mi canción  1 - Estribillo - Mi audio - fiel.mid"), "todas las pistas: " + nombre (-1));
    escena (3, ""); ok (nombre (-1) == juce::String::fromUTF8 ("Mi canción  1 - Mi audio - fiel.mid"), "una escena sin nombre no pone nada");
    escena (-1, "");
    Osc ("/ml/sections").i (5).i (0).i (2).i (0).f (32.0f).s ("Puente").f (8.0f).s ("Estrofa").dar (*rec);
    p.pulsoProyecto = -1.0; ok (p.seccionLive().isEmpty(), "sin saber dónde está el cursor, ninguna");
    p.pulsoProyecto = 4.0;  ok (p.seccionLive().isEmpty(), "antes del primer localizador, ninguna");
    p.pulsoProyecto = 8.0;  ok (p.seccionLive() == "Estrofa", "en el localizador, el suyo: " + p.seccionLive());
    p.pulsoProyecto = 31.9; ok (p.seccionLive() == "Estrofa", "hasta el siguiente");
    p.pulsoProyecto = 90.0; ok (p.seccionLive() == "Puente", "y el último, hasta el final");
    cancion ("Mi audio"); ok (nombre (-1) == "Puente - Mi audio - fiel.mid", "la canción no se repite si el audio se llama igual: " + nombre (-1));
    { const auto l = std::string (90, 'a'); cancion (l.c_str()); escena (1, l.c_str()); const auto f = p.archivoMidi (true, melodica); ok (f.existsAsFile() && f.getFileName().length() < 120, "nombres larguísimos: se acortan (" + juce::String (f.getFullPathName().length()) + ")"); }
    escena (1, "Estribillo"); live.pedido.clear(); p.enviarALive (false); live.hasta ([&] { return ! p.mensajero.ocupado(); }, 8000);
    ok (p.mensajero.bien() && live.pedido[0].startsWith ("track ") && ! live.pedido[0].contains ("Estribillo") && live.pedido[1].contains (" - Estribillo "), "a Live: la pista con su nombre y el clip con la sección: " + live.pedido[0] + ", " + live.pedido[1]);
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
