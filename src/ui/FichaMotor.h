// Con qué trabaja WAVIDI: qué modelo hace cada cosa, si está instalado y dónde se calcula.
#pragma once
#include "Recientes.h"

class FichaMotor final : public juce::Component
{
public:
    FichaMotor();
    void mirar (const juce::String& equipo);                   // vuelve a ver qué hay en el disco. El equipo, el de la última conversión; vacío si no se sabe
    void paint (juce::Graphics&) override;
    void resized() override;
    struct Modelo { const char *nombre, *para; std::vector<const char*> archivos; juce::int64 ocupa = 0; bool esta = false; };
    const std::vector<Modelo>& dame() const { return modelos; }

private:
    std::vector<Modelo> modelos;
    juce::String donde;
    juce::int64 total = 0;
    Enlace carpeta { "Abrir la carpeta de WAVIDI" }, diario { Theme::u8 ("Ver el último fallo") };
};
