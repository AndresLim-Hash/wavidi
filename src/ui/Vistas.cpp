#include "Vistas.h"

using Theme::letra;
using Theme::u8;

//==============================================================================
Pistas::Pistas (Procesador& p, Linea& l) : Vista (p, l)
{
    barra.setAutoHide (false);
    barra.addListener (this);
    addChildComponent (barra);
    addAndMakeVisible (recorte);
    recorte.setInterceptsMouseClicks (false, true);
}

void BotonOir::paintButton (juce::Graphics& g, bool sobre, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    const auto c = sola ? Theme::warning : Theme::accent2;
    g.setColour (on ? c.withAlpha (0.25f) : Theme::well); g.fillRoundedRectangle (r, 3.5f);
    g.setColour (on ? c : sobre ? Theme::dim : Theme::panelEdge); g.drawRoundedRectangle (r, 3.5f, 1.0f);
    g.setColour (on ? c : sobre ? Theme::text : Theme::dim); g.setFont (letra (10.5f, true));
    g.drawText (getName(), getLocalBounds(), juce::Justification::centred, false);
}

Oidas Pistas::pulsar (Oidas o, int pista, bool sola, bool suma)
{
    auto& s = sola ? o.solas : o.mudas;
    const bool estaba = s.contains (pista);
    if (sola && ! suma) { s.clear(); if (! estaba) s.insert (pista); }
    else if (estaba) s.erase (pista);
    else s.insert (pista);
    return o;
}

void Pistas::rehacer()
{
    const auto r = proc.resultado();
    juce::StringArray nombres;
    if (r != nullptr) for (const auto& p : r->pistas) nombres.add (p.quitada ? juce::String() : p.nombre);
    if (nombres != puestas || fichas.size() != 2 * nombres.size())
    {
        puestas = nombres;
        fichas.clear(); botones.clear();
        for (int i = 0; i < nombres.size(); ++i)
        {
            for (const bool c : { false, true })
            {
                auto* f = fichas.add (new Ficha (c ? "Cuant." : "Fiel", c, Ficha::pequena));
                f->setTitle (nombres[i] + (c ? ", MIDI cuantizado" : ", MIDI fiel"));
                f->setTooltip (u8 ("Arrastra solo «") + nombres[i] + u8 ("» al DAW, ") + (c ? "ajustada a la rejilla" : "con sus tiempos reales") + ". Un clic la guarda");
                f->archivo = [this, i, c] { return proc.archivoMidi (c, i); };
                f->alFallar = [this] (const juce::String& t) { if (alFallar) alFallar (t); };
                recorte.addChildComponent (f);
            }
            for (const bool sola : { true, false })
            {
                auto* b = botones.add (new BotonOir (sola));
                b->setTitle ((sola ? "Escuchar solo " : "Silenciar ") + nombres[i]);
                b->setTooltip (sola ? u8 ("Escuchar solo «") + nombres[i] + u8 ("»: su sonido en el original y su MIDI. Con Ctrl, añade otra")
                                    : u8 ("Callar «") + nombres[i] + u8 ("» en la escucha. No la quita del MIDI que te llevas"));
                b->onClick = [this, b, i, sola]
                {
                    const bool suma = b->sumar();
                    if (alOir) alOir (pulsar (proc.loOido(), i, sola, suma));
                };
                recorte.addChildComponent (b);
            }
        }
    }
    const bool varias = r != nullptr && r->visibles() > 1;
    for (int i = 0; i < fichas.size(); ++i)
    {
        const auto& p = r->pistas[(size_t) (i / 2)];
        fichas[i]->setVisible (! p.quitada);
        fichas[i]->setEnabled (! p.notas.empty() && (i % 2 == 0 || proc.puedeCuantizar()));
        botones[i]->setVisible (! p.quitada && varias);
    }
    refrescarOidas();
}

void Pistas::refrescarOidas()
{
    const auto& o = proc.loOido();
    for (int i = 0; i < botones.size(); ++i) botones[i]->setToggleState ((i % 2 == 0 ? o.solas : o.mudas).contains (i / 2), juce::dontSendNotification);
    repaint();
}

void Pistas::nuevoResultado()
{
    fichas.clear(); botones.clear(); puestas.clear();
    rehacer();
    barra.setCurrentRangeStart (0.0, juce::dontSendNotification);
    encima = -1;
    resized();
}

void Pistas::corregido() { rehacer(); resized(); }

void Pistas::colocar()
{
    recorte.setBounds (margen() - 106, 0, 80, getHeight());
    for (int i = 0; i < fichas.size(); ++i)
    {
        const int y = fila (i / 2).getCentreY() - 18 + 19 * (i % 2);
        fichas[i]->setBounds (24, y, 56, 17);
        botones[i]->setBounds (0, y, 20, 17);
    }
}

juce::Rectangle<int> Pistas::fila (int i) const
{
    const auto r = proc.resultado();
    if (r == nullptr || ! juce::isPositiveAndBelow (i, (int) r->pistas.size()) || r->pistas[(size_t) i].quitada) return {};
    int puesto = 0;                                       // entre las que se ven
    for (int k = 0; k < i; ++k) puesto += ! r->pistas[(size_t) k].quitada;
    const double h = juce::jmax (42.0, (double) getHeight() / r->visibles());
    const int a = juce::roundToInt (h * puesto), b = juce::roundToInt (h * (puesto + 1));
    return { 0, a - juce::roundToInt (barra.getCurrentRangeStart()), getWidth(), b - a };
}

void Pistas::resized()
{
    const auto r = proc.resultado();
    const int alto = getHeight();
    const double total = juce::jmax ((double) alto, 42.0 * (r ? r->visibles() : 0));
    barra.setBounds (getWidth() - 10, 0, 10, alto);
    barra.setRangeLimits (0.0, total, juce::dontSendNotification);
    barra.setCurrentRange (barra.getCurrentRangeStart(), alto, juce::dontSendNotification);
    barra.setVisible (total > alto + 0.5);
    colocar();
}

int Pistas::enCabecera (juce::Point<int> p) const
{
    const auto r = proc.resultado();
    if (r != nullptr && p.x < margen())
        for (int i = 0; i < (int) r->pistas.size(); ++i)
            if (fila (i).contains (p)) return i;
    return -1;
}

void Pistas::mouseUp (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    const int i = enCabecera (p), aqui = enCabecera (p.withX (0));
    const bool clic = ! e.mouseWasDraggedSinceMouseDown();
    if (clic && e.mods.isPopupMenu()) { if (alMenu) alMenu (aqui, { p.x, p.y, 1, 1 }); }
    else if (clic && i >= 0 && enPuntos (p)) { if (alMenu) alMenu (i, fila (i).withX (margen() - 25).withWidth (21)); }
    else if (clic && i >= 0) { if (alAbrir) alAbrir (i); }
    else Vista::mouseUp (e);
}
void Pistas::mouseMove (const juce::MouseEvent& e)
{
    const int i = enCabecera (e.getPosition());
    const bool puntos = i >= 0 && enPuntos (e.getPosition());
    if (i == encima && puntos == sobrePuntos) return;
    encima = i; sobrePuntos = puntos;
    setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (puntos ? u8 ("Cambiar el nombre o el instrumento, unir con otra o quitar la pista (también con el botón derecho)") : i >= 0 ? u8 ("Abre esta pista en la vista Notas") : juce::String());
    repaint (0, 0, margen(), getHeight());
}
void Pistas::mouseExit (const juce::MouseEvent&) { encima = -1; sobrePuntos = false; repaint (0, 0, margen(), getHeight()); }
void Pistas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (barra.isVisible() && e.x < margen()) barra.setCurrentRangeStart (barra.getCurrentRangeStart() - w.deltaY * 160.0);
    else Vista::mouseWheelMove (e, w);
}

void Pistas::paint (juce::Graphics& g)
{
    g.fillAll (Theme::well);
    const auto r = proc.resultado();
    if (r == nullptr) return;
    const float m = (float) margen(), derecha = (float) getWidth(), fin = (float) (linea.inicio + linea.visible);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (margen(), 0, getWidth() - margen(), getHeight());
        pintarRejilla (g, 0.0f, (float) getHeight());
    }
    const bool varias = r->visibles() > 1;
    for (int i = 0; i < (int) r->pistas.size(); ++i)
    {
        const auto f = fila (i);
        if (f.isEmpty() || f.getBottom() <= 0 || f.getY() >= getHeight()) continue;
        const auto& p = r->pistas[(size_t) i];
        const auto color = linea.colores[(size_t) i];
        const float viva = proc.loOido().seOye (i) ? 1.0f : 0.35f;   // la que no suena se apaga
        juce::Graphics::ScopedSaveState s (g);
        const float arriba = (float) f.getY(), h = (float) f.getHeight();

        g.setColour (i == encima ? Theme::panelTop : Theme::panel); g.fillRect (0.0f, arriba, m, h);
        g.setColour (color.withAlpha (juce::jmax (0.5f, viva))); g.fillRect (0.0f, arriba, 3.0f, h);
        g.setColour (Theme::panelEdge); g.fillRect (m - 1.0f, arriba, 1.0f, h); g.fillRect (0.0f, arriba, derecha, 1.0f);
        const int ancho = margen() - 13 - (varias ? 110 : 88);
        const auto rotulo = f.withWidth (ancho).withX (13).withSizeKeepingCentre (ancho, 34);
        g.setColour (Theme::text.withAlpha (juce::jmax (0.5f, viva))); g.setFont (letra (13.0f, true));
        g.drawFittedText (p.nombre, rotulo.withHeight (18), juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (Theme::dim.withAlpha (juce::jmax (0.6f, viva)));  g.setFont (letra (11.0f));
        g.drawText (miles ((int) p.notas.size()) + (p.bateria ? (p.notas.size() == 1 ? " golpe" : " golpes") : (p.notas.size() == 1 ? " nota" : " notas")), rotulo.withTrimmedTop (18), juce::Justification::centredLeft);
        g.setColour (i == encima && sobrePuntos ? Theme::text : Theme::dim.withAlpha (i == encima ? 1.0f : 0.6f));
        for (int k = -1; k <= 1; ++k) g.fillEllipse (m - 15.0f, arriba + h * 0.5f - 1.5f + 5.0f * (float) k, 3.0f, 3.0f);

        g.reduceClipRegion (margen(), 0, getWidth() - margen(), getHeight());
        for (const auto& k : p.separadas)
            if (auto* onda = proc.ondaDe (k)) pintarSilueta (g, *onda, { m, arriba + 3.0f, derecha - m, h - 6.0f }, linea.inicio, linea.inicio + linea.visible, color.withAlpha (0.2f * viva));
        Pincel pincel;
        if (p.bateria)
        {
            const float paso = (h - 10.0f) / (float) familias, grueso = juce::jlimit (3.0f, 12.0f, paso - 1.5f);
            for (const auto& n : p.notas)
                if (n.fin >= linea.inicio && n.inicio <= fin)
                    pincel.nota (x (n.inicio), arriba + 5.0f + paso * ((float) familia (n.tono) + 0.5f) - grueso * 0.5f, juce::jmax (3.0f, x (n.inicio + 0.06) - x (n.inicio)), grueso, n.vel);
        }
        else
        {
            int bajo = 127, alto = 0;
            for (const auto& n : p.notas) { bajo = juce::jmin (bajo, n.tono); alto = juce::jmax (alto, n.tono); }
            const float paso = (h - 10.0f) / (float) juce::jmax (12, alto - bajo + 1), grueso = juce::jlimit (2.4f, 9.0f, paso);
            const float centro = arriba + h * 0.5f, medio = (float) (alto + bajo) * 0.5f;
            for (const auto& n : p.notas)
                if (n.fin >= linea.inicio && n.inicio <= fin)
                    pincel.nota (x (n.inicio), centro + (medio - (float) n.tono) * paso - grueso * 0.5f, juce::jmax (2.0f, x (n.fin) - x (n.inicio) - 1.2f), grueso, n.vel);
        }
        pincel.pintar (g, color, viva);
    }
}

//==============================================================================
Mapa::Mapa (Procesador& p, Linea& l) : linea (l), fondo (p, l)
{
    addAndMakeVisible (fondo);
    setTooltip (u8 ("El audio entero. Pulsa o arrastra para ir a otra parte"));
}

void Mapa::Fondo::paint (juce::Graphics& g)
{
    g.setColour (Theme::bg);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    const auto r = proc.resultado();
    if (r == nullptr) return;
    if (auto& p = proc.picos; p.abierto())
    {
        pintarOnda (g, p, -1, getLocalBounds().toFloat().reduced (0.0f, 1.5f), 0.0, linea.duracion, p.completo() ? 0.98f / juce::jmax (0.05f, p.maximo()) : 1.0f, Theme::dim.withAlpha (0.8f));
        return;
    }
    if (r->visibles() == 0) return;
    const float w = (float) getWidth(), h = (float) getHeight() - 4.0f, fila = h / (float) r->visibles();
    int puesto = -1;
    for (size_t i = 0; i < r->pistas.size(); ++i)
    {
        if (r->pistas[i].quitada) continue;
        ++puesto;
        juce::RectangleList<float> l;
        for (const auto& n : r->pistas[i].notas)
        {
            const float a = (float) (n.inicio / linea.duracion) * w, b = (float) (n.fin / linea.duracion) * w;
            l.addWithoutMerging ({ a, 2.0f + fila * (float) puesto, juce::jmax (1.0f, b - a), juce::jmax (1.0f, fila - 0.8f) });
        }
        g.setColour (linea.colores[i].withAlpha (0.5f));
        g.fillRectList (l);
    }
}

void Mapa::paintOverChildren (juce::Graphics& g)
{
    const float w = (float) getWidth();
    if (! linea.region.isEmpty())
    {
        const float a = (float) (linea.region.getStart() / linea.duracion) * w, b = (float) (linea.region.getEnd() / linea.duracion) * w;
        g.setColour (Theme::good.withAlpha (0.4f)); g.fillRect (a, 0.0f, juce::jmax (2.0f, b - a), (float) getHeight());
    }
    const auto r = juce::Rectangle<float> ((float) (linea.inicio / linea.duracion) * w, 0.0f, juce::jmax (4.0f, (float) (linea.visible / linea.duracion) * w), (float) getHeight()).reduced (0.5f);
    g.setColour (Theme::accent.withAlpha (0.2f)); g.fillRoundedRectangle (r, 2.0f);
    g.setColour (Theme::accent.withAlpha (0.9f)); g.drawRoundedRectangle (r, 2.0f, 1.0f);
    g.setColour (Theme::text); g.fillRect ((float) columna - 0.75f, 0.0f, 1.5f, (float) getHeight());
}

void Mapa::cursor (double s)
{
    const int c = juce::roundToInt (s / linea.duracion * getWidth());
    if (c == columna) return;
    repaint (columna - 2, 0, 5, getHeight());
    columna = c;
    repaint (columna - 2, 0, 5, getHeight());
}

void Mapa::mouseDrag (const juce::MouseEvent& e)
{
    linea.poner (e.position.x / (float) juce::jmax (1, getWidth()) * linea.duracion - linea.visible * 0.5, linea.visible);
}

//==============================================================================
Escenario::Escenario (Procesador& p, Linea& l) : onda (p, l), pistas (p, l), rollo (p, l), mapa (p, l), barra (p, l, rollo), linea (l)
{
    addAndMakeVisible (mapa);
    addAndMakeVisible (onda);
    addAndMakeVisible (pistas);
    addChildComponent (rollo);
    addChildComponent (barra);
    addAndMakeVisible (zona);
    addAndMakeVisible (cabezal);
    addChildComponent (detalle);
    rollo.alSenalar = [this] (const juce::StringArray& t, int x, juce::Range<float> alto, juce::Colour c)
        { detalle.poner (t, x + rollo.getX(), { rollo.getY() + (int) alto.getStart(), rollo.getY() + (int) alto.getEnd() }, rollo.getBounds(), c); };
    onda.alCambiarAlto = [this] { resized(); refrescar(); };
}

void Escenario::nuevoResultado() { pistas.nuevoResultado(); rollo.preparar(); mapa.nuevoResultado(); resized(); refrescar(); }

void Escenario::corregido()
{
    rollo.preparar();
    pistas.corregido();
    mapa.nuevoResultado();
    refrescar();
}

void Escenario::editar (bool si)
{
    rollo.editar (si);
    barra.setVisible (si);
    if (si) barra.buscarDudosas (false);
    resized();
    refrescar();
}

void Escenario::ondaNueva()
{
    if (onda.getHeight() != onda.alto (enNotas())) resized();   // al leer se descubre si es estéreo
    onda.repaint();
    mapa.nuevoResultado();
}

void Escenario::regionNueva() { zona.repaint(); mapa.repaint(); }

void Escenario::verNotas (bool si)
{
    pistas.setVisible (! si);
    rollo.setVisible (si);
    if (! si && rollo.editando()) { rollo.editar (false); barra.setVisible (false); }
    rollo.preparar();
    resized();
    refrescar();
}

void Escenario::refrescar()
{
    detalle.setVisible (false);
    onda.ponerMargen (vista().margen());
    vista().repaint();
    onda.repaint();
    zona.repaint();
    mapa.repaint();
    const double s = linea.cursor;
    linea.cursor = -1;
    posicion (s, false);
}

void Escenario::posicion (double s, bool sonando)
{
    if (std::abs (s - linea.cursor) < 1e-4) return;
    linea.cursor = s;
    // Con menos de medio segundo a la vista se está mirando un detalle: pasaría de página sin parar.
    if (sonando && linea.seguir && linea.visible >= 0.5 && ! isMouseButtonDown (true) && (s > linea.inicio + linea.visible * 0.95 || s < linea.inicio))
        linea.poner (s - linea.visible * 0.05, linea.visible);
    const float x = onda.x (linea.cursor);
    cabezal.setVisible (x >= (float) onda.margen() - 1.0f && x <= (float) onda.getWidth());
    mapa.cursor (s);
    if (cabezal.isVisible()) cabezal.setTopLeftPosition (onda.getX() + juce::roundToInt (x) - cabezal.getWidth() / 2, onda.getY());
}

void Escenario::Zona::paint (juce::Graphics& g)
{
    const auto r = esc.linea.region;
    if (r.isEmpty()) return;
    const float m = (float) esc.onda.margen(), a = esc.onda.x (r.getStart()), b = esc.onda.x (r.getEnd()), h = (float) getHeight();
    g.reduceClipRegion ((int) m, 0, getWidth() - (int) m, getHeight());
    const float x0 = juce::jmax (m - 4.0f, a), x1 = juce::jmin ((float) getWidth() + 4.0f, b);
    if (x1 < m || x0 > (float) getWidth()) return;
    g.setColour (Theme::good.withAlpha (0.10f)); g.fillRect (x0, 0.0f, x1 - x0, h);
    g.setColour (Theme::good.withAlpha (0.30f)); g.fillRect (x0, 0.0f, x1 - x0, (float) Onda::regla);
    g.setColour (Theme::good);
    for (float x : { a, b }) if (x > m - 4.0f && x < (float) getWidth() + 4.0f) g.fillRect (x - 0.75f, 0.0f, 1.5f, h);
}

void Escenario::Detalle::poner (const juce::StringArray& t, int px, juce::Range<int> nota, juce::Rectangle<int> dentro, juce::Colour c)
{
    if (t.isEmpty()) { setVisible (false); return; }
    if (t != texto || c != color) { texto = t; color = c; repaint(); }
    float w = 0;
    for (int i = 0; i < t.size(); ++i) w = juce::jmax (w, Theme::ancho (fuente (i), t[i]));
    const int ancho = (int) std::ceil (w) + 24, alto = 14 + 17 * t.size();
    // Debajo de la nota, o encima si no cabe: nunca tapa la curva que se está mirando.
    const int x = px + 16 + ancho > dentro.getRight() - 4 ? px - ancho - 12 : px + 16;
    const int debajo = nota.getEnd() + 14, encima = nota.getStart() - alto - 16;
    const int y = debajo + alto <= dentro.getBottom() - 4 || encima < dentro.getY() + 4 ? debajo : encima;
    setBounds (juce::Rectangle<int> (x, y, ancho, alto).constrainedWithin (dentro.reduced (4)));
    setVisible (true);
}

void Escenario::Detalle::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (Theme::panelTop.withAlpha (0.96f)); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (Theme::panelEdge.brighter (0.3f));  g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    g.setColour (color);                             g.fillRoundedRectangle (4.0f, 7.0f, 3.0f, r.getHeight() - 14.0f, 1.5f);
    for (int i = 0; i < texto.size(); ++i)
    {
        g.setColour (i == 0 ? Theme::text : i == 1 ? Theme::dim : Theme::text.withAlpha (0.85f)); g.setFont (fuente (i));
        g.drawText (texto[i], 14, 7 + 17 * i, getWidth() - 14, 17, juce::Justification::centredLeft, false);
    }
}

void Escenario::Cabezal::paint (juce::Graphics& g)
{
    const float c = (float) getWidth() * 0.5f;
    juce::Path t;
    t.addTriangle (c - 5.0f, 0.0f, c + 5.0f, 0.0f, c, 6.0f);
    g.setColour (Theme::text);
    g.fillPath (t);
    g.fillRect (c - 0.75f, 0.0f, 1.5f, (float) getHeight());
}

void Escenario::paint (juce::Graphics& g)
{
    g.fillAll (Theme::well);
    g.setColour (Theme::dim); g.setFont (letra (11.0f));
    g.drawText (u8 ("Todo el audio"), 13, 4, 160, 22, juce::Justification::centredLeft);
}
void Escenario::paintOverChildren (juce::Graphics& g)
{
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
}

void Escenario::resized()
{
    auto r = getLocalBounds().reduced (1);
    if (barra.isVisible()) barra.setBounds (r.removeFromBottom (BarraEdicion::alto));
    mapa.setBounds (r.removeFromTop (30).withTrimmedLeft (pistas.margen()).reduced (0, 4).withTrimmedRight (6));
    onda.ponerMargen (vista().margen());
    zona.setBounds (r);
    cabezal.setSize (12, r.getHeight());
    onda.setBounds (r.removeFromTop (onda.alto (enNotas())));
    pistas.setBounds (r);
    rollo.setBounds (r);
}
