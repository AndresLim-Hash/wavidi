#include "Editor.h"

using Theme::letra;
using Theme::u8;

namespace
{
using R = juce::Rectangle<int>;
constexpr int abajo = 628, altoPanel = 140;
const R zonaArchivo { 224, 10, 484, 34 }, zonaTodo { 12, 62, 1176, abajo - 70 }, zonaVista { 12, 94, 1176, abajo - 102 };
const R zonaTempo { 12, abajo, 330, altoPanel }, zonaEscucha { 350, abajo, 300, altoPanel }, zonaLlevar { 658, abajo, 530, altoPanel };
const R zonaMedidores { zonaEscucha.getRight() - 88, abajo + 44, 76, 16 };

const std::pair<const char*, const char*> modos[] {
    { "auto", "Automático" }, { "cancion", "Canción completa" }, { "voz", "Voz" }, { "piano", "Piano" },
    { "guitarra", "Guitarra" }, { "bajo", "Bajo" }, { "saxo", "Saxo" }, { "bateria", "Batería" }, { "otro", "Otros instrumentos" } };
constexpr int rangos[] { 2, 12, 24, 48 };
const char* extensiones = "*.wav;*.wave;*.w64;*.rf64;*.aif;*.aiff;*.aifc;*.caf;*.flac;*.wv;*.mp3;*.mp2;*.ogg;*.oga;*.opus;*.m4a;*.aac;*.ac3;*.wma;*.mka;"
                          "*.mp4;*.mov;*.mkv;*.webm;*.avi";   // de los vídeos se toma el sonido. Todos probados: pruebas/prueba_formatos.py
enum { tempoAuto = 1, tempoProyecto, tempoEscribir };

juce::String bpm (double v, int decimales)
{
    auto s = juce::String (v, decimales);
    if (s.containsChar ('.')) s = s.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    return s.replaceCharacter ('.', ',');
}
/** El primero de la lista que es un audio que se puede abrir. */
juce::File primerAudio (const juce::StringArray& f)
{
    static const auto validas = juce::String (extensiones).replace ("*.", "");
    for (const auto& r : f)
        if (juce::File::isAbsolutePath (r) && juce::File (r).hasFileExtension (validas)) return juce::File (r);
    return {};
}
void onda (juce::Graphics& g, float x, float centro, juce::Colour c, float escala = 1.0f)
{
    static constexpr float a[] { 4, 9, 17, 11, 22, 14, 7, 12, 5 };
    g.setColour (c);
    for (int i = 0; i < 9; ++i)
        g.fillRoundedRectangle (x + 7.0f * (float) i * escala, centro - a[i] * escala, 3.0f * escala, 2.0f * a[i] * escala, 1.5f * escala);
}
}

//==============================================================================
void BotonEscucha::paintButton (juce::Graphics& g, bool sobre, bool pulsado)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto c = isEnabled() ? Theme::good : Theme::panelEdge;
    g.setColour (isEnabled() ? c.withAlpha (pulsado ? 0.45f : sobre ? 0.3f : 0.16f) : Theme::well);
    g.fillEllipse (r);
    g.setColour (c); g.drawEllipse (r, 1.0f);
    g.setColour (isEnabled() ? c : Theme::dim.withAlpha (0.6f));
    const auto m = r.getCentre();
    if (suena) { g.fillRoundedRectangle (m.x - 6.0f, m.y - 6.0f, 12.0f, 12.0f, 1.5f); return; }
    juce::Path p;
    p.addTriangle (m.x - 4.0f, m.y - 7.0f, m.x - 4.0f, m.y + 7.0f, m.x + 7.0f, m.y);
    g.fillPath (p);
}

void BotonMarca::paintButton (juce::Graphics& g, bool sobre, bool)
{
    const auto f = letra (11.0f, true);
    const float w = Theme::ancho (f, getName()), x = (float) getWidth() - w, y = (float) getHeight() * 0.5f;
    const bool on = getToggleState();
    const auto c = ! isEnabled() ? Theme::dim.withAlpha (0.5f) : on ? Theme::good : sobre ? Theme::text : Theme::dim;
    const juce::Rectangle<float> caja (x - 15.0f, y - 5.0f, 10.0f, 10.0f);
    g.setColour (on ? c.withAlpha (0.2f) : Theme::well); g.fillRoundedRectangle (caja, 2.5f);
    g.setColour (c); g.drawRoundedRectangle (caja, 2.5f, 1.0f);
    if (on)
    {
        juce::Path p;
        p.startNewSubPath (x - 12.5f, y); p.lineTo (x - 10.7f, y + 2.0f); p.lineTo (x - 7.4f, y - 2.4f);
        g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setFont (f); g.drawText (getName(), getLocalBounds(), juce::Justification::centredRight, false);
}

//==============================================================================
Editor::Editor (Procesador& p)
    : AudioProcessorEditor (p), proc (p),
      pTempo (u8 ("TEMPO Y AFINACIÓN"), Theme::accent2), pEscucha ("ESCUCHA", Theme::good), pLlevar ("LLEVAR AL DAW", Theme::accent),
      escenario (p, linea), convirtiendo (p)
{
    setLookAndFeel (&estilo);
    ayudas.setLookAndFeel (&estilo);
    addAndMakeVisible (lienzo);
    lienzo.setSize (baseAncho, baseAlto);
    auto pon = [this] (juce::Component& c, R r) { c.setBounds (r); lienzo.addAndMakeVisible (c); };
    auto boton = [&] (juce::TextButton& b, const char* texto, R r, const char* explica, std::function<void()> f)
        { b.setButtonText (u8 (texto)); b.setTooltip (u8 (explica)); b.onClick = std::move (f); pon (b, r); };

    linea.alCambiar = [this] { escenario.refrescar(); };
    linea.alPulsar = [this] (double s)
    {
        ajustar ("región", [&] { proc.escucha.irA (s); linea.region = proc.escucha.region(); });   // fuera de la región, la quita
        escenario.regionNueva();
        escenario.posicion (s, false);
    };
    linea.alMarcar = [this] (bool fin)
    {
        if (fin)   // mientras se arrastra no se toca lo que suena
        {
            ajustar ("región", [this] { proc.escucha.marcar (linea.region); linea.region = proc.escucha.region(); });
            escenario.posicion (proc.escucha.posicion(), false);
        }
        escenario.regionNueva();
    };

    // Cabecera.
    {
        juce::Path reloj;
        reloj.addEllipse (1.0f, 1.0f, 14.0f, 14.0f); reloj.startNewSubPath (8.0f, 4.0f); reloj.lineTo (8.0f, 8.0f); reloj.lineTo (11.0f, 9.7f);
        juce::DrawablePath d; d.setPath (reloj); d.setFill (juce::Colours::transparentBlack); d.setStrokeFill (Theme::dim); d.setStrokeType (juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        auto on = d; on.setStrokeFill (Theme::accent);
        verRecientes.setImages (&d, nullptr, nullptr, nullptr, &on); verRecientes.setEdgeIndent (6);
        verRecientes.setTooltip (u8 ("Conversiones anteriores, con lo que corregiste en ellas"));
        verRecientes.onClick = [this] { verHoja (abierta == Hoja::recientes ? Hoja::ninguna : Hoja::recientes); };
        pon (verRecientes, { 474, 14, 28, 26 });
    }
    {
        juce::Path flecha;
        flecha.startNewSubPath (6.0f, 2.5f); flecha.lineTo (2.5f, 6.0f); flecha.lineTo (6.0f, 9.5f);
        flecha.startNewSubPath (2.5f, 6.0f); flecha.lineTo (9.8f, 6.0f); flecha.cubicTo (14.8f, 6.0f, 14.8f, 13.5f, 9.8f, 13.5f); flecha.lineTo (7.0f, 13.5f);
        for (const bool vuelve : { true, false })
        {
            if (! vuelve) flecha.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f).translated (16.0f, 0.0f));
            juce::DrawablePath d; d.setPath (flecha); d.setFill (juce::Colours::transparentBlack); d.setStrokeFill (Theme::text); d.setStrokeType (juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            auto apagado = d; apagado.setStrokeFill (Theme::dim.withAlpha (0.4f));
            auto& b = vuelve ? atras : adelante;
            b.setImages (&d, nullptr, nullptr, &apagado); b.setEdgeIndent (6);
            b.setTitle (vuelve ? "Deshacer" : "Rehacer");
            b.setWantsKeyboardFocus (false); b.setMouseClickGrabsKeyboardFocus (false);
            b.onClick = [this, vuelve] { deshacer (! vuelve); };
            pon (b, { vuelve ? 1092 : 1124, 14, 28, 26 });
        }
    }
    boton (volver, "Volver", { 1090, 76, 84, 26 }, "Vuelve a lo que estabas viendo (Esc)", [this] { verHoja (Hoja::ninguna); });
    recientes.alAbrir = [this] (const Sesion& s) { abrirSesion (s); };
    recientes.alBorrar = [this] (const Sesion& s) { pedirBorrar (s); };
    lienzo.addChildComponent (recientes); lienzo.addChildComponent (fichaMotor);
    fichaMotor.setBounds (250, 110, 700, 420);
    sesiones.mirar();
    boton (abrir, "Abrir audio…", { 507, 14, 104, 26 }, "Elige un audio del disco. También puedes soltarlo en cualquier parte de la ventana", [this] { elegir(); });
    boton (clip, "Clip de Live", { 616, 14, 87, 26 }, "", [this] { pedirClip(); });
    for (int i = 0; i < (int) std::size (modos); ++i) modo.addItem (u8 (modos[i].second), i + 1);
    modo.onChange = [this] { if (const int i = modo.getSelectedId(); i > 0) ajustar ("qué suena", [&] { proc.modo = modos[i - 1].first; }); };
    modo.setTooltip (u8 ("Qué hay en el audio. Si es un solo instrumento, elegirlo usa directamente su especialista"));
    modo.setTitle (u8 ("Qué suena"));
    pon (modo, { 782, 14, 172, 26 });
    boton (convertir, "Convertir", { 966, 12, 112, 30 }, "Convierte el audio a MIDI con lo que has elegido", [this]
    {
        if (proc.conversion.activa()) proc.conversion.cancelar();
        else if (proc.ultimoAudio.existsAsFile()) pedirConvertir (proc.ultimoAudio);
        refrescar();
    });
    boton (ayudaBoton, "?", { 1160, 14, 28, 26 }, "Visita guiada, ayuda de cada sección y tamaño de la ventana", [this] { menuAyuda(); });
    ayudaBoton.setTitle ("Ayuda");
    ayudaBoton.setToggleState (true, juce::dontSendNotification);

    // Vista.
    pon (escenario, zonaVista);
    lienzo.addChildComponent (convirtiendo);
    convirtiendo.setBounds (zonaTodo);
    escenario.pistas.alAbrir = [this] (int i) { verNotas (true, i); };
    escenario.pistas.alOir = [this] (const Oidas& o) { proc.oir (o); refrescar(); tomarTeclas(); };
    escenario.pistas.alMenu = [this] (int pista, juce::Rectangle<int> z)
    {
        auto m = menuPista (pista);
        if (m.getNumItems() == 0) return;
        m.setLookAndFeel (&estilo);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (escenario.pistas.localAreaToGlobal (z)),
                         [w = juce::Component::SafePointer<Editor> (this), pista] (int r) { if (w != nullptr && r != 0) w->ordenPista (pista, r); });
    };
    boton (pestanas[0], "PISTAS", { 12, 62, 80, 24 }, "Una fila por instrumento", [this] { verNotas (false); });
    boton (pestanas[1], "NOTAS", { 98, 62, 80, 24 }, "Las notas en grande, de todas las pistas o de una", [this] { editar (false); verNotas (true); });
    boton (pestanas[2], "EDITAR", { 184, 62, 80, 24 }, "Corrige las notas. Lo detectado se conserva: siempre puedes volver", [this] { editar (true); });
    pon (puntos[0], { 270, 65, 18, 18 });
    auto& rollo = escenario.rollo;
    rollo.alElegir = [this] { escenario.barra.refrescar(); };
    rollo.alEditar = [this] (const Cambios& c) { proc.editar (c); refrescar(); };
    rollo.alDeshacer = [this] (bool rehacer) { deshacer (rehacer); };
    rollo.alEscapar = [this] { if (! escenario.barra.buscando()) return false; escenario.barra.verEscala (false); return true; };
    rollo.alAvisar = [this] (const juce::String& t) { escenario.barra.avisar (t); };
    rollo.alMenu = [this] (juce::Point<int> p) { escenario.barra.menu (escenario.rollo, { p.x, p.y, 1, 1 }); };
    escenario.barra.alQuitarTodo = [this] { proc.restaurarTodo(); refrescar(); };
    escenario.barra.alPasar = [this] (const Paso& s, const Eleccion& quedan, const juce::String& aviso)
    {
        if (! proc.editar (s) || quedan.empty()) return;
        refrescar();
        // Lo que no se ve no puede quedarse elegido: se borraría sin querer.
        const auto& p = visto->pistas[(size_t) quedan.begin()->pista];
        escenario.rollo.elegir (linea.pista == quedan.begin()->pista || (linea.pista < 0 && ! p.bateria) ? quedan : Eleccion {});
        const int n = (int) quedan.size();
        escenario.barra.avisar (aviso.isNotEmpty() ? aviso : miles (n) + (n == 1 ? u8 (" nota pasada a «") : u8 (" notas pasadas a «")) + p.nombre + u8 ("»"));
    };
    pistaVista.setTitle ("Pista que se ve");
    pistaVista.setTooltip (u8 ("La pista que se ve. La batería se ve aparte, con el nombre de cada golpe"));
    pistaVista.onChange = [this] { if (pistaVista.getSelectedId() > 0) verNotas (true, pistaVista.getSelectedId() - 2); };
    pon (pistaVista, { 296, 62, 156, 24 });
    verComo.setTitle (u8 ("Qué se ve"));
    verComo.setTooltip (u8 ("Lo que ha oído WAVIDI, con su afinación real, o lo que lleva dentro cada MIDI"));
    verComo.addItemList ({ "Lo detectado", "Dentro del MIDI fiel", "Dentro del cuantizado" }, 1);
    verComo.onChange = [this] { if (verComo.getSelectedId() > 0) verMidi ((Ver) (verComo.getSelectedId() - 1)); };
    pon (verComo, { 296, 62, 158, 24 });
    boton (seguir, "Seguir", { 1000, 62, 62, 24 }, "La vista acompaña a la escucha", [this] { ajustar ("seguir a la escucha", [this] { proc.seguir = ! proc.seguir; }); });
    boton (menos, "−", { 1068, 62, 26, 24 }, "Alejar (también con la rueda)", [this] { linea.acercar (1.6, linea.inicio + linea.visible * 0.5); });
    boton (mas, "+", { 1100, 62, 26, 24 }, "Acercar (también con la rueda)", [this] { linea.acercar (1.0 / 1.6, linea.inicio + linea.visible * 0.5); });
    boton (todo, "Todo", { 1132, 62, 56, 24 }, "Ver el audio entero", [this] { escenario.rollo.verTodo(); linea.poner (0.0, linea.duracion); });
    menos.setTitle ("Alejar"); mas.setTitle ("Acercar");
    boton (abrirGrande, "Abrir audio…", { 534, 398, 132, 32 }, "Elige un audio del disco", [this]
    {
        if ((proc.conversion.error().isNotEmpty() || proc.falta() != juce::File()) && proc.ultimoAudio.existsAsFile()) pedirConvertir (proc.ultimoAudio); else elegir();
        refrescar();
    });
    boton (verDetalle, "Ver el detalle", { 606, 398, 132, 32 }, "Abre el archivo donde el motor ha apuntado lo que ha pasado", [] { Conversion::diario().startAsProcess(); });
    abrirGrande.setToggleState (true, juce::dontSendNotification);
    boton (clipGrande, "Clip de Live", { 606, 398, 132, 32 }, "", [this] { pedirClip(); });

    // Tempo y afinación.
    pon (pTempo, zonaTempo); pon (pEscucha, zonaEscucha); pon (pLlevar, zonaLlevar);
    pon (rotulos, { 0, abajo, baseAncho, altoPanel });
    auto punto = [&] (HelpDot& d, const Panel& q, R r) { pon (d, { r.getX() + juce::roundToInt (q.finTitulo()) + 6, r.getY() + 6, 18, 18 }); };
    punto (puntos[1], pTempo, zonaTempo); punto (puntos[2], pEscucha, zonaEscucha); punto (puntos[3], pLlevar, zonaLlevar);
    for (int i = 0; i < 4; ++i) { puntos[i].setTooltip (u8 ("Explica esta sección")); puntos[i].setTitle (u8 ("Ayuda de esta sección")); puntos[i].onClick = [this, i] { guiaDe (i > 0 ? secTempo + i - 1 : escenario.rollo.editando() ? secEditar : secVista); }; }
    boton (aLive, "A Live", { zonaTempo.getRight() - 72, abajo + 5, 62, 20 }, "", [this] { proc.tonalidadALive(); refrescar(); });
    aLive.setTitle ("Poner la tonalidad en Live");
    tempo.setTitle ("Tempo");
    tempo.setTooltip (u8 ("De dónde sale el tempo de la rejilla. Cambiarlo no toca las notas: solo dónde caen los compases y el MIDI cuantizado"));
    tempo.onChange = [this] { menuTempo (tempo.getSelectedId()); };
    pon (tempo, { zonaTempo.getRight() - 124, abajo + 34, 112, 26 });
    for (int i = 0; i < 4; ++i)
    {
        static const char* t[] { "±2", "±12", "±24", "±48" };
        boton (bends[i], t[i], { zonaTempo.getRight() - 172 + 42 * i, abajo + 106, 38, 24 },
               "Rango del pitch bend, en semitonos. Pon el mismo en tu instrumento: lo habitual es ±2",
               [this, i] { ajustar ("pitch bend", [&] { proc.bend = rangos[i]; }); });
        bends[i].setColour (juce::TextButton::buttonOnColourId, Theme::accent2.withAlpha (0.16f));
        bends[i].setColour (juce::TextButton::textColourOnId, Theme::accent2);
    }

    // Escucha.
    tocar.setTooltip (u8 ("Escucha el original y el MIDI a la vez. Se suma al sonido de tu pista"));
    tocar.onClick = [this]
    {
        if (proc.escucha.sonando()) proc.escucha.parar(); else proc.escucha.tocar();
        refrescar();
    };
    pon (tocar, { zonaEscucha.getX() + 11, abajo + 32, 42, 42 });
    mezcla.setSliderStyle (juce::Slider::LinearHorizontal);
    mezcla.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    mezcla.setRange (0.0, 1.0);
    mezcla.setDoubleClickReturnValue (true, 0.5);
    mezcla.setColour (juce::Slider::trackColourId, Theme::good);
    mezcla.setTitle (u8 ("Mezcla entre original y MIDI"));
    mezcla.setTooltip (u8 ("Cuánto se oye del original y cuánto del MIDI. Doble clic: a partes iguales"));
    mezcla.onValueChange = [this] { ponerMezcla ((float) mezcla.getValue(), gesto); };
    // Un arrastre se deshace de una vez, y también los pasos seguidos de la rueda o un doble clic: JUCE los cuenta como arrastres sueltos.
    mezcla.onDragStart = [this] { gesto = juce::Time::getMillisecondCounter() - finGesto < 500 ? ultimoGesto : proc.nuevoGesto(); };
    mezcla.onDragEnd = [this] { ultimoGesto = std::exchange (gesto, 0); finGesto = juce::Time::getMillisecondCounter(); proc.finDeGesto(); };
    for (int i = 0; i < 3; ++i)
    {
        static const char* t[] { "Original", "Los dos", "MIDI" };
        static const char* e[] { "Solo el audio original. Se cambia al momento, sin parar", "El original y el MIDI a la vez, a partes iguales", "Solo el MIDI, con un sonido sencillo para comprobar las notas" };
        boton (cual[i], t[i], { zonaEscucha.getX() + 12 + 92 * i + (i == 2), abajo + 81, 91, 22 }, e[i], [this, i] { ponerMezcla (0.5f * (float) i, 0); });
        cual[i].setColour (juce::TextButton::buttonOnColourId, Theme::good.withAlpha (0.16f));
        cual[i].setColour (juce::TextButton::textColourOnId, Theme::good);
    }
    igualar.setTooltip (u8 ("Pone el original y el MIDI igual de fuertes, para que no parezca mejor el que suena más alto. No toca los MIDI que te llevas"));
    igualar.onClick = [this] { ajustar ("igualar volumen", [this] { proc.escucha.igualar (igualar.getToggleState()); }); };
    pon (igualar, { zonaEscucha.getRight() - 124, abajo + 61, 112, 16 });
    boton (quitar, "", { puntos[2].getRight() + 8, abajo + 5, zonaEscucha.getRight() - puntos[2].getRight() - 18, 20 }, "Se repite la región marcada. Pulsa para quitarla", [this]
    {
        linea.region = {};
        ajustar ("región", [this] { proc.escucha.marcar ({}); });
        escenario.regionNueva();
    });
    quitar.setTitle (u8 ("Quitar la región"));
    quitar.setToggleState (true, juce::dontSendNotification);
    quitar.setColour (juce::TextButton::buttonOnColourId, Theme::good.withAlpha (0.14f));
    quitar.setColour (juce::TextButton::textColourOnId, Theme::good);
    pon (mezcla, { zonaEscucha.getX() + 5, abajo + 109, zonaEscucha.getWidth() - 10, 20 });

    // Llevar al DAW.
    fichaFiel.setTooltip (u8 ("Arrastra al DAW solo la pista que ves, con sus tiempos reales. Un clic la guarda"));
    fichaCuant.setTooltip (u8 ("Arrastra al DAW solo la pista que ves, ajustada a la rejilla. Un clic la guarda"));
    auto fallar = [this] (const juce::String& t) { fallo = t; lienzo.repaint(); };
    escenario.pistas.alFallar = fallar;
    for (auto* f : { &fiel, &cuantizado, &fichaFiel, &fichaCuant })
    {
        const bool c = f == &cuantizado || f == &fichaCuant, sola = f == &fichaFiel || f == &fichaCuant;
        f->archivo = [this, c, sola] { return proc.archivoMidi (c, sola ? linea.pista : -1); };
        f->alFallar = fallar;
    }
    pon (fichaFiel, { 460, 63, 58, 22 });
    pon (fichaCuant, { 523, 63, 84, 22 });
    pon (fiel, { zonaLlevar.getX() + 12, abajo + 31, 249, 52 });
    pon (cuantizado, { zonaLlevar.getX() + 269, abajo + 31, 249, 52 });

    boton (enviarFiel, "Enviar fiel", { zonaLlevar.getX() + 56, abajo + 92, 98, 24 }, "", [this] { enviar (false); });
    boton (enviarCuant, "Enviar cuant.", { zonaLlevar.getX() + 160, abajo + 92, 101, 24 }, "", [this] { enviar (true); });
    enviarFiel.setTitle ("Enviar el MIDI fiel a Live"); enviarCuant.setTitle ("Enviar el MIDI cuantizado a Live");

    static const char* partes[] { "Rejilla automática", "Negras", "Corcheas", "Semicorcheas", "Fusas", "Tresillos de corchea", "Tresillos de semicorchea" };
    for (int i = 0; i < (int) std::size (partes); ++i) division.addItem (u8 (partes[i]), i + 1);
    division.setTitle (u8 ("Rejilla del MIDI cuantizado"));
    division.setTooltip (u8 ("A qué se ajustan las notas del cuantizado. En automática, cada pulso va a semicorcheas o a tresillos, lo que mejor encaje"));
    division.onChange = [this] { if (const int i = division.getSelectedId(); i > 0) { proc.cuantizarCon ({ Exportador::divisiones[i - 1], proc.cuantizacion().fuerza }); refrescar(); tomarTeclas(); } };
    pon (division, { zonaLlevar.getX() + 269, abajo + 92, 146, 24 });
    ajuste.setTooltip (u8 ("Cuánto se acercan las notas del cuantizado a la rejilla. Al 100 % caen justo encima. Doble clic: 100 %"));
    ajuste.texto = [] (double v) { return juce::String (juce::roundToInt (v)) + " %"; };
    ajuste.alEmpezar = [this] { gestoAjuste = proc.nuevoGesto(); };
    ajuste.alMover = [this] (double v) { proc.cuantizarCon ({ proc.cuantizacion().division, v * 0.01 }, gestoAjuste); refrescar(); };
    ajuste.alSoltar = [this] (double) { proc.finDeGesto(); tomarTeclas(); };
    ajuste.alDobleClic = [this] { proc.cuantizarCon ({ proc.cuantizacion().division, 1.0 }); refrescar(); tomarTeclas(); };
    pon (ajuste, { zonaLlevar.getX() + 419, abajo + 92, 99, 24 });

    lienzo.addChildComponent (ayuda);
    ayuda.setBounds (0, 0, baseAncho, baseAlto);

    proc.conectarLive();
    refrescar();
    const auto pantalla = areaPantalla();
    const int ancho = anchoInicial (proc.anchoVentana, pantalla);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) baseAncho / baseAlto);
    setResizeLimits (baseAncho / 2, baseAlto / 2, baseAncho * 3, baseAlto * 3);
    setSize (ancho, juce::roundToInt (ancho * (double) baseAlto / baseAncho));
    startTimerHz (30);
}

Editor::~Editor() { stopTimer(); recordarMirada(); dialogo.reset(); ayudas.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }

juce::Rectangle<int> Editor::areaPantalla()
{
    const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    return d != nullptr ? d->userBounds.toNearestInt() : juce::Rectangle<int> (baseAncho * 3, baseAlto * 3);
}

int Editor::anchoMaximo (juce::Rectangle<int> pantalla)
{
    // En puntos, ya sin la barra de tareas. Se deja sitio para la barra de título del DAW.
    const double cabe = juce::jmin ((pantalla.getHeight() - 60) / (double) baseAlto, (pantalla.getWidth() - 20) / (double) baseAncho);
    return juce::roundToInt (baseAncho * juce::jlimit (0.5, 3.0, cabe));
}

int Editor::anchoInicial (int recordado, juce::Rectangle<int> pantalla)
{
    if (recordado > 0) return juce::jmin (recordado, anchoMaximo (pantalla));   // pudo elegirse en una pantalla mayor
    // La primera vez, algo menos que toda la pantalla: hay que ver el DAW para arrastrar hasta él.
    const double cabe = juce::jmin ((pantalla.getHeight() - 120) / (double) baseAlto, (pantalla.getWidth() - 60) / (double) baseAncho);
    return juce::roundToInt (baseAncho * juce::jlimit (0.5, 1.0, cabe));
}

void Editor::resized()
{
    lienzo.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseAncho));
    lienzo.setTopLeftPosition (0, 0);
    if (isTimerRunning()) proc.anchoVentana = getWidth();
}

//==============================================================================
juce::String Editor::textoTempo() const
{
    if (proc.conversion.activa()) return proc.tempoManual > 0 ? u8 ("Puesto a mano.") : u8 ("Se detecta al final de la conversión.");
    if (proc.ajustePendiente()) return u8 ("Es de una versión anterior: pulsa Convertir para aplicarlo.");
    if (visto == nullptr) return proc.tempoManual > 0 ? u8 ("Puesto a mano.") : u8 ("Se detecta al convertir, o elígelo tú antes.");
    const auto& o = proc.rejilla().origen;
    if (! proc.rejilla().hayPulso()) return u8 ("No hay un pulso claro.");
    if (o == "manual") return "Puesto a mano.";
    if (o == "nombre") return "Tomado del nombre del archivo.";
    if (o == "proyecto") return "Tomado del proyecto.";
    return proc.rejilla().estable ? u8 ("Detectado. Es estable en todo el audio.") : u8 ("Variable: no sigue un pulso fijo.");
}

void Editor::pintar (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    g.setGradientFill (juce::ColourGradient (Theme::panelTop, 0.0f, 0.0f, Theme::bg, 0.0f, 54.0f, false));
    g.fillRect (0, 0, baseAncho, 54);
    g.setColour (Theme::panelEdge);
    g.fillRect (0, 54, baseAncho, 1);
    Theme::marca (g, 16.0f, 28.0f, 20.0f);
    g.setColour (Theme::dim); g.setFont (Theme::mayus (9.0f));
    g.drawText (u8 ("BLACKPANDA  ·  AUDIO A MIDI"), 16, 34, 200, 12, juce::Justification::centredLeft);

    const bool hay = proc.ultimoAudio != juce::File();
    g.setColour (Theme::well);      g.fillRoundedRectangle (zonaArchivo.toFloat(), 5.0f);
    g.setColour (Theme::panelEdge); g.drawRoundedRectangle (zonaArchivo.toFloat().reduced (0.5f), 5.0f, 1.0f);
    onda (g, 236.0f, 27.0f, hay ? Theme::accent : Theme::dim, 0.3f);
    const auto nombre = R (264, 11, verRecientes.isVisible() ? 206 : 236, 32);
    g.setColour (hay ? Theme::text : Theme::dim); g.setFont (letra (12.5f, true));
    g.drawText (hay ? proc.ultimoAudio.getFileName() : juce::String ("Sin audio"), detalleAudio.isEmpty() ? nombre : nombre.withHeight (17), juce::Justification::centredLeft);
    g.setColour (Theme::dim); g.setFont (letra (11.0f));
    g.drawText (detalleAudio, nombre.withTrimmedTop (16), juce::Justification::centredLeft);
    g.setFont (letra (11.5f));
    g.drawText (u8 ("Qué suena"), 714, 14, 62, 26, juce::Justification::centredRight);

    if (proc.conversion.activa()) {}
    else if (abierta != Hoja::ninguna)
    {
        g.setColour (Theme::well);      g.fillRoundedRectangle (zonaTodo.toFloat(), 6.0f);
        g.setColour (Theme::panelEdge); g.drawRoundedRectangle (zonaTodo.toFloat().reduced (0.5f), 6.0f, 1.0f);
        if (fallo.isNotEmpty()) { g.setColour (Theme::danger); g.setFont (letra (12.0f)); g.drawText (fallo, 250, 76, 820, 26, juce::Justification::centredLeft); }
    }
    else if (visto == nullptr) pintarInicio (g);
    else
    {
        int notas = 0;
        for (const auto& p : visto->pistas) notas += (int) p.notas.size();
        const int cambios = proc.edicion().cuantas();
        auto error = fallo.isNotEmpty() ? fallo : proc.conversion.error(), aviso = proc.conversion.aviso();
        if (proc.audioResultado != proc.ultimoAudio)   // se canceló o falló un audio nuevo: siguen aquí las notas del anterior
            (error.isNotEmpty() ? error : aviso) = (error.isNotEmpty() ? error + " " : juce::String()) + u8 ("Estas notas son de «") + proc.audioResultado.getFileName() + u8 ("», el audio anterior.");
        const int desde = verComo.isVisible() ? verComo.getRight() + 10 : fichaCuant.isVisible() ? fichaCuant.getRight() + 10 : pistaVista.isVisible() ? pistaVista.getRight() + 10 : 296;
        const R texto (desde, 62, 990 - desde, 24);
        // Que algo esté sola o en silencio se olvida enseguida: se dice siempre, salvo si es justo la pista que se está mirando.
        const auto& oidas = proc.loOido();
        const auto oido = escenario.enNotas() && oidas.solas == std::set<int> { linea.pista } ? juce::String() : textoOidas();
        const auto leyenda = escenario.enNotas() && error.isEmpty() && apunte.isEmpty() && aviso.isEmpty() && oido.isEmpty() ? escenario.rollo.leyenda() : std::vector<std::pair<juce::Colour, juce::String>>();
        if (! leyenda.empty())
        {
            const auto f = letra (11.5f);
            float px = (float) texto.getRight();
            g.setFont (f);
            for (auto i = leyenda.rbegin(); i != leyenda.rend(); ++i)
            {
                const float w = Theme::ancho (f, i->second);
                px -= w;
                g.setColour (Theme::dim); g.drawText (i->second, juce::Rectangle<float> (px, 62.0f, w + 2.0f, 24.0f), juce::Justification::centredLeft, false);
                px -= 19.0f;
                g.setColour (i->first); g.fillRoundedRectangle (px, 73.0f, 14.0f, 2.0f, 1.0f);
                px -= 11.0f;
            }
            return;
        }
        g.setFont (letra (12.0f));
        g.setColour (error.isNotEmpty() ? Theme::danger : apunte.isNotEmpty() ? Theme::text : aviso.isNotEmpty() || oido.isNotEmpty() ? Theme::warning : Theme::dim);
        const int n = visto->visibles();
        g.drawFittedText (error.isNotEmpty() ? error : apunte.isNotEmpty() ? apunte : aviso.isNotEmpty() ? aviso : oido.isNotEmpty() ? oido
                          : miles (notas) + " notas" + (n > 1 ? u8 (" · ") + juce::String (n) + " pistas" : juce::String())
                            + (cambios > 0 ? u8 (" · ") + miles (cambios) + " con cambios" : proc.edicion().hayCambios() ? u8 (" · pistas cambiadas") : juce::String()),
                          texto, juce::Justification::centredRight, 2, 0.8f);
    }
}

void Editor::pintarInicio (juce::Graphics& g)
{
    const auto z = zonaTodo.toFloat();
    g.setColour (Theme::well);      g.fillRoundedRectangle (z, 6.0f);
    g.setColour (Theme::panelEdge); g.drawRoundedRectangle (z.reduced (0.5f), 6.0f, 1.0f);
    juce::Path borde, rayas;
    borde.addRoundedRectangle (z.reduced (14.0f), 8.0f);
    static constexpr float d[] { 5.0f, 4.0f };
    juce::PathStrokeType (1.4f).createDashedStroke (rayas, borde, d, 2);
    g.setColour (Theme::accent.withAlpha (0.5f)); g.fillPath (rayas);

    const int sube = conRecientes ? 121 : 0;               // la lista ocupa la parte de abajo
    const float y = 262.0f - (float) sube;
    onda (g, 527.0f, y, Theme::accent);
    juce::Path f;
    f.startNewSubPath (597.0f, y); f.lineTo (609.0f, y); f.startNewSubPath (604.0f, y - 5.0f); f.lineTo (609.0f, y); f.lineTo (604.0f, y + 5.0f);
    g.setColour (Theme::dim); g.strokePath (f, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const std::tuple<float, float, float, juce::Colour> notas[] { { 621.0f, 7.0f, 16.0f, Theme::accent2 }, { 635.0f, -5.0f, 14.0f, Theme::good }, { 647.0f, -17.0f, 22.0f, Theme::violet }, { 653.0f, 13.0f, 14.0f, Theme::warning } };
    for (const auto& [x, dy, w, c] : notas) { g.setColour (c); g.fillRoundedRectangle (x, y + dy, w, 6.0f, 2.0f); }

    const auto error = fallo.isNotEmpty() ? fallo : proc.conversion.error();
    if (const auto falta = proc.falta(); error.isEmpty() && falta != juce::File())
    {
        const auto nombre = u8 ("«") + falta.getFileName() + u8 ("»"), donde = falta.getParentDirectory().getFullPathName();
        const bool esta = falta.isDirectory();             // está la carpeta, pero no hay quien lea lo que tiene
        g.setColour (Theme::text); g.setFont (letra (22.0f, true));
        g.drawText (u8 ("No se puede abrir la conversión de este proyecto"), 12, 304 - sube, 1176, 30, juce::Justification::centred);
        g.setColour (Theme::warning); g.setFont (letra (13.0f));
        g.drawFittedText ((esta ? u8 ("Está dañada la carpeta ") : u8 ("Falta la carpeta ")) + nombre + ", en " + donde + (esta ? u8 (".\nPuedes convertir el audio de nuevo.") : u8 (".\nDevuélvela ahí y abre otra vez el proyecto, o convierte el audio de nuevo."))
                          + (proc.faltaCorregida() ? u8 (" Tus correcciones siguen guardadas en el proyecto.") : juce::String()),
                          100, 340 - sube, 1000, 44, juce::Justification::centredTop, 2);
        return;
    }
    g.setColour (Theme::text); g.setFont (letra (22.0f, true));
    g.drawText (error.isEmpty() ? u8 ("Suelta aquí un audio") : fallo.isNotEmpty() ? juce::String ("No se ha podido") : u8 ("No se ha podido convertir"), 12, 304 - sube, 1176, 30, juce::Justification::centred);
    g.setColour (error.isEmpty() ? Theme::dim : Theme::danger); g.setFont (letra (13.0f));
    g.drawFittedText (error.isEmpty() ? u8 ("Una canción entera o un solo instrumento. WAV, MP3, FLAC, AIFF, OGG, M4A…") : error, 200, 340 - sube, 800, 44, juce::Justification::centredTop, 2);
    if (error.isEmpty() && conLive())
    {
        const bool listo = deLive.estado == Live::Estado::listo;
        g.setColour (listo ? Theme::accent : Theme::dim); g.setFont (letra (12.0f));
        g.drawText (listo ? "En Live: " + deLive.clip : porQueNoClip(), 200, 366 - sube, 800, 18, juce::Justification::centred);
    }
}

void Editor::pintarPaneles (juce::Graphics& g)
{
    const bool hay = visto != nullptr && ! proc.conversion.activa(), manual = proc.tempoManual > 0;
    static const Rejilla ninguna;
    const auto& rejilla = hay ? proc.rejilla() : ninguna;
    const auto valor = manual ? bpm (proc.tempoManual, 2) : rejilla.hayPulso() ? rejilla.estable ? bpm (rejilla.bpm(), 2) : juce::String (juce::roundToInt (rejilla.bpm())) : juce::String (hay ? u8 ("—") : "Auto");
    const auto grande = letra (30.0f, true);
    g.setColour (hay || manual ? Theme::text : Theme::dim.withAlpha (0.7f)); g.setFont (grande);
    g.drawText (valor, 24, abajo + 30, 200, 34, juce::Justification::centredLeft);
    g.setColour (Theme::dim); g.setFont (letra (12.0f));
    if (hay || manual)
        g.drawText (hay ? "BPM" + u8 (" · ") + juce::String (rejilla.compas) + "/4" : juce::String ("BPM"), 24 + (int) Theme::ancho (grande, valor) + 6, abajo + 42, 90, 18, juce::Justification::centredLeft);
    g.setColour (proc.ajustePendiente() ? Theme::warning : Theme::dim); g.setFont (letra (11.5f));
    g.drawText (textoTempo(), 24, abajo + 70, 306, 18, juce::Justification::centredLeft);
    if (const auto a = hay ? avisoBend() : juce::String(); a.isNotEmpty())
    {
        g.setColour (Theme::warning);
        g.drawText (a, 24, abajo + 87, 306, 16, juce::Justification::centredLeft);
    }
    g.setColour (Theme::dim);
    g.drawText ("Pitch bend", 24, abajo + 106, 100, 24, juce::Justification::centredLeft);

    if (const auto& tono = proc.tonalidad(); hay && tono.escala.hay())
    {
        const int fin = aLive.isVisible() ? aLive.getX() - 7 : zonaTempo.getRight() - 12, desde = puntos[1].getRight() + 4;
        g.setColour (tono.clara ? Theme::text : Theme::dim); g.setFont (letra (12.0f, true));
        g.drawFittedText (tono.clara ? tono.escala.nombre() : u8 ("¿") + tono.escala.nombre() + "?", desde, abajo + 5, fin - desde, 20, juce::Justification::centredRight, 1, 0.75f);
    }

    const int ex = zonaEscucha.getX();
    const auto pos = letra (18.0f, true);
    const auto t = minutos (hay ? proc.escucha.posicion() : 0.0);
    g.setColour (hay ? Theme::text : Theme::dim.withAlpha (0.7f)); g.setFont (pos);
    g.drawText (t, ex + 64, abajo + 40, 80, 26, juce::Justification::centredLeft);
    g.setColour (Theme::dim); g.setFont (letra (12.0f));
    g.drawText ("/ " + minutos (hay ? visto->duracion : 0.0), ex + 64 + (int) Theme::ancho (pos, t) + 5, abajo + 42, 70, 24, juce::Justification::centredLeft);
    for (int c = 0; c < 2; ++c)
    {
        const auto b = juce::Rectangle<float> ((float) zonaMedidores.getX(), (float) zonaMedidores.getY() + 10.0f * (float) c, (float) zonaMedidores.getWidth(), 6.0f);
        g.setColour (Theme::well);      g.fillRoundedRectangle (b, 3.0f);
        g.setColour (Theme::panelEdge); g.drawRoundedRectangle (b.reduced (0.5f), 2.5f, 1.0f);
        const float db = juce::Decibels::gainToDecibels (nivel[c], -60.0f), f = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
        if (f > 0.02f) { g.setColour (nivel[c] > 1.0f ? Theme::danger : db > -3.0f ? Theme::warning : Theme::good); g.fillRoundedRectangle (b.withWidth (b.getWidth() * f), 3.0f); }
    }
    g.setColour (Theme::dim); g.setFont (letra (11.5f));
    if (hay && conLive())
    {
        const int x = zonaLlevar.getX() + 12;
        g.drawText ("A Live", x, abajo + 92, 44, 24, juce::Justification::centredLeft);
        if (deLive.envio.isEmpty()) return;
        const bool bien = proc.mensajero.bien();
        g.setColour (bien ? Theme::good : deLive.ocupado ? Theme::dim : Theme::danger);
        if (bien)
        {
            juce::Path v; const float y = (float) abajo + 128.0f;
            v.startNewSubPath ((float) x + 1.0f, y); v.lineTo ((float) x + 4.0f, y + 3.0f); v.lineTo ((float) x + 9.0f, y - 4.0f);
            g.strokePath (v, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.drawFittedText (deLive.envio, x + (bien ? 15 : 0), abajo + 119, 506 - (bien ? 15 : 0), 18, juce::Justification::centredLeft, 1, 0.75f);
        return;
    }
    const bool varias = hay && visto->visibles() > 1;   // Live descarta sin avisar la pista que cae en una de audio, como la de WAVIDI
    g.drawFittedText (! hay ? u8 ("Aparecerán aquí al terminar.")
                      : varias ? u8 ("En Live, suéltalos en el hueco vacío a la altura de los clips, no en una pista de audio. Un clic los guarda.")
                               : u8 ("Arrástralos a una pista de tu DAW, o haz clic para guardarlos donde quieras."), zonaLlevar.getX() + 12, abajo + 88, 249, 46, juce::Justification::topLeft, 3, 1.0f);
}

void Editor::pintarEncima (juce::Graphics& g)
{
    if (soltable.isNotEmpty())
    {
        g.setColour (Theme::well.withAlpha (0.94f)); g.fillRoundedRectangle (zonaTodo.toFloat(), 6.0f);
        g.setColour (Theme::accent); g.drawRoundedRectangle (zonaTodo.toFloat().reduced (1.0f), 6.0f, 2.0f);
        g.setFont (letra (22.0f, true)); g.drawFittedText (soltable, zonaTodo.reduced (120, 0), juce::Justification::centred, 3);
    }
}

//==============================================================================
bool Editor::isInterestedInFileDrag (const juce::StringArray& f)
{
    return primerAudio (f) != juce::File();
}

juce::StringArray Editor::rutas (const juce::String& texto)
{
    juce::StringArray r;
    for (auto l : juce::StringArray::fromLines (texto))
    {
        l = l.trim().unquoted();
        if (l.startsWithIgnoreCase ("file:")) l = juce::URL (l).getLocalFile().getFullPathName();
        if (juce::File::isAbsolutePath (l)) r.add (l);
    }
    return r;
}

void Editor::fileDragEnter (const juce::StringArray& f, int, int)
{
    int audios = 0;
    for (const auto& a : f) audios += primerAudio ({ a }) != juce::File();
    soltable = proc.conversion.activa() ? u8 ("Suelta para parar la conversión actual y empezar con este audio") : "Suelta para convertir";
    if (audios > 1) soltable += u8 ("\nSe convierte uno cada vez: «") + primerAudio (f).getFileName() + u8 ("»");
    lienzo.repaint();
}

void Editor::filesDropped (const juce::StringArray& f, int, int)
{
    soltable = {};
    if (const auto a = primerAudio (f); a != juce::File()) pedirConvertir (a);
    refrescar();
}

void Editor::elegir()
{
    selector = std::make_unique<juce::FileChooser> (u8 ("Elige un audio"), proc.ultimoAudio, extensiones);
    selector->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [w = juce::Component::SafePointer<Editor> (this)] (const juce::FileChooser& c)
        { if (w != nullptr && c.getResult().existsAsFile()) { w->pedirConvertir (c.getResult()); w->refrescar(); } });
}

void Editor::pedirConvertir (const juce::File& f, std::optional<Live::Origen> de)
{
    abierta = Hoja::ninguna;
    fallo = {};
    if (proc.conversion.activa() || proc.aSalvo()) { proc.convertir (f, de); return; }
    preguntar ("Hay correcciones sin guardar", u8 ("No están guardadas junto a su conversión.\nAl convertir otra vez se pierden."), "Convertir", [this, f, de] { proc.convertir (f, de); });
}

//==============================================================================
Editor::DeLive Editor::mirarLive() const
{
    DeLive d { proc.estadoLive(), {}, proc.mensajero.texto(), proc.mensajero.ocupado(), proc.escalaLive() };
    if (d.estado == Live::Estado::listo)
    {
        const auto c = proc.clipLive();
        d.clip = u8 ("«") + juce::String::fromUTF8 (c.name.c_str()) + u8 ("» · ") + minutos (c.end - c.start);
        if (const double b = Live::origen (c).bpm; b > 0) d.clip += u8 (" · ") + bpm (b, 2) + " BPM";
    }
    return d;
}

juce::String Editor::porQueNoClip() const
{
    switch (deLive.estado)
    {
        case Live::Estado::sinSenal:   return u8 ("Pon MASTER LINK en una pista MIDI de tu proyecto de Live para usar el clip que tengas seleccionado");
        case Live::Estado::sinClip:    return u8 ("Selecciona en Live un clip de audio");
        case Live::Estado::esMidi:     return u8 ("El clip seleccionado en Live ya es MIDI. Selecciona uno de audio");
        case Live::Estado::sinArchivo: return u8 ("No se encuentra el archivo de audio del clip seleccionado en Live");
        case Live::Estado::listo:      break;
    }
    return {};
}

void Editor::pedirClip()
{
    deLive = mirarLive();                             // el de ahora mismo, no el de la última mirada
    if (deLive.estado == Live::Estado::listo && ! proc.conversion.activa())
    {
        const auto c = proc.clipLive();
        const auto a = Live::audio (c, Live::carpetaClips());
        if (a.error.isEmpty()) pedirConvertir (a.archivo, Live::origen (c));
        else { abierta = Hoja::ninguna; fallo = a.error; }
    }
    refrescar();
}

void Editor::enviar (bool cuant)
{
    proc.enviarALive (cuant);
    deLive = mirarLive();
    refrescar();
}

void Editor::preguntar (const juce::String& titulo, const juce::String& texto, const juce::String& si, std::function<void()> hacer)
{
    dialogo = std::make_unique<juce::AlertWindow> (titulo, texto, juce::MessageBoxIconType::NoIcon, this);
    dialogo->setLookAndFeel (&estilo);
    dialogo->addButton (si, 1);
    dialogo->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    dialogo->enterModalState (true, juce::ModalCallbackFunction::create ([w = juce::Component::SafePointer<Editor> (this), hacer] (int r)
    {
        if (w == nullptr || w->dialogo == nullptr) return;
        w->dialogo->setVisible (false);
        if (r == 1) hacer();
        w->refrescar();
    }));
}

//==============================================================================
void Editor::verHoja (Hoja h)
{
    abierta = proc.conversion.activa() ? Hoja::ninguna : h;
    fallo = {};
    if (abierta == Hoja::recientes) { proc.guardado(); sesiones.mirar(); }
    if (abierta == Hoja::motor) fichaMotor.mirar (visto != nullptr ? visto->equipo : juce::String());
    if (abierta != Hoja::ninguna) setWantsKeyboardFocus (true);   // para cerrarla con Esc
    if (abierta != Hoja::ninguna && isShowing()) grabKeyboardFocus();
    refrescar();
}

void Editor::abrirSesion (const Sesion& s)
{
    if (proc.conversion.activa()) return;
    if (s.carpeta == proc.carpetaActual()) return verHoja (Hoja::ninguna);   // ya es la que está abierta
    auto abre = [this, s]
    {
        if (proc.abrir (s)) return verHoja (Hoja::ninguna);
        fallo = u8 ("No se puede leer «") + s.audio.getFileName() + u8 ("». Quizá se haya borrado o esté dañada.");
        sesiones.mirar();
        refrescar();
    };
    if (proc.aSalvo()) return abre();
    preguntar ("Hay correcciones sin guardar", u8 ("No están guardadas junto a su conversión.\nAl abrir otra se pierden."), "Abrir", abre);
}

void Editor::pedirBorrar (const Sesion& s)
{
    preguntar (u8 ("¿Mandar «") + s.audio.getFileName() + u8 ("» a la papelera?"), u8 ("Se quitan sus MIDI y sus correcciones (") + Recientes::tamano (s.ocupa) + u8 (").\nSi un proyecto de tu DAW la usa, al abrirlo no la encontrará. Tu audio no se toca."),
               "A la papelera", [this, s] { borrarSesion (s); });
}

void Editor::borrarSesion (const Sesion& s)
{
    fallo = Sesiones::aPapelera (s) ? juce::String() : u8 ("No se ha podido borrar «") + s.audio.getFileName() + u8 ("». Puede que esté abierta en otra pista.");
    sesiones.mirar();
    refrescar();
}

void Editor::ponerTempos()
{
    const double p = bpmVisto = proc.bpmProyecto.load();
    tempo.clear (juce::dontSendNotification);
    tempo.addItem (u8 ("Automático"), tempoAuto);
    if (p > 0) tempo.addItem ("Proyecto (" + bpm (p, 2) + ")", tempoProyecto);
    tempo.addItem (u8 ("Escribirlo…"), tempoEscribir);
    if (proc.tempoManual > 0) tempo.setText ("A mano", juce::dontSendNotification);
    else tempo.setSelectedId (tempoAuto, juce::dontSendNotification);
}

void Editor::menuTempo (int que)
{
    const double v = que == tempoProyecto ? proc.bpmProyecto.load() : 0.0;
    if (que == tempoAuto || v > 0) ajustar ("tempo", [&] { proc.tempoManual = v; });
    else if (que == tempoEscribir) pedirTempo();
    refrescar();
}

void Editor::pedirTexto (const juce::String& titulo, const juce::String& explica, const juce::String& inicial, const juce::String& caracteres, int largo, std::function<void (const juce::String&)> alAceptar)
{
    dialogo = std::make_unique<juce::AlertWindow> (titulo, explica, juce::MessageBoxIconType::NoIcon, this);
    dialogo->setLookAndFeel (&estilo);
    dialogo->addTextEditor ("texto", inicial);
    dialogo->addButton ("Aceptar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialogo->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto* campo = dialogo->getTextEditor ("texto");
    campo->setInputRestrictions (largo, caracteres);
    // Se abre con el campo listo para escribir: JUCE se lo daría al primer botón.
    campo->setExplicitFocusOrder (1);
    for (int i = 0; i < dialogo->getNumButtons(); ++i) dialogo->getButton (i)->setExplicitFocusOrder (i + 2);
    // Intro y Esc los atiende el campo. Si se dejan a los botones, dentro de un DAW se pierden: el botón los reclama, pero no llega a pulsarse.
    campo->setEscapeAndReturnKeysConsumed (true);
    const auto cerrar = [d = juce::Component::SafePointer<juce::AlertWindow> (dialogo.get())] (int r) { if (d != nullptr) d->exitModalState (r); };
    campo->onReturnKey = [cerrar] { cerrar (1); };
    campo->onEscapeKey = [cerrar] { cerrar (0); };
    dialogo->enterModalState (true, juce::ModalCallbackFunction::create ([w = juce::Component::SafePointer<Editor> (this), alAceptar] (int r)
    {
        if (w == nullptr || w->dialogo == nullptr) return;
        const auto t = w->dialogo->getTextEditorContents ("texto");
        w->dialogo->setVisible (false);
        if (r == 1) alAceptar (t);
        w->refrescar();
    }));
}

void Editor::pedirTempo()
{
    pedirTexto ("Tempo del audio", "Escribe los BPM (de 20 a 400)", proc.tempoManual > 0 ? juce::String (proc.tempoManual) : juce::String(), "0123456789.,", 8, [this] (const juce::String& t)
    {
        if (const double v = t.replaceCharacter (',', '.').getDoubleValue(); v >= 20 && v <= 400) ajustar ("tempo", [&] { proc.tempoManual = v; });
    });
}

//==============================================================================
void Editor::cambiarPistas (const Paso& s, const juce::String& aviso)
{
    if (s.vacio() || ! proc.editar (s)) return;
    refrescar();
    apunte = aviso;
    tomarTeclas();
}

void Editor::ajustar (const char* que, const std::function<void()>& f)
{
    if (proc.hacer (u8 (que), f)) tomarTeclas();
    refrescar();
}

void Editor::ponerMezcla (float v, int que)
{
    if (proc.hacer ("mezcla", [&] { proc.mezcla = v; }, que)) tomarTeclas();
    if (que == 0) refrescar();
    for (int i = 0; i < 3; ++i) cual[i].setToggleState (std::abs (v - 0.5f * (float) i) < 0.005f, juce::dontSendNotification);
}

void Editor::tomarTeclas()
{
    setWantsKeyboardFocus (true);
    if (! isShowing() || hasKeyboardFocus (true)) return;
    if (escenario.rollo.editando() && escenario.rollo.isShowing()) escenario.rollo.grabKeyboardFocus(); else grabKeyboardFocus();
}

void Editor::deshacer (bool rehacer)
{
    const auto que = rehacer ? proc.porRehacer() : proc.porDeshacer();
    if (que.isEmpty() || proc.conversion.activa()) return;
    if (rehacer) proc.rehacer(); else proc.deshacer();
    linea.region = proc.escucha.region();
    escenario.regionNueva();
    refrescar();
    apunte = (rehacer ? "Rehecho: " : "Deshecho: ") + que;   // puede ser de algo que ahora no se ve
    tomarTeclas();
}

void Editor::recordarMirada()
{
    if (visto == nullptr || proc.detectado() != origen) return;
    const auto [filas, arriba] = escenario.rollo.ampliacion();
    proc.mirada = { ! escenario.enNotas() ? 0 : escenario.rollo.editando() ? 2 : 1, linea.pista, linea.inicio, linea.visible, filas, arriba, escenario.onda.ampliada(), linea.altura };
}

void Editor::recuperarMirada()
{
    const auto m = proc.mirada;
    if (visto == nullptr || m.vista < 0) return;
    const auto& v = visto->pistas;
    linea.altura = m.ondaAltura;
    verNotas (m.vista > 0, juce::isPositiveAndBelow (m.pista, (int) v.size()) && ! v[(size_t) m.pista].quitada ? m.pista : Linea::unica (*visto));
    if (m.vista == 2) editar (true);
    if (m.visible > 0) linea.poner (m.inicio, m.visible);
    escenario.rollo.ampliar (m.filas, m.arriba);
    if (m.ondaGrande != escenario.onda.ampliada()) escenario.onda.ampliar (m.ondaGrande);
}

void Editor::renombrar (int pista, const juce::String& t)
{
    if (visto != nullptr && pista < (int) visto->pistas.size()) cambiarPistas (Editar::renombrar (*visto, pista, t), {});
}

void Editor::ordenPista (int pista, int orden)
{
    if (visto == nullptr) return;
    const auto& v = visto->pistas;
    const auto nombre = juce::isPositiveAndBelow (pista, (int) v.size()) ? v[(size_t) pista].nombre : juce::String();
    if (orden == MenuPistas::nombre)
        return pedirTexto ("Nombre de la pista", u8 ("Es el que llevará también en el DAW"), nombre, {}, 40, [this, pista] (const juce::String& t) { renombrar (pista, t); });
    if (orden == MenuPistas::deshacer || orden == MenuPistas::rehacer)
        return deshacer (orden == MenuPistas::rehacer);
    int perdidas = 0;
    const auto s = MenuPistas::paso (proc, pista, orden, &perdidas);
    auto aviso = MenuPistas::avisoCurvas (perdidas);
    if (aviso.isNotEmpty()) {}
    else if (orden == MenuPistas::quitar) aviso = MenuPistas::avisoQuitar (proc, pista);
    else if (orden >= MenuPistas::recuperar && orden < MenuPistas::anadir) aviso = u8 ("Vuelve tal como se detectó");
    else if (orden >= MenuPistas::anadir) aviso = u8 ("Pista vacía al final. Ábrela en Editar y haz doble clic para añadir notas");
    cambiarPistas (s, aviso);
}

bool Editor::keyPressed (const juce::KeyPress& k)
{
    if (abierta != Hoja::ninguna && k == juce::KeyPress (juce::KeyPress::escapeKey)) { verHoja (Hoja::ninguna); return true; }
    if (escenario.isVisible() && escenario.enNotas() && escenario.rollo.tecla (k)) return true;
    const auto m = k.getModifiers();
    const auto tecla = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
    if (! m.isCommandDown() || m.isAltDown() || (tecla != 'z' && tecla != 'y') || proc.conversion.activa()) return false;
    if (proc.porDeshacer().isEmpty() && proc.porRehacer().isEmpty()) return false;   // la tecla es para el DAW
    deshacer (tecla == 'y' || m.isShiftDown());
    return true;
}

juce::String Editor::textoOidas() const
{
    const auto& o = proc.loOido();
    if (visto == nullptr || o == Oidas {}) return {};
    const auto& v = visto->pistas;
    const bool solas = ! o.solas.empty();
    juce::StringArray nombres, comparten;
    juce::StringArray claves;
    for (int i : solas ? o.solas : o.mudas) { nombres.add (v[(size_t) i].nombre); for (const auto& k : v[(size_t) i].separadas) if (visto->separadas.contains (k)) claves.addIfNotAlreadyThere (k); }
    auto t = (solas ? "Suena solo: " : "En silencio: ") + nombres.joinIntoString (", ");
    // Lo que se ha oído junto no se puede separar más: se dice con quién va.
    for (int i = 0; i < (int) v.size(); ++i)
        if (! v[(size_t) i].quitada && ! (solas ? o.solas : o.mudas).contains (i))
            for (const auto& k : v[(size_t) i].separadas) if (claves.contains (k) && (solas || o.seOye (i))) comparten.addIfNotAlreadyThere (v[(size_t) i].nombre);
    if (claves.isEmpty()) return t + (solas ? u8 (". El original suena entero: no hay separación de esta pista") : u8 (". Solo se calla su MIDI: no hay separación de esta pista"));
    if (! comparten.isEmpty()) t += (solas ? u8 (". En el original va junto con ") : u8 (". En el original sigue: va junto con ")) + comparten.joinIntoString (", ");
    return t;
}

void Editor::ponerOnda()
{
    juce::String clave, nombre;
    juce::Colour color;
    if (visto != nullptr && ! proc.loOido().solas.empty())
    {
        juce::StringArray claves, nombres;
        for (int i : proc.loOido().solas) for (const auto& k : visto->pistas[(size_t) i].separadas) if (visto->separadas.contains (k)) claves.addIfNotAlreadyThere (k);
        if (claves.size() == 1 && proc.ondaDe (claves[0]) != nullptr)   // de varios no hay una onda conjunta: se queda el original
        {
            clave = claves[0];
            for (int i = 0; i < (int) visto->pistas.size(); ++i)
                if (const auto& p = visto->pistas[(size_t) i]; ! p.quitada && p.separadas.contains (clave)) { if (nombres.isEmpty()) color = linea.colores[(size_t) i]; nombres.add (p.nombre); }
            nombre = nombres.joinIntoString (" y ");
        }
    }
    escenario.onda.ponerInstrumento (clave, nombre, color);
}

void Editor::verNotas (bool si, int pista)
{
    if (pista != -2) linea.pista = pista;
    if (si && linea.pista < 0 && visto != nullptr)
    {
        // Si solo hay batería no existe «todas»: se abre ella.
        const auto& v = visto->pistas;
        const bool melodia = std::any_of (v.begin(), v.end(), [] (const auto& p) { return ! p.bateria && ! p.quitada; });
        if (! melodia && visto->visibles() > 0) linea.pista = (int) (std::find_if (v.begin(), v.end(), [] (const auto& p) { return ! p.quitada; }) - v.begin());
    }
    escenario.verNotas (si);
    refrescar();
}

void Editor::editar (bool si)
{
    si = si && proc.puedeEditar();
    if (si && ! escenario.enNotas()) verNotas (true);
    if (si) setWantsKeyboardFocus (true);
    if (si != escenario.rollo.editando()) escenario.editar (si);
    refrescar();
    if (si && isShowing()) escenario.rollo.grabKeyboardFocus();
}

void Editor::verMidi (Ver v)
{
    ajustar ("qué se ve", [&] { proc.ver = (int) v; });
}

juce::String Editor::avisoBend() const
{
    const int n = visto != nullptr ? notasRecortadas (visto->pistas, proc.bend) : 0;
    if (n == 0) return {};
    int cabe = 0;
    for (int b : rangos) if (cabe == 0 && b > proc.bend && notasRecortadas (visto->pistas, b) == 0) cabe = b;
    return miles (n) + (n == 1 ? " nota no cabe" : " notas no caben") + u8 (" en ±") + juce::String (proc.bend) + (cabe > 0 ? u8 (": con ±") + juce::String (cabe) + u8 (" sí.") : juce::String ("."));
}

void Editor::refrescar()
{
    const bool activa = proc.conversion.activa(), otra = proc.detectado() != origen;
    if (std::exchange (cambiosVistos, proc.cambios) != proc.cambios) { apunte = {}; proc.mensajero.olvidar(); }   // lo enviado ya no es lo que se ve
    deLive = mirarLive();
    if (const auto r = proc.resultado(); ! otra)
    {
        if (r != visto) { visto = r; linea.corregido (proc.edicion()); escenario.corregido(); }
    }
    else
    {
        visto = r;
        origen = proc.detectado();
        fallo = {};
        linea.nuevo (r.get());
        linea.region = proc.escucha.region();
        proc.picos.empezar();
        ondaVista = -1.0f;
        apunte = {};
        escenario.nuevoResultado();
        escenario.verNotas (r != nullptr && r->visibles() == 1);   // con un solo instrumento, las notas ocupan todo
    }
    {
        juce::StringArray nombres;
        if (visto != nullptr) for (const auto& p : visto->pistas) nombres.add (p.quitada ? juce::String() : p.nombre);
        if (nombres != nombresVistos)
        {
            nombresVistos = nombres;
            pistaVista.clear (juce::dontSendNotification);
            pistaVista.addItem ("Todas las pistas", 1);
            for (int i = 0; i < nombres.size(); ++i) if (! visto->pistas[(size_t) i].quitada) pistaVista.addItem (nombres[i], i + 2);
        }
    }
    escenario.pistas.refrescarOidas();
    ponerOnda();
    if (proc.ultimoAudio != audioVisto || (detalleAudio.isEmpty() && visto != nullptr))
    {
        audioVisto = proc.ultimoAudio;
        detalleAudio = {};
        juce::AudioFormatManager f;
        f.registerBasicFormats();
        if (const std::unique_ptr<juce::AudioFormatReader> l { f.createReaderFor (audioVisto) }; l != nullptr && l->sampleRate > 0)
            detalleAudio = minutos ((double) l->lengthInSamples / l->sampleRate) + u8 (" · ") + (l->numChannels == 1 ? "mono" : u8 ("estéreo")) + u8 (" · ") + bpm (l->sampleRate / 1000.0, 1) + " kHz";
        else if (visto != nullptr) detalleAudio = minutos (visto->duracion);
    }
    const bool hay = visto != nullptr && ! activa, notas = escenario.enNotas();
    for (int i = 0; i < (int) std::size (modos); ++i)
        if (proc.modo == modos[i].first) modo.setSelectedId (i + 1, juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> { &modo, &abrir, &tempo, &bends[0], &bends[1], &bends[2], &bends[3] }) c->setEnabled (! activa);
    convertir.setButtonText (activa ? "Cancelar" : "Convertir");
    convertir.setEnabled (activa || proc.ultimoAudio.existsAsFile());
    convertir.setToggleState (convertir.isEnabled(), juce::dontSendNotification);
    convertir.setTooltip (activa ? u8 ("Deja la conversión a medias") : convertir.isEnabled() ? u8 ("Convierte este audio otra vez, con lo que hayas cambiado en «Qué suena»")
                          : visto != nullptr ? u8 ("El audio de esta conversión ya no está donde estaba. Ábrelo para volver a convertirlo") : u8 ("Abre antes un audio"));
    const auto c = activa ? Theme::warning : Theme::accent;
    convertir.setColour (juce::TextButton::buttonOnColourId, c.withAlpha (0.2f));
    convertir.setColour (juce::TextButton::textColourOnId, c);

    if (activa) abierta = Hoja::ninguna;
    const bool vista = hay && abierta == Hoja::ninguna;
    for (auto* k : std::initializer_list<juce::Component*> { &escenario, &pestanas[0], &pestanas[1], &pestanas[2], &puntos[0], &seguir, &menos, &mas, &todo }) k->setVisible (vista);
    pistaVista.setVisible (vista && notas && visto->visibles() > 1);
    if (pistaVista.isVisible()) pistaVista.setSelectedId (linea.pista + 2, juce::dontSendNotification);
    verComo.setVisible (vista && notas && ! escenario.rollo.editando());
    verComo.changeItemText (1, hay && proc.edicion().hayCambios() ? "Con tus cambios" : "Lo detectado");
    verComo.setItemEnabled (3, proc.puedeCuantizar());
    linea.seguir = proc.seguir;
    seguir.setToggleState (proc.seguir, juce::dontSendNotification);
    linea.ver = escenario.rollo.editando() || (proc.ver == (int) Ver::cuantizado && ! proc.puedeCuantizar()) ? Ver::detectado : (Ver) proc.ver;   // se corrige sobre lo detectado
    verComo.setSelectedId ((int) linea.ver + 1, juce::dontSendNotification);
    if (const Ajuste ahora { proc.bend, proc.tempoManual, proc.cuantizacion(), linea.ver }; ! (ahora == ajusteVisto))
    {
        ajusteVisto = ahora;
        if (visto != nullptr) { escenario.rollo.exportado(); escenario.refrescar(); }   // los compases también cambian de sitio
    }
    convirtiendo.setVisible (activa);
    const bool inicio = visto == nullptr && ! activa && abierta == Hoja::ninguna, fallida = inicio && proc.conversion.error().isNotEmpty();
    recientes.poner (visto != nullptr ? proc.carpetaActual() : juce::File());
    conRecientes = inicio && recientes.cuantas() > 0;
    recientes.setVisible (conRecientes || abierta == Hoja::recientes);
    recientes.setBounds (abierta == Hoja::recientes ? R (250, 110, 700, 494) : R (250, 326, 700, 278));
    fichaMotor.setVisible (abierta == Hoja::motor);
    volver.setVisible (abierta != Hoja::ninguna);
    verRecientes.setVisible (! inicio && ! activa);        // en la de inicio ya está la lista
    verRecientes.setToggleState (abierta == Hoja::recientes, juce::dontSendNotification);
    abrirGrande.setVisible (inicio);
    const bool puede = proc.ultimoAudio.existsAsFile();
    abrirGrande.setButtonText (fallida && puede ? juce::String ("Reintentar") : inicio && puede && proc.falta() != juce::File() ? juce::String ("Convertir otra vez") : u8 ("Abrir audio…"));
    verDetalle.setVisible (fallida && Conversion::diario().existsAsFile());
    clipGrande.setVisible (inicio);
    {
        const int altura = conRecientes ? 277 : 398;
        int x = verDetalle.isVisible() ? 390 : 462;
        for (auto* b : { &abrirGrande, &verDetalle, &clipGrande }) if (b->isVisible()) { b->setTopLeftPosition (x, altura); x += 144; }
        for (auto* b : { &clip, &clipGrande })
        {
            b->setEnabled (! activa && deLive.estado == Live::Estado::listo);
            b->setToggleState (b->isEnabled(), juce::dontSendNotification);
            b->setTooltip (activa ? u8 ("Espera a que termine la conversión") : deLive.estado == Live::Estado::listo ? u8 ("Convierte el clip seleccionado en Live, solo el trozo que usa: ") + deLive.clip : porQueNoClip() + (deLive.estado == Live::Estado::sinSenal ? u8 (". Se instala con WAVIDI: búscalo en el navegador de Live") : juce::String()));
        }
    }
    pestanas[0].setToggleState (! notas, juce::dontSendNotification);
    const bool edita = escenario.rollo.editando();
    pestanas[1].setToggleState (notas && ! edita, juce::dontSendNotification);
    pestanas[2].setToggleState (edita, juce::dontSendNotification);
    pestanas[2].setEnabled (hay && proc.puedeEditar());
    if (hay) pestanas[2].setTooltip (proc.puedeEditar() ? u8 ("Corrige las notas. Lo detectado se conserva: siempre puedes volver") : u8 ("Esta conversión es de una versión anterior. Pulsa Convertir para poder corregirla"));
    division.setSelectedId (1 + (int) (std::find (std::begin (Exportador::divisiones), std::end (Exportador::divisiones), proc.cuantizacion().division) - std::begin (Exportador::divisiones)), juce::dontSendNotification);
    ajuste.poner (juce::roundToInt (proc.cuantizacion().fuerza * 100.0));
    for (auto* k : std::initializer_list<juce::Component*> { &division, &ajuste }) k->setEnabled (hay && proc.puedeCuantizar() && proc.rejilla().completa());

    ponerTempos();
    {
        const auto& t = proc.tonalidad();
        aLive.setVisible (hay && t.escala.hay() && conLive());
        const bool ya = deLive.escala == t.escala;
        aLive.setEnabled (aLive.isVisible() && ! ya && ! deLive.ocupado && deLive.estado != Live::Estado::sinSenal);
        aLive.setToggleState (aLive.isEnabled(), juce::dontSendNotification);
        aLive.setTooltip (ya ? u8 ("Live ya está en ") + t.escala.nombre() : u8 ("Pone ") + t.escala.nombre() + u8 (" como escala del proyecto de Live. La calcula WAVIDI de las notas convertidas")
                             + (t.clara ? juce::String (".") : u8 (". No está clara: compruébala de oído.")) + (proc.transporte() != 0 ? u8 (" Cuenta el transporte del clip.") : juce::String()));
    }
    for (int i = 0; i < 4; ++i) bends[i].setToggleState (proc.bend == rangos[i], juce::dontSendNotification);

    tocar.setEnabled (hay && proc.escucha.hay());
    tocar.sonando (proc.escucha.sonando());
    quitar.setVisible (hay && ! linea.region.isEmpty());
    if (quitar.isVisible()) quitar.setButtonText (minutos (linea.region.getStart(), 2) + u8 (" – ") + minutos (linea.region.getEnd(), 2) + u8 ("   ×"));
    mezcla.setValue (proc.mezcla.load(), juce::dontSendNotification);
    mezcla.setEnabled (hay);
    for (int i = 0; i < 3; ++i) { cual[i].setEnabled (hay); cual[i].setToggleState (hay && std::abs (proc.mezcla.load() - 0.5f * (float) i) < 0.005f, juce::dontSendNotification); }
    igualar.setEnabled (hay);
    igualar.setToggleState (proc.escucha.igualando(), juce::dontSendNotification);
    const int n = hay ? visto->visibles() : 0;
    const auto cuantas = n > 1 ? juce::String (n) + u8 (" pistas · ") : juce::String();
    fiel.detalle (n > 1 ? cuantas + "tiempos reales" : u8 ("Tiempos y dinámica reales"));
    cuantizado.detalle (n > 1 ? cuantas + "en la rejilla" : juce::String ("Ajustado a la rejilla"));
    fiel.setEnabled (hay); cuantizado.setEnabled (hay && proc.puedeCuantizar());
    {
        const bool live = hay && conLive(), puedeEnviar = live && deLive.estado != Live::Estado::sinSenal && ! deLive.ocupado;
        const juce::String destino = n > 1 ? u8 (" Crea una pista nueva por instrumento, en la vista Session.") : u8 (" Va a la pista MIDI seleccionada, o a una nueva, en la vista Session.");
        const auto sinBend = u8 (" El pitch bend no viaja así: para llevarlo, arrastra el MIDI.");
        enviarFiel.setVisible (live); enviarCuant.setVisible (live);
        enviarFiel.setEnabled (puedeEnviar); enviarCuant.setEnabled (puedeEnviar && proc.puedeCuantizar());
        for (auto* b : { &enviarFiel, &enviarCuant }) b->setToggleState (b->isEnabled(), juce::dontSendNotification);
        enviarFiel.setTooltip (u8 ("Crea en Live clips con los tiempos y la fuerza reales.") + destino + sinBend);
        enviarCuant.setTooltip (u8 ("Crea en Live clips con las notas ajustadas al compás.") + destino + sinBend);
        const auto donde = live && n > 1 ? u8 (". En Live, suéltalo en el hueco vacío a la altura de los clips, no en una pista de audio") : juce::String();
        fiel.setTooltip (u8 ("Arrástralo al DAW: se escribe al tempo de tu proyecto, así coincide con el audio. Un clic lo guarda donde quieras") + donde);
        cuantizado.setTooltip (u8 ("Arrástralo al DAW: las notas quedan ajustadas al compás. Un clic lo guarda donde quieras") + donde);
    }
    for (auto* f : { &fichaFiel, &fichaCuant }) f->setVisible (vista && notas && n > 1 && linea.pista >= 0);
    fichaCuant.setEnabled (cuantizado.isEnabled());
    verComo.setTopLeftPosition (fichaFiel.isVisible() ? 618 : pistaVista.isVisible() ? 462 : 296, 62);
    const auto porDeshacer = activa ? juce::String() : proc.porDeshacer(), porRehacer = activa ? juce::String() : proc.porRehacer();
    atras.setEnabled (porDeshacer.isNotEmpty()); adelante.setEnabled (porRehacer.isNotEmpty());
    atras.setTooltip ((porDeshacer.isEmpty() ? juce::String ("No hay nada que deshacer") : "Deshacer: " + porDeshacer) + u8 (" (Ctrl+Z)"));
    adelante.setTooltip ((porRehacer.isEmpty() ? juce::String ("No hay nada que rehacer") : "Rehacer: " + porRehacer) + u8 (" (Ctrl+Y)"));
    escenario.barra.alDia();
    lienzo.repaint();
    if (otra) recuperarMirada();
}

void Editor::timerCallback()
{
    const bool activa = proc.conversion.activa();
    const bool suena = proc.escucha.sonando();
    if (const int ms = suena ? 16 : 33; ms != getTimerInterval()) startTimer (ms);   // sonando, el cursor va a 60 por segundo
    if (cargasVistas != proc.cargas)   // el DAW ha puesto otro estado, quizá de esta misma conversión
    {
        cargasVistas = proc.cargas;
        linea.region = proc.escucha.region();
        escenario.repaint();
        refrescar();
    }
    if (proc.cambios != cambiosVistos && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
    {
        linea.region = proc.escucha.region();
        escenario.regionNueva();
        refrescar();
    }
    if (activa != estabaActiva || proc.resultado() != visto || proc.ultimoAudio != audioVisto || tocar.estaSonando() != suena)
        refrescar();
    if (proc.bpmProyecto.load() != bpmVisto && ! tempo.isPopupActive()) ponerTempos();   // ha cambiado en el DAW con la ventana abierta
    if (const auto ya = juce::Time::getMillisecondCounter(); ya - liveMirado > 150) { liveMirado = ya; if (! (mirarLive() == deLive)) refrescar(); }
    if (activa) convirtiendo.latido();
    estabaActiva = activa;
    if (const int r = sesiones.version(); r != sesionesVistas) { sesionesVistas = r; refrescar(); }
    if (const int o = proc.leerOndas(); o != ondasVistas) { ondasVistas = o; ponerOnda(); escenario.pistas.repaint(); }
    if (const bool v = isShowing(); v != seVeia)
    {
        seVeia = v;   // al volver a la ventana, las teclas siguen siendo de las notas
        if (v && escenario.rollo.editando() && escenario.rollo.isShowing()) escenario.rollo.grabKeyboardFocus();
    }
    if (const float h = proc.picos.hecho(); h != ondaVista && visto != nullptr) { ondaVista = h; escenario.ondaNueva(); }
    const double s = proc.escucha.posicion();
    escenario.posicion (s, suena);
    recordarMirada();
    bool cambia = false;
    for (int c = 0; c < 2; ++c)
    {
        const float nuevo = juce::jmax (proc.nivel[c].exchange (0.0f), nivel[c] * (suena ? 0.905f : 0.82f));
        cambia = cambia || std::abs (nuevo - nivel[c]) > 1.0e-4f;
        nivel[c] = nuevo < 1.0e-3f ? 0.0f : nuevo;
    }
    if (cambia) lienzo.repaint (zonaMedidores.expanded (2));
    if ((int) s != segundoVisto) { segundoVisto = (int) s; lienzo.repaint (zonaEscucha.withTrimmedLeft (60).withHeight (76)); }
}

//==============================================================================
juce::File Editor::guiaPdf (bool completa)
{
    const juce::String n = completa ? "WAVIDI-Guia-completa.pdf" : "WAVIDI-Guia-rapida.pdf";
    const auto aqui = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    for (const auto& c : { aqui.getSiblingFile ("Resources"), aqui.getChildFile ("Manual"), Conversion::raiz().getChildFile ("Manual"), Conversion::raiz().getChildFile ("docs/manual") })   // dentro del VST3, junto al programa suelto y al desarrollar
        if (const auto f = c.getChildFile (n); f.existsAsFile()) return f;
    return {};
}

void Editor::menuAyuda()
{
    if (ayuda.isRunning()) { ayuda.stop(); lienzo.repaint(); return; }
    static const char* secciones[] { "Abrir y convertir", "Pistas y notas", "Corregir notas", "Tempo y afinación", "Escucha", "Llevar al DAW" };
    juce::PopupMenu m, t;
    m.setLookAndFeel (&estilo);
    m.addItem (1, "Visita guiada");
    m.addSectionHeader (u8 ("Ayuda de cada sección"));
    for (int i = 0; i < numSecciones; ++i) m.addItem (10 + i, u8 (secciones[i]));
    m.addSeparator();
    m.addItem (4, u8 ("Guía rápida (PDF)"), guiaPdf (false) != juce::File());
    m.addItem (5, u8 ("Guía completa (PDF)"), guiaPdf (true) != juce::File());
    for (int z : { 75, 100, 125, 150, 200 }) t.addItem (100 + z, juce::String (z) + " %", baseAncho * z / 100 <= anchoMaximo (areaPantalla()), std::abs (getWidth() - baseAncho * z / 100) < 3);
    m.addSeparator();
    m.addItem (3, u8 ("Motor y modelos…"), ! proc.conversion.activa());
    m.addSubMenu (u8 ("Tamaño de la ventana"), t);
    m.addItem (2, u8 ("WAVIDI ") + JucePlugin_VersionString, false);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (ayudaBoton), [w = juce::Component::SafePointer<Editor> (this)] (int r)
    {
        if (w == nullptr) return;
        if (r == 1) w->visita();
        else if (r == 3) w->verHoja (Hoja::motor);
        else if (r == 4 || r == 5) guiaPdf (r == 5).startAsProcess();
        else if (r >= 100) w->setSize (baseAncho * (r - 100) / 100, baseAlto * (r - 100) / 100);
        else if (r >= 10) w->guiaDe (r - 10);
    });
}

void Editor::visita()
{
    if (abierta != Hoja::ninguna) verHoja (Hoja::ninguna);
    std::vector<Guide::Step> t;
    for (int s = 0; s < numSecciones; ++s) if (s != secEditar || escenario.isVisible()) for (auto& p : pasos (s)) t.push_back (std::move (p));
    ayuda.start (std::move (t), "Visita", Theme::accent);
    lienzo.repaint();
}

void Editor::guiaDe (int s)
{
    if (abierta != Hoja::ninguna) verHoja (Hoja::ninguna);
    if (s == secEditar && ! escenario.rollo.editando()) editar (true);   // para explicar los botones hay que verlos
    static const juce::Colour c[] { Theme::accent, Theme::accent, Theme::accent, Theme::accent2, Theme::good, Theme::accent };
    ayuda.start (pasos (s), "Ayuda", c[juce::jlimit (0, numSecciones - 1, s)]);
    lienzo.repaint();
}

std::vector<Guide::Step> Editor::pasos (int s)
{
    auto zona = [] (R r) { return [r] { return r; }; };
    auto paso = [] (const char* titulo, const char* texto, std::function<R()> donde, const char* accion = "", const char* truco = "")
        { return Guide::Step { u8 (titulo), u8 (texto), std::move (donde), u8 (accion), u8 (truco), {} }; };
    const bool hay = escenario.isVisible(), convirtiendose = proc.conversion.activa();
    auto zonaNotas = [this] { const auto z = (escenario.enNotas() ? escenario.rollo.getBounds() : escenario.pistas.getBounds()) + escenario.getPosition(); return z.withBottom (juce::jmin (z.getBottom(), 485)); };   // debajo va la explicación
    auto zonaOnda = [this] { return escenario.onda.getBounds() + escenario.getPosition(); };
    switch (s)
    {
        case secCabecera: return {
            paso ("TU AUDIO", "Abre un archivo o suéltalo en cualquier parte de la ventana. Al soltarlo, la conversión empieza sola.", zona (zonaArchivo)),
            paso ("CLIP DE LIVE", "Convierte el clip de audio que tengas seleccionado en Ableton Live, solo el trozo que usa y con su tempo.", [this] { return clip.getBounds(); }, "Pon antes MASTER LINK en una pista MIDI del proyecto. Se instala con WAVIDI: búscalo en el navegador de Live.",
                  "Si está apagado, deja el ratón encima: te dice qué falta."),
            paso ("QUÉ SUENA", "Dile qué hay en el audio. En Automático lo decide WAVIDI. Si es un solo instrumento, elígelo: usa directamente su especialista y acierta más.", zona ({ 712, 10, 246, 34 }), "",
                  "Canción completa separa los instrumentos y da una pista de cada uno."),
            paso ("CONVERTIR", "Vuelve a convertir el mismo audio con lo que hayas cambiado. Mientras trabaja, este botón cancela.", zona ({ 966, 12, 112, 30 }), "", "La primera vez no sabe cuánto va a tardar. Después lo calcula con lo que tardaron las anteriores en tu ordenador."),
            paso ("RECIENTES", "Tus conversiones anteriores siguen aquí, cada una con lo que corregiste en ella. Un clic la abre tal como la dejaste.", [this] { return conRecientes ? recientes.getBounds() : verRecientes.isVisible() ? verRecientes.getBounds() : R (zonaArchivo); },
                  conRecientes ? "" : "Pulsa el reloj, junto a Abrir audio.", "Tus correcciones se guardan solas. El aspa manda la conversión a la papelera; tu audio no se toca."),
            paso ("DESHACER", "Las dos flechas deshacen y rehacen cualquier cambio: notas, pistas, tempo, mezcla, región… Deja el ratón encima y verás cuál toca.", zona (R (1088, 10, 68, 34)), "También con Ctrl+Z y Ctrl+Y en esta ventana.",
                  "Todo se guarda con el proyecto de tu DAW. El deshacer del DAW es aparte: no toca lo que cambias aquí.") };
        case secVista:
            if (convirtiendose) return { paso ("LA CONVERSIÓN", "Cada paso, con el modelo que lo hace y lo que ha encontrado. Los pasos aparecen cuando se sabe qué instrumentos suenan de verdad.", zona (zonaTodo), "", "Puedes seguir usando tu DAW: WAVIDI trabaja aparte.") };
            if (! hay) return { paso ("LAS NOTAS", "Cuando termine la conversión, aquí verás una fila por instrumento. Con un solo instrumento se abre directamente el piano roll.", zona (zonaTodo)) };
            return {
                paso ("PISTAS Y NOTAS", "Pistas enseña una fila por instrumento, cada uno con su color. Notas es el piano roll, de todas a la vez o de una sola.", zona ({ 12, 62, 166, 24 }), "Pulsa el nombre de una fila para abrirla en Notas."),
                paso ("CADA PISTA", "En Pistas, S deja sonar solo ese instrumento y M lo calla, en el original y en el MIDI a la vez. Los tres puntos sirven para cambiarle el nombre o el instrumento, unirla con otra o quitarla.", [this] { return escenario.enNotas() ? pestanas[0].getBounds() : escenario.pistas.getBounds().withHeight (juce::jmin (150, escenario.pistas.getHeight())) + escenario.getPosition(); }, "Con Ctrl y S escuchas varias.",
                      "S y M son solo para escuchar: no cambian los MIDI. Quitar una pista sí la quita de los MIDI. Se puede recuperar tal como se detectó, o deshacer con Ctrl+Z."),
                paso ("EL AUDIO ORIGINAL", "Esta es la onda real de tu audio, justo encima de sus notas. Arrastra sobre ella para marcar una región: se escuchará en bucle.", zonaOnda, "Pulsa a la izquierda de la onda para verla más grande.",
                      "Con Ctrl, la región encaja en los pulsos. Dos clics dentro la ponen a pantalla completa."),
                paso ("LA AFINACIÓN", "En la voz, el saxo y el bajo, la línea sobre cada nota es la afinación real que ha medido WAVIDI: en azul, el vibrato; en naranja, cuando se desliza. Pasa el ratón por una nota para ver sus datos.", zonaNotas, "Alt y la rueda amplían a lo alto, para ver los cents.",
                      "Con el selector de arriba ves lo que lleva dentro cada MIDI. En el cuantizado las notas salen a tono fijo."),
                paso ("MOVERTE", escenario.rollo.editando()
                          ? "La rueda acerca y aleja donde está el ratón, hasta ver cada muestra. Para desplazarte, arrastra con el botón central o usa Mayús y la rueda. La franja de arriba es el audio entero."
                          : "La rueda acerca y aleja donde está el ratón, hasta ver cada muestra. Arrastra sobre las notas para desplazarte y pulsa en un punto para escuchar desde ahí. La franja de arriba es el audio entero.", zona (zonaVista), "",
                      "Los números de arriba son compases. Si el audio no tiene pulso claro, o si te acercas mucho, son minutos y segundos.") };
        case secEditar:
        {
            if (! hay) return { paso ("CORREGIR NOTAS", "Cuando termine la conversión, en Editar podrás mover, alargar, borrar y añadir notas, y cambiar su afinación.", zona (zonaTodo)) };
            auto zonaBarra = [this] { return escenario.barra.getBounds() + escenario.getPosition(); };
            std::vector<Guide::Step> v { paso ("CORREGIR NOTAS", "En Editar cambias lo que no haya salido bien. Lo que oyes y los dos MIDI llevan tus cambios al momento, y se guardan con el proyecto.", zona ({ 184, 62, 80, 24 }), "",
                                               "Lo que detectó WAVIDI no se pierde: en Más puedes volver a ello, en unas notas o en todas.") };
            if (! escenario.rollo.editando()) return v;
            v.push_back (paso ("CON EL RATÓN", "Arrastra una nota para moverla, o uno de sus extremos para alargarla. Doble clic en un hueco añade otra. Arrastrando desde un hueco eliges varias.", zonaNotas, "Con Ctrl, encaja en la rejilla. Supr borra y Ctrl+Z deshace.",
                               "Con Alt cambias la nota escrita sin mover la afinación que se oye."));
            v.push_back (paso ("LA AFINACIÓN", "Curva dibuja la afinación encima de una nota. Cents la afina entera. Expresión aumenta el vibrato o lo quita: al 0 % queda recta.", zonaBarra, "Los números se cambian arrastrando sobre ellos.",
                               "Solo donde una nota suena sola: el pitch bend mueve a la vez todas las que suenan en su pista."));
            v.push_back (paso ("LO QUE SOBRA", "Dudosas elige las notas muy cortas o muy flojas, que suelen ser errores. Ajusta los dos límites, revísalas y pulsa Borrar.", zonaBarra, "", "¿Unas notas son de otro instrumento? Elígelas y, en Más, pásalas a su pista."));
            v.push_back (paso ("LA ESCALA DE LIVE", "Escala marca en rojo las notas que no están en la escala de tu proyecto de Live, y Llevar a la escala mueve las elegidas a la más cercana. Que estén fuera no quiere decir que estén mal: muchas son de paso.", zonaBarra, "Quita con Mayús y clic las que quieras dejar como están.",
                               "Hace falta MASTER LINK en el proyecto y la escala de Live encendida."));
            return v;
        }
        case secTempo: return {
            paso ("TEMPO", "WAVIDI detecta el tempo del audio. Si se equivoca, escríbelo tú o usa el del proyecto. El cambio se ve al momento, sin volver a convertir.", zona (R (zonaTempo).withTrimmedBottom (44)), "",
                  "Solo afecta al MIDI cuantizado y a los compases: el fiel conserva los tiempos reales."),
            paso ("LA TONALIDAD", "Junto al título, la que mejor encaja con las notas. Entre interrogaciones, si no está clara. A Live la pone como escala del proyecto.", zona (R (zonaTempo).withHeight (32)), "",
                  "A Live sale con MASTER LINK en el proyecto. Los demás plugins que siguen la escala de Live cambian con ella."),
            paso ("PITCH BEND", "Es el rango con el que se guardan los vibratos y las notas que se deslizan. Tiene que ser el mismo que en tu instrumento.", zona (R (zonaTempo).withTrimmedTop (100)), "", "Déjalo en ±2 si no lo has cambiado en tu sinte. Si alguna nota se desliza más de lo que cabe, aquí te lo dice.") };
        case secEscucha: return { paso ("ESCUCHA", "Compara el original con el MIDI antes de llevártelo. Los tres botones saltan de uno a otro sin perder el sitio, y el deslizador los mezcla. Si has marcado una región, se repite sin parar.", zona (zonaEscucha), "Deja sonar una región y ve cambiando entre Original y MIDI.",
                                        "Igualar volumen hace que los dos suenen igual de fuerte, para no confundir más alto con mejor. El MIDI suena con un sonido sencillo: en tu DAW sonará con tus instrumentos.") };
        default: return { paso ("LLEVAR AL DAW", "Arrastra un MIDI a tu proyecto. El fiel guarda los tiempos y la fuerza reales, al tempo que tenga tu proyecto. El cuantizado ajusta las notas a la rejilla.", zona (zonaLlevar), "Un clic lo guarda donde elijas.",
                                "Estos dos llevan todas las pistas. En Live, suéltalos en el hueco vacío a la altura de los clips: más abajo, junto al mezclador, no los admite, y en una pista de audio los descarta. Para una sola, arrastra las fichas de su fila. Con MASTER LINK, el archivo lleva también el nombre de la canción y de la sección."),
                          paso ("ENVIAR A LIVE", "Con MASTER LINK en tu proyecto de Live, aquí salen dos botones que crean los clips MIDI sin arrastrar: una pista nueva por instrumento o, si solo hay uno, en la pista MIDI seleccionada. Van a la vista Session.", [this] { return enviarFiel.isVisible() ? enviarFiel.getBounds().getUnion (enviarCuant.getBounds()) : R (zonaLlevar); }, "",
                                "El pitch bend no viaja así. Si lo necesitas, arrastra el MIDI."),
                          paso ("LA REJILLA", "Elige a qué figura se ajustan las notas del cuantizado, y cuánto se acercan: al 100 % caen justo encima, y con menos conservan parte de su sitio.", [this] { return division.getBounds().getUnion (ajuste.getBounds()); }, "",
                                "En automática, WAVIDI decide pulso a pulso entre semicorcheas y tresillos.") };
    }
}
