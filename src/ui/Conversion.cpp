#include "Conversion.h"
#include "Vista.h"

using Theme::letra;
using Theme::u8;

juce::String PantallaConversion::cuantoQueda (double s)
{
    if (s < 0.0) return {};
    if (s < 8.0) return "quedan unos segundos";
    if (s < 57.0) return "quedan unos " + juce::String (5 * (int) std::ceil (s / 5.0)) + " s";
    const int medios = juce::jmax (2, juce::roundToInt (s / 30.0));   // de medio en medio minuto
    return medios == 2 ? juce::String ("queda un minuto") : "quedan unos " + juce::String (medios / 2) + (medios % 2 != 0 && medios < 10 ? " minutos y medio" : " minutos");
}

juce::String PantallaConversion::hallado (const Conversion::Fila& f)
{
    if (f.estado != Conversion::Fila::hecha) return {};
    if (f.id == "separar") return f.encontrados == 0 ? juce::String ("nada") : juce::String (f.encontrados) + (f.encontrados == 1 ? " encontrado" : " encontrados");
    if (f.bpm > 0.0) return coma (f.bpm, std::abs (f.bpm - std::round (f.bpm)) < 0.05 ? 0 : 1) + " BPM";
    if (f.id == "tempo") return "sin pulso claro";
    if (f.id == "preparar" || f.id == "escribir") return {};
    int notas = 0;
    for (const auto& p : f.pistas) notas += p.second;
    return notas == 0 ? juce::String ("nada") : miles (notas) + (f.id == "bateria" ? (notas == 1 ? " golpe" : " golpes") : (notas == 1 ? " nota" : " notas"));
}

void PantallaConversion::paint (juce::Graphics& g)
{
    const auto z = getLocalBounds().toFloat();
    g.setColour (Theme::well);      g.fillRoundedRectangle (z, 6.0f);
    g.setColour (Theme::panelEdge); g.drawRoundedRectangle (z.reduced (0.5f), 6.0f, 1.0f);
    const auto& c = proc.conversion;
    const float v = juce::jlimit (0.0f, 1.0f, (float) c.progreso());
    const int x = 238, w = 700, y = 56, derecha = x + w;
    g.setColour (Theme::text); g.setFont (letra (20.0f, true));
    g.drawFittedText (c.texto() + u8 ("…"), x, y, w - 100, 30, juce::Justification::centredLeft, 1);
    g.setColour (Theme::accent); g.setFont (letra (26.0f, true));
    g.drawText (juce::String (juce::roundToInt (v * 100.0f)) + " %", derecha - 100, y - 4, 100, 34, juce::Justification::centredRight);
    g.setColour (Theme::panelTop); g.fillRoundedRectangle ((float) x, (float) y + 40.0f, (float) w, 8.0f, 4.0f);
    g.setColour (Theme::accent);   g.fillRoundedRectangle ((float) x, (float) y + 40.0f, juce::jmax (8.0f, (float) w * v), 8.0f, 4.0f);
    g.setFont (letra (12.5f));
    const auto queda = cuantoQueda (c.quedan());
    g.setColour (Theme::text);
    g.drawText ("Lleva " + minutos (c.lleva()) + (queda.isEmpty() ? juce::String() : u8 (" · ") + queda), x, y + 56, 320, 20, juce::Justification::centredLeft);
    g.setColour (Theme::dim);
    g.drawText ("Puedes seguir usando tu DAW o cerrar esta ventana", derecha - 380, y + 56, 380, 20, juce::Justification::centredRight);

    const auto filas = c.filas();
    if (filas.empty()) return;
    const int cPaso = x + 44, cModelo = x + 250, cHallado = x + 590, alto = 31;
    int fy = y + 86;
    g.setFont (letra (10.5f)); g.setColour (Theme::dim);
    g.drawText ("PASO", cPaso, fy, 120, 16, juce::Justification::centredLeft);
    g.drawText ("MODELO", cModelo, fy, 120, 16, juce::Justification::centredLeft);
    g.drawText ("RESULTADO", cHallado - 160, fy, 160, 16, juce::Justification::centredRight);
    g.drawText ("TIEMPO", derecha - 90, fy, 90, 16, juce::Justification::centredRight);
    fy += 21;
    const juce::PathStrokeType trazo (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    for (const auto& f : filas)
    {
        const bool ahora = f.estado == Conversion::Fila::ahora, hecha = f.estado == Conversion::Fila::hecha;
        const float cy = (float) fy + (float) alto * 0.5f, apagado = hecha || ahora ? 1.0f : 0.45f;
        g.setColour (Theme::panelEdge.withAlpha (0.8f)); g.fillRect (x, fy, w, 1);
        juce::Path p;
        if (ahora)
        {
            g.setColour (Theme::panelEdge); g.drawEllipse ((float) x + 2.0f, cy - 5.0f, 10.0f, 10.0f, 2.0f);
            p.addCentredArc ((float) x + 7.0f, cy, 5.0f, 5.0f, giro, 0.0f, 1.6f, true);
            g.setColour (Theme::accent); g.strokePath (p, trazo);
        }
        else if (hecha)
        {
            p.startNewSubPath ((float) x + 2.5f, cy); p.lineTo ((float) x + 5.5f, cy + 3.5f); p.lineTo ((float) x + 11.5f, cy - 4.0f);
            g.setColour (Theme::good); g.strokePath (p, trazo);
        }
        // Al terminar, «Otros instrumentos» dice cuáles.
        juce::StringArray nombres;
        if (f.id == "otro") for (const auto& q : f.pistas) nombres.add (q.first);
        const auto nombre = nombres.isEmpty() ? f.nombre : "Otros: " + nombres.joinIntoString (", ");
        static const std::set<juce::String> sinColor { "", "preparar", "separar", "tempo", "escribir" };
        if (! sinColor.contains (f.id))
        {
            g.setColour (Theme::instrumento (nombres.isEmpty() ? f.nombre : nombres[0], f.id == "bateria", 0).withMultipliedAlpha (apagado));
            g.fillRoundedRectangle ((float) x + 26.0f, cy - 6.0f, 4.0f, 12.0f, 1.5f);
        }
        g.setColour ((ahora ? Theme::text : hecha ? Theme::text.withAlpha (0.9f) : Theme::dim).withMultipliedAlpha (hecha || ahora ? 1.0f : 0.75f)); g.setFont (letra (13.0f, ahora));
        g.drawFittedText (nombre, cPaso, fy, cModelo - cPaso - 12, alto, juce::Justification::centredLeft, 1, 0.8f);
        g.setFont (letra (12.5f));
        g.setColour (Theme::dim.withMultipliedAlpha (apagado * (hecha || ahora ? 1.0f : 1.2f)));
        g.drawFittedText (f.modelo, cModelo, fy, 190, alto, juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (Theme::text.withAlpha (0.9f));
        g.drawText (hallado (f), cHallado - 150, fy, 150, alto, juce::Justification::centredRight);
        g.setColour (Theme::dim);
        if (hecha || ahora) g.drawText (minutos (hecha ? std::round (f.segundos) : f.segundos), derecha - 90, fy, 90, alto, juce::Justification::centredRight);
        fy += alto;
    }
}
