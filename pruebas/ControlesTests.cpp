// Todos los controles de la ventana, uno por uno y usados como se usan: cambian algo, Ctrl+Z lo devuelve de una vez, Ctrl+Y lo repite,
// el DAW se entera, y el proyecto guardado se abre igual en otra ventana. Moverse por ella se guarda, pero ni se deshace ni avisa.
//   AtmTests controles carpeta resultado.json   (con WAVIDI_SESIONES = carpeta/sesiones)
#include "Comun.h"

void mandarTeclas (void* ventana, const std::string& texto);

void fingirLive (const juce::File& audio);

namespace
{
using M = juce::ModifierKeys;
void esperaMs (int ms) { esperar ([] { return false; }, ms); }
juce::String u (const char* t) { return juce::String::fromUTF8 (t); }

struct Daw final : juce::AudioProcessorListener
{
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override { veces += d.nonParameterStateChanged; }
    int veces = 0;
};

juce::MemoryBlock guardar (Procesador& p) { juce::MemoryBlock b; p.getStateInformation (b); return b; }
juce::ValueTree arbol (Procesador& p) { const auto b = guardar (p); return juce::ValueTree::readFromData (b.getData(), b.getSize()); }
juce::MemoryBlock midis (Procesador& p) { juce::MemoryOutputStream m; for (const bool c : { false, true }) if (! c || p.puedeCuantizar()) p.midi (c).writeTo (m, 1); return m.getMemoryBlock(); }

juce::String titulo (juce::Component& c) { const auto t = c.getTitle(); auto* b = dynamic_cast<juce::Button*> (&c); return t.isEmpty() && b != nullptr ? b->getButtonText() : t; }
juce::Component* hallar (juce::Component& raiz, const juce::String& nombre)
{
    if (! raiz.isVisible()) return nullptr;
    if (titulo (raiz) == nombre) return &raiz;
    for (auto* h : raiz.getChildren()) if (auto* r = hallar (*h, nombre)) return r;
    return nullptr;
}

/** Lo que enseña la ventana, control a control. */
juce::StringArray huella (Editor& e)
{
    juce::StringArray s;
    std::function<void (juce::Component&)> mira = [&] (juce::Component& c)
    {
        if (! c.isVisible() || &c == &e.guia() || &c == &e.vistas().barra) return;
        const auto t = titulo (c);
        if (auto* m = dynamic_cast<Mando*> (&c)) s.add (t + " = " + juce::String (m->dame()) + (m->isEnabled() ? "" : " (apagado)"));
        else if (auto* l = dynamic_cast<juce::ComboBox*> (&c)) { s.add (t + " = " + l->getText()); return; }
        else if (auto* d = dynamic_cast<juce::Slider*> (&c)) { s.add (t + " = " + juce::String (d->getValue(), 5)); return; }
        else if (auto* b = dynamic_cast<juce::Button*> (&c)) { if (t != "Deshacer" && t != "Rehacer") s.add (t + (b->getToggleState() ? " [x]" : "") + (b->isEnabled() ? "" : " (apagado)")); }
        for (auto* h : c.getChildren()) mira (*h);
    };
    mira (e.superficie());
    const auto& l = e.tramo(); const auto& b = e.vistas().barra;
    s.add ("region " + juce::String (l.region.getStart(), 4) + " a " + juce::String (l.region.getEnd(), 4));
    s.add ("se ve " + juce::String ((int) l.ver) + ", pista " + juce::String (l.pista) + (l.seguir ? ", sigue" : "") + (e.vistas().enNotas() ? ", notas" : ", pistas") + (e.vistas().rollo.editando() ? ", editando" : ""));
    s.add ("dudosas " + juce::String (b.cortas.dame()) + " y " + juce::String (b.flojas.dame())); s.add ("suena: " + e.textoOidas());
    return s;
}
juce::StringArray tramoVisto (Editor& e)
{
    const auto& l = e.tramo(); const auto [filas, arriba] = e.vistas().rollo.ampliacion();
    return { "tramo " + juce::String (l.inicio, 4) + " + " + juce::String (l.visible, 4), "filas " + juce::String (filas, 3) + " desde " + juce::String (arriba, 3),
             "onda " + juce::String (l.altura, 3) + (e.vistas().onda.ampliada() ? " grande" : ""), "ventana " + juce::String (e.getWidth()) + " x " + juce::String (e.getHeight()) };
}
/** Solo lo que se elige: moverse por la ventana no se deshace. */
juce::ValueTree sinVista (juce::ValueTree t) { t = t.createCopy(); for (const char* k : { "vista", "vistaPista", "vistaDesde", "vistaTramo", "vistaFilas", "vistaArriba" }) t.removeProperty (k, nullptr); return t; }
juce::String distinto (const juce::StringArray& a, const juce::StringArray& b)
{
    juce::StringArray d;
    for (const auto& x : a) if (! b.contains (x)) d.add (x);
    for (const auto& x : b) if (! a.contains (x)) d.add ("-> " + x);
    return d.joinIntoString ("; ");
}
juce::String distinto (const juce::ValueTree& a, const juce::ValueTree& b)
{
    juce::StringArray d;
    for (int k = 0; k < 2; ++k)
        for (int i = 0; i < (k ? b : a).getNumProperties(); ++i)
            if (const auto n = (k ? b : a).getPropertyName (i); a[n] != b[n]) d.addIfNotAlreadyThere (n.toString() + ": " + a[n].toString().substring (0, 60) + " -> " + b[n].toString().substring (0, 60));
    return d.joinIntoString ("; ");
}

/** Lo que se ve de las vistas. Siempre al mismo tamaño: así sale también lo que se haya quedado sin redibujar. */
juce::Image foto (Editor& e) { auto& v = e.vistas(); return v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); }
int distintos (const juce::Image& a, const juce::Image& b)
{
    if (a.getBounds() != b.getBounds()) return -1;
    const juce::Image::BitmapData x (a, juce::Image::BitmapData::readOnly), y (b, juce::Image::BitmapData::readOnly);
    int n = 0;
    for (int j = 0; j < a.getHeight(); ++j) for (int i = 0; i < a.getWidth(); ++i) n += x.getPixelColour (i, j) != y.getPixelColour (i, j);
    return n;
}

/** El ratón sobre un control, con los mismos sucesos que manda la ventana. */
struct Raton
{
    juce::Component& c;
    juce::Point<float> abajo {};
    juce::MouseEvent suceso (juce::Point<float> p, int m, int clics, bool movido) const
    {
        const auto t = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), p, M (m), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, t, abajo, t, clics, movido };
    }
    static constexpr int izq = M::leftButtonModifier;
    void clic (juce::Point<float> p, int m = izq, int clics = 1) { abajo = p; c.mouseDown (suceso (p, m, clics, false)); if (clics == 2) c.mouseDoubleClick (suceso (p, m, 2, false)); c.mouseUp (suceso (p, m, clics, false)); }
    void doble (juce::Point<float> p) { clic (p); clic (p, izq, 2); }
    void arrastrar (juce::Point<float> a, juce::Point<float> b, int m = izq)
    {
        abajo = a; c.mouseDown (suceso (a, m, 1, false));
        for (int i = 1; i <= 6; ++i) { c.mouseDrag (suceso (a + (b - a) * ((float) i / 6.0f), m, 1, true)); if (i == 3) esperaMs (45); }   // a medias, que la ventana lata
        c.mouseUp (suceso (b, m, 1, true));
    }
    void rueda (juce::Point<float> p, float dy, int m = 0) { juce::MouseWheelDetails w {}; w.deltaY = dy; c.mouseWheelMove (suceso (p, m, 0, false), w); }
    juce::Point<float> en (float x, float y) const { return { (float) c.getWidth() * x, (float) c.getHeight() * y }; }
};
}

int pruebaControles (const juce::File& salida, const juce::File& json)
{
    salida.createDirectory();
    const auto casa = Sesiones::carpeta();
    if (casa != salida.getChildFile ("sesiones")) { ok (false, "falta WAVIDI_SESIONES: aqui no se tocan las de verdad"); return 1; }
    casa.deleteRecursively(); casa.createDirectory();
    const auto suya = casa.getChildFile ("2026-12-24 100000 prueba"), otra = casa.getChildFile ("2026-12-24 110000 otra");
    json.getParentDirectory().copyDirectoryTo (suya); json.getParentDirectory().copyDirectoryTo (otra);

    Daw daw;
    Procesador p; p.setPlayConfigDetails (2, 2, 44100, 512); p.prepareToPlay (44100, 512); p.addListener (&daw);
    p.bpmProyecto = 98.0;
    p.ultimoAudio = suya.getChildFile ("escucha.wav"); p.conversion.alTerminar (suya.getChildFile ("resultado.json"));
    if (p.resultado() == nullptr) { ok (false, "no se lee la conversion"); return 1; }
    ok (p.porDeshacer().isEmpty() && p.porRehacer().isEmpty(), "recien convertido no hay nada que deshacer");
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto* ventana = dynamic_cast<Editor*> (base.get());
    ventana->addToDesktop (0); ventana->setTopLeftPosition (-3000, 0); ventana->setVisible (true); esperaMs (150);
    auto e = [&]() -> Editor& { return *ventana; };
    auto control = [&] (const juce::String& n) -> juce::Component&
    {
        static juce::Component nada;
        if (auto* c = hallar (e().superficie(), n)) return *c;
        ok (false, "no se encuentra " + n);
        return nada;
    };
    auto lista = [&] (const char* n, int id) { return [&, n, id] { if (auto* c = dynamic_cast<juce::ComboBox*> (&control (u (n)))) c->setSelectedId (id, juce::sendNotificationSync); }; };
    auto boton = [&] (const char* n) { return [&, n] { if (auto* b = dynamic_cast<juce::Button*> (&control (u (n)))) { ok (b->isEnabled(), "encendido: " + u (n)); b->triggerClick(); } }; };
    auto tecla = [&] (int k) { return e().keyPressed (juce::KeyPress (k, M::commandModifier, 0)); };
    auto cuadro = [] { return dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent()); };
    auto escribir = [&] (const char* t) { if (esperar ([&] { return cuadro() != nullptr; }, 1000)) { esperaMs (80); mandarTeclas (cuadro()->getWindowHandle(), t); esperar ([&] { return cuadro() == nullptr; }, 1500); } else ok (false, "no se abre el cuadro"); };

    const auto arbol0 = arbol (p); const auto huella0 = huella (e()); const auto midi0 = midis (p);
    int probados = 0, fotos = 0;
    const auto leidas = [] (Procesador& x) { return x.picos.hecho() >= 1.0f && x.leerOndas() == (int) x.resultado()->separadas.size(); };
    ok (esperar ([&] { return leidas (p); }, 30000), "se leen todas las ondas");

    /** Otro proyecto abierto con lo guardado, con su ventana. */
    struct Otra { std::unique_ptr<Procesador> p; std::unique_ptr<juce::AudioProcessorEditor> v; Editor& e() { return dynamic_cast<Editor&> (*v); } };
    auto reabrir = [&]
    {
        Otra q; q.p = std::make_unique<Procesador>(); q.p->bpmProyecto = 98.0; q.p->prepareToPlay (44100, 512);
        const auto g = guardar (p); q.p->setStateInformation (g.getData(), (int) g.getSize());
        q.v.reset (q.p->createEditor()); esperaMs (50);
        return q;
    };

    /** Un control que se puede deshacer. */
    auto prueba = [&] (const juce::String& que, const std::function<void()>& usa)
    {
        ++probados;
        esperaMs (40);
        const auto a = arbol (p); const auto ha = huella (e()); const auto ma = midis (p); const auto previo = p.porDeshacer();
        const bool conFoto = ! e().vistas().rollo.editando();     // al editar se ven las notas elegidas, que no se guardan
        if (conFoto) foto (e());
        daw.veces = 0; usa(); esperaMs (50); const int n1 = daw.veces;
        if (conFoto) { foto (e()); esperaMs (150); }              // JUCE apaga un botón pulsado una décima después de pintarlo, y fuera de la pantalla no se pinta solo
        const auto vista = conFoto ? foto (e()) : juce::Image(); const double cursor = p.escucha.posicion();
        const auto b = arbol (p); const auto hb = huella (e()); const auto mb = midis (p); const auto paso = p.porDeshacer();
        juce::StringArray mal;
        if (a.isEquivalentTo (b)) mal.add ("no cambia nada que se guarde");
        if (n1 < 1 || n1 > 3) mal.add ("avisa al DAW " + juce::String (n1) + " veces");
        if (paso.isEmpty()) mal.add ("no se puede deshacer");
        const auto igual = [&] (const char* cuando, const juce::ValueTree& t, const juce::StringArray& h, const juce::MemoryBlock& m)
        {
            if (! arbol (p).isEquivalentTo (t)) mal.add (u (cuando) + " no guarda lo mismo: " + distinto (t, arbol (p)));
            if (huella (e()) != h) mal.add (u (cuando) + " no se ve lo mismo: " + distinto (h, huella (e())));
            if (midis (p) != m) mal.add (u (cuando) + " no salen los mismos MIDI");
        };
        daw.veces = 0; if (! tecla ('z')) mal.add ("Ctrl+Z no llega"); esperaMs (40);
        igual ("deshecho", a, ha, ma);
        if (daw.veces < 1) mal.add ("deshacer no avisa al DAW");
        if (p.porDeshacer() != previo) mal.add ("no se deshace de una vez: queda " + p.porDeshacer());
        daw.veces = 0; tecla ('y'); esperaMs (40);
        igual ("rehecho", b, hb, mb);
        if (daw.veces < 1) mal.add ("rehacer no avisa al DAW");
        {
            auto q = reabrir();
            if (! arbol (*q.p).isEquivalentTo (b)) mal.add ("al abrirlo no es lo guardado: " + distinto (b, arbol (*q.p)));
            if (huella (q.e()) != hb) mal.add ("al abrirlo no se ve igual: " + distinto (hb, huella (q.e())));
            if (midis (*q.p) != mb) mal.add ("al abrirlo no salen los mismos MIDI");
            if (q.p->porDeshacer().isNotEmpty()) mal.add ("recien abierto dice que hay algo que deshacer");
            if (conFoto)
            {
                ++fotos;
                q.p->escucha.irA (cursor);
                if (! esperar ([&] { return leidas (*q.p); }, 20000)) mal.add ("no se leen las ondas");
                esperaMs (70);
                const auto nueva = foto (q.e());
                if (const int d = distintos (vista, nueva); d != 0)
                {
                    mal.add ("lo dibujado no es lo mismo que al abrir: " + juce::String (d) + " puntos");
                    for (int k = 0; k < 2; ++k) { juce::FileOutputStream f (salida.getChildFile ("dif_" + juce::String (probados) + (k ? "_nueva.png" : "_vieja.png"))); f.setPosition (0); f.truncate(); juce::PNGImageFormat().writeImageToStream (k ? nueva : vista, f); }
                }
            }
        }
        // Y con los botones de la cabecera.
        boton ("Deshacer")(); esperaMs (50); igual ("con el boton", a, ha, ma);
        boton ("Rehacer")(); esperaMs (50); igual ("con el otro boton", b, hb, mb);
        ok (mal.isEmpty(), que + u (" («") + paso + u ("»)") + (mal.isEmpty() ? juce::String() : ": " + mal.joinIntoString (" | ")));
    };
    /** Algo que no cambia ningún ajuste. */
    auto calla = [&] (const juce::String& que, const std::function<void()>& usa)
    {
        esperaMs (40);
        const auto a = arbol (p); const auto previo = p.porDeshacer(); const int n = p.cambios;
        daw.veces = 0; usa(); esperaMs (60);
        const auto d = distinto (sinVista (a), sinVista (arbol (p)));
        ok (daw.veces == 0 && p.porDeshacer() == previo && p.cambios == n && d.isEmpty(), que + ": ni avisa ni deja nada que deshacer" + (d.isEmpty() ? juce::String() : " (" + d + ")"));
    };

    std::cout << "--- Cabecera" << std::endl;
    if (auto* c = dynamic_cast<juce::ComboBox*> (&control (u ("Qué suena"))))
        for (int i = c->getNumItems(); i >= 1; --i) prueba (u ("Qué suena: ") + c->getItemText (i - 1), lista ("Qué suena", i));
    calla ("elegir lo que ya estaba", lista ("Qué suena", 1));

    std::cout << "--- Tempo y afinacion" << std::endl;
    prueba ("Tempo: el del proyecto", lista ("Tempo", 2));
    prueba ("Tempo: escrito", [&] { lista ("Tempo", 3)(); escribir ("a87,5\r"); });
    calla ("escribir un tempo y arrepentirse", [&] { lista ("Tempo", 3)(); escribir ("60\x1b"); if (auto* d = cuadro()) { d->exitModalState (0); esperaMs (60); } });
    calla ("escribir un tempo imposible", [&] { lista ("Tempo", 3)(); escribir ("5\r"); });
    prueba (u ("Tempo: automático"), lista ("Tempo", 1));
    for (const char* b : { "±12", "±24", "±48", "±2" }) prueba ("Pitch bend " + u (b), boton (b));

    std::cout << "--- Llevar al DAW" << std::endl;
    const bool cuantiza = control (u ("Rejilla del MIDI cuantizado")).isEnabled();
    if (cuantiza)
    {
        if (auto* c = dynamic_cast<juce::ComboBox*> (&control (u ("Rejilla del MIDI cuantizado"))))
            for (int i = c->getNumItems(); i >= 1; --i) prueba ("Rejilla: " + c->getItemText (i - 1), lista ("Rejilla del MIDI cuantizado", i));
        prueba ("Ajuste, arrastrando", [&] { Raton r { control ("Ajuste") }; r.arrastrar (r.en (0.5f, 0.5f), r.en (0.5f, 0.5f) - juce::Point<float> (90.0f, 0.0f)); });
        prueba ("Ajuste, otro arrastre", [&] { Raton r { control ("Ajuste") }; r.arrastrar (r.en (0.5f, 0.5f), r.en (0.5f, 0.5f) + juce::Point<float> (30.0f, 0.0f)); });
        calla ("Ajuste, sin moverlo", [&] { Raton r { control ("Ajuste") }; r.clic (r.en (0.5f, 0.5f)); });
        prueba ("Ajuste, doble clic", [&] { Raton r { control ("Ajuste") }; r.doble (r.en (0.5f, 0.5f)); });
    }
    else std::cout << "   (sin pulso: la rejilla y el ajuste estan apagados)" << std::endl;

    std::cout << "--- Escucha" << std::endl;
    prueba ("Original", boton ("Original"));
    prueba ("Mezcla, arrastrando", [&] { Raton r { control (u ("Mezcla entre original y MIDI")) }; r.arrastrar (r.en (0.1f, 0.5f), r.en (0.8f, 0.5f)); });
    esperaMs (520);
    prueba ("Mezcla, tres pasos de rueda", [&] { Raton r { control (u ("Mezcla entre original y MIDI")) }; for (int i = 0; i < 3; ++i) { r.rueda (r.en (0.5f, 0.5f), -0.2f); esperaMs (60); } });
    esperaMs (520);
    prueba ("Mezcla, doble clic", [&] { Raton r { control (u ("Mezcla entre original y MIDI")) }; r.doble (r.en (0.2f, 0.5f)); });
    prueba ("MIDI", boton ("MIDI")); prueba ("Los dos", boton ("Los dos"));
    prueba ("Igualar volumen, quitarlo", boton ("Igualar volumen")); prueba ("Igualar volumen, ponerlo", boton ("Igualar volumen"));
    auto& onda = e().vistas().onda;
    auto enOnda = [&] (double s) { return juce::Point<float> (onda.x (s), 40.0f); };
    const double T = e().tramo().visible;                    // lo que cabe a la vista: más allá, al arrastrar, la vista se mueve
    prueba (u ("Región, marcarla en la onda"), [&] { Raton r { onda }; r.arrastrar (enOnda (T * 0.2), enOnda (T * 0.5)); });
    prueba (u ("Región, mover un borde"), [&] { Raton r { onda }; r.arrastrar (enOnda (T * 0.5), enOnda (T * 0.7)); });
    calla ("pulsar dentro", [&] { Raton r { onda }; r.clic (enOnda (T * 0.4)); });
    prueba (u ("Región, pulsar fuera"), [&] { Raton r { onda }; r.clic (enOnda (T * 0.9)); });
    prueba (u ("Región, otra vez"), [&] { Raton r { onda }; r.arrastrar (enOnda (T * 0.3), enOnda (T * 0.6)); });
    prueba (u ("Región, su botón"), boton ("Quitar la región"));
    calla ("escuchar y parar", [&] { boton ("Escuchar")(); esperaMs (120); boton ("Parar")(); esperaMs (60); });
    prueba (u ("Seguir, quitarlo"), boton ("Seguir")); prueba (u ("Seguir, ponerlo"), boton ("Seguir"));

    const int pistas = (int) p.resultado()->pistas.size();
    if (pistas > 1)
    {
        std::cout << "--- Pistas" << std::endl;
        auto& filas = e().vistas().pistas;
        auto oye = [&] (int i, bool sola) { return [&, i, sola] { filas.oir (i, sola)->triggerClick(); }; };
        prueba ("S en la primera", oye (0, true)); prueba ("S en la segunda", oye (1, true)); prueba ("quitar la S", oye (1, true));
        prueba ("M en la primera", oye (0, false)); prueba ("M en la segunda", oye (1, false)); prueba ("quitar una M", oye (0, false)); prueba ("quitar la otra", oye (1, false));
        prueba ("cambiar el nombre", [&] { e().ordenPista (0, MenuPistas::nombre); escribir ("Mia\r"); });
        calla ("cambiarlo por el mismo", [&] { e().ordenPista (0, MenuPistas::nombre); escribir ("Mia\r"); });
        prueba ("cambiar el instrumento", [&] { e().ordenPista (1, MenuPistas::instrumento + 9); });
        prueba ("quitar una pista", [&] { e().ordenPista (0, MenuPistas::quitar); });
        prueba ("recuperarla", [&] { e().ordenPista (1, MenuPistas::recuperar); });
        prueba ("volver a lo detectado", [&] { e().ordenPista (1, MenuPistas::volver); });
        prueba ("unir dos", [&] { e().ordenPista (1, MenuPistas::unir); });
        prueba (u ("añadir una"), [&] { e().ordenPista (-1, MenuPistas::anadir + 1); });
        prueba (u ("añadir una de batería"), [&] { e().ordenPista (-1, MenuPistas::anadirBateria); });
        prueba (u ("sola la que se ha añadido"), oye (pistas, true));
        prueba ("quitarla mientras suena sola", [&] { e().ordenPista (pistas, MenuPistas::quitar); });
    }

    std::cout << "--- Notas" << std::endl;
    int cual = 0; while (p.resultado()->pistas[(size_t) cual].quitada || p.resultado()->pistas[(size_t) cual].notas.size() < 6) ++cual;
    calla (u ("ver las notas de una pista"), [&] { e().verNotas (true, cual); esperaMs (60); e().verNotas (false); });
    e().verNotas (true, cual); esperaMs (80);
    prueba (u ("Qué se ve: dentro del fiel"), lista ("Qué se ve", 2));
    if (cuantiza) prueba (u ("Qué se ve: dentro del cuantizado"), lista ("Qué se ve", 3));
    prueba (u ("Qué se ve: lo detectado"), lista ("Qué se ve", 1));

    std::cout << "--- Editar" << std::endl;
    e().editar (true); esperaMs (80);
    auto& rollo = e().vistas().rollo; auto& barra = e().vistas().barra;
    const bool bateria = p.resultado()->pistas[(size_t) cual].bateria;
    auto todas = [&] { Eleccion s; for (const auto& n : p.resultado()->pistas[(size_t) cual].notas) s.insert ({ cual, n.id }); rollo.elegir (s); esperaMs (20); };
    auto mando = [&] (Mando& m, float dx) { return [&m, dx] { Raton r { m }; r.arrastrar (r.en (0.5f, 0.5f), r.en (0.5f, 0.5f) + juce::Point<float> (dx, 0.0f)); }; };
    auto orden = [&] (int n) { return [&, n] { barra.orden (n); }; };
    todas();
    prueba ("Fuerza", mando (barra.fuerza, 40.0f)); todas();
    if (barra.cents.isEnabled())
    {
        prueba ("Cents", mando (barra.cents, 180.0f)); todas();
        prueba (u ("Expresión"), mando (barra.expresion, 80.0f)); todas();
        prueba ("escribir el semitono que suena", orden (1)); todas();
        prueba (u ("centrar la afinación"), orden (2)); todas();
        prueba ("a tono fijo", orden (3)); todas();
    }
    else std::cout << "   (en esta pista no hay afinacion que cambiar)" << std::endl;
    if (! bateria) { prueba ("subir una octava", orden (4)); todas(); prueba ("bajarla", orden (5)); todas(); }
    if (barra.rejilla.isEnabled()) { prueba ("A la rejilla", [&] { barra.rejilla.triggerClick(); }); todas(); }
    prueba ("volver a lo detectado, las elegidas", orden (8));
    const auto nota = [&] (int k) { return p.resultado()->pistas[(size_t) cual].notas[(size_t) k]; };
    e().tramo().poner (juce::jmax (0.0, nota (0).inicio - 0.5), 8.0); esperaMs (60);
    prueba ("mover una nota con el raton", [&] { Raton r { rollo }; const auto c = rollo.caja (nota (0)).getCentre(); r.arrastrar (c, c + juce::Point<float> (60.0f, 0.0f)); });
    prueba ("con las flechas", [&] { rollo.elegir ({ { cual, nota (0).id } }); rollo.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)); });
    prueba (u ("añadir una con doble clic"), [&] { Raton r { rollo };
        // En la fila de la primera, donde no haya nada.
        const auto n0 = nota (0); double t = e().tramo().inicio + 0.1;
        for (; std::any_of (p.resultado()->pistas[(size_t) cual].notas.begin(), p.resultado()->pistas[(size_t) cual].notas.end(), [&] (const auto& n) { return n.tono == n0.tono && t > n.inicio - 0.15 && t < juce::jmax (n.fin, n.inicio + 0.06) + 0.15; });) t += 0.05;
        r.doble ({ rollo.x (t), rollo.caja (n0).getCentreY() });
    });
    if (! bateria)
    {
        // La más larga de las que suenan sin otra a la vez: a un acorde no se le puede dar una curva por nota.
        const auto& v = p.resultado()->pistas[(size_t) cual].notas; int k = -1;
        for (int i = 0; i < (int) v.size(); ++i)
            if (std::none_of (v.begin(), v.end(), [&] (const auto& n) { return n.id != v[(size_t) i].id && n.inicio < v[(size_t) i].fin && n.fin > v[(size_t) i].inicio; }) && (k < 0 || v[(size_t) i].fin - v[(size_t) i].inicio > v[(size_t) k].fin - v[(size_t) k].inicio)) k = i;
        ok (k >= 0, "hay una nota suelta para dibujarle la afinacion");
        if (k >= 0)
        {
            e().tramo().poner (nota (k).inicio - 0.2, nota (k).fin - nota (k).inicio + 0.4); esperaMs (60);
            prueba ("dibujar una curva", [&] { rollo.ponerUtil (Rollo::Util::curva); Raton r { rollo }; const auto c = rollo.caja (nota (k)); r.arrastrar ({ c.getX() + 1.0f, c.getCentreY() }, { c.getRight() - 1.0f, c.getCentreY() - 8.0f }); rollo.ponerUtil (Rollo::Util::notas); });
        }
    }
    prueba ("borrar con Supr", [&] { rollo.elegir ({ { cual, nota (0).id } }); rollo.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)); });
    prueba ("pasar notas a una pista nueva", [&] { rollo.elegir ({ { cual, nota (0).id }, { cual, nota (1).id } }); barra.orden (MenuPistas::anadir + 3); });
    calla ("elegir notas y cambiar de herramienta", [&] { todas(); rollo.ponerUtil (Rollo::Util::curva); rollo.ponerUtil (Rollo::Util::notas); });
    prueba (u ("que no suene la nota al tocarla"), orden (10)); prueba ("que suene", orden (10));

    calla ("abrir Dudosas", [&] { barra.buscarDudosas (true); });
    auto elegidasBien = [&] { return rollo.elegidas() == Editar::dudosas (*p.resultado(), cual, p.cortas * 0.001, juce::roundToInt (p.flojas)); };
    if (! bateria) prueba (u ("Dudosas: más cortas de"), mando (barra.cortas, 120.0f));
    prueba (u ("Dudosas: más flojas de"), mando (barra.flojas, 70.0f));
    { const bool a = elegidasBien(); tecla ('z'); esperaMs (40); const bool b = elegidasBien(); tecla ('y'); esperaMs (40); ok (a && b && elegidasBien(), "y las elegidas son las que dicen los limites, tambien al deshacer"); }
    calla ("cerrar Dudosas", [&] { barra.buscarDudosas (false); });
    if (! bateria)
    {
        fingirLive ({}); esperaMs (250);
        calla ("abrir y cerrar Escala", [&] { barra.escala.onClick(); esperaMs (40); barra.listo.onClick(); });
        const Escala doM { 0, Escala::mayor };
        if (! Editar::fueraDeEscala (*p.resultado(), cual, doM).empty())
            prueba ("llevar a la escala", [&] { fingirLive ({}); barra.verEscala (true); barra.llevar.onClick(); ok (Editar::fueraDeEscala (*p.resultado(), cual, doM).empty(), "no queda ninguna fuera"); barra.verEscala (false); });
        esperaMs (4200);     // hasta que se note que ya no hay MASTER LINK: lo de despues se compara con la ventana de siempre
    }
    prueba ("quitar todos los cambios", orden (9));
    captura (e(), salida.getChildFile ("1_editar.png"), 1.5f);

    std::cout << "--- Todo seguido" << std::endl;
    {
        const auto fin = arbol (p); const auto huellaFin = huella (e()); const auto midiFin = midis (p);
        int n = 0; while (tecla ('z') && p.porDeshacer().isNotEmpty() && ++n < 600) {}
        esperaMs (60);
        ok (sinVista (arbol (p)).isEquivalentTo (sinVista (arbol0)) && midis (p) == midi0, "deshacer " + juce::String (n + 1) + " pasos deja todo como al principio: " + distinto (sinVista (arbol0), sinVista (arbol (p))));
        e().editar (false); e().verNotas (p.resultado()->visibles() == 1, Linea::unica (*p.resultado())); esperaMs (60);
        ok (huella (e()) == huella0, "y la ventana tambien: " + distinto (huella0, huella (e())));
        int m = 0; while (p.porRehacer().isNotEmpty() && tecla ('y') && ++m < 600) {}
        e().verNotas (true, cual); e().editar (true); esperaMs (60);
        ok (m == n + 1 && sinVista (arbol (p)).isEquivalentTo (sinVista (fin)) && midis (p) == midiFin, "y rehacerlos, como al final: " + distinto (sinVista (fin), sinVista (arbol (p))));
        ok (huella (e()) == huellaFin, "tambien en la ventana: " + distinto (huellaFin, huella (e())));
        ok (tecla ('y') && arbol (p).getProperty ("tempo") == fin["tempo"], "sin nada mas que rehacer, la tecla no se escapa al DAW");
    }

    std::cout << "--- Moverse por la ventana" << std::endl;
    int vistas = 0;
    auto mirada = [&] (const juce::String& que, const std::function<void()>& usa)
    {
        ++vistas; esperaMs (40);
        const auto previo = p.porDeshacer(); const int n = p.cambios; const auto antes = huella (e()), antesT = tramoVisto (e());
        daw.veces = 0; usa(); esperaMs (250);
        const auto h = huella (e()), t = tramoVisto (e());
        juce::StringArray mal;
        if (h == antes && t == antesT) mal.add ("no hace nada");
        if (daw.veces > 0 || p.cambios != n || p.porDeshacer() != previo) mal.add ("cuenta como un cambio");
        { auto q = reabrir(); if (huella (q.e()) != h || tramoVisto (q.e()) != t) mal.add ("al abrir el proyecto no se ve igual: " + distinto (h, huella (q.e())) + " / " + distinto (t, tramoVisto (q.e()))); }
        base.reset(); base.reset (p.createEditor()); ventana = dynamic_cast<Editor*> (base.get()); ventana->addToDesktop (0); ventana->setTopLeftPosition (-3000, 0); ventana->setVisible (true); esperaMs (90);
        if (huella (e()) != h || tramoVisto (e()) != t) mal.add ("al cerrar y abrir la ventana no se ve igual: " + distinto (h, huella (e())) + " / " + distinto (t, tramoVisto (e())));
        ok (mal.isEmpty(), que + (mal.isEmpty() ? juce::String (": se guarda y no es un cambio") : ": " + mal.joinIntoString (" | ")));
    };
    mirada (u ("pestaña Pistas"), boton ("PISTAS")); mirada (u ("pestaña Notas"), boton ("NOTAS"));
    if (p.resultado()->visibles() > 1) mirada ("otra pista", [&] { int k = 0; while (k == cual || p.resultado()->pistas[(size_t) k].quitada || p.resultado()->pistas[(size_t) k].bateria) ++k; lista ("Pista que se ve", k + 2)(); });
    if (p.resultado()->visibles() > 1) mirada ("esa otra vez", lista ("Pista que se ve", cual + 2));
    mirada (u ("pestaña Editar"), boton ("EDITAR"));
    mirada ("Acercar", boton ("Acercar")); mirada ("Acercar mas", boton ("Acercar")); mirada ("Alejar", boton ("Alejar"));
    mirada ("moverse con la rueda y Mayus", [&] { Raton r { e().vistas().rollo }; r.rueda (r.en (0.5f, 0.5f), -0.4f, M::shiftModifier); });
    mirada ("acercarse con la rueda", [&] { Raton r { e().vistas().rollo }; r.rueda (r.en (0.7f, 0.5f), 0.4f); });
    if (! bateria) mirada ("ampliar a lo alto con Alt", [&] { Raton r { e().vistas().rollo }; r.rueda (r.en (0.7f, 0.3f), 0.5f, M::altModifier); });
    mirada ("ampliar la onda", [&] { Raton r { e().vistas().onda }; r.clic ({ 10.0f, 45.0f }); });
    mirada ("su altura", [&] { Raton r { e().vistas().onda }; r.rueda ({ 10.0f, 45.0f }, 0.5f); });
    const auto pantalla = Editor::areaPantalla(); const int menor = Editor::anchoMaximo (pantalla) * 9 / 10;
    mirada ("el tamano de la ventana", [&] { e().setSize (menor, juce::roundToInt (menor * 0.65)); });
    captura (e(), salida.getChildFile ("2_ampliada.png"), 1.0f);
    mirada ("Todo", boton ("Todo"));

    std::cout << "--- Otras conversiones" << std::endl;
    {
        p.conversion.alTerminar (suya.getChildFile ("resultado.json")); esperaMs (80);
        const bool habia = p.porDeshacer().isNotEmpty();
        const auto recien = midis (p); bool bien = true; int n = 0;
        while (p.deshacer() && ++n < 600) bien = bien && p.resultado() == p.detectado();
        ok (habia && bien && n > 10, "al convertir otra vez, los ajustes se siguen pudiendo deshacer (" + juce::String (n) + ") y las notas de antes no");
        const auto s = Sesion::leer (otra);
        ok (s && p.abrir (*s) && p.porDeshacer().isEmpty() && p.porRehacer().isEmpty(), "al abrir otra de Recientes se empieza de cero");
    }
    {
        // Un proyecto de antes de esto: sin nada de lo nuevo.
        auto t = arbol0.createCopy();
        for (const char* k : { "seguir", "verComo", "cortas", "flojas", "vista", "vistaPista", "vistaDesde", "vistaTramo", "vistaFilas", "vistaArriba", "ondaGrande", "ondaAltura" }) t.removeProperty (k, nullptr);
        juce::MemoryOutputStream m; t.writeToStream (m);
        Procesador q; q.setStateInformation (m.getData(), (int) m.getDataSize());
        std::unique_ptr<juce::AudioProcessorEditor> v (q.createEditor()); esperaMs (60); auto& w = dynamic_cast<Editor&> (*v);
        ok (q.seguir && q.ver == 0 && q.cortas == 60.0 && q.flojas == 30.0 && w.vistas().enNotas() == (pistas == 1) && w.tramo().visible == juce::jmin (16.0, w.tramo().duracion), "un proyecto de una version anterior se abre como siempre");
        // Y uno roto, con números imposibles.
        for (const char* k : { "verComo", "cortas", "flojas", "vista", "vistaPista", "vistaDesde", "vistaTramo", "vistaFilas", "vistaArriba", "ondaAltura" }) t.setProperty (k, k[0] == 'v' ? 9.0e30 : -1.0e30, nullptr);
        juce::MemoryOutputStream roto; t.writeToStream (roto);
        Procesador z; z.setStateInformation (roto.getData(), (int) roto.getDataSize());
        std::unique_ptr<juce::AudioProcessorEditor> x (z.createEditor()); esperaMs (60); x->setSize (1200, 780);
        ok (z.resultado() != nullptr && z.ver >= 0 && z.ver <= 2 && z.cortas >= 0 && z.flojas >= 0, "y uno con numeros imposibles se abre sin romper nada");
    }
    p.removeListener (&daw);
    std::cout << fotos << " vistas comparadas punto a punto" << std::endl << probados << " cambios y " << vistas << " formas de mirar" << std::endl;
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
