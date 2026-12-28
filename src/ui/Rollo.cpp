#include "Rollo.h"

using Theme::letra;
using Theme::u8;

namespace
{
const juce::Colour colorClase[] { Theme::text, Theme::accent, Theme::accent2 };

/** Una línea con muchos más puntos que píxeles: de cada columna guarda el recorrido entero, así no se pierde ningún pico. */
struct Trazo
{
    juce::Path camino;
    float col = 0, x0 = 0, bajo = 0, alto = 0, ultimo = 0;
    bool abierto = false;
    void punto (float x, float y, bool nuevo)
    {
        if (nuevo || ! abierto) { cerrar(); camino.startNewSubPath (x, y); abierto = true; abrir (x, y); return; }
        if (x - col < 0.7f) { bajo = juce::jmin (bajo, y); alto = juce::jmax (alto, y); ultimo = y; x0 = x; return; }
        volcar();
        camino.lineTo (x, y);
        abrir (x, y);
    }
    void abrir (float x, float y) { col = x0 = x; bajo = alto = ultimo = y; }
    void volcar()
    {
        if (alto - bajo > 0.3f) { camino.lineTo (col, bajo); camino.lineTo (col, alto); }
        if (ultimo != alto || x0 != col) camino.lineTo (x0, ultimo);
    }
    void cerrar() { if (abierto) volcar(); abierto = false; }
    void pintar (juce::Graphics& g, juce::Colour c, float grueso)
    {
        cerrar();
        if (camino.isEmpty()) return;
        g.setColour (c);
        g.strokePath (camino, juce::PathStrokeType (grueso, juce::PathStrokeType::beveled, juce::PathStrokeType::butt));
    }
};
juce::String milis (double s) { return s < 0.9995 ? juce::String (juce::roundToInt (s * 1000)) + " ms" : coma (s, 2) + " s"; }
juce::String cents (double semitonos)
{
    const int c = juce::roundToInt (semitonos * 100);
    return (c > 0 ? "+" : c < 0 ? u8 ("−") : juce::String()) + juce::String (std::abs (c)) + " cents";
}
juce::String cuanto (double semitonos)
{
    const double a = std::abs (semitonos);
    const auto n = std::abs (a - std::round (a)) < 0.05 ? juce::String (juce::roundToInt (a)) : coma (a, 1);
    return n + (n == "1" ? " semitono" : " semitonos");
}
}

bool Rollo::sola() const { const auto r = proc.resultado(); return r != nullptr && juce::isPositiveAndBelow (linea.pista, (int) r->pistas.size()) && ! r->pistas[(size_t) linea.pista].quitada; }
bool Rollo::seVe (int i) const { return sola() ? i == linea.pista : ! proc.resultado()->pistas[(size_t) i].bateria; }

void Rollo::preparar()
{
    const auto r = proc.resultado();
    const bool otro = proc.detectado() != origen, otraPista = linea.pista != pistaVista;
    if (otro) { curvas.clear(); versiones.clear(); }
    if (r != nullptr && r != visto)
    {
        curvas.resize (r->pistas.size()); versiones.resize (r->pistas.size(), -1);
        for (size_t i = 0; i < r->pistas.size(); ++i)
        {
            if (versiones[i] == proc.edicion().version ((int) i)) continue;
            versiones[i] = proc.edicion().version ((int) i);
            std::vector<Punto> c;
            for (const auto& n : r->pistas[i].notas)
                for (const auto& q : n.curva) c.push_back ({ q.t, (float) (n.tono + q.semitonos), (juce::int16) n.tono, quieta, false, n.id });
            std::stable_sort (c.begin(), c.end(), [] (const auto& x, const auto& y) { return x.t < y.t; });
            for (size_t k = 0; k < c.size(); ++k) c[k].nuevo = k == 0 || c[k].t - c[k - 1].t > 0.03 || std::abs (c[k].p - c[k - 1].p) > 1.0f;
            for (const auto tipo : { vibra, mueve })
                for (const auto& g : linea.afinacion[i].gestos)
                    if ((g.tipo == Gesto::vibrato) == (tipo == vibra))
                        for (auto k = std::lower_bound (c.begin(), c.end(), g.a, [] (const Punto& q, double t) { return q.t < t; }); k != c.end() && k->t <= g.b; ++k) k->clase = tipo;
            curvas[i] = std::move (c);
        }
    }
    if (otro || otraPista || r != visto)
    {
        // Al corregir no se pierde de vista lo que se está mirando: el teclado solo crece si hace falta.
        const bool conservar = ! otro && ! otraPista;
        const int agudoAntes = agudo, graveAntes = grave;
        const float filasAntes = filas, arribaAntes = arriba;
        const bool entero = filas >= filasTotales() - 0.01f;
        auto antes = conservar ? golpes : std::vector<int>();
        visto = r; origen = proc.detectado(); pistaVista = linea.pista;
        golpes = antes;
        grave = 127; agudo = 0;
        if (r)
        {
            if (sola() && r->pistas[(size_t) linea.pista].bateria)
            {
                for (const auto& n : r->pistas[(size_t) linea.pista].notas) golpes.push_back (n.tono);
                std::sort (golpes.begin(), golpes.end(), [] (int x, int y) { return std::pair (-familia (x), x) < std::pair (-familia (y), y); });
                golpes.erase (std::unique (golpes.begin(), golpes.end()), golpes.end());
            }
            for (int i = 0; i < (int) r->pistas.size(); ++i)
                if (seVe (i))
                    for (const auto& n : r->pistas[(size_t) i].notas) { grave = juce::jmin (grave, n.tono); agudo = juce::jmax (agudo, n.tono); }
        }
        if (conservar)
        {
            grave = grave < graveAntes ? juce::jmax (0, grave - 2) : graveAntes;
            agudo = agudo > agudoAntes ? juce::jmin (127, agudo + 2) : agudoAntes;
            filas = entero ? filasTotales() : filasAntes;
            arriba = entero ? 0.0f : arribaAntes + (float) (agudo - agudoAntes);
            std::erase_if (eleccion, [&] (const Cual& c) { return Editar::buscar (*r, c) == nullptr; });
        }
        else
        {
            if (agudo < grave) { grave = 48; agudo = 72; }
            const int falta = juce::jmax (4, 18 - (agudo - grave));
            grave = juce::jmax (0, grave - falta / 2);
            agudo = juce::jmin (127, agudo + falta - falta / 2);
            filas = filasTotales(); arriba = 0;
            eleccion.clear();
        }
        borrador.clear(); ocultas.clear();
    }
    exportado();
    if (alElegir) alElegir();
}

void Rollo::exportado()
{
    leidas.clear(); dePista.clear();
    if (const auto r = proc.resultado(); r != nullptr && linea.ver != Ver::detectado)
    {
        leidas = Exportador::leer (proc.midi (linea.ver == Ver::cuantizado, sola() ? linea.pista : -1), proc.rejilla(), linea.ver == Ver::cuantizado);
        for (int i = 0; i < (int) r->pistas.size(); ++i)
            if (! r->pistas[(size_t) i].notas.empty() && (! sola() || i == linea.pista)) dePista.push_back (i);
        leidas.resize (juce::jmin (leidas.size(), dePista.size()));
    }
    callar();
    repaint();
}

void Rollo::colocar (float f, float a)
{
    filas = juce::jlimit (juce::jmin (3.0f, filasTotales()), filasTotales(), f);
    arriba = juce::jlimit (0.0f, juce::jmax (0.0f, filasTotales() - filas), a);
    callar();
    repaint();
}
void Rollo::verTodo() { colocar (filasTotales(), 0.0f); }

//==============================================================================
void Rollo::mouseDown (const juce::MouseEvent& e)
{
    arribaAlPulsar = arriba; callar();
    Vista::mouseDown (e);
    if (editandoAqui()) empezar (e);
}

void Rollo::mouseDrag (const juce::MouseEvent& e)
{
    if (editandoAqui() && arrastra != Arrastra::vista) { seguir (e); return; }
    if (e.mouseWasDraggedSinceMouseDown() && golpes.empty()) colocar (filas, arribaAlPulsar - (float) e.getDistanceFromDragStartY() / altoFila());
    Vista::mouseDrag (e);
}

void Rollo::mouseUp (const juce::MouseEvent& e)
{
    if (editandoAqui()) acabar (e); else Vista::mouseUp (e);
}

void Rollo::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! e.mods.isAltDown()) { callar(); Vista::mouseWheelMove (e, w); return; }
    if (! golpes.empty()) return;
    const float aqui = e.position.y / altoFila(), f = filas * std::pow (0.5f, (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * 2.0f);
    const float nueva = juce::jlimit (juce::jmin (3.0f, filasTotales()), filasTotales(), f);
    colocar (nueva, arriba + aqui - aqui * nueva / filas);   // el semitono que hay bajo el ratón no se mueve
}

Rollo::Sitio Rollo::bajo (juce::Point<float> donde) const
{
    Sitio s;
    const auto r = proc.resultado();
    if (r == nullptr || r != visto || donde.x < (float) margen()) return s;
    const double t = segundo (donde.x), margenT = (editandoAqui() ? 4.0 : 2.0) * linea.visible / juce::jmax (1, getWidth() - margen());
    float cerca = 1.0e9f;
    auto probar = [&] (int p, int k, const NotaVista& n, double altura)
    {
        if (t < n.inicio - margenT || t > juce::jmax (n.fin, golpes.empty() ? n.fin : n.inicio + 0.06) + margenT) return;
        const auto c = caja (n);
        float d = std::abs (donde.y - c.getCentreY()) - (golpes.empty() ? altoFila() : altoGolpe()) * 0.5f;
        if (golpes.empty()) d = juce::jmin (d, std::abs (donde.y - yTono (altura)) - 5.0f);
        if (d <= 0.0f && d < cerca) { cerca = d; s = { p, k }; }
    };
    if (linea.ver == Ver::detectado)
    {
        for (int i = 0; i < (int) r->pistas.size(); ++i)
            if (seVe (i))
                for (int k = 0; k < (int) r->pistas[(size_t) i].notas.size(); ++k)
                {
                    const auto& n = r->pistas[(size_t) i].notas[(size_t) k];
                    if (n.inicio - margenT > t) continue;
                    const auto c = std::lower_bound (n.curva.begin(), n.curva.end(), t, [] (const PuntoCurva& q, double u) { return q.t < u; });
                    probar (i, k, n, n.tono + (c != n.curva.end() ? c->semitonos : 0.0));
                }
    }
    else for (int i = 0; i < (int) leidas.size(); ++i)
        if (seVe (dePista[(size_t) i]))
            for (int k = 0; k < (int) leidas[(size_t) i].notas.size(); ++k) probar (i, k, leidas[(size_t) i].notas[(size_t) k], leidas[(size_t) i].notas[(size_t) k].tono);
    return s;
}

void Rollo::mouseMove (const juce::MouseEvent& e)
{
    const auto r = proc.resultado();
    if (r == nullptr || ! alSenalar) return;
    const auto sitio = bajo (e.position);
    const int pista = sitio.pista, nota = sitio.nota;
    const double t = segundo (e.position.x);
    if (editandoAqui())
    {
        const auto z = zona (e.position, sitio);
        setMouseCursor (e.x < margen() ? juce::MouseCursor::NormalCursor : conQue == Util::curva ? juce::MouseCursor::CrosshairCursor
                        : z == Arrastra::principio || z == Arrastra::final ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
    if (! sitio.hay()) { callar(); return; }
    const bool det = linea.ver == Ver::detectado;
    juce::Range<float> alto;
    if (golpes.empty())
    {
        const auto& n = det ? r->pistas[(size_t) pista].notas[(size_t) nota] : leidas[(size_t) pista].notas[(size_t) nota];
        alto = { yTono (n.tono) - altoFila() * 0.5f, yTono (n.tono) + altoFila() * 0.5f };
        const auto& p = r->pistas[(size_t) (det ? pista : dePista[(size_t) pista])];
        if (linea.ver != Ver::cuantizado)
            for (const auto& m : p.notas)
                if (std::abs (m.inicio - n.inicio) < 0.002 && m.tono == n.tono)
                    for (const auto& c : m.curva) if (c.t >= linea.inicio && c.t <= linea.inicio + linea.visible) alto = alto.getUnionWith (yTono (m.tono + c.semitonos));
    }
    else alto = { e.position.y - 12.0f, e.position.y + 12.0f };
    alSenalar (det ? describir (pista, nota, t) : describirLeido (pista, nota), e.x, alto, linea.colores[(size_t) (det ? pista : dePista[(size_t) pista])]);
}

juce::StringArray Rollo::describir (int i, int k, double t) const
{
    const auto r = proc.resultado();
    const auto& p = r->pistas[(size_t) i];
    const auto& n = p.notas[(size_t) k];
    const auto& a = linea.afinacion[(size_t) i];
    if (p.bateria) return { nombreGolpe (n.tono), minutos (n.inicio, 3) + u8 (" · fuerza ") + juce::String (n.vel) };
    juce::StringArray s;
    const bool medida = ! n.curva.empty() || n.exacto >= 0.0f;
    s.add (nombreNota (n.tono) + (medida ? "  " + cents (a.centro[(size_t) k]) : juce::String()));
    s.add (minutos (n.inicio, 3) + u8 (" – ") + minutos (n.fin, 3) + u8 (" · ") + milis (n.fin - n.inicio) + u8 (" · fuerza ") + juce::String (n.vel));
    if (n.curva.empty()) { if (a.hay) s.add (proc.edicion().cambiada ({ i, n.id }) ? juce::String ("Tono fijo") : u8 ("Sin curva fiable: sale a tono fijo")); return s; }
    const auto c = std::lower_bound (n.curva.begin(), n.curva.end(), t, [] (const PuntoCurva& q, double x) { return q.t < x; });
    if (c != n.curva.end() && c->t - t < 0.015)
    {
        const double x = n.tono + c->semitonos;
        const int cual = juce::roundToInt (x);
        s.add (u8 ("Aquí: ") + nombreNota (cual) + " " + cents (x - cual));
    }
    for (const auto& g : a.gestos)
    {
        const auto en = ", en " + milis (g.dura());
        if (g.tipo == Gesto::enlace && g.otra == k)
            s.add ((g.portamento() ? "Portamento desde " : "Ligada desde ") + nombreNota (p.notas[(size_t) g.nota].tono) + en);
        if (g.nota != k) continue;
        switch (g.tipo)
        {
            case Gesto::vibrato: s.add ("Vibrato de " + coma (g.hz, 1) + u8 (" Hz, ±") + juce::String (juce::roundToInt (g.valor * 100)) + " cents, " + milis (g.dura())); break;
            case Gesto::entrada: s.add ("Entra desde " + cuanto (g.valor) + (g.valor > 0 ? u8 (" más abajo") : u8 (" más arriba")) + en); break;
            case Gesto::salida:  s.add ((g.valor > 0 ? "Acaba subiendo " : "Acaba bajando ") + cuanto (g.valor) + en); break;
            case Gesto::desliza: s.add ("Se desliza " + cuanto (g.valor) + (g.valor > 0 ? " hacia arriba" : " hacia abajo") + en); break;
            case Gesto::enlace:  s.add ((g.portamento() ? "Portamento hasta " : "Ligada con ") + nombreNota (p.notas[(size_t) g.otra].tono) + en); break;
        }
    }
    return s;
}

juce::StringArray Rollo::describirLeido (int i, int k) const
{
    const auto& p = leidas[(size_t) i];
    const auto& n = p.notas[(size_t) k];
    juce::StringArray s { p.bateria ? nombreGolpe (n.tono) : nombreNota (n.tono) };
    if (linea.ver == Ver::cuantizado)
    {
        const auto& r = proc.rejilla();
        const double x = r.pulso (n.inicio) + 1e-6;
        const int compas = (int) std::floor (x / r.compas);
        auto corto = [] (double v) { auto t = coma (v, 2); return t.containsChar (',') ? t.trimCharactersAtEnd ("0").trimCharactersAtEnd (",") : t; };
        const auto dura = corto (r.pulso (n.fin) - r.pulso (n.inicio));
        s.add (u8 ("Compás ") + juce::String (compas + 1) + ", pulso " + corto (x - compas * r.compas + 1) + u8 (" · dura ") + dura + (dura == "1" ? " pulso" : " pulsos") + u8 (" · fuerza ") + juce::String (n.vel));
        return s;
    }
    s.add (minutos (n.inicio, 3) + u8 (" – ") + minutos (n.fin, 3) + u8 (" · ") + milis (n.fin - n.inicio) + u8 (" · fuerza ") + juce::String (n.vel));
    if (p.rango == 0) return s;
    double bajo = 1e9, alto = -1e9;
    int cuantas = 0;
    for (auto b = std::lower_bound (p.bends.begin(), p.bends.end(), n.inicio, [] (const PuntoCurva& q, double x) { return q.t < x; }); b != p.bends.end() && b->t < n.fin; ++b, ++cuantas)
        { bajo = juce::jmin (bajo, b->semitonos); alto = juce::jmax (alto, b->semitonos); }
    if (cuantas > 1) s.add ("Pitch bend de " + cents (bajo) + " a " + cents (alto) + u8 (" · ") + juce::String (cuantas) + " cambios");
    else s.add ("Tono fijo");
    if (juce::jmax (-bajo, alto) > p.rango - 0.01) s.add (u8 ("Recortada: no cabe en ±") + juce::String (p.rango));
    return s;
}

std::vector<std::pair<juce::Colour, juce::String>> Rollo::leyenda() const
{
    const auto r = proc.resultado();
    if (r == nullptr || ! golpes.empty()) return {};
    if (linea.ver == Ver::cuantizado) return { { Theme::dim, "contorno: lo detectado" } };
    bool curva = false, corta = false;
    for (int i = 0; i < (int) r->pistas.size(); ++i)
        if (seVe (i)) { curva = curva || linea.afinacion[(size_t) i].hay; corta = corta || notasRecortadas ({ r->pistas[(size_t) i] }, proc.bend) > 0; }
    if (! curva) return editandoAqui() && proc.edicion().cuantas() > 0 ? std::vector<std::pair<juce::Colour, juce::String>> { { Theme::dim, u8 ("contorno: así estaba") } } : std::vector<std::pair<juce::Colour, juce::String>>();
    if (linea.ver == Ver::detectado)
    {
        std::vector<std::pair<juce::Colour, juce::String>> l { { colorClase[quieta], "sostenida" }, { colorClase[vibra], "vibrato" }, { colorClase[mueve], "se desliza" } };
        if (editable && proc.edicion().cuantas() > 0) l.push_back ({ Theme::dim, u8 ("así estaba") });
        return l;
    }
    std::vector<std::pair<juce::Colour, juce::String>> l { { Theme::text, u8 ("pitch bend ±") + juce::String (proc.bend) } };
    if (corta) l.push_back ({ Theme::danger, "no cabe" });
    return l;
}

//==============================================================================
void Rollo::pintarTeclado (juce::Graphics& g) const
{
    const float m = 37.0f, h = altoFila();
    auto y = [&] (int t) { return yTono (t) - h * 0.5f; };
    g.setColour (juce::Colour (0xffc3cddd)); g.fillRect (0.0f, 0.0f, m, (float) getHeight());
    for (int t = grave; t <= agudo; ++t)
    {
        if (juce::MidiMessage::isMidiNoteBlack (t)) { g.setColour (Theme::panelTop); g.fillRect (0.0f, y (t), m * 0.45f, h); }
        if (t % 12 == 0 || t % 12 == 5) { g.setColour (Theme::dim); g.fillRect (0.0f, y (t) + h - 0.4f, m, 0.8f); }
    }
    g.setColour (Theme::panel); g.setFont (letra (9.0f, true));
    for (int t = grave; t <= agudo; ++t)
        if (t % 12 == 0 || (h > 26.0f && ! juce::MidiMessage::isMidiNoteBlack (t))) g.drawText (nombreNota (t), juce::Rectangle<float> (0.0f, y (t) + h * 0.5f - 6.0f, m - 2.0f, 12.0f), juce::Justification::centredRight);
    g.setColour (Theme::well); g.fillRect (m, 0.0f, (float) margen() - m, (float) getHeight());
}

juce::Rectangle<float> Rollo::caja (const NotaVista& n) const
{
    const float a = x (n.inicio);
    if (golpes.empty()) return { a, yTono (n.tono) - altoFila() * 0.5f + 0.5f, juce::jmax (2.0f, x (n.fin) - a - 1.4f), juce::jmax (2.0f, altoFila() - 1.0f) };
    const float h = altoGolpe(), grueso = juce::jmin (18.0f, h - 3.0f);
    return { a, (float) getHeight() - (float) (filaDe (n.tono) + 1) * h + (h - grueso) * 0.5f, juce::jmax (4.0f, x (n.inicio + 0.06) - a), grueso };
}

void Rollo::pintarGolpes (juce::Graphics& g, const std::vector<NotaVista>& notas, juce::Colour c, int pista) const
{
    Pincel pincel;
    for (const auto& n : notas)
    {
        if (n.fin < linea.inicio || n.inicio > linea.inicio + linea.visible || enBorrador (pista, n.id)) continue;
        const auto q = caja (n);
        pincel.nota (q.getX(), q.getY(), q.getWidth(), q.getHeight(), n.vel);
    }
    pincel.pintar (g, c);
}

/** Con curva, el nombre va encima de la nota: dentro taparía la afinación. */
void Rollo::nombre (juce::Graphics& g, const NotaVista& n, bool conCurva) const
{
    const float h = altoFila(), a = juce::jmax ((float) margen(), x (n.inicio));
    if (h < (conCurva ? 11.0f : 15.0f) || n.fin < linea.inicio || n.inicio > linea.inicio + linea.visible || x (n.fin) - a < 34.0f) return;
    const float y = yTono (n.tono) - h * 0.5f;
    const bool dentro = ! conCurva || h > 44.0f;
    g.setColour (conCurva ? Theme::text.withAlpha (0.8f) : Theme::well);
    g.drawText (nombreNota (n.tono), dentro && conCurva ? juce::Rectangle<float> (a + 5.0f, y + 1.0f, 32.0f, 14.0f) : dentro ? juce::Rectangle<float> (a + 4.0f, y, 32.0f, h) : juce::Rectangle<float> (a + 1.0f, y - 12.0f, 32.0f, 12.0f), juce::Justification::centredLeft);
}

void Rollo::pintarDetectado (juce::Graphics& g, int i) const
{
    const auto r = proc.resultado();
    const auto& p = r->pistas[(size_t) i];
    const auto color = linea.colores[(size_t) i];
    const double fin = linea.inicio + linea.visible;
    const float h = altoFila();
    Pincel lisas, curvadas, rojas;
    juce::RectangleList<float> ataques, finales;
    auto dentro = [&] (const NotaVista& n) { return n.fin >= linea.inicio && n.inicio <= fin && ! enBorrador (i, n.id); };
    for (const auto& n : p.notas)
    {
        if (! dentro (n)) continue;
        const float a = x (n.inicio), w = juce::jmax (2.0f, x (n.fin) - a - 1.4f), y = yTono (n.tono) - h * 0.5f + 0.5f, alto = juce::jmax (2.0f, h - 1.0f);
        const bool roja = ! marcadas.empty() && marcadas.contains ({ i, n.id });
        (roja ? rojas : n.curva.empty() ? lisas : curvadas).nota (a, y, w, alto, roja ? 127 : n.vel);
        if (w > 7.0f && ! roja) { ataques.addWithoutMerging ({ a, y, 2.5f, alto }); if (! n.curva.empty()) finales.addWithoutMerging ({ a + w - 1.0f, y, 1.0f, alto }); }
    }
    lisas.pintar (g, color);
    curvadas.pintar (g, color, 0.4f);
    rojas.pintar (g, Theme::danger);
    g.setColour (color.interpolatedWith (juce::Colours::white, 0.35f)); g.fillRectList (ataques);
    g.setColour (color.withAlpha (0.8f)); g.fillRectList (finales);

    const auto& c = curvas[(size_t) i];
    Trazo trazos[3];
    auto k = (size_t) (std::lower_bound (c.begin(), c.end(), linea.inicio, [] (const Punto& q, double t) { return q.t < t; }) - c.begin());
    if (k > 0) --k;
    for (bool primero = true; k < c.size(); ++k)
    {
        if (enBorrador (i, c[k].id)) { primero = true; continue; }
        const float px = x (c[k].t), py = yTono (c[k].p);
        const bool nuevo = primero || c[k].nuevo;
        if (! nuevo && c[k].clase != c[k - 1].clase)        // el tramo nuevo sale de donde acaba el anterior
            trazos[c[k].clase].punto (x (c[k - 1].t), yTono (c[k - 1].p), true);
        trazos[c[k].clase].punto (px, py, nuevo);
        primero = false;
        if (c[k].t > fin) break;
    }
    for (int q = 0; q < 3; ++q) trazos[q].pintar (g, colorClase[q], 1.7f);

    g.setFont (letra (10.0f, true));
    for (const auto& n : p.notas) if (dentro (n)) nombre (g, n, ! n.curva.empty());
    g.setFont (letra (9.5f)); g.setColour (Theme::accent.withAlpha (0.9f));
    if (h >= 9.0f)
        for (const auto& v : linea.afinacion[(size_t) i].gestos)
            if (v.tipo == Gesto::vibrato && v.b >= linea.inicio && v.a <= fin && x (v.b) - x (v.a) > 40.0f && ! enBorrador (i, p.notas[(size_t) v.nota].id))
            {
                // En el centro del vibrato y por debajo de la curva, para que no se pisen.
                const auto s = juce::Rectangle<float> (34.0f, 11.0f).withCentre ({ (x (v.a) + x (v.b)) * 0.5f, 0.0f });
                float y = yTono (p.notas[(size_t) v.nota].tono) + h * 0.5f;
                for (auto q = std::lower_bound (c.begin(), c.end(), v.a, [] (const Punto& u, double t) { return u.t < t; }); q != c.end() && q->t <= v.b; ++q)
                    if (const float px = x (q->t); px >= s.getX() - 2.0f && px <= s.getRight() + 2.0f) y = juce::jmax (y, yTono (q->p));
                g.drawText (coma (v.hz, 1) + " Hz", s.withY (y + 1.0f), juce::Justification::centred);
            }
}

void Rollo::pintarLeido (juce::Graphics& g, int cual) const
{
    const auto& p = leidas[(size_t) cual];
    const int i = dePista[(size_t) cual];
    const auto color = linea.colores[(size_t) i];
    const double fin = linea.inicio + linea.visible;
    const float h = altoFila();
    if (! golpes.empty()) { pintarGolpes (g, p.notas, color); return; }
    auto dentro = [&] (const NotaVista& n) { return n.fin >= linea.inicio && n.inicio <= fin; };
    if (linea.ver == Ver::cuantizado)
    {
        juce::RectangleList<float> contorno;
        for (const auto& n : proc.resultado()->pistas[(size_t) i].notas)
        {
            if (! dentro (n)) continue;
            const float a = x (n.inicio), y = yTono (n.tono) - h * 0.5f + 0.5f, w = juce::jmax (2.0f, x (n.fin) - a - 0.5f), alto = juce::jmax (2.0f, h - 1.0f);
            for (const auto& q : { juce::Rectangle<float> (a, y, w, 1.0f), { a, y + alto - 1.0f, w, 1.0f }, { a, y, 1.0f, alto }, { a + w - 1.0f, y, 1.0f, alto } }) contorno.addWithoutMerging (q);
        }
        g.setColour (Theme::dim.withAlpha (0.8f)); g.fillRectList (contorno);
    }
    const bool bend = p.rango > 0;
    Pincel pincel;
    Trazo escalones, fuera;
    for (const auto& n : p.notas)
    {
        if (! dentro (n)) continue;
        const float a = x (n.inicio);
        pincel.nota (a, yTono (n.tono) - h * 0.5f + 0.5f, juce::jmax (2.0f, x (n.fin) - a - 1.4f), juce::jmax (2.0f, h - 1.0f), n.vel);
        if (! bend) continue;
        // Cada orden vale hasta la siguiente: por eso se dibuja a escalones, que es como lo oirá el instrumento.
        auto b = std::upper_bound (p.bends.begin(), p.bends.end(), juce::jmax (n.inicio, linea.inicio), [] (double t, const PuntoCurva& q) { return t < q.t; });
        double t = n.inicio, d = b != p.bends.begin() ? std::prev (b)->semitonos : 0.0;
        escalones.punto (x (juce::jmax (t, linea.inicio)), yTono (n.tono + d), true);
        for (; b != p.bends.end() && b->t < juce::jmin (n.fin, fin); ++b)
        {
            escalones.punto (x (b->t), yTono (n.tono + d), false);
            d = b->semitonos;
            escalones.punto (x (b->t), yTono (n.tono + d), false);
        }
        escalones.punto (x (juce::jmin (n.fin, fin)), yTono (n.tono + d), false);
    }
    pincel.pintar (g, color, bend ? 0.4f : 1.0f);
    if (bend)
    {
        const auto& c = curvas[(size_t) i];
        bool antes = false;
        for (auto k = std::lower_bound (c.begin(), c.end(), linea.inicio, [] (const Punto& q, double t) { return q.t < t; }); k != c.end() && k->t <= fin; ++k)
        {
            const bool no = std::abs (k->p - (float) k->tono) > (float) p.rango + 0.05f;
            if (no) fuera.punto (x (k->t), yTono (k->p), ! antes || k->nuevo);
            antes = no;
        }
        fuera.pintar (g, Theme::danger, 1.7f);
        escalones.pintar (g, Theme::text, 1.4f);
    }
    g.setFont (letra (10.0f, true));
    for (const auto& n : p.notas) nombre (g, n, bend);
}

void Rollo::paint (juce::Graphics& g)
{
    g.fillAll (Theme::well);
    const auto r = proc.resultado();
    if (r == nullptr || r != visto) return;
    const bool percusion = ! golpes.empty();
    const float h = percusion ? (float) getHeight() / (float) golpes.size() : altoFila(), m = (float) margen(), ancho = (float) getWidth();
    if (percusion)
    {
        auto y = [&] (int fila) { return (float) getHeight() - (float) (fila + 1) * h; };
        g.setColour (juce::Colours::white.withAlpha (0.028f));
        for (int i = 1; i < (int) golpes.size(); i += 2) g.fillRect (m, y (i), ancho, h);
        g.setColour (Theme::panel);     g.fillRect (0, 0, margen(), getHeight());
        g.setColour (Theme::panelEdge); g.fillRect (m - 1.0f, 0.0f, 1.0f, (float) getHeight());
        g.setColour (Theme::text);      g.setFont (letra (12.0f));
        for (int i = 0; i < (int) golpes.size(); ++i)
            g.drawText (nombreGolpe (golpes[(size_t) i]), juce::Rectangle<float> (12.0f, y (i) + h * 0.5f - 9.0f, m - 18.0f, 18.0f), juce::Justification::centredLeft);
    }
    else
    {
        for (int t = grave; t <= agudo; ++t)
        {
            const float y = yTono (t) - h * 0.5f;
            if (juce::MidiMessage::isMidiNoteBlack (t)) { g.setColour (juce::Colours::white.withAlpha (0.028f)); g.fillRect (m, y, ancho, h); }
            if (t % 12 == 0) { g.setColour (Theme::panelEdge.withAlpha (0.7f)); g.fillRect (m, y + h - 0.5f, ancho, 1.0f); }
            // Ampliado: el centro de cada semitono y sus cuartos, para leer los cents.
            if (h > 44.0f)
                for (int q = -1; q <= 1; ++q) { g.setColour (Theme::panelEdge.withAlpha (q == 0 ? 0.8f : 0.35f)); g.fillRect (m, yTono (t + q * 0.25) - 0.5f, ancho, 1.0f); }
        }
        pintarTeclado (g);
    }
    g.reduceClipRegion (margen(), 0, getWidth() - margen(), getHeight());
    pintarRejilla (g, 0.0f, (float) getHeight());
    if (linea.ver != Ver::detectado) { for (int i = 0; i < (int) leidas.size(); ++i) if (seVe (dePista[(size_t) i])) pintarLeido (g, i); }
    else for (int i = 0; i < (int) r->pistas.size(); ++i)
        if (seVe (i)) { if (percusion) pintarGolpes (g, r->pistas[(size_t) i].notas, linea.colores[(size_t) i], i); else pintarDetectado (g, i); }
    if (editandoAqui()) pintarEdicion (g);
}
