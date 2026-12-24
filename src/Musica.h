// Los datos de una conversión. De aquí salen el dibujo, la escucha y el MIDI que se lleva al DAW.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>

struct PuntoCurva                                           // desviación respecto a la nota
{
    double t, semitonos;
    bool operator== (const PuntoCurva&) const = default;
};
struct NotaVista
{
    double inicio, fin; int tono, vel;
    float exacto = -1.0f;                                   // tono con decimales; -1 si el modelo no lo da
    std::vector<PuntoCurva> curva;                          // afinación continua, si la hay
    int id = -1;                                            // no cambia al editar: su puesto en lo detectado o, si se ha añadido, uno posterior
    bool operator== (const NotaVista&) const = default;
};
using Pedal = std::vector<std::pair<double, double>>;       // inicio y fin en segundos
/** Lo que se puede cambiar de una pista sin tocar sus notas. */
struct Rasgos
{
    juce::String nombre, instrumento;                       // el que se lee, que se puede cambiar, y el que le da el color («Guitarra 2»)
    int programa = 0;
    bool bateria = false, quitada = false;                  // quitada: ni se ve, ni suena, ni se exporta. Se queda sin notas
    Pedal pedal;
    juce::StringArray separadas;                            // los sonidos separados de los que sale: claves de Resultado::separadas
    bool operator== (const Rasgos&) const = default;
};
struct PistaVista
{
    juce::String nombre; bool bateria = false;
    std::vector<NotaVista> notas;
    int programa = 0;
    Pedal pedal;
    juce::String instrumento {};
    bool quitada = false;
    juce::StringArray separadas {};
    juce::String modelo {};                                 // el que la ha transcrito; vacío en resultados anteriores a la 0.8

    Rasgos rasgos() const { return { nombre, instrumento, programa, bateria, quitada, pedal, separadas }; }
    void poner (const Rasgos& r) { nombre = r.nombre; instrumento = r.instrumento; programa = r.programa; bateria = r.bateria; quitada = r.quitada; pedal = r.pedal; separadas = r.separadas; }
};

/** Lo que el motor ha oído del pulso, sin interpretar. Con esto se rehace la rejilla a otro tempo sin volver a escuchar el audio. */
struct Ritmo
{
    std::vector<double> pulsos, fuertes;                    // en segundos
    double paso = 0;                                        // segundos entre pulsos, si son regulares
    bool claro = false;                                     // el pulso es regular y fiable
};

/** Dónde caen los pulsos y los compases. */
struct Rejilla
{
    std::vector<double> pulsos;                             // en segundos; vacío en resultados anteriores a la 0.3
    double periodo = 0.5;
    int compas = 4, desfase = 0;                            // el compás n empieza en el pulso i con i + desfase = (n - 1) * compas
    juce::String origen { "ninguno" };                      // manual, nombre, detectado, proyecto, variable o ninguno
    bool estable = false;

    double bpm() const { return 60.0 / periodo; }
    bool hayPulso() const { return origen != "ninguno"; }
    bool completa() const { return pulsos.size() > 1; }     // se puede cuantizar con ella
    double pulso (double segundos) const;                   // pulsos desde el principio del primer compás
    double segundo (double pulso) const;                    // al revés
};

struct Resultado
{
    juce::File fiel, cuantizado, escucha;                   // los MIDI que escribió el motor, y el audio de comprobación
    double duracion = 0;
    Rejilla rejilla;                                        // la automática; en resultados viejos, la que se usó al convertir
    Ritmo ritmo;
    bool conRitmo = false;                                  // falso en resultados anteriores a la 0.4: cambiar el tempo exige convertir otra vez
    std::vector<PistaVista> pistas;
    struct Separada { juce::File archivo; float ganancia = 1.0f; };   // un instrumento suelto, y por cuánto hay que multiplicarlo
    std::map<juce::String, Separada> separadas;             // vacío si es un solo instrumento, o de antes de la 0.8
    juce::String equipo;                                    // la tarjeta gráfica o el procesador con que se hizo

    int visibles() const { int n = 0; for (const auto& p : pistas) n += ! p.quitada; return n; }
    static std::shared_ptr<const Resultado> leer (const juce::File& json);
};
