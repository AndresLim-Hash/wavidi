// Ficha de un MIDI: arrastrarla lo lleva al DAW y un clic lo guarda donde se elija, como los botones de ReAnima.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

class Ficha final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Tamano { grande, pequena };
    Ficha (juce::String titulo, bool conRejilla, Tamano);
    void detalle (const juce::String&);
    std::function<juce::File()> archivo;                    // se escribe justo al arrastrar o al guardar: siempre es lo que se ve
    std::function<void (const juce::String&)> alFallar;
    static juce::File ultimaCarpeta;                        // donde se guardó la última vez

    void paint (juce::Graphics&) override;
    juce::String getTooltip() override { return enCurso == nullptr ? juce::SettableTooltipClient::getTooltip() : juce::String(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void enablementChanged() override { repaint(); }

private:
    juce::File escribir();
    juce::String titulo, texto;
    std::unique_ptr<juce::FileChooser> selector;
    const bool rejilla;
    const Tamano tamano;
    // La que se está arrastrando. Mientras dura, las demás no se iluminan ni se explican: el ratón pasa por encima de ellas.
    static juce::Component::SafePointer<Ficha> enCurso;
};
