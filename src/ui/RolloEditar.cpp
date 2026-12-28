// Los gestos para corregir notas. Mientras se arrastra solo se enseña el cambio (borrador); al soltar se hace.
#include "Rollo.h"

using Theme::u8;

namespace
{
constexpr double paso = 0.005;
constexpr float zonaMuerta = 4.0f;                    // píxeles que hay que mover el ratón para que cuente en cada sentido
juce::String cuantoDura (double s) { return s < 0.9995 ? juce::String (juce::roundToInt (s * 1000)) + " ms" : coma (s, 2) + " s"; }
}

void Rollo::editar (bool si)
{
    if (si == editable) return;
    editable = si;
    arrastra = Arrastra::nada;
    setWantsKeyboardFocus (si);
    setMouseCursor (juce::MouseCursor::NormalCursor);
    ensayar ({});
    elegir ({});
}

void Rollo::ponerUtil (Util u) { if (u == conQue) return; conQue = u; if (alElegir) alElegir(); }

void Rollo::elegir (Eleccion e)
{
    if (e == eleccion) return;
    eleccion = std::move (e);
    repaint();
    if (alElegir) alElegir();
}

void Rollo::marcar (Eleccion e) { if (e == marcadas) return; marcadas = std::move (e); repaint(); }

void Rollo::ensayar (Cambios cs)
{
    if (cs.empty() && borrador.empty()) return;
    borrador = std::move (cs);
    ocultas.clear();
    for (const auto& c : borrador) ocultas.insert ({ c.pista, (c.antes ? *c.antes : *c.despues).id });
    repaint();
}

int Rollo::tonoEn (float y) const
{
    if (golpes.empty()) return juce::jlimit (0, 127, agudo - (int) std::floor (y / altoFila() + arriba));
    return golpes[(size_t) juce::jlimit (0, (int) golpes.size() - 1, (int) std::floor (((float) getHeight() - y) / altoGolpe()))];
}

double Rollo::encajar (double s, bool si) const
{
    if (! si || ! proc.rejilla().hayPulso()) return s;
    const int d = proc.cuantizacion().division > 0 ? proc.cuantizacion().division : 4;
    return juce::jlimit (0.0, linea.duracion, proc.rejilla().segundo (std::nearbyint (proc.rejilla().pulso (s) * d) / d));
}

Cambios Rollo::moverElegidas (double s, int cuantas, bool dejar) const
{
    const auto r = proc.resultado();
    if (golpes.empty()) return Editar::mover (*r, eleccion, s, cuantas, dejar);
    // En la batería, arriba y abajo se cambia de pieza. Si una llega al tope, las demás tampoco siguen.
    int baja = (int) golpes.size() - 1, alta = 0;
    for (const auto& c : eleccion) if (const auto* n = Editar::buscar (*r, c)) { baja = juce::jmin (baja, filaDe (n->tono)); alta = juce::jmax (alta, filaDe (n->tono)); }
    cuantas = juce::jlimit (-baja, juce::jmax (-baja, (int) golpes.size() - 1 - alta), cuantas);
    return Editar::cambiarGolpe (*r, eleccion, s, [&] (int t) { return golpes[(size_t) juce::jlimit (0, (int) golpes.size() - 1, filaDe (t) + cuantas)]; });
}

//==============================================================================
Rollo::Arrastra Rollo::zona (juce::Point<float> donde, Sitio s) const
{
    if (! s.hay()) return Arrastra::marco;
    if (! golpes.empty()) return Arrastra::mover;     // de un golpe no importa cuánto dura
    const auto& n = proc.resultado()->pistas[(size_t) s.pista].notas[(size_t) s.nota];
    const float a = x (n.inicio), b = x (n.fin), dentro = juce::jmin (6.0f, (b - a) * 0.25f);
    if (donde.x > b - dentro) return Arrastra::final;
    if (donde.x < a + dentro && b - a > 12.0f) return Arrastra::principio;
    return Arrastra::mover;
}

void Rollo::empezar (const juce::MouseEvent& e)
{
    arrastra = Arrastra::nada;
    quitarSiSuelta = reducirSiSuelta = false;
    ensayar ({});
    const auto r = proc.resultado();
    if (r == nullptr || r != visto || e.x < margen()) return;
    grabKeyboardFocus();
    if (e.mods.isMiddleButtonDown()) { arrastra = Arrastra::vista; return; }
    segundoAlPulsar = segundo (e.position.x);
    tonoAlPulsar = tonoEn (e.position.y);
    auto s = bajo (e.position);
    if (conQue == Util::curva && ! e.mods.isPopupMenu())
    {
        // Vale cualquier nota que suene en ese momento, aunque el ratón esté lejos de ella.
        float cerca = 1.0e9f;
        for (int i = 0; i < (int) r->pistas.size(); ++i)
            if (seVe (i) && golpes.empty())
                for (int k = 0; k < (int) r->pistas[(size_t) i].notas.size(); ++k)
                    if (const auto& n = r->pistas[(size_t) i].notas[(size_t) k]; n.inicio <= segundoAlPulsar && n.fin >= segundoAlPulsar)
                        if (const float d = std::abs (yTono (n.tono + Editar::enCurva (n, segundoAlPulsar)) - e.position.y); d < cerca) { cerca = d; s = { i, k }; }
        if (! s.hay()) { elegir ({}); if (alAvisar) alAvisar (golpes.empty() ? u8 ("Dibuja sobre una nota") : u8 ("La batería no lleva afinación")); return; }
        ancla = { s.pista, r->pistas[(size_t) s.pista].notas[(size_t) s.nota].id };
        elegir ({ ancla });
        if (! Editar::admiteCurva (*r, ancla)) { if (alAvisar) alAvisar (u8 ("Aquí suenan varias notas a la vez: la curva las movería a todas")); return; }
        arrastra = Arrastra::curva;
        trazo.clear();
        trazar (e);
        return;
    }
    const Cual c = s.hay() ? Cual { s.pista, r->pistas[(size_t) s.pista].notas[(size_t) s.nota].id } : Cual {};
    if (e.mods.isPopupMenu())
    {
        if (s.hay() && ! eleccion.contains (c)) elegir ({ c });
        if (alMenu) alMenu (e.getPosition());
        return;
    }
    const bool suma = Teclas::alPulsar (e).isShiftDown();
    if (! s.hay())
    {
        if (e.getNumberOfClicks() == 2)
        {
            if (! sola()) { if (alAvisar) alAvisar (u8 ("Elige una sola pista arriba para añadir notas")); return; }
            arrastra = Arrastra::nueva;
            seguir (e);
            return;
        }
        arrastra = Arrastra::marco;
        marco = {};
        eleccionAntes = suma ? eleccion : Eleccion {};
        elegir (eleccionAntes);
        return;
    }
    ancla = c;
    if (suma && eleccion.contains (c)) quitarSiSuelta = true;
    else if (suma) { auto x = eleccion; x.insert (c); elegir (x); }
    else if (eleccion.contains (c)) reducirSiSuelta = eleccion.size() > 1;
    else elegir ({ c });
    arrastra = zona (e.position, s);
    probar (r->pistas[(size_t) s.pista].notas[(size_t) s.nota], s.pista);
}

void Rollo::probar (const NotaVista& n, int pista)
{
    tonoProbado = n.tono;
    if (proc.probarNotas) proc.escucha.probar (n, proc.resultado()->pistas[(size_t) pista].bateria);
}

void Rollo::seguir (const juce::MouseEvent& e)
{
    const auto r = proc.resultado();
    if (arrastra == Arrastra::nada || r == nullptr || r != visto) return;
    if (! e.mouseWasDraggedSinceMouseDown() && arrastra != Arrastra::nueva) return;

    // Al salirse por un lado, la vista sigue al ratón.
    if (e.mouseWasDraggedSinceMouseDown() && arrastra != Arrastra::curva)
    {
        const float sx = e.position.x < (float) margen() ? e.position.x - (float) margen() : juce::jmax (0.0f, e.position.x - (float) getWidth());
        const float sy = golpes.empty() ? e.position.y < 0 ? e.position.y : juce::jmax (0.0f, e.position.y - (float) getHeight()) : 0.0f;
        if (sx != 0.0f) linea.poner (linea.inicio + juce::jlimit (-0.05, 0.05, (double) sx * 0.001) * linea.visible, linea.visible);
        if (sy != 0.0f) colocar (filas, arriba + juce::jlimit (-0.5f, 0.5f, sy * 0.01f));
        if (sx != 0.0f || sy != 0.0f) beginDragAutoRepeat (30);
    }
    const auto donde = e.position.withX (juce::jlimit ((float) margen(), (float) getWidth(), e.position.x)).withY (juce::jlimit (0.0f, (float) getHeight() - 1.0f, e.position.y));
    const float dx = (float) e.getDistanceFromDragStartX(), dy = (float) e.getDistanceFromDragStartY();
    const bool ctrl = e.mods.isCommandDown();
    const double t = segundo (donde.x);
    const auto* n = Editar::buscar (*r, ancla);

    switch (arrastra)
    {
        case Arrastra::marco:
        {
            marco = juce::Rectangle<float> (juce::Point<float> (x (segundoAlPulsar), e.mouseDownPosition.y), donde);
            auto x1 = eleccionAntes;
            for (int i = 0; i < (int) r->pistas.size(); ++i)
                if (seVe (i))
                    for (const auto& q : r->pistas[(size_t) i].notas) if (caja (q).intersects (marco.expanded (0.5f))) x1.insert ({ i, q.id });
            elegir (std::move (x1));
            repaint();
            break;
        }
        case Arrastra::mover:
        {
            if (n == nullptr) return;
            const bool soloX = e.mods.isShiftDown() && std::abs (dx) >= std::abs (dy), soloY = e.mods.isShiftDown() && ! soloX;
            double s = std::abs (dx) < zonaMuerta || soloY ? 0.0 : t - segundoAlPulsar;
            if (s != 0 && ctrl) s = encajar (n->inicio + s, true) - n->inicio;
            const int f = std::abs (dy) < zonaMuerta || soloX ? 0 : golpes.empty() ? tonoEn (donde.y) - tonoAlPulsar : filaDe (tonoEn (donde.y)) - filaDe (tonoAlPulsar);
            ensayar (moverElegidas (s, f, e.mods.isAltDown()));
            break;
        }
        case Arrastra::principio:
        case Arrastra::final:
        {
            if (n == nullptr) return;
            const bool ini = arrastra == Arrastra::principio;
            const double borde = ini ? n->inicio : n->fin, s = encajar (borde + t - segundoAlPulsar, ctrl) - borde;
            ensayar (Editar::alargar (*r, eleccion, ini ? s : 0.0, ini ? 0.0 : s));
            break;
        }
        case Arrastra::curva: trazar (e); return;
        case Arrastra::nueva:
        {
            const auto& p = r->pistas[(size_t) linea.pista];
            const double inicio = juce::jlimit (0.0, juce::jmax (0.0, linea.duracion - Edicion::minima), encajar (segundoAlPulsar, ctrl)), pulso = proc.rejilla().hayPulso() ? proc.rejilla().periodo * 0.5 : 0.25;
            double fin = inicio + (p.bateria ? 0.06 : pulso);
            if (! p.bateria && dx > zonaMuerta) fin = juce::jmax (inicio + Edicion::minima, encajar (t, ctrl));
            // Con la fuerza habitual de esa pista, o de esa pieza de la batería.
            std::vector<int> fuerzas;
            for (const auto& q : p.notas) if (! p.bateria || q.tono == tonoAlPulsar) fuerzas.push_back (q.vel);
            std::nth_element (fuerzas.begin(), fuerzas.begin() + (std::ptrdiff_t) fuerzas.size() / 2, fuerzas.end());
            ancla = { linea.pista, proc.edicion().siguienteId (linea.pista) };
            ensayar ({ { linea.pista, {}, NotaVista { inicio, juce::jmin (fin, juce::jmax (inicio + Edicion::minima, linea.duracion)), tonoAlPulsar, fuerzas.empty() ? 90 : fuerzas[fuerzas.size() / 2], -1.0f, {}, ancla.id } } });
            break;
        }
        case Arrastra::nada: case Arrastra::vista: return;
    }
    for (const auto& c : borrador)
        if (c.despues && Cual { c.pista, c.despues->id } == ancla)
        {
            if (c.despues->tono != tonoProbado || (arrastra == Arrastra::nueva && ! c.antes && ! e.mouseWasDraggedSinceMouseDown())) probar (*c.despues, c.pista);
            contar (c.antes ? *c.antes : *c.despues, *c.despues, c.pista, donde.x);
            return;
        }
    callar();
}

void Rollo::trazar (const juce::MouseEvent& e)
{
    const auto r = proc.resultado();
    const auto* n = Editar::buscar (*r, ancla);
    if (n == nullptr) return;
    const PuntoCurva ahora { juce::jlimit (n->inicio, n->fin, segundo (e.position.x)), juce::jlimit (-48.0, 48.0, (double) agudo - arriba + 0.5 - e.position.y / altoFila() - n->tono) };
    // Un valor cada 5 ms; volver atrás corrige lo ya dibujado. Con Mayús, una recta desde donde se empezó.
    const auto cuantos = (size_t) std::floor ((n->fin - n->inicio) / paso + 1.0e-6) + 1;
    if (trazo.empty()) trazoDesde = trazoUltimo = ahora;
    if (trazo.empty() || e.mods.isShiftDown()) { trazo.assign (cuantos, { 0.0, std::numeric_limits<double>::quiet_NaN() }); if (e.mods.isShiftDown()) trazoUltimo = trazoDesde; }
    auto a = trazoUltimo, b = ahora;
    if (a.t > b.t) std::swap (a, b);
    // De la casilla de antes a la de después, para que lo dibujado llegue justo hasta donde ha pasado el ratón.
    for (auto i = (size_t) std::floor ((a.t - n->inicio) / paso + 1.0e-6); i < cuantos && n->inicio + ((double) i - 1.0) * paso < b.t - 1.0e-9; ++i)
    {
        const double t = n->inicio + (double) i * paso;
        trazo[i] = { t, b.t > a.t ? a.semitonos + (b.semitonos - a.semitonos) * juce::jlimit (0.0, 1.0, (t - a.t) / (b.t - a.t)) : ahora.semitonos };
    }
    trazoUltimo = ahora;
    std::vector<PuntoCurva> v;
    for (const auto& q : trazo) if (! std::isnan (q.semitonos)) v.push_back (q);
    ensayar (Editar::dibujar (*r, ancla, std::move (v)));
}

void Rollo::acabar (const juce::MouseEvent& e)
{
    const auto que = std::exchange (arrastra, Arrastra::nada);
    if (! marco.isEmpty()) { marco = {}; repaint(); }
    if (que == Arrastra::vista || que == Arrastra::nada) return;
    if (que == Arrastra::marco)
    {
        if (! e.mouseWasDraggedSinceMouseDown() && e.getNumberOfClicks() == 1) Vista::mouseUp (e);   // un clic en un hueco mueve la escucha, como siempre
        return;
    }
    if (borrador.empty())
    {
        if (quitarSiSuelta) { auto x = eleccion; x.erase (ancla); elegir (x); }
        else if (reducirSiSuelta && ! e.mouseWasDraggedSinceMouseDown()) elegir ({ ancla });
        return;
    }
    const auto cs = borrador;
    callar();
    ensayar ({});
    if (alEditar) alEditar (cs);
    if (que == Arrastra::nueva) elegir ({ ancla });
}

void Rollo::contar (const NotaVista& antes, const NotaVista& n, int pista, float px)
{
    if (! alSenalar) return;
    const bool bateria = proc.resultado()->pistas[(size_t) pista].bateria;
    auto llama = [&] (int t) { return bateria ? nombreGolpe (t) : nombreNota (t); };
    juce::StringArray s { antes.tono != n.tono ? llama (antes.tono) + u8 (" → ") + llama (n.tono) : llama (n.tono) };
    s.add (minutos (n.inicio, 3) + (bateria ? juce::String() : u8 (" – ") + minutos (n.fin, 3) + u8 (" · ") + cuantoDura (n.fin - n.inicio)));
    if (const double d = n.inicio - antes.inicio; std::abs (d) >= 0.0005) s.add (cuantoDura (std::abs (d)) + (d > 0 ? u8 (" más tarde") : u8 (" más temprano")));
    if (const auto& r = proc.rejilla(); r.hayPulso())
    {
        const double p = r.pulso (n.inicio) + 1.0e-6;
        const int compas = (int) std::floor (p / r.compas);
        s.add (u8 ("Compás ") + juce::String (compas + 1) + ", pulso " + coma (p - compas * r.compas + 1, 2));
    }
    const auto c = caja (n);
    alSenalar (s, (int) px, { c.getY() - 4.0f, c.getBottom() + 4.0f }, linea.colores[(size_t) pista]);
}

//==============================================================================
bool Rollo::tecla (const juce::KeyPress& k)
{
    if (! editandoAqui() || proc.resultado() == nullptr) return false;
    const auto m = k.getModifiers();
    const auto letra = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
    const int c = k.getKeyCode();
    const bool ocupado = arrastra != Arrastra::nada;   // a medio arrastrar solo vale cancelar
    if (c == juce::KeyPress::escapeKey) { if (ocupado) { arrastra = Arrastra::nada; marco = {}; ensayar ({}); callar(); repaint(); } else if (! (alEscapar && alEscapar())) elegir ({}); return true; }
    if (m.isCommandDown() && ! m.isAltDown())
    {
        if (letra == 'z' || letra == 'y') { if (! ocupado && alDeshacer) alDeshacer (letra == 'y' || m.isShiftDown()); return true; }
        if (letra == 'a')
        {
            Eleccion e;
            const auto r = proc.resultado();
            for (int i = 0; i < (int) r->pistas.size(); ++i) if (seVe (i)) for (const auto& n : r->pistas[(size_t) i].notas) e.insert ({ i, n.id });
            if (! ocupado) elegir (std::move (e));
            return true;
        }
    }
    auto hacer = [&] (const Cambios& cs) { if (! ocupado && ! cs.empty() && alEditar) alEditar (cs); return true; };
    const auto r = proc.resultado();
    if (c == juce::KeyPress::deleteKey || c == juce::KeyPress::backspaceKey) return hacer (Editar::borrar (*r, eleccion));
    if (c == juce::KeyPress::upKey || c == juce::KeyPress::downKey)
    {
        hacer (moverElegidas (0.0, (c == juce::KeyPress::upKey ? 1 : -1) * (m.isShiftDown() && golpes.empty() ? 12 : 1), m.isAltDown()));
        if (! ocupado && ! eleccion.empty()) if (const auto* n = Editar::buscar (*proc.resultado(), *eleccion.begin())) probar (*n, eleccion.begin()->pista);
        return true;
    }
    if (c == juce::KeyPress::leftKey || c == juce::KeyPress::rightKey)
    {
        const double lado = c == juce::KeyPress::rightKey ? 1.0 : -1.0;
        double s = 0.01 * lado;
        if (m.isCommandDown() && proc.rejilla().hayPulso())
        {
            // A la siguiente línea de la rejilla desde donde empieza la primera.
            double primera = 1.0e9;
            for (const auto& q : eleccion) if (const auto* n = Editar::buscar (*r, q)) primera = juce::jmin (primera, n->inicio);
            const int d = proc.cuantizacion().division > 0 ? proc.cuantizacion().division : 4;
            const double p = proc.rejilla().pulso (primera) * d;
            s = proc.rejilla().segundo ((lado > 0 ? std::floor (p + 1.0 + 1.0e-3) : std::ceil (p - 1.0 - 1.0e-3)) / d) - primera;
        }
        return hacer (eleccion.empty() ? Cambios {} : moverElegidas (s, 0, false));
    }
    return false;
}

//==============================================================================
void Rollo::pintarEdicion (juce::Graphics& g) const
{
    const auto r = proc.resultado();
    const auto& ed = proc.edicion();
    const double desde = linea.inicio, hasta = linea.inicio + linea.visible;
    auto dentro = [&] (const NotaVista& n) { return n.inicio <= hasta && juce::jmax (n.fin, n.inicio + 0.06) >= desde; };
    juce::RectangleList<float> contorno, relleno, bordes;
    auto marcoDe = [] (juce::RectangleList<float>& l, juce::Rectangle<float> q, float w)
    {
        for (const auto& z : { q.withHeight (w), q.withTop (q.getBottom() - w), q.withWidth (w), q.withLeft (q.getRight() - w) }) l.addWithoutMerging (z);
    };
    juce::Path marcas;
    for (int i = 0; i < (int) r->pistas.size(); ++i)
    {
        if (! seVe (i)) continue;
        const auto& cambiadas = ed.cambiadas (i);
        std::set<int> quedan = cambiadas;                  // las que no aparezcan están borradas
        for (const auto& n : r->pistas[(size_t) i].notas)
        {
            const bool cambia = ! cambiadas.empty() && cambiadas.contains (n.id);
            if (cambia) quedan.erase (n.id);
            if (! dentro (n) || enBorrador (i, n.id)) { if (! cambia) continue; }
            else
            {
                const auto q = caja (n);
                if (eleccion.contains ({ i, n.id })) { relleno.addWithoutMerging (q); marcoDe (bordes, q.expanded (1.0f), 1.5f); }
                if (cambia && q.getWidth() > 5.0f) marcas.addTriangle (q.getX(), q.getY(), q.getX() + 6.0f, q.getY(), q.getX(), q.getY() + 6.0f);
            }
            if (const auto* o = cambia ? ed.detectada ({ i, n.id }) : nullptr; o != nullptr && dentro (*o) && (o->inicio != n.inicio || o->fin != n.fin || o->tono != n.tono)) marcoDe (contorno, caja (*o), 1.0f);
        }
        for (int id : quedan) if (const auto* o = ed.detectada ({ i, id }); o != nullptr && dentro (*o)) marcoDe (contorno, caja (*o), 1.0f);
    }
    g.setColour (Theme::dim.withAlpha (0.55f)); g.fillRectList (contorno);
    g.setColour (Theme::text.withAlpha (0.25f)); g.fillRectList (relleno);
    g.setColour (Theme::text); g.fillRectList (bordes);
    g.setColour (Theme::text.withAlpha (0.9f)); g.fillPath (marcas);

    for (const auto& c : borrador)
    {
        if (! c.despues || ! dentro (*c.despues)) continue;
        const auto& n = *c.despues;
        const auto q = caja (n);
        g.setColour (linea.colores[(size_t) c.pista].withAlpha (n.curva.empty() ? 0.9f : 0.5f)); g.fillRect (q);
        juce::RectangleList<float> b; marcoDe (b, q.expanded (1.0f), 1.5f);
        g.setColour (Theme::text); g.fillRectList (b);
        if (n.curva.empty() || ! golpes.empty()) continue;
        juce::Path p;
        float ultimo = -1.0e9f;
        for (const auto& k : n.curva)
        {
            if (k.t < desde - 0.05 || k.t > hasta + 0.05) continue;
            const float px = x (k.t), py = yTono (n.tono + k.semitonos);
            if (ultimo < 0.0f) p.startNewSubPath (px, py); else if (px - ultimo >= 0.7f) p.lineTo (px, py); else continue;   // Path::isEmpty no vale: sin líneas sigue "vacío"
            ultimo = juce::jmax (0.0f, px);
        }
        g.setColour (Theme::text); g.strokePath (p, juce::PathStrokeType (1.7f));
    }
    if (! marco.isEmpty())
    {
        g.setColour (Theme::accent.withAlpha (0.12f)); g.fillRect (marco);
        g.setColour (Theme::accent); g.drawRect (marco, 1.0f);
    }
}
