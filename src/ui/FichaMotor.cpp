#include "FichaMotor.h"
#include "../Processor.h"
#include "Vista.h"

using Theme::letra;
using Theme::u8;

// Las rutas de la lista son las de Windows; en Mac, Python va sin entorno virtual y los programas no llevan .exe.
static juce::String enEste (const char* ruta)
{
   #if JUCE_WINDOWS
    return u8 (ruta);
   #else
    return u8 (ruta).replace ("motor/venv/Lib/", "motor/python/lib/python3.12/").replace (".exe", "");
   #endif
}

FichaMotor::FichaMotor()
{
    // Los archivos, desde la carpeta de WAVIDI. Son los que abre motor/atm/modelos.py.
    modelos = {
        { "BS-RoFormer", "Separa los instrumentos de una canción", { "modelos/BS-Rofo-SW-Fixed.ckpt" } },
        { "GAME", "Las notas de la voz", { "modelos/GAME/GAME-1.0-large/model.pt" } },
        { "CREPE", "La afinación de la voz dentro de cada nota", { "motor/venv/Lib/site-packages/torchcrepe/assets/full.pth" } },
        { "CRNN de alta resolución", "Guitarra, bajo y saxo", { "modelos/oido_guitarra.pt", "modelos/filobass_20000_iterations.pth", "modelos/filosax_25k.pth" } },
        { "Transkun V2", "Piano", { "motor/venv/Lib/site-packages/transkun/pretrained/2.0.pt", "modelos/oido_piano.pt" } },
        { "YourMT3+ y Basic Pitch", "Los demás: sintes, cuerdas, vientos…", { "modelos/yourmt3-nops.safetensors", "motor/libs_yourmt3/basic_pitch/saved_models/icassp_2022/nmp.onnx" } },
        { "ADTOF y red propia", "Los golpes de la batería y el nombre de cada uno", { "vendor/ADTOF-pytorch/src/adtof_pytorch/data/adtof_frame_rnn_pytorch_weights.pth", "modelos/oido_bateria.pt" } },
        { "Beat This!", "El pulso y el tempo", { "modelos/beat_this-final0.ckpt" } },
    };
    carpeta.onClick = [] { Conversion::raiz().startAsProcess(); };
    diario.onClick = [] { Conversion::diario().startAsProcess(); };
    diario.setTooltip (u8 ("El archivo donde el motor apunta el detalle cuando algo sale mal"));
    addAndMakeVisible (carpeta);
    addChildComponent (diario);
}

void FichaMotor::mirar (const juce::String& equipo)
{
    const auto r = Conversion::raiz();
    total = 0;
    for (auto& m : modelos)
    {
        m.ocupa = 0; m.esta = true;
        for (const auto* a : m.archivos) { const auto f = r.getChildFile (enEste (a)); m.esta = m.esta && f.existsAsFile(); m.ocupa += f.getSize(); }
        total += m.ocupa;
    }
    donde = equipo;
    for (const auto& f : { Conversion::tiempos(), r.getChildFile ("motor/tiempos.json") })   // el segundo, de cuando se apuntaban ahí
        if (donde.isEmpty()) donde = juce::JSON::parse (f)["ultimo"].toString();
    diario.setVisible (Conversion::diario().existsAsFile());
    repaint();
}

void FichaMotor::resized()
{
    const int y = 56 + 31 * ((int) modelos.size() + 1) + 14;
    carpeta.setBounds (getWidth() - 170, y, 170, 18);
    diario.setBounds (getWidth() - 330, y, 130, 18);
}

void FichaMotor::paint (juce::Graphics& g)
{
    const int w = getWidth();
    g.setColour (Theme::text); g.setFont (letra (20.0f, true));
    g.drawText ("Motor y modelos", 0, 0, 400, 28, juce::Justification::centredLeft, false);
    const bool cpu = donde == "Procesador";
    g.setColour (cpu ? Theme::warning : Theme::dim); g.setFont (letra (12.5f));
    g.drawText (donde.isEmpty() ? u8 ("Todo se calcula en este ordenador. Si es con la tarjeta gráfica o con el procesador, se sabrá en la primera conversión.")
                : cpu           ? u8 ("Todo se calcula en este ordenador, con el procesador: es bastante más lento que con una tarjeta gráfica NVIDIA.")
                                : u8 ("Todo se calcula en este ordenador, con la tarjeta gráfica ") + donde + ".", 0, 28, w, 20, juce::Justification::centredLeft, true);
    int y = 56;
    g.setFont (letra (10.5f)); g.setColour (Theme::dim);
    g.drawText ("MODELO", 22, y, 200, 26, juce::Justification::centredLeft); g.drawText (u8 ("PARA QUÉ"), 240, y, 200, 26, juce::Justification::centredLeft); g.drawText (u8 ("TAMAÑO"), w - 120, y, 120, 26, juce::Justification::centredRight);
    y += 31;
    for (const auto& m : modelos)
    {
        g.setColour (Theme::panelEdge.withAlpha (0.8f)); g.fillRect (0, y - 4, w, 1);
        juce::Path p;
        const float cy = (float) y + 11.0f;
        if (m.esta) { p.startNewSubPath (2.5f, cy); p.lineTo (5.5f, cy + 3.5f); p.lineTo (11.5f, cy - 4.0f); }
        else { p.startNewSubPath (3.0f, cy - 4.0f); p.lineTo (11.0f, cy + 4.0f); p.startNewSubPath (11.0f, cy - 4.0f); p.lineTo (3.0f, cy + 4.0f); }
        g.setColour (m.esta ? Theme::good : Theme::danger); g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (Theme::text.withAlpha (0.9f)); g.setFont (letra (13.0f));
        g.drawText (u8 (m.nombre), 22, y, 210, 22, juce::Justification::centredLeft, true);
        g.setColour (Theme::dim); g.setFont (letra (12.5f));
        g.drawText (u8 (m.para), 240, y, w - 370, 22, juce::Justification::centredLeft, true);
        g.setColour (m.esta ? Theme::text.withAlpha (0.9f) : Theme::danger);
        g.drawText (m.esta ? Recientes::tamano (m.ocupa) : juce::String ("no se encuentra"), w - 130, y, 130, 22, juce::Justification::centredRight, false);
        y += 31;
    }
    g.setColour (Theme::panelEdge.withAlpha (0.8f)); g.fillRect (0, y - 4, w, 1);
    g.setColour (Theme::dim); g.setFont (Enlace::fuente());
    g.drawText ("En total, " + Recientes::tamano (total), 0, y + 14, 200, 18, juce::Justification::centredLeft, false);
}
