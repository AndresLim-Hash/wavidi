#include "Editor.h"

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

// Paleta de la familia (la misma que ReAnima, apeSCape y VocalChief).
const juce::Colour fondo { 0xff0c0e12 }, panel { 0xff151820 }, borde { 0xff2b313d }, pozo { 0xff08090c };
const juce::Colour texto { 0xffe6eaf1 }, tenue { 0xff8b94a6 }, acento { 0xff3fc8ff }, peligro { 0xffff4d4d }, ambar { 0xffffd257 };

juce::Colour colorPista (int i)
{
    static const juce::uint32 c[] { 0xff3fc8ff, 0xff7be08a, 0xffff9a3c, 0xffb79bff, 0xffff86b4, 0xffffd257, 0xffc3cddd };
    return juce::Colour (c[(size_t) i % std::size (c)]);
}

juce::Font letra (float t, bool negrita = false)
{
    return juce::FontOptions ("Segoe UI", t, negrita ? juce::Font::bold : juce::Font::plain);
}

const std::pair<const char*, const char*> modos[] {
    { "auto", "Automático" }, { "cancion", "Canción completa" }, { "voz", "Voz" }, { "piano", "Piano" },
    { "guitarra", "Guitarra" }, { "bajo", "Bajo" }, { "saxo", "Saxo" }, { "bateria", "Batería" }, { "otro", "Otros instrumentos" } };

const char* extensiones = "*.wav;*.mp3;*.flac;*.aif;*.aiff;*.ogg;*.opus;*.m4a;*.aac;*.wma";

juce::String minutos (double s) { return juce::String ((int) s / 60) + ":" + juce::String ((int) s % 60).paddedLeft ('0', 2); }
}

//==============================================================================
void Rollo::nuevoResultado()
{
    grave = 127; agudo = 0;
    if (const auto r = proc.resultado())
    {
        for (const auto& p : r->pistas)
            for (const auto& n : p.notas)
                { grave = juce::jmin (grave, n.tono); agudo = juce::jmax (agudo, n.tono); }
        visible = juce::jlimit (1.0, 20.0, r->duracion);
    }
    if (agudo < grave) { grave = 48; agudo = 72; }
    grave = juce::jmax (0, grave - 2);
    agudo = juce::jmin (127, juce::jmax (agudo + 2, grave + 23));
    inicio = cursor = 0;
    repaint();
}

float Rollo::x (double s) const { return (float) teclas + (float) ((s - inicio) / visible * (getWidth() - teclas)); }
double Rollo::segundo (float px) const { return inicio + (px - teclas) / juce::jmax (1, getWidth() - teclas) * visible; }

void Rollo::limitar()
{
    const auto r = proc.resultado();
    const double d = r ? r->duracion : 10.0;
    visible = juce::jlimit (juce::jmin (0.5, d), juce::jmax (0.5, d), visible);
    inicio = juce::jlimit (0.0, juce::jmax (0.0, d - visible), inicio);
}

void Rollo::paint (juce::Graphics& g)
{
    g.fillAll (pozo);
    const int filas = agudo - grave + 1;
    const float h = (float) getHeight() / (float) filas;
    auto y = [&] (int tono) { return (float) (agudo - tono) * h; };
    for (int t = grave; t <= agudo; ++t)
    {
        const bool negra = juce::MidiMessage::isMidiNoteBlack (t);
        if (negra) { g.setColour (juce::Colours::white.withAlpha (0.025f)); g.fillRect ((float) teclas, y (t), (float) getWidth(), h); }
        g.setColour (negra ? juce::Colour (0xff1c2029) : juce::Colour (0xffc3cddd));
        g.fillRect (0.0f, y (t), (float) teclas - 3.0f, juce::jmax (1.0f, h - 0.6f));
        if (t % 12 == 0)
        {
            g.setColour (borde); g.fillRect ((float) teclas, y (t) + h - 0.5f, (float) getWidth(), 1.0f);
            g.setColour (juce::Colour (0xff151820)); g.setFont (letra (9.5f, true));
            g.drawText (juce::MidiMessage::getMidiNoteName (t, true, true, 4), 2, (int) (y (t) + h * 0.5f) - 6, teclas - 8, 12, juce::Justification::centredRight);
        }
    }
    const auto r = proc.resultado();
    if (r == nullptr)
        return;

    juce::Graphics::ScopedSaveState guardar (g);
    g.reduceClipRegion (teclas, 0, getWidth() - teclas, getHeight());
    const double paso = visible > 60 ? 10 : visible > 25 ? 5 : visible > 8 ? 1 : 0.5;
    g.setFont (letra (10.0f));
    for (double s = std::ceil (inicio / paso) * paso; s < inicio + visible; s += paso)
    {
        g.setColour (borde.withAlpha (0.6f)); g.fillRect (x (s), 0.0f, 1.0f, (float) getHeight());
        if (std::abs (s - std::round (s)) < 1e-6) { g.setColour (tenue); g.drawText (minutos (s), (int) x (s) + 4, 2, 40, 12, juce::Justification::centredLeft); }
    }
    for (size_t i = 0; i < r->pistas.size(); ++i)
        for (const auto& n : r->pistas[i].notas)
        {
            if (n.fin < inicio || n.inicio > inicio + visible) continue;
            const float a = x (n.inicio), ancho = juce::jmax (2.0f, x (n.fin) - a - 0.5f);
            const juce::Rectangle<float> caja (a, y (n.tono) + 0.5f, ancho, juce::jmax (2.0f, h - 1.0f));
            g.setColour (colorPista ((int) i).withAlpha (0.35f + 0.65f * (float) n.vel / 127.0f));
            g.fillRoundedRectangle (caja, juce::jmin (2.0f, h * 0.3f));
        }
    g.setColour (texto);
    g.fillRect (x (cursor), 0.0f, 1.5f, (float) getHeight());
}

void Rollo::mouseDown (const juce::MouseEvent&) { inicioAlPulsar = inicio; }

void Rollo::mouseDrag (const juce::MouseEvent& e)
{
    if (! e.mouseWasDraggedSinceMouseDown()) return;
    inicio = inicioAlPulsar - e.getDistanceFromDragStartX() / (double) juce::jmax (1, getWidth() - teclas) * visible;
    limitar();
    repaint();
}

void Rollo::mouseUp (const juce::MouseEvent& e)
{
    const auto r = proc.resultado();
    if (r == nullptr || e.mouseWasDraggedSinceMouseDown()) return;
    cursor = juce::jlimit (0.0, r->duracion, segundo (e.position.x));
    proc.transporte.setPosition (cursor);
    repaint();
}

void Rollo::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (w.deltaX != 0.0f || e.mods.isShiftDown())
        inicio -= (w.deltaX != 0.0f ? w.deltaX : w.deltaY) * visible * 0.5;
    else
    {
        const double s = segundo (e.position.x), antes = visible;
        visible *= std::pow (0.5, (double) w.deltaY * 1.5);
        const auto r = proc.resultado();
        visible = juce::jlimit (0.5, juce::jmax (0.5, r ? r->duracion : 10.0), visible);
        inicio = s - (s - inicio) * visible / antes;
    }
    limitar();
    repaint();
}

void Rollo::posicion (double s)
{
    if (std::abs (s - cursor) < 1e-4) return;
    cursor = s;
    if (proc.transporte.isPlaying() && ! isMouseButtonDown() && (s > inicio + visible * 0.95 || s < inicio))
        { inicio = s - visible * 0.05; limitar(); }
    repaint();
}

//==============================================================================
void Ficha::paint (juce::Graphics& g)
{
    const bool on = isEnabled();
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (on && isMouseOver() ? borde : panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? acento.withAlpha (0.7f) : borde);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    // Puntos de agarre: indican que se arrastra.
    g.setColour (on ? acento : borde);
    for (int i = 0; i < 6; ++i)
        g.fillEllipse (13.0f + 5.0f * (float) (i % 2), r.getCentreY() - 7.5f + 6.0f * (float) (i / 2), 2.5f, 2.5f);
    auto t = getLocalBounds().withTrimmedLeft (32).withTrimmedRight (8);
    g.setColour (on ? texto : tenue.withAlpha (0.5f));
    g.setFont (letra (14.0f, true));
    g.drawText (titulo, t.removeFromTop (getHeight() / 2).withTrimmedTop (4), juce::Justification::centredLeft);
    g.setColour (on ? tenue : tenue.withAlpha (0.4f));
    g.setFont (letra (12.0f));
    g.drawFittedText (detalle, t.withTrimmedBottom (4), juce::Justification::centredLeft, 1);
}

void Ficha::mouseDrag (const juce::MouseEvent& e)
{
    if (arrastrando || ! isEnabled() || e.getDistanceFromDragStart() < 6 || ! archivo.existsAsFile()) return;
    arrastrando = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ archivo.getFullPathName() }, false, this,
        [w = juce::Component::SafePointer<Ficha> (this)] { if (w != nullptr) w->arrastrando = false; });
}

void Ficha::mouseUp (const juce::MouseEvent& e)
{
    if (isEnabled() && ! e.mouseWasDraggedSinceMouseDown() && ! arrastrando)
        archivo.revealToUser();
}

//==============================================================================
Editor::Aspecto::Aspecto()
{
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::textColourOffId, texto);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, borde);
    setColour (juce::ComboBox::textColourId, texto);
    setColour (juce::ComboBox::arrowColourId, tenue);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, texto);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, borde);
    setColour (juce::PopupMenu::highlightedTextColourId, texto);
    setColour (juce::Slider::trackColourId, borde);
    setColour (juce::Slider::backgroundColourId, borde);
    setColour (juce::Slider::thumbColourId, acento);
    setColour (juce::TooltipWindow::backgroundColourId, panel);
    setColour (juce::TooltipWindow::textColourId, texto);
}
juce::Font Editor::Aspecto::getTextButtonFont (juce::TextButton&, int) { return letra (14.0f, true); }
juce::Font Editor::Aspecto::getComboBoxFont (juce::ComboBox&) { return letra (14.0f); }

Editor::Editor (Procesador& p)
    : AudioProcessorEditor (p), proc (p), rollo (p),
      fiel (u8 ("MIDI fiel"), u8 ("Tiempos y dinámica reales")),
      cuantizado (u8 ("MIDI cuantizado"), u8 ("Ajustado a la rejilla"))
{
    setLookAndFeel (&aspecto);
    for (int i = 0; i < (int) std::size (modos); ++i)
        modo.addItem (u8 (modos[i].second), i + 1);
    modo.onChange = [this] { if (modo.getSelectedId() > 0) proc.modo = modos[modo.getSelectedId() - 1].first; };
    modo.setTooltip (u8 ("Si eliges el instrumento exacto se usa directamente su especialista"));
    abrir.setButtonText (u8 ("Abrir audio…"));
    abrir.onClick = [this] { elegir(); };
    convertir.onClick = [this]
    {
        if (proc.conversion.activa()) proc.conversion.cancelar();
        else if (proc.ultimoAudio.existsAsFile()) proc.convertir (proc.ultimoAudio);
        refrescar();
    };
    tocar.onClick = [this]
    {
        if (proc.transporte.isPlaying()) proc.transporte.stop();
        else
        {
            if (proc.transporte.getCurrentPosition() >= proc.transporte.getLengthInSeconds() - 0.02) proc.transporte.setPosition (0.0);
            proc.transporte.start();
        }
        refrescar();
    };
    mezcla.setSliderStyle (juce::Slider::LinearHorizontal);
    mezcla.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    mezcla.setRange (0.0, 1.0);
    mezcla.setDoubleClickReturnValue (true, 0.5);
    mezcla.setTitle (u8 ("Mezcla entre original y MIDI"));
    mezcla.onValueChange = [this] { proc.mezcla = (float) mezcla.getValue(); };
    fiel.setTooltip (u8 ("Arrástralo al DAW; un clic abre la carpeta. Al tempo del proyecto coincide con el audio"));
    cuantizado.setTooltip (u8 ("Arrástralo al DAW; un clic abre la carpeta"));
    for (auto* c : std::initializer_list<juce::Component*> { &rollo, &modo, &abrir, &convertir, &tocar, &mezcla, &fiel, &cuantizado })
        addAndMakeVisible (c);
    setResizable (true, true);
    setResizeLimits (760, 440, 2400, 1600);
    setSize (980, 580);
    refrescar();
    startTimerHz (30);
}

Editor::~Editor() { stopTimer(); setLookAndFeel (nullptr); }

void Editor::resized()
{
    auto r = getLocalBounds().reduced (16);
    auto alto = r.removeFromTop (32);
    convertir.setBounds (alto.removeFromRight (110)); alto.removeFromRight (8);
    modo.setBounds (alto.removeFromRight (180)); alto.removeFromRight (8);
    abrir.setBounds (alto.removeFromRight (120));
    r.removeFromTop (38); // línea de estado
    auto bajo = r.removeFromBottom (50);
    r.removeFromBottom (12);
    cuantizado.setBounds (bajo.removeFromRight (190)); bajo.removeFromRight (8);
    fiel.setBounds (bajo.removeFromRight (210)); bajo.removeFromRight (16);
    tocar.setBounds (bajo.removeFromLeft (90).withSizeKeepingCentre (90, 32)); bajo.removeFromLeft (70);
    bajo.removeFromRight (44);
    mezcla.setBounds (bajo.withWidth (juce::jmin (260, bajo.getWidth())).withSizeKeepingCentre (juce::jmin (260, bajo.getWidth()), 28));
    rollo.setBounds (r);
}

void Editor::paint (juce::Graphics& g)
{
    g.fillAll (fondo);
    g.setFont (letra (22.0f, true));
    const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "AUDIO"));
    g.setColour (texto);  g.drawText ("AUDIO", 16, 16, w + 4, 32, juce::Justification::centredLeft);
    g.setColour (acento); g.drawText ("TOMIDI", 16 + w, 16, 140, 32, juce::Justification::centredLeft);

    // Línea de estado.
    auto linea = juce::Rectangle<int> (16, 56, getWidth() - 32, 22);
    const auto r = proc.resultado();
    const auto error = proc.conversion.error(), aviso = proc.conversion.aviso();
    g.setFont (letra (13.0f));
    if (proc.conversion.activa())
    {
        const float v = (float) proc.conversion.progreso();
        g.setColour (borde);  g.fillRoundedRectangle (linea.withTrimmedTop (18).toFloat(), 2.0f);
        g.setColour (acento); g.fillRoundedRectangle (linea.withTrimmedTop (18).toFloat().withWidth ((float) linea.getWidth() * v), 2.0f);
        g.setColour (texto);
        g.drawText (proc.conversion.texto() + u8 ("…  ") + juce::String (juce::roundToInt (v * 100)) + " %", linea.withHeight (17), juce::Justification::centredLeft);
    }
    else if (error.isNotEmpty()) { g.setColour (peligro); g.drawFittedText (error, linea, juce::Justification::centredLeft, 1); }
    else if (r != nullptr)
    {
        int notas = 0;
        for (const auto& p : r->pistas) notas += (int) p.notas.size();
        auto s = juce::String (notas) + " notas   " + (r->tempoDetectado ? juce::String (r->bpm, r->tempoEstable ? 2 : 1) + " BPM" + (r->tempoEstable ? "" : " (variable)") : u8 ("sin pulso claro")) + "   ";
        g.setColour (tenue);
        const int a = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), s) + 8;
        g.drawText (s, linea, juce::Justification::centredLeft);
        auto resto = linea.withTrimmedLeft (a);
        for (size_t i = 0; i < r->pistas.size(); ++i)
        {
            const int ancho = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), r->pistas[i].nombre) + 26;
            if (resto.getWidth() < ancho) break;
            auto c = resto.removeFromLeft (ancho);
            g.setColour (colorPista ((int) i)); g.fillEllipse (c.removeFromLeft (12).toFloat().withSizeKeepingCentre (8.0f, 8.0f));
            g.setColour (texto); g.drawText (r->pistas[i].nombre, c, juce::Justification::centredLeft);
        }
        if (aviso.isNotEmpty() && resto.getWidth() > 160) { g.setColour (ambar); g.drawFittedText (aviso, resto, juce::Justification::centredRight, 1); }
    }
    else { g.setColour (tenue); g.drawText (proc.ultimoAudio.existsAsFile() ? proc.ultimoAudio.getFileName() : u8 ("Suelta un audio en la ventana o ábrelo"), linea, juce::Justification::centredLeft); }

    const auto m = mezcla.getBounds();
    g.setColour (tenue.withAlpha (r ? 1.0f : 0.4f));
    g.setFont (letra (12.0f));
    g.drawText ("Original", m.getX() - 60, m.getY(), 56, m.getHeight(), juce::Justification::centredRight);
    g.drawText ("MIDI", m.getRight() + 4, m.getY(), 40, m.getHeight(), juce::Justification::centredLeft);
    if (encima) { g.setColour (acento); g.drawRect (getLocalBounds(), 3); }
}

bool Editor::isInterestedInFileDrag (const juce::StringArray& f)
{
    return f.size() > 0 && juce::File (f[0]).hasFileExtension (juce::String (extensiones).replace ("*.", ""));
}

void Editor::filesDropped (const juce::StringArray& f, int, int)
{
    encima = false;
    if (f.size() > 0) proc.convertir (juce::File (f[0]));
    refrescar();
}

void Editor::elegir()
{
    selector = std::make_unique<juce::FileChooser> (u8 ("Elige un audio"), proc.ultimoAudio, extensiones);
    selector->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [w = juce::Component::SafePointer<Editor> (this)] (const juce::FileChooser& c)
        { if (w != nullptr && c.getResult().existsAsFile()) { w->proc.convertir (c.getResult()); w->refrescar(); } });
}

void Editor::refrescar()
{
    const auto r = proc.resultado();
    if (r.get() != visto)
    {
        visto = r.get();
        rollo.nuevoResultado();
    }
    const bool activa = proc.conversion.activa();
    for (int i = 0; i < (int) std::size (modos); ++i)
        if (proc.modo == modos[i].first) modo.setSelectedId (i + 1, juce::dontSendNotification);
    modo.setEnabled (! activa);
    abrir.setEnabled (! activa);
    convertir.setButtonText (activa ? "Cancelar" : "Convertir");
    convertir.setEnabled (activa || proc.ultimoAudio.existsAsFile());
    tocar.setEnabled (r != nullptr && proc.transporte.getLengthInSeconds() > 0);
    tocar.setButtonText (proc.transporte.isPlaying() ? "Parar" : "Escuchar");
    mezcla.setValue (proc.mezcla.load(), juce::dontSendNotification);
    fiel.poner (r && ! activa ? r->fiel : juce::File());
    cuantizado.poner (r && ! activa ? r->cuantizado : juce::File());
    repaint();
}

void Editor::timerCallback()
{
    const bool activa = proc.conversion.activa();
    if (proc.transporte.hasStreamFinished() && proc.transporte.isPlaying()) proc.transporte.stop();
    if (activa || estabaActiva || proc.resultado().get() != visto || tocar.getButtonText() != (proc.transporte.isPlaying() ? "Parar" : "Escuchar"))
        refrescar();
    estabaActiva = activa;
    rollo.posicion (proc.transporte.getCurrentPosition());
}
