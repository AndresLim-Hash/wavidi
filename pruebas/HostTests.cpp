// Prueba el plugin real: conversión completa, cancelación, estado, escucha y capturas de la ventana.
#include "../src/Editor.h"
#include <iostream>
#include <windows.h>
#include <shellapi.h>

static int fallos = 0;
static void ok (bool c, const char* que) { std::cout << (c ? "[ok]   " : "[FALLO] ") << que << std::endl; fallos += c ? 0 : 1; }
static bool esperar (std::function<bool()> f, int ms)
{
    const auto fin = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (! f()) { if (juce::Time::getMillisecondCounter() > fin) return false; juce::MessageManager::getInstance()->runDispatchLoopUntil (20); }
    return true;
}
static void captura (juce::Component& c, const juce::File& f)
{
    f.deleteFile();
    juce::FileOutputStream s (f);
    juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds()), s);
}

// argv llega en la página de códigos ANSI y pierde los acentos: se lee la línea de comandos en Unicode.
static juce::String arg (int i) { int n = 0; auto** a = CommandLineToArgvW (GetCommandLineW(), &n); juce::String s (i < n ? a[i] : L""); LocalFree (a); return s; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::cout << "uso: AtmTests audio carpeta [modo]\n"; return 2; }
    const juce::File audio (arg (1)), salida (arg (2));
    salida.createDirectory();
    juce::MemoryBlock estado;
    {
        Procesador p;
        p.setPlayConfigDetails (2, 2, 48000, 512);
        p.prepareToPlay (48000, 512);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        captura (*e, salida.getChildFile ("1_vacio.png"));
        ok (p.resultado() == nullptr, "empieza sin resultado");

        p.convertir (salida.getChildFile ("no_existe.wav"));
        ok (esperar ([&] { return ! p.conversion.activa(); }, 60000) && p.conversion.error().isNotEmpty(), "un archivo inexistente da un error legible");
        esperar ([] { return false; }, 100);
        captura (*e, salida.getChildFile ("2_error.png"));

        p.modo = "auto";
        p.convertir (audio);
        esperar ([&] { return p.conversion.progreso() > 0.02; }, 60000);
        captura (*e, salida.getChildFile ("3_progreso.png"));
        const auto t0 = juce::Time::getMillisecondCounter();
        p.conversion.cancelar();
        ok (juce::Time::getMillisecondCounter() - t0 < 3000 && ! p.conversion.activa(), "cancelar responde en menos de 3 s");
        ok (p.conversion.error().isEmpty(), "cancelar no deja un error");

        p.modo = argc > 3 ? argv[3] : "auto";
        p.convertir (audio);
        ok (esperar ([&] { return p.resultado() != nullptr || p.conversion.error().isNotEmpty(); }, 600000) && p.resultado() != nullptr, "conversión completa");
        if (p.resultado() == nullptr) { std::cout << p.conversion.error() << "\n"; return 1; }
        ok (p.resultado()->fiel.existsAsFile() && p.resultado()->cuantizado.existsAsFile(), "los dos MIDI existen");
        esperar ([] { return false; }, 200);
        captura (*e, salida.getChildFile ("4_resultado.png"));
        e->setSize (760, 440);
        esperar ([] { return false; }, 100);
        captura (*e, salida.getChildFile ("5_minimo.png"));

        // Escucha: suma encima del audio de la pista; parada, la pista pasa intacta.
        juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m;
        for (int i = 0; i < 512; ++i) { b.setSample (0, i, 0.25f); b.setSample (1, i, -0.25f); }
        p.processBlock (b, m);
        ok (b.getSample (0, 100) == 0.25f && b.getSample (1, 100) == -0.25f, "en reposo el audio pasa intacto");
        for (float mz : { 0.0f, 1.0f })
        {
            p.mezcla = mz;
            p.transporte.setPosition (0.0); p.transporte.start();
            float pico = 0;
            for (int k = 0; k < 400; ++k) { b.clear(); p.processBlock (b, m); pico = juce::jmax (pico, b.getMagnitude (0, 512)); if (k % 10 == 0) juce::Thread::sleep (2); }
            p.transporte.stop();
            ok (pico > 0.01f, mz == 0.0f ? "suena el original" : "suena el MIDI");
        }
        p.getStateInformation (estado);
    }
    {
        Procesador p;
        p.setStateInformation (estado.getData(), (int) estado.getSize());
        ok (p.resultado() != nullptr && p.modo == (argc > 3 ? argv[3] : "auto"), "el proyecto se reabre con su resultado");
        const char basura[] = "basura";
        p.setStateInformation (basura, 6);
        ok (p.resultado() != nullptr, "un estado corrupto se ignora");
        // Cerrar el plugin a media conversión no debe bloquear ni fallar.
        p.convertir (audio);
        esperar ([] { return false; }, 500);
    }
    ok (true, "cerrar a media conversión");
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
