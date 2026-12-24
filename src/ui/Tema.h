// Tema de WAVIDI: la misma familia que Reanima y apeSCape (partes de apeSCape/src/ui/Look.h).
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace Theme
{
const juce::Colour bg        { 0xff0c0e12 };
const juce::Colour panelTop  { 0xff1c2029 };
const juce::Colour panel     { 0xff151820 };
const juce::Colour panelEdge { 0xff2b313d };
const juce::Colour well      { 0xff08090c };
const juce::Colour text      { 0xffe6eaf1 };
const juce::Colour dim       { 0xff8b94a6 };
const juce::Colour accent    { 0xff3fc8ff };
const juce::Colour accent2   { 0xffff9a3c };
const juce::Colour good      { 0xff7be08a };
const juce::Colour violet    { 0xffb79bff };
const juce::Colour pink      { 0xffff86b4 };
const juce::Colour warning   { 0xffffd257 };
const juce::Colour danger    { 0xffff4d4d };

inline juce::String u8 (const char* t)
{
   #if JUCE_MAC
    return juce::String::fromUTF8 (t).replace ("Ctrl", "Cmd");
   #else
    return juce::String::fromUTF8 (t);
   #endif
}

inline juce::Font font (float alto, bool negrita = false)
{
    const int estilo = negrita ? juce::Font::bold : juce::Font::plain;
   #if JUCE_WINDOWS
    return juce::FontOptions ("Segoe UI", alto, estilo);
   #else
    return juce::FontOptions (alto, estilo);
   #endif
}
inline juce::Font caps (float alto) { return font (alto, true).withExtraKerningFactor (0.08f); }

/** Tamaño en píxeles de letra, como en las maquetas (font() mide la línea entera). */
inline juce::Font letra (float px, bool negrita = false) { return font (px, negrita).withPointHeight (px); }
inline juce::Font mayus (float px) { return letra (px, true).withExtraKerningFactor (0.06f); }
inline float ancho (const juce::Font& f, const juce::String& t) { return juce::GlyphArrangement::getStringWidth (f, t); }

/** Color fijo de cada instrumento. El segundo del mismo tipo («Guitarra 2») es un tono más claro. */
inline juce::Colour instrumento (const juce::String& nombre, bool bateria, int orden)
{
    static const std::pair<const char*, juce::Colour> fijos[] {
        { "Voz", violet }, { "Guitarra", accent2 }, { "Piano", good }, { "Bajo", pink }, { "Bater", warning }, { "Saxo", juce::Colour (0xff6fd3c6) } };
    static const juce::Colour otros[] { juce::Colour (0xffc3cddd), juce::Colour (0xff9db2ff), juce::Colour (0xffd9b38c), juce::Colour (0xff8fd0a8) };
    auto c = otros[(size_t) juce::jmax (0, orden) % std::size (otros)];
    if (bateria) c = warning;
    else for (const auto& [n, k] : fijos) if (nombre.startsWith (n)) { c = k; break; }
    const int n = nombre.getTrailingIntValue();
    return n >= 2 ? c.interpolatedWith (juce::Colours::white, juce::jmin (0.6f, 0.42f + 0.1f * (float) (n - 2))) : c;
}

/** Marca: WAVIDI con las dos íes como notas de piano roll, la primera más aguda. «base» es la línea de apoyo de las letras. */
inline void marca (juce::Graphics& g, float x, float base, float px)
{
    const float e = px / 20.0f, alto = 14.0f * e;
    const auto f = letra (px, true);
    g.setFont (f);
    auto pon = [&] (const char* c)
    {
        g.setColour (text);
        juce::GlyphArrangement a; a.addLineOfText (f, c, x, base); a.draw (g);
        x += ancho (f, c) + 3.0f * e;
    };
    auto nota = [&] (float sube)
    {
        g.setColour (accent);
        g.fillRoundedRectangle (x + 0.4f * e, base - alto - sube * e, 4.6f * e, alto, 1.6f * e);
        x += 8.4f * e;
    };
    pon ("W"); x -= 1.6f * e; pon ("A"); x -= 1.6f * e; pon ("V"); nota (4.6f); pon ("D"); nota (0.0f);
}
}

class Estilo final : public juce::LookAndFeel_V4
{
public:
    Estilo()
    {
        using namespace juce;
        setColour (ResizableWindow::backgroundColourId, Theme::bg);
        setColour (Label::textColourId, Theme::text);
        setColour (Slider::trackColourId, Theme::accent);
        setColour (ComboBox::backgroundColourId, Theme::well);
        setColour (ComboBox::outlineColourId, Theme::panelEdge);
        setColour (ComboBox::textColourId, Theme::text);
        setColour (ComboBox::arrowColourId, Theme::dim);
        setColour (PopupMenu::backgroundColourId, Theme::panel);
        setColour (PopupMenu::textColourId, Theme::text);
        setColour (PopupMenu::headerTextColourId, Theme::dim);
        setColour (PopupMenu::highlightedBackgroundColourId, Theme::accent.withAlpha (0.25f));
        setColour (PopupMenu::highlightedTextColourId, Colours::white);
        setColour (TextButton::buttonColourId, Theme::well);
        setColour (TextButton::buttonOnColourId, Theme::accent.withAlpha (0.16f));
        setColour (TextButton::textColourOffId, Theme::dim);
        setColour (TextButton::textColourOnId, Theme::accent);
        setColour (TextEditor::backgroundColourId, Theme::well);
        setColour (TextEditor::textColourId, Theme::text);
        setColour (TextEditor::outlineColourId, Theme::panelEdge);
        setColour (TextEditor::highlightColourId, Theme::accent.withAlpha (0.4f));
        setColour (CaretComponent::caretColourId, Theme::accent);
        setColour (AlertWindow::backgroundColourId, Theme::panel);
        setColour (AlertWindow::textColourId, Theme::text);
        setColour (AlertWindow::outlineColourId, Theme::panelEdge);
        setColour (ScrollBar::thumbColourId, Theme::panelEdge.brighter (0.4f));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const auto c = s.isEnabled() ? s.findColour (juce::Slider::trackColourId) : Theme::panelEdge;
        const auto via = juce::Rectangle<float> ((float) x, (float) y + ((float) h - 7.0f) * 0.5f, (float) w, 7.0f);
        g.setColour (Theme::well);     g.fillRoundedRectangle (via, 3.5f);
        g.setColour (Theme::panelEdge); g.drawRoundedRectangle (via.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (c);               g.fillRoundedRectangle (via.withRight (pos), 3.5f);
        g.setColour (s.isEnabled() ? Theme::text : Theme::dim.darker (0.4f));
        g.fillEllipse (juce::Rectangle<float> (15.0f, 15.0f).withCentre ({ pos, via.getCentreY() }));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool encima, bool pulsado) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState() && b.isEnabled();
        auto c = b.findColour (on ? juce::TextButton::buttonOnColourId : juce::TextButton::buttonColourId);
        if (encima && b.isEnabled()) c = on ? c.withMultipliedAlpha (1.6f) : c.brighter (0.15f);
        if (pulsado) c = c.brighter (0.3f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? b.findColour (juce::TextButton::textColourOnId).withAlpha (0.7f) : (encima && b.isEnabled() ? Theme::dim : Theme::panelEdge));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return Theme::letra (juce::jmin (12.5f, (float) h * 0.48f), true); }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c) override
    {
        const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (c.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (c.isEnabled() && c.isMouseOver (true) ? Theme::dim : c.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        juce::Path f;
        const float x = (float) w - 13.0f, y = (float) h * 0.5f;
        f.startNewSubPath (x - 3.5f, y - 1.5f); f.lineTo (x, y + 2.0f); f.lineTo (x + 3.5f, y - 1.5f);
        g.setColour (Theme::dim.withMultipliedAlpha (c.isEnabled() ? 1.0f : 0.4f));
        g.strokePath (f, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void positionComboBoxText (juce::ComboBox& c, juce::Label& l) override
    {
        l.setBounds (4, 1, c.getWidth() - 24, c.getHeight() - 2);
        l.setFont (getComboBoxFont (c));
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return Theme::letra (12.5f); }
    juce::Font getPopupMenuFont() override { return Theme::letra (12.5f); }
    juce::Font getAlertWindowMessageFont() override { return Theme::letra (12.5f); }
    juce::Font getAlertWindowTitleFont() override { return Theme::letra (14.0f, true); }

    juce::Rectangle<int> getTooltipBounds (const juce::String& t, juce::Point<int> p, juce::Rectangle<int> dentro) override
    {
        const auto l = ayuda (t);
        const int w = (int) std::ceil (l.getWidth()) + 16, h = (int) std::ceil (l.getHeight()) + 16;
        return juce::Rectangle<int> (p.x > dentro.getCentreX() ? p.x - (w + 12) : p.x + 24, p.y > dentro.getCentreY() ? p.y - (h + 6) : p.y + 6, w, h).constrainedWithin (dentro);
    }
    void drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h) override
    {
        const auto r = juce::Rectangle<float> ((float) w, (float) h);
        g.setColour (Theme::panelTop);              g.fillRect (r);
        g.setColour (Theme::accent.withAlpha (0.6f)); g.drawRect (r, 1.0f);
        ayuda (t).draw (g, r.reduced (8.0f));
    }

private:
    static juce::TextLayout ayuda (const juce::String& t)
    {
        juce::AttributedString s;
        s.append (t, Theme::letra (12.0f), Theme::text);
        juce::TextLayout l;
        l.createLayoutWithBalancedLineLengths (s, 320.0f);
        return l;
    }
};

/** Panel redondeado con barra de color y título, como los de apeSCape. */
class Panel final : public juce::Component
{
public:
    Panel (juce::String t, juce::Colour c) : titulo (std::move (t)), color (c) { setInterceptsMouseClicks (false, false); }
    static juce::Font fuente() { return Theme::mayus (11.5f); }
    float finTitulo() const { return 20.0f + Theme::ancho (fuente(), titulo); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setGradientFill (juce::ColourGradient (Theme::panelTop, 0.0f, 0.0f, Theme::panel, 0.0f, 120.0f, false));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (Theme::panelEdge);
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
        g.setColour (color);
        g.fillRoundedRectangle (11.0f, 9.0f, 3.0f, 12.0f, 1.5f);
        g.setColour (Theme::text);
        g.setFont (fuente());
        g.drawText (titulo, 20, 6, getWidth() - 28, 18, juce::Justification::centredLeft);
    }

private:
    juce::String titulo;
    juce::Colour color;
};
