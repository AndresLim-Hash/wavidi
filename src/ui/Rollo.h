// Piano roll. Enseña lo que ha detectado el motor, con la afinación real sobre cada nota, o lo que lleva dentro cada MIDI.
#pragma once
#include "../Exportador.h"
#include "Vista.h"

/** La batería se ve con el nombre de cada golpe en vez del teclado. Los gestos para editar están en RolloEditar.cpp. */
class Rollo final : public Vista
{
public:
    Rollo (Procesador& p, Linea& l) : Vista (p, l) {}
    int margen() const override { return golpes.empty() ? 40 : 118; }
    void preparar();                                  // tras cambiar de resultado, de pista o de lo que se ve
    void exportado();                                 // tras cambiar el tempo o el pitch bend
    void verTodo();                                   // deshace la ampliación a lo alto
    std::pair<float, float> ampliacion() const { return { filas < filasTotales() - 0.01f ? filas : 0.0f, arriba }; }   // filas que se ven y las que quedan por encima; sin filas, entero
    void ampliar (float f, float a) { if (golpes.empty()) colocar (f > 0.0f ? f : filasTotales(), a); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { callar(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** Los colores que se ven y qué significan. */
    std::vector<std::pair<juce::Colour, juce::String>> leyenda() const;
    /** Texto de la nota que hay bajo el ratón; vacío = ninguna. */
    std::function<void (const juce::StringArray&, int x, juce::Range<float> alto, juce::Colour)> alSenalar;   // «alto»: lo que ocupan la nota y su curva

    // Editar. Con la edición apagada, nada de esto actúa.
    enum class Util { notas, curva };
    void editar (bool);
    bool editando() const { return editable; }
    void ponerUtil (Util);
    Util util() const { return conQue; }
    const Eleccion& elegidas() const { return eleccion; }
    void elegir (Eleccion);
    void marcar (Eleccion);                           // las que están fuera de la escala, en rojo
    void ensayar (Cambios);                           // enseña un cambio sin hacerlo; vacío lo quita
    bool tecla (const juce::KeyPress&);               // cierto si es suya, aunque no haya nada que hacer: si no, la recibiría el DAW
    bool keyPressed (const juce::KeyPress& k) override { return tecla (k); }
    std::function<void()> alElegir;                   // otra elección u otra herramienta
    std::function<void (const Cambios&)> alEditar;    // hay que hacer este cambio
    std::function<void (bool rehacer)> alDeshacer;
    std::function<void (const juce::String&)> alAvisar;   // por qué no se puede
    std::function<bool()> alEscapar;                  // Esc, sin nada a medias; cierto si había algo que cerrar
    std::function<void (juce::Point<int>)> alMenu;    // botón derecho, en la ventana de esta vista
    juce::Rectangle<float> caja (const NotaVista&) const;   // dónde se dibuja

    // Para las pruebas: lo que se dibuja, y dónde.
    const std::vector<Exportador::PistaLeida>& leido() const { return leidas; }
    float yTono (double tono) const { return ((float) ((double) agudo - tono) - arriba + 0.5f) * altoFila(); }   // centro
    float altoFila() const { return (float) getHeight() / filas; }

private:
    enum Clase : juce::uint8 { quieta, vibra, mueve };
    struct Punto { double t; float p; juce::int16 tono; Clase clase; bool nuevo; int id; };   // nuevo: no se une con el anterior
    struct Sitio { int pista = -1, nota = -1; bool hay() const { return nota >= 0; } };   // de lo que se ve: en un MIDI, el puesto entre las leídas
    Sitio bajo (juce::Point<float>) const;
    enum class Arrastra { nada, vista, marco, mover, principio, final, curva, nueva };
    Arrastra zona (juce::Point<float>, Sitio) const;
    void empezar (const juce::MouseEvent&);
    void seguir (const juce::MouseEvent&);
    void acabar (const juce::MouseEvent&);
    void trazar (const juce::MouseEvent&);
    void contar (const NotaVista& antes, const NotaVista& despues, int pista, float x);
    double encajar (double segundos, bool) const;     // a la rejilla de cuantizar
    int tonoEn (float y) const;
    int filaDe (int tono) const { return (int) (std::find (golpes.begin(), golpes.end(), tono) - golpes.begin()); }
    float altoGolpe() const { return (float) getHeight() / (float) golpes.size(); }
    Cambios moverElegidas (double segundos, int filas, bool dejarAfinacion) const;
    bool editandoAqui() const { return editable && linea.ver == Ver::detectado; }
    bool enBorrador (int pista, int id) const { return ocultas.contains ({ pista, id }); }
    void pintarEdicion (juce::Graphics&) const;
    void pintarTeclado (juce::Graphics&) const;
    void pintarDetectado (juce::Graphics&, int pista) const;
    void pintarLeido (juce::Graphics&, int cual) const;
    void pintarGolpes (juce::Graphics&, const std::vector<NotaVista>&, juce::Colour, int pista = -1) const;
    void nombre (juce::Graphics&, const NotaVista&, bool conCurva) const;
    bool sola() const;
    bool seVe (int pista) const;
    float filasTotales() const { return (float) (agudo - grave + 1); }
    void colocar (float filasNuevas, float arribaNueva);
    void callar() { if (alSenalar) alSenalar ({}, 0, {}, {}); }
    juce::StringArray describir (int pista, int nota, double t) const;
    juce::StringArray describirLeido (int cual, int nota) const;

    int grave = 36, agudo = 84;
    float filas = 49, arriba = 0;                     // cuántos semitonos caben a lo alto y cuántos quedan por encima
    float arribaAlPulsar = 0;
    std::vector<int> golpes;                          // tonos de la batería, de abajo arriba; vacío = teclado
    std::vector<std::vector<Punto>> curvas;           // por pista
    std::vector<Exportador::PistaLeida> leidas;       // lo que hay en el MIDI
    std::vector<int> dePista;                         // a qué pista corresponde cada una
    std::shared_ptr<const Resultado> visto, origen;   // «origen»: lo detectado de donde sale
    std::vector<int> versiones;                       // de las curvas, por pista
    int pistaVista = -9;

    bool editable = false;
    Util conQue = Util::notas;
    Eleccion eleccion, eleccionAntes, marcadas;
    Cambios borrador;                                 // lo que se está arrastrando
    Eleccion ocultas;                                 // las notas a las que sustituye
    Arrastra arrastra = Arrastra::nada;
    Cual ancla;                                       // la nota que se ha cogido
    double segundoAlPulsar = 0;
    int tonoAlPulsar = 0, tonoProbado = -1;
    void probar (const NotaVista&, int pista);        // que suene, si se quiere
    bool quitarSiSuelta = false, reducirSiSuelta = false;   // un clic sobre una de varias elegidas se queda solo con esa
    juce::Rectangle<float> marco;
    std::vector<PuntoCurva> trazo;                    // lo dibujado, cada 5 ms; sin valor donde no se ha pasado
    PuntoCurva trazoDesde {}, trazoUltimo {};
};
