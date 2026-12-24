// Lo que se ve mientras convierte: una fila por paso, con su modelo, lo que ha encontrado y lo que ha tardado.
#pragma once
#include "../Processor.h"
#include "Tema.h"

class PantallaConversion final : public juce::Component
{
public:
    explicit PantallaConversion (Procesador& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    void latido() { giro = std::fmod (giro + 0.2f, juce::MathConstants<float>::twoPi); repaint(); }
    static juce::String cuantoQueda (double segundos);         // «quedan unos 35 s»; vacío si no se sabe
    static juce::String hallado (const Conversion::Fila&);     // «6 encontrados», «1.504 notas», «80 BPM»

private:
    Procesador& proc;
    float giro = 0.0f;
};
