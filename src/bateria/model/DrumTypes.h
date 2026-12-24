#pragma once

#include <juce_graphics/juce_graphics.h>

namespace bs
{

/** Familias de sonido (cada una tiene su carril). Las nuevas van al final para
    que los proyectos guardados con versiones anteriores sigan siendo validos. */
enum class DrumClass : int
{
    Kick,
    Snare,
    Clap,
    Rim,
    Tom,
    ClosedHat,
    OpenHat,
    Ride,
    Crash,
    Cowbell,
    Conga,
    Bongo,
    Shaker,
    Perc,        // percusion que no encaja en otra familia (silbato, cuica, campanas...)
    Tambourine,  // pandereta, pandeiro, riq, cascabeles
    Wood,        // claves, bloque de madera, castanuelas, baquetas
    Timbale,
    Agogo,
    Triangle,
    Snap,        // chasquido de dedos
    Scraper,     // guiro, guira
    WorldDrum,   // tabla, djembe, surdo, taiko, cajon, darbuka...
    Fx,          // efectos percusivos: zap, laser, ruido, click, scratch
    Count
};

constexpr int numDrumClasses = (int) DrumClass::Count;

struct DrumClassInfo
{
    const char* name;
    const char* shortName;
    juce::uint32 colour;
    int defaultMidiNote;   // Mapeo General MIDI (GM2) / Drum Rack de Ableton (C1 = 36)
    int chokeGroup;        // 0 = suena entero; mismo grupo = el nuevo corta la cola del anterior
};

inline const DrumClassInfo& getInfo (DrumClass c)
{
    static const DrumClassInfo infos[numDrumClasses] = {
        // Toms y platos no se cortan entre si (en una bateria real resuenan juntos).
        // Los dos hats comparten grupo: el cerrado corta al abierto.
        { "Kick",       "KICK",  0xffff3d6e, 36, 1 },
        { "Snare",      "SNR",   0xffffb02e, 38, 2 },
        { "Clap",       "CLAP",  0xffffe14d, 39, 3 },
        { "Rimshot",    "RIM",   0xffc9f24b, 37, 4 },
        { "Tom",        "TOM",   0xffff7a45, 45, 0 },
        { "Closed Hat", "CH",    0xff33d6ff, 42, 5 },
        { "Open Hat",   "OH",    0xff3d8bff, 46, 5 },
        { "Ride",       "RIDE",  0xff8f6bff, 51, 0 },
        { "Crash",      "CRSH",  0xffd36bff, 49, 0 },
        { "Cowbell",    "COW",   0xff4dffb8, 56, 6 },
        { "Conga",      "CONG",  0xffff8fc7, 63, 7 },
        { "Bongo",      "BONG",  0xffffa8a8, 60, 8 },
        { "Shaker",     "SHK",   0xff9ee6ff, 70, 9 },
        { "Perc",       "PERC",  0xffb0b8c8, 77, 0 },
        { "Tambourine", "TAMB",  0xff7fe0c4, 54, 0 },
        { "Wood Block", "WOOD",  0xffd9a066, 75, 0 },
        { "Timbale",    "TIMB",  0xffff9e5e, 65, 0 },
        { "Agogo",      "AGO",   0xff63f0a0, 67, 0 },
        { "Triangle",   "TRI",   0xffe8f07a, 81, 10 },
        { "Snap",       "SNAP",  0xfff5d0ff, 28, 0 },
        { "Guiro",      "GUI",   0xffa3d977, 73, 0 },
        { "World Drum", "WRLD",  0xffe07a5f, 87, 0 },
        { "FX",         "FX",    0xff9aa7ff, 27, 0 },
    };

    return infos[juce::jlimit (0, numDrumClasses - 1, (int) c)];
}

inline juce::Colour getColour (DrumClass c)    { return juce::Colour (getInfo (c).colour); }
inline juce::String getClassName (DrumClass c) { return getInfo (c).name; }

//==============================================================================
/** Variante dentro de una familia (lo que la IA reconoce ademas del tipo). */
enum class DrumVariant : int
{
    None,
    Kick808,                                  // kick 808 / sub largo
    SnareBrush, SnarePiccolo,
    HatPedal,
    RideBell,
    China, Splash, Gong,
    Cabasa,
    Whistle, Cuica, Vibraslap, Bells,
    Tabla, Djembe, Surdo, Taiko,
    FxZap, FxNoise, FxClick, FxScratch,
    Count
};

constexpr int numDrumVariants = (int) DrumVariant::Count - 1;   // sin contar None

struct DrumVariantInfo
{
    const char* key;      // nombre en el catalogo (tools/catalog_samples.py)
    const char* name;     // para mostrar
    DrumClass family;
};

inline const DrumVariantInfo& getVariantInfo (DrumVariant v)
{
    static const DrumVariantInfo infos[(int) DrumVariant::Count] = {
        { "",             "",                  DrumClass::Perc },
        { "Kick808",      "808 / sub largo",   DrumClass::Kick },
        { "SnareBrush",   "con escobillas",    DrumClass::Snare },
        { "SnarePiccolo", "piccolo",           DrumClass::Snare },
        { "HatPedal",     "de pedal",          DrumClass::ClosedHat },
        { "RideBell",     "campana del ride",  DrumClass::Ride },
        { "China",        "china",             DrumClass::Crash },
        { "Splash",       "splash",            DrumClass::Crash },
        { "Gong",         "gong",              DrumClass::Crash },
        { "Cabasa",       "cabasa",            DrumClass::Shaker },
        { "Whistle",      "silbato",           DrumClass::Perc },
        { "Cuica",        "cuica",             DrumClass::Perc },
        { "Vibraslap",    "vibraslap",         DrumClass::Perc },
        { "Bells",        "campanas",          DrumClass::Perc },
        { "Tabla",        "tabla",             DrumClass::WorldDrum },
        { "Djembe",       "djembe",            DrumClass::WorldDrum },
        { "Surdo",        "surdo",             DrumClass::WorldDrum },
        { "Taiko",        "taiko / timpani",   DrumClass::WorldDrum },
        { "FxZap",        "zap / laser",       DrumClass::Fx },
        { "FxNoise",      "ruido",             DrumClass::Fx },
        { "FxClick",      "click",             DrumClass::Fx },
        { "FxScratch",    "scratch",           DrumClass::Fx },
    };
    return infos[juce::jlimit (0, (int) DrumVariant::Count - 1, (int) v)];
}

} // namespace bs
