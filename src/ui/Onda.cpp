#include "Onda.h"

using Theme::letra;
using Theme::u8;

void enlazar (std::vector<Picos::Columna>& cs)
{
    for (size_t i = 1; i < cs.size(); ++i)
    {
        if (! cs[i].hay || ! cs[i - 1].hay) continue;
        if (cs[i].bajo > cs[i - 1].alto) cs[i].bajo = cs[i - 1].alto;
        else if (cs[i].alto < cs[i - 1].bajo) cs[i].alto = cs[i - 1].bajo;
    }
}

void pintarOnda (juce::Graphics& g, Picos& p, int canal, juce::Rectangle<float> z, double desde, double hasta, float ganancia, juce::Colour color)
{
    const double sr = p.frecuencia(), tramo = hasta - desde;
    if (sr <= 0 || z.isEmpty() || tramo <= 0) return;
    const float escala = juce::jmax (0.1f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int n = juce::jmax (1, juce::roundToInt (z.getWidth() * escala));
    const double paso = tramo * sr / n;
    const float medio = z.getCentreY(), alto = z.getHeight() * 0.5f;
    auto y = [&] (float v) { return medio - juce::jlimit (-1.0f, 1.0f, v * ganancia) * alto; };

    if (paso < 1.0)
    {
        const auto a = juce::jmax ((juce::int64) 0, (juce::int64) std::floor (desde * sr) - 1), b = juce::jmin (p.total(), (juce::int64) std::ceil (hasta * sr) + 2);
        const float* m = p.muestras (juce::jmax (0, canal), a, (int) (b - a));
        if (m == nullptr) return;
        auto px = [&] (juce::int64 i) { return z.getX() + (float) (((double) i / sr - desde) / tramo) * z.getWidth(); };
        juce::Path linea, puntos;
        const bool sueltas = z.getWidth() / (float) (tramo * sr) >= 4.0f;
        for (auto i = a; i < b; ++i)
        {
            const float v = y (m[i - a]);
            if (i == a) linea.startNewSubPath (px (i), v); else linea.lineTo (px (i), v);
            if (sueltas) puntos.addEllipse (px (i) - 1.5f, v - 1.5f, 3.0f, 3.0f);
        }
        g.setColour (color);
        g.strokePath (linea, juce::PathStrokeType (1.3f));
        g.fillPath (puntos);
        return;
    }

    std::vector<Picos::Columna> cs ((size_t) n);
    p.columnas (canal, desde * sr, paso, cs);
    enlazar (cs);
    juce::RectangleList<float> picos, cuerpo;
    picos.ensureStorageAllocated (n); cuerpo.ensureStorageAllocated (n);
    const float w = z.getWidth() / (float) n, fino = 1.0f / escala;
    for (int i = 0; i < n; ++i)
    {
        const auto& c = cs[(size_t) i];
        if (! c.hay) continue;
        const float x = z.getX() + w * (float) i;
        float a = y (c.alto), b = y (c.bajo);
        if (b - a < fino) { const float m = (a + b) * 0.5f; a = m - fino * 0.5f; b = m + fino * 0.5f; }
        picos.addWithoutMerging ({ x, a, w, b - a });
        const float ea = juce::jmax (a, y (c.energia)), eb = juce::jmin (b, y (-c.energia));
        if (eb > ea) cuerpo.addWithoutMerging ({ x, ea, w, eb - ea });
    }
    g.setColour (color.withMultipliedAlpha (0.6f)); g.fillRectList (picos);
    g.setColour (color);                            g.fillRectList (cuerpo);
}

void pintarSilueta (juce::Graphics& g, Picos& p, juce::Rectangle<float> z, double desde, double hasta, juce::Colour color)
{
    const double sr = p.frecuencia(), tramo = hasta - desde;
    if (sr <= 0 || z.isEmpty() || tramo <= 0) return;
    const float G = juce::jlimit (1.0f, 24.0f, 0.95f / juce::jmax (0.001f, p.maximo()));
    const float escala = juce::jmax (0.1f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int n = juce::jmax (1, juce::roundToInt (z.getWidth() * escala * 0.5f));
    const double paso = tramo * sr / n;
    if (paso < 1.0) { pintarOnda (g, p, -1, z, desde, hasta, G, color); return; }
    std::vector<Picos::Columna> cs ((size_t) n);
    p.columnas (-1, desde * sr, paso, cs);
    // Un solo contorno: en columnas sueltas y translúcidas se verían las juntas.
    const float w = z.getWidth() / (float) n, medio = z.getCentreY(), alto = z.getHeight() * 0.5f;
    auto arriba = [&] (int i) { return medio - (cs[(size_t) i].hay ? juce::jlimit (0.0f, 1.0f, cs[(size_t) i].alto * G) * alto : 0.0f); };
    auto debajo = [&] (int i) { return medio + (cs[(size_t) i].hay ? juce::jlimit (0.0f, 1.0f, -cs[(size_t) i].bajo * G) * alto : 0.0f); };
    juce::Path f;
    f.preallocateSpace (6 * n + 16);
    f.startNewSubPath (z.getX(), medio);
    for (int i = 0; i < n; ++i) f.lineTo (z.getX() + w * ((float) i + 0.5f), arriba (i));
    f.lineTo (z.getRight(), medio);
    for (int i = n; --i >= 0;) f.lineTo (z.getX() + w * ((float) i + 0.5f), debajo (i));
    f.closeSubPath();
    g.setColour (color); g.fillPath (f);
}

//==============================================================================
void Onda::ponerInstrumento (const juce::String& k, const juce::String& nombre, juce::Colour c)
{
    if (k == clave && nombre == deQuien && c == color) return;
    clave = k; deQuien = nombre; color = c;
    repaint();
}

int Onda::alto (bool enNotas) const
{
    if (! picos().abierto()) return regla;
    if (grande) return 320;
    return enNotas ? regla + (canales() == 2 ? 76 : 56) : 112;
}

float Onda::ganancia() const
{
    if (linea.altura > 0) return linea.altura;
    return picos().completo() && picos().maximo() > 0 ? juce::jlimit (1.0f, 24.0f, 0.95f / picos().maximo()) : 1.0f;
}

juce::Rectangle<float> Onda::carril (int canal) const
{
    const float h = (float) (getHeight() - regla) / (float) canales();
    return juce::Rectangle<float> ((float) margen(), (float) regla + h * (float) canal, (float) (getWidth() - margen()), h).reduced (0.0f, 3.0f);
}

void Onda::paint (juce::Graphics& g)
{
    g.fillAll (Theme::well);
    if (proc.resultado() == nullptr) return;
    const float m = (float) margen(), abajo = (float) getHeight();
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (margen(), 0, getWidth() - margen(), getHeight());
        pintarRejilla (g, 0.0f, abajo, true);
    }
    const bool hay = picos().abierto(), estrecho = margen() < 100;
    const float G = ganancia();
    const bool suelto = &picos() != &proc.picos;
    const auto tinta = suelto ? color : Theme::accent;
    g.setColour (hay && encima ? Theme::panelTop : Theme::panel); g.fillRect (0.0f, 0.0f, m, abajo);
    if (hay)
    {
        for (int c = 0; c < canales(); ++c)
        {
            const auto z = carril (c);
            // Marcas de nivel: -6 dB es la mitad de lo que cabe en el archivo.
            g.setFont (letra (8.5f, true));
            float ultima = 1.0e4f;
            for (int db = 0; db >= -48; db -= 6)
            {
                const float o = juce::Decibels::decibelsToGain ((float) db) * G * z.getHeight() * 0.5f;
                if (o > z.getHeight() * 0.5f - 3.0f || ultima - o < 13.0f) continue;
                if (o < 9.0f) break;
                ultima = o;
                for (float y : { z.getCentreY() - o, z.getCentreY() + o })
                {
                    g.setColour (Theme::panelEdge.withAlpha (0.45f)); g.fillRect (m, y, z.getWidth(), 0.7f);
                    g.setColour (Theme::dim.withAlpha (0.75f));
                    g.drawText (juce::String (db), juce::Rectangle<float> (m - (estrecho ? 26.0f : 56.0f), y - 6.0f, estrecho ? 22.0f : 28.0f, 12.0f), juce::Justification::centredRight);
                }
            }
            {
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (z.expanded (0.0f, 2.0f).toNearestInt());
                pintarOnda (g, picos(), c, z, linea.inicio, linea.inicio + linea.visible, G, tinta);
            }
            if (canales() == 2)
            {
                g.setColour (Theme::text.withAlpha (0.8f)); g.setFont (letra (10.0f, true));
                g.drawText (c == 0 ? "L" : "R", juce::Rectangle<float> (m + 5.0f, z.getBottom() - 13.0f, 12.0f, 12.0f), juce::Justification::centredLeft);
            }
        }
        g.setColour (tinta); g.fillRect (0.0f, (float) regla, 3.0f, abajo - regla);
        if (! estrecho)
        {
            const auto rotulo = juce::Rectangle<int> (13, regla, margen() - 75, getHeight() - regla).withSizeKeepingCentre (margen() - 75, 34);
            g.setColour (Theme::text); g.setFont (letra (13.0f, true));
            g.drawFittedText (suelto ? deQuien : juce::String ("Original"), rotulo.withHeight (18), juce::Justification::centredLeft, 1, 0.75f);
            auto t = suelto ? juce::String ("separada del original") : canales() == 2 ? u8 ("estéreo") : juce::String ("mono (L = R)");
            if (! picos().completo()) t = "leyendo, " + juce::String (juce::roundToInt (100.0f * picos().hecho())) + " %";
            else if (! suelto && std::abs (G - 1.0f) > 0.05f) t << u8 (" · ×") << juce::String (G, G < 10.0f ? 1 : 0).replaceCharacter ('.', ',');
            g.setColour (Theme::dim); g.setFont (letra (11.0f));
            g.drawText (t, rotulo.withTrimmedTop (18), juce::Justification::centredLeft);
        }
        const float cx = estrecho ? 11.0f : m - 16.0f, cy = (float) regla + (abajo - (float) regla) * 0.5f, d = grande ? 2.0f : -2.0f;
        juce::Path f;
        f.startNewSubPath (cx - 4.0f, cy + d); f.lineTo (cx, cy - d); f.lineTo (cx + 4.0f, cy + d);
        g.setColour (encima ? Theme::accent : Theme::dim.withAlpha (0.55f));
        g.strokePath (f, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (Theme::panelEdge);
    g.fillRect (m - 1.0f, 0.0f, 1.0f, abajo);
    if (hay) { g.fillRect (0.0f, (float) regla, m, 1.0f); g.fillRect (0.0f, abajo - 1.0f, (float) getWidth(), 1.0f); }
}

//==============================================================================
int Onda::borde (float px) const
{
    if (linea.region.isEmpty() || px < (float) margen()) return 0;
    const float a = std::abs (px - x (linea.region.getStart())), b = std::abs (px - x (linea.region.getEnd()));
    return juce::jmin (a, b) > 5.0f ? 0 : a < b ? -1 : 1;
}

double Onda::encajar (double s, bool si) const
{
    s = juce::jlimit (0.0, linea.duracion, s);
    if (! si || proc.resultado() == nullptr || ! proc.rejilla().hayPulso()) return s;
    const auto& p = proc.rejilla().pulsos;
    const auto i = std::lower_bound (p.begin(), p.end(), s);
    if (i == p.end()) return p.empty() ? s : p.back();
    return i != p.begin() && s - *(i - 1) < *i - s ? *(i - 1) : *i;
}

void Onda::mouseDown (const juce::MouseEvent& e)
{
    Vista::mouseDown (e);
    marcando = false;
    if (e.x < margen()) return;
    if (const int b = borde (e.position.x); b != 0) { marcando = true; ancla = b < 0 ? linea.region.getEnd() : linea.region.getStart(); }
    else ancla = segundo (e.position.x);
}

void Onda::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getMouseDownX() < margen() || ! e.mouseWasDraggedSinceMouseDown()) return;
    const bool ctrl = e.mods.isCommandDown();
    if (! marcando) { marcando = true; ancla = encajar (ancla, ctrl); }
    // Al salirse por un lado, la vista sigue al ratón.
    const float sobra = e.position.x < (float) margen() ? e.position.x - (float) margen() : juce::jmax (0.0f, e.position.x - (float) getWidth());
    if (sobra != 0.0f)
    {
        linea.poner (linea.inicio + juce::jlimit (-0.08, 0.08, (double) sobra * 0.001) * linea.visible, linea.visible);
        beginDragAutoRepeat (30);
    }
    const double s = encajar (segundo (juce::jlimit ((float) margen(), (float) getWidth(), e.position.x)), ctrl);
    linea.region = juce::Range<double>::between (ancla, s);
    if (linea.alMarcar) linea.alMarcar (false);
}

void Onda::mouseUp (const juce::MouseEvent& e)
{
    if (e.getMouseDownX() < margen())
    {
        if (enNombre (e.getPosition()) && ! e.mouseWasDraggedSinceMouseDown() && picos().abierto()) ampliar (! grande);
        return;
    }
    if (e.mouseWasDraggedSinceMouseDown()) { if (marcando && linea.alMarcar) linea.alMarcar (true); }
    else if (e.getNumberOfClicks() < 2) Vista::mouseUp (e);
    marcando = false;
}

void Onda::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.x < margen() || ! linea.region.contains (segundo (e.position.x))) return;
    const double l = linea.region.getLength();
    linea.poner (linea.region.getStart() - l * 0.04, l * 1.08);
}

void Onda::mouseMove (const juce::MouseEvent& e)
{
    const bool n = enNombre (e.getPosition()) && picos().abierto();
    setMouseCursor (n ? juce::MouseCursor::PointingHandCursor : e.x < margen() ? juce::MouseCursor::NormalCursor
                      : borde (e.position.x) != 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::IBeamCursor);
    if (n == encima) return;
    encima = n;
    setTooltip (n ? u8 ("Amplía o reduce la onda. La rueda, aquí, cambia su altura") : juce::String());
    repaint (0, 0, margen(), getHeight());
}

void Onda::mouseExit (const juce::MouseEvent&) { if (encima) { encima = false; repaint (0, 0, margen(), getHeight()); } }

void Onda::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! e.mods.isAltDown() && ! enNombre (e.getPosition())) { Vista::mouseWheelMove (e, w); return; }
    const float g = ganancia() * std::pow (2.0f, (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * 1.5f);
    linea.altura = juce::jlimit (1.0f, 64.0f, g);
    repaint();
}
