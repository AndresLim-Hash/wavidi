#include "Vista.h"

using Theme::letra;
using Theme::u8;

juce::String miles (int n)
{
    auto s = juce::String (n);
    for (int i = s.length() - 3; i > 0; i -= 3) s = s.substring (0, i) + "." + s.substring (i);
    return s;
}

juce::String minutos (double s, int decimales)
{
    const auto escala = (juce::int64) std::pow (10, decimales);
    const auto t = juce::jmax ((juce::int64) 0, (juce::int64) std::floor (s * (double) escala + (decimales > 0 ? 0.5 : 0.0)));
    const auto enteros = t / escala;
    return juce::String (enteros / 60) + ":" + juce::String (enteros % 60).paddedLeft ('0', 2)
           + (decimales > 0 ? "," + juce::String (t % escala).paddedLeft ('0', decimales) : juce::String());
}

juce::String coma (double v, int decimales)
{
    auto s = juce::String (std::abs (v), decimales).replaceCharacter ('.', ',');
    return v < 0 && s.containsAnyOf ("123456789") ? u8 ("−") + s : s;
}

int familia (int tono)
{
    switch (tono)
    {
        case 35: case 36: return 5;
        case 37: case 38: case 39: case 40: return 4;
        case 41: case 43: case 45: case 47: case 48: case 50: return 3;
        case 42: case 44: case 46: return 1;
        case 49: case 51: case 52: case 53: case 55: case 57: case 59: return 0;
        default: return 2;
    }
}

juce::String nombreGolpe (int tono)
{
    static const std::map<int, const char*> n {
        { 35, "Bombo" }, { 36, "Bombo" }, { 37, "Aro" }, { 38, "Caja" }, { 39, "Palmas" }, { 40, "Caja" }, { 41, "Tom grave" }, { 43, "Tom grave" },
        { 45, "Tom medio" }, { 47, "Tom medio" }, { 48, "Tom agudo" }, { 50, "Tom agudo" }, { 42, "Charles cerrado" }, { 44, "Charles pie" },
        { 46, "Charles abierto" }, { 49, "Crash" }, { 51, "Ride" }, { 53, "Campana ride" }, { 54, "Pandereta" }, { 56, "Cencerro" }, { 57, "Crash" },
        { 59, "Ride" }, { 60, "Bongó" }, { 63, "Conga" }, { 65, "Timbal" }, { 67, "Agogó" }, { 70, "Shaker" }, { 73, "Güiro" }, { 76, "Madera" }, { 81, "Triángulo" } };
    const auto i = n.find (tono);
    return i != n.end() ? u8 (i->second) : "Golpe " + juce::String (tono);
}

juce::String nombreNota (int tono)
{
    static const char* n[] { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    return juce::String (n[tono % 12]) + juce::String (tono / 12 - 2);
}

//==============================================================================
void Linea::nuevo (const Resultado* r)
{
    duracion = r ? juce::jmax (0.1, r->duracion) : 10.0;
    visible = juce::jlimit (juce::jmin (1.0, duracion), 16.0, duracion);
    inicio = cursor = 0;
    pista = -1;
    altura = 0;
    region = {};
    afinacion.clear();
    versiones.clear();
    ver = Ver::detectado;
    if (r)
    {
        for (const auto& p : r->pistas) { afinacion.push_back (AfinacionPista::analizar (p)); versiones.push_back (0); }
        pista = unica (*r);
    }
    colorear (r);
}

int Linea::unica (const Resultado& r)
{
    if (r.visibles() != 1) return -1;
    return (int) (std::find_if (r.pistas.begin(), r.pistas.end(), [] (const auto& p) { return ! p.quitada; }) - r.pistas.begin());
}

void Linea::colorear (const Resultado* r)
{
    colores.clear();
    if (r == nullptr) return;
    int otros = 0;
    for (const auto& p : r->pistas)
    {
        const auto c = Theme::instrumento (p.instrumento, p.bateria, otros);
        if (c == Theme::instrumento ({}, false, otros)) ++otros;
        colores.push_back (c);
    }
}

void Linea::corregido (const Edicion& e)
{
    const auto r = e.actual();
    if (r != nullptr) { afinacion.resize (r->pistas.size()); versiones.resize (r->pistas.size(), -1); }
    colorear (r.get());
    if (r != nullptr && pista >= 0 && (pista >= (int) r->pistas.size() || r->pistas[(size_t) pista].quitada)) pista = -1;   // ya no existe
    if (r != nullptr && pista < 0) pista = unica (*r);
    for (int i = 0; r != nullptr && i < (int) r->pistas.size(); ++i)
        if (versiones[(size_t) i] != e.version (i)) { versiones[(size_t) i] = e.version (i); afinacion[(size_t) i] = AfinacionPista::analizar (r->pistas[(size_t) i]); }
}

void Linea::poner (double i, double v)
{
    visible = juce::jlimit (juce::jmin (cerca, duracion), duracion, v);
    inicio = juce::jlimit (0.0, juce::jmax (0.0, duracion - visible), i);
    if (alCambiar) alCambiar();
}

void Linea::acercar (double factor, double centro)
{
    const double v = juce::jlimit (juce::jmin (cerca, duracion), duracion, visible * factor);
    poner (centro - (centro - inicio) * v / visible, v);
}

//==============================================================================
Vista::Vista (Procesador& p, Linea& l) : proc (p), linea (l)
{
    setOpaque (true);
    setBufferedToImage (true);
}

float Vista::x (double s) const { return (float) margen() + (float) ((s - linea.inicio) / linea.visible * (getWidth() - margen())); }
double Vista::segundo (float px) const { return linea.inicio + (px - (float) margen()) / juce::jmax (1, getWidth() - margen()) * linea.visible; }

void Vista::mouseDown (const juce::MouseEvent&) { inicioAlPulsar = linea.inicio; }

void Vista::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown() && e.getMouseDownX() >= margen())
        linea.poner (inicioAlPulsar - e.getDistanceFromDragStartX() / (double) juce::jmax (1, getWidth() - margen()) * linea.visible, linea.visible);
}

void Vista::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasDraggedSinceMouseDown() && e.x >= margen() && linea.alPulsar)
        linea.alPulsar (juce::jlimit (0.0, linea.duracion, segundo (e.position.x)));
}

void Vista::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (w.deltaX != 0.0f || e.mods.isShiftDown())
        linea.poner (linea.inicio - (w.deltaX != 0.0f ? w.deltaX : w.deltaY) * linea.visible * 0.5, linea.visible);
    else
        linea.acercar (std::pow (0.5, (double) w.deltaY * 2.0), segundo (juce::jmax ((float) margen(), e.position.x)));
}

void Vista::pintarRejilla (juce::Graphics& g, float arriba, float abajo, bool rotulos) const
{
    const auto r = proc.resultado();
    if (r == nullptr) return;
    const double ancho = getWidth() - margen(), porSegundo = ancho / linea.visible, fin = linea.inicio + linea.visible;
    auto raya = [&] (double s, bool fuerte) { g.setColour (Theme::panelEdge.withAlpha (fuerte ? 1.0f : 0.4f)); g.fillRect (x (s), arriba, 1.0f, abajo - arriba); };
    auto rotulo = [&] (double s, const juce::String& t, bool fuerte)
    {
        if (! rotulos) return;
        g.setColour (Theme::dim.withAlpha (fuerte ? 1.0f : 0.6f));
        g.drawText (t, juce::roundToInt (x (s)) + 4, 3, 70, 14, juce::Justification::centredLeft);
    };
    g.setFont (letra (10.0f, true));

    const auto& rejilla = proc.rejilla();
    const auto& p = rejilla.pulsos;
    const double pulso = p.size() > 1 ? (p.back() - p.front()) / (double) (p.size() - 1) * porSegundo : 0.0;
    if (rejilla.hayPulso() && p.size() > 1 && pulso < ancho * 0.5)
    {
        // Compases: los mismos que tendrá el MIDI cuantizado en el DAW.
        int salto = 1;
        while (pulso * rejilla.compas * salto < 46.0) salto *= 2;
        for (auto i = (size_t) (std::lower_bound (p.begin(), p.end(), linea.inicio) - p.begin()); i < p.size() && p[i] <= fin; ++i)
        {
            const int k = (int) i + rejilla.desfase, compas = k / rejilla.compas;
            const bool primero = k % rejilla.compas == 0;
            if (primero ? compas % salto != 0 : pulso < 9.0) continue;
            raya (p[i], primero);
            if (primero) rotulo (p[i], juce::String (compas + 1), true);
            else if (pulso >= 80.0) rotulo (p[i], juce::String (compas + 1) + "." + juce::String (k % rejilla.compas + 1), false);
        }
        return;
    }
    static constexpr double pasos[] { 0.0005, 0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300 };
    double paso = 600;
    for (double q : pasos) if (q * porSegundo >= (q < 1.0 ? 66.0 : 46.0)) { paso = q; break; }
    const int decimales = paso >= 1.0 ? 0 : paso >= 0.1 ? 1 : paso >= 0.01 ? 2 : paso >= 0.001 ? 3 : 4;
    for (auto k = (juce::int64) std::ceil (linea.inicio / paso); (double) k * paso < fin; ++k)
    {
        raya ((double) k * paso, true);
        rotulo ((double) k * paso, minutos ((double) k * paso + (decimales > 0 ? 0.0 : 1e-6), decimales), true);
    }
}
