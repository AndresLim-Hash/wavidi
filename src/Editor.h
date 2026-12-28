// Ventana de WAVIDI. Todo se dibuja sobre un lienzo fijo de 1200 x 780 que se escala entero, como en apeSCape.
#pragma once
#include "ui/Conversion.h"
#include "ui/FichaMotor.h"
#include "ui/Guia.h"
#include "ui/MenuPistas.h"
#include "ui/Vistas.h"

/** Botón redondo de escuchar y parar. */
class BotonEscucha final : public juce::Button
{
public:
    BotonEscucha() : juce::Button ("Escuchar") {}
    void sonando (bool s) { if (s != suena) { suena = s; setTitle (s ? "Parar" : "Escuchar"); repaint(); } }
    bool estaSonando() const { return suena; }
    void paintButton (juce::Graphics&, bool, bool) override;

private:
    bool suena = false;
};

/** Un ajuste que se enciende y se apaga, en una línea: una marca y su nombre. */
class BotonMarca final : public juce::Button
{
public:
    explicit BotonMarca (const juce::String& t) : juce::Button (t) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool, bool) override;
};

class Editor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, public juce::TextDragAndDropTarget, private juce::Timer
{
public:
    explicit Editor (Procesador&);
    ~Editor() override;
    static constexpr int baseAncho = 1200, baseAlto = 780;
    void paint (juce::Graphics& g) override { g.fillAll (Theme::bg); }
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override { soltable = {}; lienzo.repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    // Algunos navegadores de sonidos arrastran la ruta como texto en vez de como archivo.
    bool isInterestedInTextDrag (const juce::String& t) override { return isInterestedInFileDrag (rutas (t)); }
    void textDragEnter (const juce::String& t, int x, int y) override { fileDragEnter (rutas (t), x, y); }
    void textDragExit (const juce::String&) override { fileDragExit ({}); }
    void textDropped (const juce::String& t, int x, int y) override { filesDropped (rutas (t), x, y); }
    static juce::StringArray rutas (const juce::String& texto);
    const juce::String& letrero() const noexcept { return soltable; }

    // Tamaño con el que se abre: nunca mayor que la pantalla.
    static juce::Rectangle<int> areaPantalla();
    static int anchoMaximo (juce::Rectangle<int> pantalla);
    static int anchoInicial (int recordado, juce::Rectangle<int> pantalla);

    /** Una hoja que tapa la vista: las conversiones anteriores o los modelos. */
    enum class Hoja { ninguna, recientes, motor };
    void verHoja (Hoja);
    Hoja hoja() const { return abierta; }
    Recientes& reciente() noexcept { return recientes; }
    FichaMotor& motor() noexcept { return fichaMotor; }
    void abrirSesion (const Sesion&);
    void borrarSesion (const Sesion&);                // ya confirmado

    enum Seccion { secCabecera, secVista, secEditar, secTempo, secEscucha, secLlevar, numSecciones };
    void visita();
    static juce::File guiaPdf (bool completa);        // vacío si no está
    void guiaDe (int seccion);
    void verNotas (bool, int pista = -2);             // -2 = la que hubiera
    void editar (bool);
    bool keyPressed (const juce::KeyPress&) override;
    juce::PopupMenu menuPista (int pista) const { return MenuPistas::dePista (proc, pista); }
    void ordenPista (int pista, int orden);           // una línea de ese menú
    void renombrar (int pista, const juce::String&);
    void deshacer (bool rehacer);                     // lo último que se hizo, sea lo que sea
    void pedirTempo();
    juce::String textoOidas() const;                  // qué suena, si no es todo
    Guide& guia() noexcept { return ayuda; }
    Escenario& vistas() noexcept { return escenario; }
    juce::Component& superficie() noexcept { return lienzo; }
    Linea& tramo() noexcept { return linea; }
    bool regionVisible() const { return quitar.isVisible(); }
    void verMidi (Ver);
    juce::String avisoBend() const;                   // notas que no caben en el pitch bend elegido; vacío = caben todas

    /** Tras arrastrar un MIDI fuera de la ventana, JUCE cree que el ratón sigue encima de la ficha: aquí se mira dónde está de verdad. */
    struct Ayudas final : juce::TooltipWindow
    {
        using juce::TooltipWindow::TooltipWindow;
        static bool encima (const juce::Component& c, juce::Point<float> raton) { return c.getScreenBounds().toFloat().contains (raton); }
        juce::String getTipFor (juce::Component& c) override { return encima (c, juce::Desktop::getMousePosition().toFloat()) ? juce::TooltipWindow::getTipFor (c) : juce::String(); }
    };

private:
    struct Lienzo final : juce::Component
    {
        explicit Lienzo (Editor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.pintar (g); }
        void paintOverChildren (juce::Graphics& g) override { ed.pintarEncima (g); }
        Editor& ed;
    };

    /** Los textos de los paneles: por encima de ellos y por debajo de la ayuda. */
    struct Rotulos final : juce::Component
    {
        explicit Rotulos (Editor& e) : ed (e) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { g.setOrigin (-getPosition()); ed.pintarPaneles (g); }
        Editor& ed;
    };

    void timerCallback() override;
    void refrescar();
    void pintar (juce::Graphics&);
    void pintarPaneles (juce::Graphics&);
    void pintarEncima (juce::Graphics&);
    void pintarInicio (juce::Graphics&);
    void elegir();
    void pedirConvertir (const juce::File&, std::optional<Live::Origen> = {});          // si hay correcciones y no se han podido guardar, pregunta antes
    void pedirClip();                                 // el clip de audio seleccionado en Live
    void enviar (bool cuantizado);                    // las notas, a pistas de Live
    /** Lo que se sabe de Live, para no redibujar si no cambia. */
    struct DeLive
    {
        Live::Estado estado = Live::Estado::sinSenal;
        juce::String clip, envio;                     // qué clip hay seleccionado y cómo va lo último que se ha enviado
        bool ocupado = false;
        Escala escala;                                // la del proyecto
        bool operator== (const DeLive&) const = default;
    };
    DeLive mirarLive() const;
    bool conLive() const { return deLive.estado != Live::Estado::sinSenal || deLive.ocupado || proc.mensajero.error().isNotEmpty(); }
    juce::String porQueNoClip() const;                // vacío si se puede convertir
    void pedirBorrar (const Sesion&);
    void preguntar (const juce::String& titulo, const juce::String& texto, const juce::String& si, std::function<void()>);
    void menuTempo (int eleccion);
    void ponerTempos();                               // la lista del tempo, con el del proyecto al día
    /** Pide un texto y, si se acepta, lo entrega. */
    void pedirTexto (const juce::String& titulo, const juce::String& explica, const juce::String& inicial, const juce::String& caracteres, int largo, std::function<void (const juce::String&)>);
    void cambiarPistas (const Paso&, const juce::String& aviso);
    void ajustar (const char* que, const std::function<void()>&);   // un ajuste que ha cambiado quien usa la ventana: se podrá deshacer
    void ponerMezcla (float, int gesto);
    void tomarTeclas();                               // para que Ctrl+Z llegue aquí, sin quitárselas al DAW hasta que haya algo que deshacer
    void recordarMirada();
    void recuperarMirada();
    void ponerOnda();                                 // la de arriba: el original, o el instrumento que suena solo
    void menuAyuda();
    juce::String textoTempo() const;
    std::vector<Guide::Step> pasos (int seccion);

    Estilo estilo;
    Procesador& proc;
    Linea linea;
    Lienzo lienzo { *this };
    Panel pTempo, pEscucha, pLlevar;
    Rotulos rotulos { *this };
    Escenario escenario;
    PantallaConversion convirtiendo;
    Sesiones sesiones;
    Recientes recientes { sesiones };
    FichaMotor fichaMotor;
    Hoja abierta = Hoja::ninguna;
    juce::DrawableButton verRecientes { "Recientes", juce::DrawableButton::ImageOnButtonBackground };
    juce::DrawableButton atras { "Deshacer", juce::DrawableButton::ImageOnButtonBackground }, adelante { "Rehacer", juce::DrawableButton::ImageOnButtonBackground };
    juce::TextButton volver;
    bool conRecientes = false;                        // la pantalla de inicio enseña la lista
    juce::TextButton abrir, abrirGrande, clip, clipGrande, enviarFiel, enviarCuant, aLive, verDetalle, convertir, ayudaBoton { "?" }, pestanas[3], seguir, menos, mas, todo, bends[4], quitar;
    juce::ComboBox modo, pistaVista, verComo, tempo, division;
    Mando ajuste { "Ajuste", 0.0, 100.0, 0.5 };
    HelpDot puntos[4] { HelpDot (Theme::accent), HelpDot (Theme::accent2), HelpDot (Theme::good), HelpDot (Theme::accent) };
    BotonEscucha tocar;
    juce::TextButton cual[3];                         // original, los dos y MIDI
    BotonMarca igualar { "Igualar volumen" };
    juce::Slider mezcla;
    Ficha fiel { "MIDI fiel", false, Ficha::grande }, cuantizado { "MIDI cuantizado", true, Ficha::grande };
    Ficha fichaFiel { "Fiel", false, Ficha::pequena }, fichaCuant { "Cuantizado", true, Ficha::pequena };   // la pista que se ve en Notas
    juce::String apunte;                              // lo que ha pasado con el último cambio
    juce::StringArray nombresVistos;
    int ondasVistas = 0, sesionesVistas = 0;
    bool seVeia = false;
    juce::String fallo;                               // un MIDI que no se ha podido escribir o guardar
    Guide ayuda;
    Ayudas ayudas { this, 600 };
    std::unique_ptr<juce::FileChooser> selector;
    std::unique_ptr<juce::AlertWindow> dialogo;
    int cargasVistas = 0, cambiosVistos = 0;
    int gesto = 0, ultimoGesto = 0, gestoAjuste = 0;  // el arrastre de la mezcla que está en marcha y el anterior, y el de Ajuste
    juce::uint32 finGesto = 0;
    std::shared_ptr<const Resultado> visto, origen;   // las notas y lo detectado. Se retienen: comparar solo la dirección confundiría uno nuevo con el borrado
    juce::File audioVisto;
    juce::String detalleAudio;
    float nivel[2] {}, ondaVista = -1.0f;   // cuánta onda se había leído al dibujarla
    int segundoVisto = -1;
    DeLive deLive;
    juce::uint32 liveMirado = 0;
    double bpmVisto = 0.0;
    struct Ajuste { int bend = 0; double tempo = -1.0; Exportador::Cuantizacion cuant; Ver ver = Ver::detectado; bool operator== (const Ajuste&) const = default; } ajusteVisto;   // con los que se leyó el MIDI que se ve
    juce::String soltable;                            // lo que dice el letrero mientras se arrastra un audio por encima; vacío = nada
    bool estabaActiva = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
