#include "BarraEdicion.h"
#include "MenuPistas.h"

using Theme::letra;
using Theme::u8;

void Mando::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool vivo = isEnabled(), encima = vivo && (isMouseOver() || arrastrando);
    g.setColour (Theme::well); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (encima ? Theme::dim : Theme::panelEdge); g.drawRoundedRectangle (r, 4.0f, 1.0f);
    g.setFont (letra (11.5f));
    g.setColour (Theme::dim.withAlpha (vivo ? 1.0f : 0.45f)); g.drawText (nombre, getLocalBounds().withTrimmedLeft (8), juce::Justification::centredLeft, false);
    g.setFont (letra (12.0f, true));
    g.setColour (vivo ? Theme::text : Theme::dim.withAlpha (0.45f));
    g.drawText (vivo && texto ? texto (valor) : u8 ("—"), getLocalBounds().withTrimmedRight (8), juce::Justification::centredRight, false);
}

void Mando::mouseDrag (const juce::MouseEvent& e)
{
    if (! isEnabled() || ! e.mouseWasDraggedSinceMouseDown()) return;
    arrastrando = true;
    const double v = juce::jlimit (juce::jmin (bajo, alPulsar), juce::jmax (alto, alPulsar), std::round (alPulsar + (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * paso));
    if (v == valor) return;
    valor = v;
    repaint();
    if (alMover) alMover (valor);
}

void Mando::mouseUp (const juce::MouseEvent&)
{
    if (! std::exchange (arrastrando, false)) return;
    if (alSoltar) alSoltar (valor);
    repaint();
}

//==============================================================================
BarraEdicion::BarraEdicion (Procesador& p, Linea& l, Rollo& r) : proc (p), linea (l), rollo (r)
{
    auto pon = [this] (juce::TextButton& b, const char* explica, std::function<void()> f)
    {
        b.setTooltip (u8 (explica)); b.onClick = std::move (f);
        b.setWantsKeyboardFocus (false); b.setMouseClickGrabsKeyboardFocus (false);   // las teclas siguen siendo de las notas
        addAndMakeVisible (b);
    };
    mas.setButtonText (u8 ("Más"));
    pon (notas, "Elegir, mover, alargar y añadir notas", [this] { rollo.ponerUtil (Rollo::Util::notas); });
    pon (curva, "Dibujar la afinación sobre una nota. Con Mayús, en línea recta", [this] { rollo.ponerUtil (Rollo::Util::curva); });
    notas.setConnectedEdges (juce::Button::ConnectedOnRight); curva.setConnectedEdges (juce::Button::ConnectedOnLeft);
    pon (deshacer, "Deshace el último cambio (Ctrl+Z)", [this] { if (rollo.alDeshacer) rollo.alDeshacer (false); });
    pon (rehacer, "Rehace lo deshecho (Ctrl+Y)", [this] { if (rollo.alDeshacer) rollo.alDeshacer (true); });
    pon (borrar, "Borra las notas elegidas (Supr)", [this] { hacer (Editar::borrar (*proc.resultado(), rollo.elegidas())); });
    pon (rejilla, "Lleva el principio de las notas elegidas a la rejilla. Cambia también el MIDI fiel", [this]
        { hacer (Editar::ajustar (*proc.resultado(), rollo.elegidas(), proc.rejilla(), { proc.cuantizacion().division, 1.0 })); });
    pon (mas, "Más cambios para las notas elegidas (también con el botón derecho)", [this] { menu (mas, mas.getLocalBounds()); });
    pon (buscar, "Elige las notas muy cortas o muy flojas, que suelen ser errores, para que las revises", [this] { buscarDudosas (true); });
    pon (listo, "Volver a las herramientas", [this] { buscarDudosas (false); });

    auto mando = [this] (Mando& m, const char* explica) { m.setTooltip (u8 (explica)); addAndMakeVisible (m); };
    mando (cents, "Afina las notas elegidas: arrastra el número. Doble clic las deja centradas");
    cents.texto = [] (double v) { return (v > 0 ? "+" : v < 0 ? u8 ("−") : juce::String()) + juce::String (std::abs (juce::roundToInt (v))); };
    auto afinar = [this] (double v) { const auto r = proc.resultado(); return Editar::afinar (*r, Editar::conCurva (*r, rollo.elegidas()), (v - mediaCents()) * 0.01); };
    cents.alMover = [this, afinar] (double v) { rollo.ensayar (afinar (v)); };
    cents.alSoltar = [this, afinar] (double v) { const auto c = afinar (v); rollo.ensayar ({}); hacer (c); };
    cents.alDobleClic = [this] { hacer (Editar::centrar (*proc.resultado(), rollo.elegidas(), linea.afinacion)); };

    mando (expresion, "Cuánto se mueve la afinación alrededor de su centro: al 0 % la nota queda recta y por encima de 100 % el vibrato crece");
    expresion.poner (100.0);
    expresion.texto = [] (double v) { return juce::String (juce::roundToInt (v)) + " %"; };
    auto expresar = [this] (double v) { return Editar::expresion (*proc.resultado(), rollo.elegidas(), linea.afinacion, v * 0.01); };
    expresion.alMover = [this, expresar] (double v) { rollo.ensayar (expresar (v)); };
    expresion.alSoltar = [this, expresar] (double v) { const auto c = expresar (v); rollo.ensayar ({}); expresion.poner (100.0); hacer (c); };

    mando (fuerza, "Con cuánta fuerza suenan las notas elegidas, de 1 a 127");
    fuerza.texto = [] (double v) { return juce::String (juce::roundToInt (v)); };
    auto media = [this] { double s = 0; int n = 0; for (const auto& c : rollo.elegidas()) if (const auto* x = Editar::buscar (*proc.resultado(), c)) { s += x->vel; ++n; } return n > 0 ? juce::roundToInt (s / n) : 0; };
    fuerza.alMover = [this, media] (double v) { rollo.ensayar (Editar::fuerza (*proc.resultado(), rollo.elegidas(), juce::roundToInt (v) - media())); };
    fuerza.alSoltar = [this, media] (double v) { const auto c = Editar::fuerza (*proc.resultado(), rollo.elegidas(), juce::roundToInt (v) - media()); rollo.ensayar ({}); hacer (c); };

    mando (cortas, "Elige las notas que duran menos que esto. En la batería no cuenta");
    cortas.texto = [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; };
    mando (flojas, "Elige las notas con menos fuerza que esto");
    flojas.texto = fuerza.texto;
    cortas.poner (proc.cortas); flojas.poner (proc.flojas);
    cortas.alEmpezar = flojas.alEmpezar = [this] { gesto = proc.nuevoGesto(); };
    cortas.alMover = [this] (double v) { limites (v, proc.flojas); };
    flojas.alMover = [this] (double v) { limites (proc.cortas, v); };
    cortas.alSoltar = flojas.alSoltar = [this] (double) { proc.finDeGesto(); };
    buscarDudosas (false);
}

double BarraEdicion::mediaCents() const
{
    const auto r = proc.resultado();
    double s = 0; int n = 0;
    for (const auto& c : rollo.elegidas())
        if (const auto* x = Editar::buscar (*r, c); x != nullptr && ! x->curva.empty())
            { s += linea.afinacion[(size_t) c.pista].centro[(size_t) (x - r->pistas[(size_t) c.pista].notas.data())]; ++n; }
    return n > 0 ? std::round (s / n * 100.0) : 0.0;
}

void BarraEdicion::dudar() { rollo.elegir (Editar::dudosas (*proc.resultado(), linea.pista, proc.cortas * 0.001, juce::roundToInt (proc.flojas))); }

void BarraEdicion::limites (double c, double f)
{
    proc.hacer (u8 ("límites de Dudosas"), [&] { proc.cortas = c; proc.flojas = f; }, gesto);
    dudar();
}

void BarraEdicion::alDia()
{
    const auto atras = proc.porDeshacer(), adelante = proc.porRehacer();
    deshacer.setEnabled (atras.isNotEmpty()); rehacer.setEnabled (adelante.isNotEmpty());
    deshacer.setTooltip ((atras.isEmpty() ? juce::String ("No hay nada que deshacer") : "Deshacer: " + atras) + u8 (" (Ctrl+Z)"));
    rehacer.setTooltip ((adelante.isEmpty() ? juce::String ("No hay nada que rehacer") : "Rehacer: " + adelante) + u8 (" (Ctrl+Y)"));
    if (cortas.dame() == proc.cortas && flojas.dame() == proc.flojas) return;
    cortas.poner (proc.cortas); flojas.poner (proc.flojas);
    if (dudosas && proc.resultado() != nullptr) dudar();
}

void BarraEdicion::buscarDudosas (bool si)
{
    dudosas = si;
    if (si) rollo.ponerUtil (Rollo::Util::notas);
    for (auto* c : std::initializer_list<juce::Component*> { &notas, &curva, &rejilla, &mas, &buscar, &cents, &expresion, &fuerza }) c->setVisible (! si);
    for (auto* c : std::initializer_list<juce::Component*> { &cortas, &flojas, &listo }) c->setVisible (si);
    resized();
    if (si && proc.resultado() != nullptr) dudar();
    refrescar();
}

void BarraEdicion::avisar (const juce::String& t) { aviso = t; repaint(); }

void BarraEdicion::refrescar()
{
    aviso = {};
    const auto r = proc.resultado();
    const auto& e = rollo.elegidas();
    const bool hay = r != nullptr && ! e.empty();
    notas.setToggleState (rollo.util() == Rollo::Util::notas, juce::dontSendNotification);
    curva.setToggleState (rollo.util() == Rollo::Util::curva, juce::dontSendNotification);
    alDia();
    borrar.setEnabled (hay);
    rejilla.setEnabled (hay && proc.rejilla().hayPulso());
    int afinables = 0, curvas = 0;
    double fuerzas = 0;
    if (hay)
        for (const auto& c : e)
            if (const auto* n = Editar::buscar (*r, c)) { curvas += ! n->curva.empty(); fuerzas += n->vel; }
    if (hay) afinables = (int) Editar::conCurva (*r, e).size();
    cents.setEnabled (afinables > 0); expresion.setEnabled (curvas > 0); fuerza.setEnabled (hay);
    if (hay) { cents.poner (mediaCents()); fuerza.poner (juce::roundToInt (fuerzas / (double) e.size())); }

    resumen = {};
    if (r != nullptr && rollo.editando())
    {
        if (dudosas) resumen = e.empty() ? juce::String ("Ninguna nota") : miles ((int) e.size()) + (e.size() == 1 ? u8 (" nota elegida. Bórrala si sobra") : u8 (" notas elegidas. Borra las que sobren"));
        else if (e.size() == 1)
        {
            const auto* n = Editar::buscar (*r, *e.begin());
            const bool bateria = r->pistas[(size_t) e.begin()->pista].bateria;
            if (n != nullptr) resumen = (bateria ? nombreGolpe (n->tono) : nombreNota (n->tono)) + u8 (" · ") + minutos (n->inicio, 3) + (bateria ? juce::String() : u8 (" · ") + miles (juce::roundToInt ((n->fin - n->inicio) * 1000)) + " ms");
        }
        else if (! e.empty()) resumen = miles ((int) e.size()) + " notas elegidas";
        else if (rollo.util() == Rollo::Util::curva) resumen = "Dibuja sobre una nota";
        else if (const int n = proc.edicion().cuantas(); n > 0) resumen = miles (n) + (n == 1 ? " nota cambiada" : " notas cambiadas");
        else resumen = linea.pista >= 0 ? u8 ("Pulsa una nota. Doble clic en un hueco añade otra") : juce::String ("Pulsa una nota para elegirla");
    }
    repaint();
}

void BarraEdicion::menu (juce::Component& donde, juce::Rectangle<int> zona)
{
    const auto r = proc.resultado();
    if (r == nullptr) return;
    const auto e = rollo.elegidas();
    const auto encajan = Editar::encajar (*r, e, linea.afinacion), vuelven = Editar::restaurar (proc.edicion(), e);
    int curvas = 0;
    for (const auto& c : e) if (const auto* n = Editar::buscar (*r, c)) curvas += ! n->curva.empty();
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addItem (1, "Escribir el semitono que suena de verdad", ! encajan.empty());
    m.addItem (2, u8 ("Centrar la afinación"), curvas > 0);
    m.addItem (3, "Dejar a tono fijo, sin curva", curvas > 0);
    m.addSeparator();
    m.addItem (4, "Subir una octava", ! e.empty() && ! r->pistas[(size_t) e.begin()->pista].bateria);
    m.addItem (5, "Bajar una octava", ! e.empty() && ! r->pistas[(size_t) e.begin()->pista].bateria);
    m.addItem (6, "Llevar a la rejilla", ! e.empty() && proc.rejilla().hayPulso());
    m.addItem (7, "Borrar", ! e.empty());
    m.addSubMenu ("Pasar a otra pista", MenuPistas::destinos (proc, e), ! e.empty());
    m.addSeparator();
    m.addItem (8, "Volver a lo detectado, solo las elegidas", ! vuelven.empty());
    m.addItem (9, "Quitar todos los cambios", proc.edicion().hayCambios());
    m.addSeparator();
    m.addItem (10, "Que suene la nota al tocarla", true, proc.probarNotas);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (donde.localAreaToGlobal (zona)), [w = juce::Component::SafePointer<BarraEdicion> (this)] (int que)
    { if (w != nullptr) w->orden (que); });
}

void BarraEdicion::orden (int que)
{
    const auto r = proc.resultado();
    if (r == nullptr) return;
    const auto e = rollo.elegidas();
    switch (que)
    {
        case 1: hacer (Editar::encajar (*r, e, linea.afinacion)); break;
        case 2: hacer (Editar::centrar (*r, e, linea.afinacion)); break;
        case 3: hacer (Editar::sinCurva (*r, e)); break;
        case 4: hacer (Editar::mover (*r, e, 0.0, 12)); break;
        case 5: hacer (Editar::mover (*r, e, 0.0, -12)); break;
        case 6: rejilla.onClick(); break;
        case 7: borrar.onClick(); break;
        case 8: hacer (Editar::restaurar (proc.edicion(), e)); break;
        case 9: if (alQuitarTodo) alQuitarTodo(); break;
        case 10: proc.hacer (u8 ("sonido al tocar una nota"), [this] { proc.probarNotas = ! proc.probarNotas; }); break;
        default:
        {
            int perdidas = 0;
            Eleccion quedan;
            if (const auto s = MenuPistas::pasar (proc, e, que, &perdidas, &quedan); ! s.vacio() && alPasar) alPasar (s, quedan, MenuPistas::avisoCurvas (perdidas));
        }
    }
}

void BarraEdicion::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::panelEdge); g.fillRect (0, 0, getWidth(), 1);
    g.setColour (aviso.isNotEmpty() ? Theme::warning : Theme::dim); g.setFont (letra (11.5f));
    const int desde = dudosas ? listo.getRight() : mas.getRight();
    g.drawFittedText (estado(), desde + 10, 0, getWidth() - desde - 20, getHeight(), juce::Justification::centredRight, 2, 0.85f);
}

void BarraEdicion::resized()
{
    int x = 8;
    auto pon = [&] (juce::Component& c, int w, int hueco) { c.setBounds (x, 7, w, 24); x += w + hueco; };
    if (! dudosas) { pon (notas, 52, 0); pon (curva, 52, 12); }
    pon (deshacer, 70, 4); pon (rehacer, 64, 12);
    if (dudosas) { pon (cortas, 156, 6); pon (flojas, 142, 12); pon (borrar, 58, 6); pon (listo, 58, 6); return; }
    pon (borrar, 58, 4); pon (rejilla, 78, 12);
    pon (cents, 92, 6); pon (expresion, 124, 6); pon (fuerza, 86, 12);
    pon (buscar, 70, 4); pon (mas, 50, 4);
}
