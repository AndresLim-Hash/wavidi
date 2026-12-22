#pragma once
#include "Processor.h"

/** Piano roll de solo lectura: rueda para zoom, arrastrar para desplazarse, clic para mover la escucha. */
class Rollo final : public juce::Component
{
public:
    explicit Rollo (Procesador& p) : proc (p) { setOpaque (true); }
    void nuevoResultado();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void posicion (double segundos);

private:
    static constexpr int teclas = 34;
    float x (double s) const;
    double segundo (float x) const;
    void limitar();

    Procesador& proc;
    double inicio = 0, visible = 10, cursor = 0, inicioAlPulsar = 0;
    int grave = 36, agudo = 84;
};

/** Botón que además se arrastra al DAW como archivo. */
class Ficha final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Ficha (juce::String t, juce::String s) : titulo (std::move (t)), detalle (std::move (s)) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void poner (const juce::File& f) { archivo = f; setEnabled (f.existsAsFile()); repaint(); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::String titulo, detalle;
    juce::File archivo;
    bool arrastrando = false;
};

class Editor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Editor (Procesador&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { encima = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { encima = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void timerCallback() override;
    void refrescar();
    void elegir();

    struct Aspecto final : juce::LookAndFeel_V4 { Aspecto(); juce::Font getTextButtonFont (juce::TextButton&, int) override; juce::Font getComboBoxFont (juce::ComboBox&) override; };
    Aspecto aspecto;
    Procesador& proc;
    Rollo rollo;
    juce::ComboBox modo;
    juce::TextButton abrir, convertir, tocar;
    juce::Slider mezcla;
    Ficha fiel, cuantizado;
    juce::TooltipWindow ayudas { this, 600 };
    std::unique_ptr<juce::FileChooser> selector;
    const Resultado* visto = nullptr;
    bool encima = false, estabaActiva = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
