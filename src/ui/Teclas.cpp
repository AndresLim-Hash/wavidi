#include "Teclas.h"

#if JUCE_WINDOWS
#include <windows.h>
#endif

juce::ModifierKeys Teclas::alPulsar (const juce::MouseEvent& e)
{
    int m = e.mods.getRawFlags();
   #if JUCE_WINDOWS
    // GetKeyState va al ritmo de los mensajes de la ventana; GetAsyncKeyState, el que usa JUCE, dice cómo está el teclado ahora.
    if (GetKeyState (VK_SHIFT) < 0) m |= juce::ModifierKeys::shiftModifier;
    if (GetKeyState (VK_CONTROL) < 0 && GetKeyState (VK_RMENU) >= 0) m |= juce::ModifierKeys::ctrlModifier;   // AltGr llega como Ctrl + Alt
   #endif
    return juce::ModifierKeys (m);
}
