// Lo que comparten las pruebas de C++.
#pragma once
#include "../src/Editor.h"
#include <iostream>

extern int fallos;
inline void ok (bool c, const juce::String& que) { std::cout << (c ? "[ok]   " : "[FALLO] ") << que << std::endl; fallos += c ? 0 : 1; }
inline void ok (bool c, const char* que) { ok (c, juce::String::fromUTF8 (que)); }
inline bool esperar (std::function<bool()> f, int ms)
{
    const auto fin = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (! f()) { if (juce::Time::getMillisecondCounter() > fin) return false; juce::MessageManager::getInstance()->runDispatchLoopUntil (20); }
    return true;
}
inline void captura (juce::Component& c, const juce::File& f, float escala = 1.0f)
{
    f.deleteFile();
    juce::FileOutputStream s (f);
    juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, escala), s);
}
