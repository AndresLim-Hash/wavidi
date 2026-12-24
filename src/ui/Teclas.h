// Ctrl y Mayús tal como estaban al pulsar el ratón.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace Teclas
{
    /** JUCE mira las teclas cuando atiende el clic, no cuando se hizo: si el DAW va cargado y ya se ha soltado Ctrl, no se entera.
        Esto añade las que estaban pulsadas en el momento del clic. Solo vale dentro de un mouseDown. */
    juce::ModifierKeys alPulsar (const juce::MouseEvent&);
}
