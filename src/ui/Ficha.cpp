#include "Ficha.h"
#include "../Arrastre.h"
#include "Tema.h"

using Theme::letra;
using Theme::u8;

juce::File Ficha::ultimaCarpeta;
juce::Component::SafePointer<Ficha> Ficha::enCurso;

Ficha::Ficha (juce::String t, bool r, Tamano n) : titulo (std::move (t)), rejilla (r), tamano (n)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTitle (titulo);
}

void Ficha::detalle (const juce::String& t) { if (t != texto) { texto = t; repaint(); } }

void Ficha::paint (juce::Graphics& g)
{
    const bool on = isEnabled(), sobre = on && (enCurso != nullptr ? enCurso == this : isMouseOver());
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float radio = tamano == grande ? 6.0f : 3.5f;
    g.setColour (on ? Theme::accent.withAlpha (sobre ? 0.2f : 0.08f) : Theme::well);
    g.fillRoundedRectangle (r, radio);
    g.setColour (on ? Theme::accent.withAlpha (sobre ? 1.0f : 0.6f) : Theme::panelEdge);
    g.drawRoundedRectangle (r, radio, 1.0f);

    // Puntos de agarre: indican que se arrastra.
    g.setColour (on ? Theme::accent : Theme::panelEdge);
    const float px = tamano == grande ? 12.0f : 5.0f, paso = tamano == grande ? 6.0f : 4.0f, punto = tamano == grande ? 2.8f : 1.8f;
    for (int i = 0; i < 6; ++i)
        g.fillEllipse (px + (paso - 1.0f) * (float) (i % 2), r.getCentreY() + paso * (float) (i / 2 - 1) - punto * 0.5f, punto, punto);
    if (tamano == pequena)
    {
        g.setColour (on ? sobre ? Theme::accent : Theme::text : Theme::dim.withAlpha (0.6f));
        g.setFont (letra (10.5f, true));
        g.drawText (titulo, getLocalBounds().withTrimmedLeft (14).withTrimmedRight (3), juce::Justification::centred);
        return;
    }
    auto t = getLocalBounds().withTrimmedLeft (31).withTrimmedRight (60).withSizeKeepingCentre (getWidth() - 91, 36);
    g.setColour (on ? Theme::text : Theme::dim.withAlpha (0.6f));
    g.setFont (letra (13.0f, true));
    g.drawText (titulo, t.removeFromTop (19), juce::Justification::centredLeft);
    g.setColour (on ? Theme::dim : Theme::dim.withAlpha (0.6f));
    g.setFont (letra (11.0f));
    g.drawText (texto, t, juce::Justification::centredLeft);
    // Dibujo: las mismas notas, sueltas o encajadas en la rejilla.
    const float x = (float) getWidth() - 56.0f, y = r.getCentreY() - 13.0f;
    if (rejilla)
    {
        g.setColour ((on ? Theme::accent : Theme::panelEdge).withAlpha (0.45f));
        for (int i = 0; i < 5; ++i) g.fillRect (x + 11.0f * (float) i, y, 1.0f, 26.0f);
    }
    static constexpr float sueltas[][3] { { 1.5f, 18, 9 }, { 12.5f, 12, 12 }, { 20.5f, 6, 10 }, { 34.5f, 14, 11 } }, fijas[][3] { { 0, 18, 11 }, { 11, 12, 11 }, { 22, 6, 11 }, { 33, 14, 11 } };
    g.setColour (on ? Theme::accent2 : Theme::panelEdge);
    for (const auto& n : rejilla ? fijas : sueltas) g.fillRoundedRectangle (x + n[0], y + n[1], n[2], 4.0f, 1.0f);
}

juce::File Ficha::escribir()
{
    const auto f = archivo ? archivo() : juce::File();
    if (alFallar) alFallar (f.existsAsFile() ? juce::String() : u8 ("No se ha podido escribir el MIDI. Mira si queda espacio en el disco."));
    return f;
}

void Ficha::mouseDrag (const juce::MouseEvent& e)
{
    if (enCurso != nullptr || ! isEnabled() || e.getDistanceFromDragStart() < 6) return;
    const auto f = escribir();
    if (! f.existsAsFile()) return;
    enCurso = this;
    repaint();
    Arrastre::llevar (f, [w = juce::Component::SafePointer<Ficha> (this)] { enCurso = nullptr; if (w != nullptr) w->repaint(); });
}

void Ficha::mouseUp (const juce::MouseEvent& e)
{
    if (! isEnabled() || e.mouseWasDraggedSinceMouseDown() || enCurso != nullptr) return;
    const auto f = escribir();
    if (! f.existsAsFile()) return;
    const auto carpeta = ultimaCarpeta.isDirectory() ? ultimaCarpeta : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    selector = std::make_unique<juce::FileChooser> (u8 ("Guardar el MIDI"), carpeta.getChildFile (f.getFileName()), "*.mid", true, false, getTopLevelComponent());
    selector->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
        [f, w = juce::Component::SafePointer<Ficha> (this)] (const juce::FileChooser& c)
        {
            auto destino = c.getResult();
            if (destino == juce::File()) return;
            if (! destino.hasFileExtension ("mid;midi")) destino = destino.withFileExtension ("mid");
            if (f.copyFileTo (destino)) ultimaCarpeta = destino.getParentDirectory();
            else if (w != nullptr && w->alFallar) w->alFallar (u8 ("No se ha podido guardar en ") + destino.getParentDirectory().getFullPathName());
        });
}
