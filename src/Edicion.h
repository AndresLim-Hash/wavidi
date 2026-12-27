// Las correcciones sobre lo detectado. Lo detectado no se toca: aquí se guarda qué notas cambian, se deshace y se rehace, y sale el resultado corregido.
#pragma once
#include "Afinacion.h"
#include "Exportador.h"
#include <optional>
#include <set>

struct Cual                                                 // una nota
{
    int pista = -1, id = -1;
    auto operator<=> (const Cual&) const = default;
};
using Eleccion = std::set<Cual>;

struct Cambio { int pista; std::optional<NotaVista> antes, despues; };   // sin «antes» se añade; sin «después» se borra
using Cambios = std::vector<Cambio>;
struct CambioPista { int pista; std::optional<Rasgos> antes, despues; };   // sin «antes» se crea, siempre al final; sin «después» desaparece, y solo puede ser la última
/** Lo que se hace, y se deshace, de una vez. */
struct Paso
{
    Cambios notas;
    std::vector<CambioPista> pistas;
    bool vacio() const { return notas.empty() && pistas.empty(); }
};

class Edicion final
{
public:
    using Datos = std::shared_ptr<const Resultado>;
    void nuevo (Datos detectado);
    const Datos& detectado() const { return original; }
    const Datos& actual() const { return ahora; }

    /** Hace un cambio, que se puede deshacer. Si una nota cambiada pisa a otra del mismo tono, la primera se corta donde empieza la segunda, y si empiezan
        a la vez se queda la cambiada: el MIDI no admite dos, y así lo que se ve es lo que sale. Falso si no cambia nada. */
    bool aplicar (const Cambios& c) { return aplicar (Paso { c, {} }); }
    bool aplicar (const Paso&);
    bool deshacer();
    bool rehacer();
    bool restaurarTodo();                                   // también se puede deshacer
    void olvidarRehacer() { deshechos.clear(); }
    int apuntados() const { return apuntes; }               // cuántos pasos se han apuntado desde siempre: si cambia, hay otro que deshacer

    /** Notas distintas de lo detectado, contando las borradas. Pasar una de pista sin tocarla no cuenta, ni las de una pista quitada. */
    int cuantas() const { return cuenta; }
    bool hayCambios() const { return ahora != original; }   // también si solo cambian las pistas
    bool cambiada (Cual c) const { return marcadas[(size_t) c.pista].contains (c.id); }
    const std::set<int>& cambiadas (int pista) const { return marcadas[(size_t) pista]; }
    const NotaVista* detectada (Cual) const;                // cómo era, aunque venga de otra pista; nada si se ha añadido
    int siguienteId (int pista) const { return siguiente[(size_t) pista]; }
    int version (int pista) const { return versiones[(size_t) pista]; }   // cambia cada vez que cambia esa pista; nunca se repite

    /** Una nota detectada que pasa a otra pista lleva en su identidad de dónde viene: así no se pierde cómo era, ni hace falta guardarlo aparte. */
    static constexpr int deOtra = 1000000;
    static std::optional<Cual> origen (Cual c, int detectadas) { return c.id >= deOtra ? std::optional<Cual> ({ c.id / deOtra - 1, c.id % deOtra }) : c.id < detectadas ? std::optional<Cual> (c) : std::nullopt; }
    std::optional<Cual> origen (Cual c) const { return origen (c, detectadasEn (c.pista)); }

    /** Solo lo que cambia en las notas de las pistas detectadas, comprimido. Vacío si no hay cambios. Las versiones 0.6 y 0.7 también lo leen. */
    static juce::MemoryBlock guardar (const Resultado& detectado, const Resultado& corregido);
    /** Lo que cambia en las pistas, y las notas de las creadas. No válido si no hay nada. */
    static juce::ValueTree guardarPistas (const Resultado& detectado, const Resultado& corregido);
    /** Falso, y sin tocar nada, si los datos no son de este resultado o están dañados. conPaso: que se pueda deshacer. */
    bool cargar (const juce::MemoryBlock& notas, const juce::ValueTree& pistas = {}, bool conPaso = false);

    /** Cómo es cada pista detectada, para reconocerla si se convierte otra vez: una línea por pista, con la huella de sus notas y su nombre. */
    static juce::String huellas (const Resultado& detectado);
    struct Encaje { std::map<int, int> pistas; juce::StringArray fuera; };   // de la pista de entonces a la de ahora, aunque traiga otras notas, y las que pierden sus correcciones
    /** Las correcciones de otra conversión del mismo audio, solo en las pistas que han salido igual. Las que se pasaron notas entre sí van juntas: o todas
        o ninguna. Sin huellas, de versiones anteriores, se reconocen por su puesto y por cuántas notas tienen. Nada, y sin tocar nada, si ninguna encaja. */
    std::optional<Encaje> cargarLoQueEncaje (const juce::MemoryBlock& notas, const juce::ValueTree& pistas, const juce::String& huellas);

    static constexpr double minima = 0.02;                  // lo más corta que se puede dejar una nota, en segundos
    static constexpr int maxPistas = 64;

private:
    void poner (const Paso&, bool alReves);
    int detectadasEn (int pista) const { return juce::isPositiveAndBelow (pista, (int) original->pistas.size()) ? (int) original->pistas[(size_t) pista].notas.size() : 0; }
    const NotaVista* enSuSitio (Cual) const;                // la detectada en esa misma pista
    void contar();
    void recordar (Paso);
    std::optional<Resultado> leer (const juce::MemoryBlock&, const juce::ValueTree&) const;
    static Paso diferencia (const Resultado& de, const Resultado& a);
    static constexpr size_t pasos = 500;
    Datos original, ahora;
    std::vector<Paso> hechos, deshechos;
    std::vector<std::set<int>> distintas, marcadas;         // respecto a esa misma pista en lo detectado, y las que ha cambiado el usuario
    std::vector<int> siguiente, versiones;
    int cuenta = 0, contador = 0, apuntes = 0;
};

/** Cada función dice qué cambiaría, sin hacerlo: sirve para enseñarlo mientras se arrastra y para aplicarlo al soltar. */
namespace Editar
{
const NotaVista* buscar (const Resultado&, Cual);
void recortarCurva (NotaVista&);                            // quita lo que queda fuera de la nota
std::vector<PuntoCurva> curvaPlana (const NotaVista&, double semitonos);
double enCurva (const NotaVista&, double t);                // desviación en ese momento; 0 sin curva

/** Todas a la vez, sin pasarse del principio, del final ni del teclado: si una no cabe, ninguna va más allá. */
Cambios mover (const Resultado&, const Eleccion&, double segundos, int semitonos, bool dejarAfinacion = false);
Cambios cambiarGolpe (const Resultado&, const Eleccion&, double segundos, const std::function<int (int)>& tono);   // batería
Cambios alargar (const Resultado&, const Eleccion&, double principio, double final);
Cambios borrar (const Resultado&, const Eleccion&);
Cambios fuerza (const Resultado&, const Eleccion&, int cuanto);
Cambios afinar (const Resultado&, const Eleccion&, double semitonos);
Cambios centrar (const Resultado&, const Eleccion&, const std::vector<AfinacionPista>&);
Cambios expresion (const Resultado&, const Eleccion&, const std::vector<AfinacionPista>&, double factor);   // 0 la deja recta en su centro
Cambios sinCurva (const Resultado&, const Eleccion&);
/** Escribe la nota en el semitono que de verdad suena, sin mover la afinación. */
Cambios encajar (const Resultado&, const Eleccion&, const std::vector<AfinacionPista>&);
Cambios dibujar (const Resultado&, Cual, std::vector<PuntoCurva> trazo);   // en segundos y semitonos respecto a la nota, por orden de tiempo
Cambios ajustar (const Resultado&, const Eleccion&, const Rejilla&, const Exportador::Cuantizacion&);   // el principio a la rejilla; la duración no cambia
Cambios restaurar (const Edicion&, const Eleccion&);
Eleccion dudosas (const Resultado&, int pista, double masCortas, int masFlojas);   // pista = -1: todas menos la batería
/** El pitch bend es de todo el canal: si otra nota de su pista suena a la vez, las movería a las dos. La que ya trae curva del motor sí la admite. */
bool admiteCurva (const Resultado&, Cual);
Eleccion conCurva (const Resultado&, const Eleccion&);      // las que la admiten

// Pistas.
juce::String nombreLibre (const Resultado&, const juce::String& instrumento, int menos = -1);   // «Piano», o «Piano 2» si ya hay uno
Paso renombrar (const Resultado&, int pista, const juce::String& nombre);
Paso cambiarInstrumento (const Resultado&, int pista, const juce::String& instrumento, int programa);
Paso crear (const Resultado&, const juce::String& instrumento, int programa, bool bateria);
Paso quitar (const Resultado&, int pista);
/** Lleva notas a otra pista del mismo tipo. Donde dos de distinta procedencia suenan a la vez, la que tuviera curva la pierde: el pitch bend
    movería a las dos. «sinCurva» dice cuántas, y «quedan», cómo se llaman ahora las que se han llevado. */
Paso pasar (const Edicion&, const Eleccion&, int destino, int* sinCurva = nullptr, Eleccion* quedan = nullptr);
Paso unir (const Edicion&, int pista, int destino, int* sinCurva = nullptr);
/** Deja una pista detectada como salió del motor: recupera las notas que se llevaron a otras, y devuelve las que vinieron de otras. */
Paso volver (const Edicion&, int pista);
}
