#include "Recientes.h"
#include "Vista.h"

using Theme::letra;
using Theme::u8;

void Enlace::paintButton (juce::Graphics& g, bool sobre, bool)
{
    const auto f = fuente();
    g.setColour (sobre ? Theme::accent : Theme::dim); g.setFont (f);
    g.drawText (getName(), getLocalBounds(), juce::Justification::centredRight, false);
    if (sobre) g.fillRect ((float) getWidth() - Theme::ancho (f, getName()), (float) getHeight() * 0.5f + 7.0f, Theme::ancho (f, getName()), 1.0f);
}

juce::String Recientes::cuando (juce::Time t, juce::Time ahora)
{
    static const char* meses[] { "ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic" };
    const auto dia = [] (juce::Time x) { return juce::Time (x.getYear(), x.getMonth(), x.getDayOfMonth(), 12, 0); };
    const int dias = juce::roundToInt ((dia (ahora) - dia (t)).inDays());   // a mediodía: así el cambio de hora no cuenta
    const auto hora = ", " + juce::String (t.getHours()) + ":" + juce::String (t.getMinutes()).paddedLeft ('0', 2);
    if (dias == 0) return "hoy" + hora;
    if (dias == 1) return "ayer" + hora;
    const auto d = juce::String (t.getDayOfMonth()) + " " + meses[t.getMonth()];
    return t.getYear() == ahora.getYear() ? d + hora : d + " " + juce::String (t.getYear());
}

juce::String Recientes::tamano (juce::int64 b)
{
    const double mb = (double) b / 1048576.0;
    return mb < 1.0 ? juce::String ("menos de 1 MB") : mb < 1024.0 ? miles (juce::roundToInt (mb)) + " MB" : coma (mb / 1024.0, 1) + " GB";
}

juce::String Recientes::resumen (const Sesion& s)
{
    const int n = s.notas();
    const bool golpes = s.pistas.size() == 1 && s.pistas[0].bateria;
    return (s.pistas.size() == 1 ? s.pistas[0].nombre : juce::String ((int) s.pistas.size()) + " pistas") + u8 (" · ") + miles (n) + (golpes ? (n == 1 ? " golpe" : " golpes") : (n == 1 ? " nota" : " notas"));
}

juce::String Recientes::cambios (const Sesion& s) { return s.cambios > 0 ? miles (s.cambios) + " con cambios" : s.pistasCambiadas ? juce::String ("pistas cambiadas") : juce::String(); }

//==============================================================================
Recientes::Recientes (Sesiones& s) : sesiones (s)
{
    tabla.setModel (this);
    tabla.setRowHeight (paso);
    tabla.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    tabla.setTitle ("Conversiones recientes");
    tabla.getViewport()->setScrollBarThickness (8);
    tabla.addMouseListener (this, true);
    addAndMakeVisible (tabla);
    carpeta.setTooltip (u8 ("La carpeta donde está cada conversión con sus MIDI"));
    carpeta.onClick = [] { Sesiones::carpeta().startAsProcess(); };
    addAndMakeVisible (carpeta);
}

void Recientes::poner (const juce::File& f)
{
    if (sesiones.version() == version && f == abierta) return;
    version = sesiones.version(); abierta = f;
    lista = sesiones.lista();
    tabla.updateContent();
    tabla.deselectAllRows();
    encima = -1;
    repaint();
}

void Recientes::resized()
{
    auto r = getLocalBounds();
    auto cabecera = r.removeFromTop (24);
    carpeta.setBounds (cabecera.removeFromRight ((int) std::ceil (Theme::ancho (Enlace::fuente(), carpeta.getName())) + 2).withHeight (18));
    tabla.setBounds (r);
}

void Recientes::paint (juce::Graphics& g)
{
    g.setColour (Theme::text); g.setFont (Theme::mayus (11.0f));
    g.drawText ("RECIENTES", 0, 0, 200, 18, juce::Justification::centredLeft, false);
    juce::int64 b = 0;
    for (const auto& s : lista) b += s.ocupa;
    g.setColour (Theme::dim); g.setFont (Enlace::fuente());
    if (! lista.empty()) g.drawText ((sesiones.mirando() ? "Ocupan al menos " : "Ocupan ") + tamano (b) + u8 (" · "), carpeta.getX() - 260, 0, 260, 18, juce::Justification::centredRight, false);
    else g.drawText (sesiones.mirando() ? u8 ("Buscando…") : u8 ("Todavía no hay ninguna conversión"), 0, 34, getWidth(), 20, juce::Justification::centredLeft, false);
}

void Recientes::paintListBoxItem (int i, juce::Graphics& g, int w, int, bool elegida)
{
    if (! juce::isPositiveAndBelow (i, (int) lista.size())) return;
    const auto& s = lista[(size_t) i];
    const bool viva = i == encima || (elegida && tabla.hasKeyboardFocus (true));
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) alto).reduced (0.5f);
    g.setColour (viva ? Theme::accent.withAlpha (0.12f).overlaidWith (Theme::panel.withAlpha (0.4f)) : Theme::panel); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (viva ? Theme::accent.withAlpha (0.6f) : Theme::panelEdge); g.drawRoundedRectangle (r, 5.0f, 1.0f);
    int otros = 0;
    const int barras = juce::jmin (7, (int) s.pistas.size());
    for (int k = 0; k < barras; ++k)
    {
        const auto& p = s.pistas[(size_t) k];
        const auto c = Theme::instrumento (p.instrumento, p.bateria, otros);
        if (c == Theme::instrumento ({}, false, otros)) ++otros;
        g.setColour (c); g.fillRoundedRectangle (12.0f + 6.0f * (float) k, 12.0f, 4.0f, 18.0f, 1.5f);
    }
    g.setColour (Theme::text); g.setFont (letra (12.5f, true));
    g.drawText (s.audio.getFileName(), 62, 5, 226, 17, juce::Justification::centredLeft, true);
    g.setColour (Theme::dim); g.setFont (letra (11.0f));
    g.drawText (cuando (s.cuando, juce::Time::getCurrentTime()) + u8 (" · ") + minutos (s.duracion), 62, 21, 226, 16, juce::Justification::centredLeft, true);
    g.setColour (Theme::text.withAlpha (0.9f)); g.setFont (letra (12.0f));
    g.drawText (resumen (s), 300, 0, 210, alto, juce::Justification::centredLeft, true);
    g.setColour (Theme::accent);
    g.drawText (! esAbierta (i) ? cambios (s) : cambios (s).isEmpty() ? juce::String ("abierta") : "abierta" + u8 (" · ") + cambios (s), 520, 0, esAbierta (i) ? 174 : 130, alto, juce::Justification::centredLeft, true);
    if (esAbierta (i)) return;
    const float cx = (float) (w - anchoAspa / 2), cy = (float) alto * 0.5f;
    g.setColour (i == encima && sobreAspa ? Theme::danger : Theme::dim);
    for (float d : { -1.0f, 1.0f }) g.drawLine (cx - 3.5f, cy - 3.5f * d, cx + 3.5f, cy + 3.5f * d, 1.3f);
}

void Recientes::listBoxItemClicked (int i, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (i, (int) lista.size()) || e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown()) return;
    const auto s = lista[(size_t) i];                          // copia: al abrirla o borrarla cambia la lista
    if (e.x >= tabla.getVisibleRowWidth() - anchoAspa) { if (! esAbierta (i) && alBorrar) alBorrar (s); }
    else if (alAbrir) alAbrir (s);
}

juce::String Recientes::getNameForRow (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) lista.size())) return {};
    const auto& s = lista[(size_t) i];
    return s.audio.getFileName() + ", " + cuando (s.cuando, juce::Time::getCurrentTime()) + ", " + resumen (s) + (cambios (s).isEmpty() ? juce::String() : ", " + cambios (s));
}

juce::String Recientes::getTooltipForRow (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) lista.size())) return {};
    if (sobreAspa && ! esAbierta (i)) return u8 ("Mandarla a la papelera (") + tamano (lista[(size_t) i].ocupa) + ")";
    return u8 ("Abrirla tal como la dejaste");
}

void Recientes::mouseMove (const juce::MouseEvent& e)
{
    const auto p = e.getEventRelativeTo (&tabla).getPosition();
    const int i = tabla.contains (p) ? tabla.getRowContainingPosition (p.x, p.y) : -1;
    senalar (i, p.x >= tabla.getVisibleRowWidth() - anchoAspa);
}

void Recientes::senalar (int i, bool aspa)
{
    if (i == encima && aspa == sobreAspa) return;
    const int antes = encima;
    encima = i; sobreAspa = aspa;
    for (int k : { antes, i }) if (k >= 0) tabla.repaintRow (k);
}
