#pragma once
#include "Edicion.h"
#include "Escucha.h"
#include "Live.h"
#include "Tonalidad.h"
#include "Picos.h"
#include "Sesiones.h"

/** Lanza el motor de Python en otro proceso: si falla, el DAW no se entera. */
class Conversion final : private juce::Thread
{
public:
    Conversion() : juce::Thread ("WAVIDI: motor") {}
    ~Conversion() override { cancelar(); }

    void empezar (const juce::File& audio, const juce::String& modo, double bpmProyecto, double tempoManual, int bend);
    void cancelar();
    bool activa() const { return isThreadRunning(); }

    /** Un paso de la conversión, para contarlo en una tabla. */
    struct Fila
    {
        enum Estado { espera, ahora, hecha };
        juce::String id, nombre, modelo;                       // sin id: lo que aún no se sabe cuánto será
        Estado estado = espera;
        double segundos = 0.0;                                 // lo que ha tardado, o lo que lleva
        int encontrados = 0;
        double bpm = 0.0;
        std::vector<std::pair<juce::String, int>> pistas;      // nombre y notas
    };
    std::vector<Fila> filas() const;
    double lleva() const { return activa() ? (juce::Time::getMillisecondCounterHiRes() - empezo.load()) * 0.001 : 0.0; }
    double quedan() const { return faltan.load(); }            // segundos; negativo, no se sabe

    double progreso() const { return valor.load(); }
    juce::String texto() const   { const juce::ScopedLock l (cerrojo); return mensaje; }
    juce::String error() const   { const juce::ScopedLock l (cerrojo); return fallo; }
    static juce::File diario();                                // donde el motor apunta el detalle de los fallos
    juce::String aviso() const   { const juce::ScopedLock l (cerrojo); return nota; }
    void avisar (const juce::String& t) { const juce::ScopedLock l (cerrojo); nota = t; }

    /** Se llama en el hilo de mensajes cuando termina bien. */
    std::function<void (juce::File json)> alTerminar;

    void olvidar() { const juce::ScopedLock l (cerrojo); fallo = {}; nota = {}; }   // lo que dijo la última ya no viene a cuento

    static juce::File raiz();                                  // la carpeta del motor y los modelos
    static bool hayMotor (const juce::File& carpeta);
    static juce::File python (const juce::File& carpeta);
    static juce::File tiempos();                               // lo que tarda cada paso en este ordenador

private:
    void run() override;
    void ponerError (const juce::String&);
    void entender (const juce::var&);                          // con el cerrojo

    juce::CriticalSection cerrojo;
    juce::String mensaje, fallo, nota;
    std::vector<Fila> tabla;
    double desdePaso = 0.0;                                    // cuándo empezó el paso de ahora
    std::atomic<double> valor { 0.0 }, faltan { -1.0 }, empezo { 0.0 };
    juce::File carpeta, json;
    juce::StringArray orden;
    JUCE_DECLARE_WEAK_REFERENCEABLE (Conversion)
};

/** Todo lo que se elige en la ventana, menos las notas y las pistas. Se guarda con el proyecto y cada cambio se puede deshacer. */
struct Ajustes
{
    juce::String modo { "auto" };
    double tempo = 0.0;                          // 0 = automático
    int bend = 2;
    Exportador::Cuantizacion cuant;
    float mezcla = 0.5f;
    bool igualar = true, probar = true, seguir = true;
    int ver = 0;                                 // lo que enseña el piano roll: 0 lo detectado, 1 el MIDI fiel, 2 el cuantizado
    double cortas = 60.0, flojas = 30.0;         // los límites de Dudosas: milisegundos y fuerza
    Oidas oidas;
    juce::Range<double> region;
    bool operator== (const Ajustes&) const = default;
};

/** Cómo se estaba mirando. Va con el proyecto para volver a encontrarlo igual, pero moverse por la ventana no es un cambio: ni se deshace ni se avisa al DAW. */
struct Mirada
{
    int vista = -1, pista = -1;                  // 0 Pistas, 1 Notas, 2 Editar; -1, como se abre la primera vez
    double inicio = 0.0, visible = 0.0;          // el tramo
    float filas = 0.0f, arriba = 0.0f;           // la ampliación a lo alto del piano roll; sin filas, entero
    bool ondaGrande = false;
    float ondaAltura = 0.0f;                     // 0 = la justa
};

class Procesador final : public juce::AudioProcessor
{
public:
    Procesador();
    ~Procesador() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "WAVIDI"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Hilo de mensajes.
    void convertir (const juce::File&, std::optional<Live::Origen> = {});

    /** Se conecta con MASTER LINK la primera vez que se abre la ventana: un plugin que no se ve no ocupa un puerto. */
    void conectarLive();
    Live::Estado estadoLive() const;
    masterlink::Clip clipLive() const;           // el seleccionado en Live
    bool hayLive() const { return live != nullptr && live->alive(); }
    Escala escalaLive() const;                   // la del proyecto; ninguna si está apagada o no hay señal
    /** Los semitonos que Live suma al clip del que salen las notas: en el proyecto suenan ahí, y así se comparan con su escala. */
    int transporte() const { return origenLive ? origenLive->semitonos : 0; }
    const Tonalidad& tonalidad() const;          // la de las notas de ahora, tal como suenan en Live
    void tonalidadALive();                       // la pone en el proyecto. Se sigue en «mensajero»
    /** Para los nombres de lo que se lleva; vacíos si no se saben. La sección es la escena que suena o, si no suena ninguna, el último localizador. */
    juce::String cancionLive() const;
    juce::String seccionLive() const;
    /** Las notas de ahora, a Live. pista = -1: todas. Se sigue en «mensajero». */
    void enviarALive (bool cuantizado, int pista = -1);
    /** El clip de Live del que salen las notas, si salieron de uno. */
    const std::optional<Live::Origen>& deLive() const { return origenLive; }
    Live::Mensajero mensajero;
    bool cargarResultado (const juce::File& json);   // falso, y sin tocar nada, si no se puede leer
    /** Abre una conversión anterior tal como se dejó. */
    bool abrir (const Sesion&);
    /** La carpeta de la conversión que pide el proyecto y que no está o no se puede leer. Nada si no falta. */
    juce::File falta() const;
    bool faltaCorregida() const { return perdida.hasProperty ("correcciones") || perdida.getChildWithName ("PISTAS").isValid(); }
    juce::File carpetaActual() const { return jsonActual.getParentDirectory(); }
    /** Las correcciones van también a la carpeta de la conversión, un momento después de la última. */
    void apuntar();
    /** Avisa al DAW de que hay algo que guardar en su proyecto: sin esto, no pregunta al cerrar y Ctrl+S puede no hacer nada. */
    void porGuardar() { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
    bool guardado() { return autoguardado.acabar(); }   // falso si no se han podido escribir
    /** Si se puede dejar esta conversión sin perder lo corregido. */
    bool aSalvo();
    /** Las notas tal como están ahora, con las correcciones. Cada cambio estrena otro: quien tenga uno puede seguir usándolo. */
    std::shared_ptr<const Resultado> resultado() const { return notas.actual(); }
    /** Lo que salió del motor. Si cambia, es otra conversión. */
    std::shared_ptr<const Resultado> detectado() const { return notas.detectado(); }

    const Edicion& edicion() const { return notas; }
    bool editar (const Cambios& c) { return editar (Paso { c, {} }); }
    bool editar (const Paso&);
    bool restaurarTodo();

    /** Por aquí pasa todo lo que se puede deshacer, sean notas, pistas o ajustes: lo hace, lo apunta en un solo historial, avisa al DAW y, si toca, lo guarda
        junto a la conversión. Lo que no cambia nada no deja rastro. Los cambios seguidos con un mismo gesto (distinto de 0) cuentan como uno: arrastrar un
        mando se deshace de una vez. «que» es como se le llama en la ventana. */
    bool hacer (const juce::String& que, const std::function<void()>& cambio, int gesto = 0);
    int nuevoGesto() { return ++gestos; }
    void finDeGesto() { if (std::exchange (porAvisar, false)) porGuardar(); }                           // el arrastre ha terminado: ahora sí se avisa al DAW
    bool deshacer() { return mover (hechos, deshechos, true); }
    bool rehacer() { return mover (deshechos, hechos, false); }
    juce::String porDeshacer() const { return hechos.empty() ? juce::String() : hechos.back().que; }     // vacío, nada
    juce::String porRehacer() const { return deshechos.empty() ? juce::String() : deshechos.back().que; }
    Ajustes ajustes() const;
    int cambios = 0;                             // sube con cada paso, hecho o deshecho: si no es el que se vio, hay algo nuevo que enseñar
    /** Los resultados que no guardan los pulsos llevan el cuantizado ya escrito: no se podría poner al día. */
    bool puedeEditar() const { return detectado() != nullptr && detectado()->rejilla.completa(); }
    void cuantizarCon (const Exportador::Cuantizacion&, int gesto = 0);
    const Exportador::Cuantizacion& cuantizacion() const { return cuant; }

    /** Qué pistas suenan en la escucha. No cambia nada de lo que se lleva al DAW. */
    void oir (const Oidas&);
    const Oidas& loOido() const { return oidas; }

    Escucha escucha;
    int cargas = 0;                             // veces que el DAW ha puesto un estado; solo del hilo de mensajes
    Picos picos;                                 // la onda de lo que se convirtió
    /** La de un instrumento separado, si ya se ha leído. Con la ventana abierta se van leyendo, una detrás de otra. */
    Picos* ondaDe (const juce::String& separada) const { const auto i = ondas.find (separada); return i != ondas.end() && i->second->completo() ? i->second.get() : nullptr; }
    int leerOndas();                             // sigue con la siguiente; devuelve cuántas hay ya
    std::atomic<float> mezcla { 0.5f };          // 0 = original, 1 = MIDI
    std::atomic<double> bpmProyecto { 0.0 };     // 0 = el host no lo informa
    std::atomic<double> pulsoProyecto { -1.0 };  // dónde está el cursor, en negras; negativo = no se sabe
    juce::String modo { "auto" };
    double tempoManual = 0.0;                    // 0 = automático
    int bend = 2;                                // rango del pitch bend en semitonos
    juce::File ultimoAudio, audioResultado;      // el elegido, y aquel del que salen las notas que se ven
    Conversion conversion;
    std::atomic<float> nivel[2] {};              // pico de la escucha desde la última lectura
    bool probarNotas = true;                     // al tocar una nota en el editor, suena
    bool seguir = true;                          // la vista acompaña a la escucha
    int ver = 0;                                 // estos tres, como en Ajustes
    double cortas = 60.0, flojas = 30.0;
    int anchoVentana = 0;                        // 0 = el de fábrica
    Mirada mirada;

    /** El mismo si puede ser de verdad (a mano, de 20 a 400; el de un DAW llega a 999); si no, automático. Lo que venga de un archivo pasa por aquí. */
    static double tempoValido (double bpm) { return bpm >= 10.0 && bpm <= 1000.0 ? bpm : 0.0; }

    /** La rejilla con el tempo elegido. Solo con resultado. */
    const Rejilla& rejilla() const;
    /** El tempo elegido no es el del resultado, y este es de una versión que no guardaba el pulso: hay que volver a convertir. */
    bool ajustePendiente() const { return detectado() != nullptr && ! detectado()->conRitmo && tempoManual != tempoUsado; }

    /** El MIDI que se lleva al DAW, sin escribirlo. pista = -1 las lleva todas. */
    juce::MidiFile midi (bool cuantizado, int pista = -1) const;
    /** Escribe el MIDI con lo que se ve ahora, junto al resultado, y devuelve el archivo. pista = -1 las lleva todas. */
    juce::File archivoMidi (bool cuantizado, int pista = -1);
    bool puedeCuantizar() const { return detectado() != nullptr && (rejilla().completa() || detectado()->cuantizado.existsAsFile()); }

private:
    struct Hecho { juce::String que; bool notas = false; Ajustes antes, despues; int gesto = 0; };   // notas: además, el último paso de «notas»
    bool anotar (const juce::String& que, const Ajustes& antes, int apuntados, int gesto = 0);          // lo que haya cambiado desde entonces
    bool mover (std::vector<Hecho>& de, std::vector<Hecho>& a, bool atras);
    void poner (const Ajustes& de, const Ajustes& a);                                                   // solo aquello en lo que se distinguen
    void ponerRegion (const juce::ValueTree& estado);
    void olvidarTodo() { hechos.clear(); deshechos.clear(); ++cambios; }
    std::vector<Hecho> hechos, deshechos;
    int gestos = 0;
    bool porAvisar = false;
    void publicar();
    bool ponerCambios (const juce::ValueTree& estado, bool conPaso);   // falso, y sin tocar nada, si no son de esta conversión
    std::optional<juce::StringArray> recuperarCambios (const juce::ValueTree& estado);   // las de otra conversión del mismo audio: qué pistas las pierden, o nada si no vuelve ninguna
    Edicion notas;
    Exportador::Cuantizacion cuant;
    juce::SpinLock cerrojoEstado;                // hay hosts que piden el estado fuera del hilo de mensajes
    std::shared_ptr<const Resultado> guardables[2];   // lo detectado y lo corregido
    juce::ValueTree perdida;                     // el estado que puso el DAW, si falta su conversión. No se modifica; se cambia con el cerrojo
    Oidas oidas, oidasGuardadas;                 // la segunda, con el cerrojo
    juce::SmoothedValue<float> gOrig { 0.5f }, gMidi { 0.5f };   // solo del hilo de audio
    juce::File jsonActual;
    Autoguardado autoguardado;
    std::map<juce::String, std::unique_ptr<Picos>> ondas;
    double tempoUsado = 0.0, tempoLanzado = 0.0;
    double bpmFiel() const { return origenLive && origenLive->bpm > 0 ? origenLive->bpm : bpmProyecto.load(); }   // para que el fiel caiga donde suena el audio
    std::shared_ptr<masterlink::Receiver> live;
    std::optional<Live::Origen> origenLive, origenLanzado;
    mutable Tonalidad suya;                      // la calculada, y de qué notas y transporte
    mutable std::shared_ptr<const Resultado> suyaDe;
    mutable int suyaCon = 0;
    mutable Rejilla aMano;                       // la de un tempo escrito, y de qué resultado y tempo salió
    mutable std::shared_ptr<const Resultado> aManoDe;
    mutable double aManoBpm = 0.0;
    juce::AudioBuffer<float> temporal;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Procesador)
};
