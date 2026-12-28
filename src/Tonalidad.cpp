#include "Tonalidad.h"
#include <numeric>

juce::String Escala::nombre() const
{
    if (! hay()) return {};
    // Como se escriben de costumbre: Sib mayor, pero Sol# menor.
    static const char* const enMayor[] { "Do", "Reb", "Re", "Mib", "Mi", "Fa", "Fa#", "Sol", "Lab", "La", "Sib", "Si" };
    static const char* const enMenor[] { "Do", "Do#", "Re", "Mib", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "Sib", "Si" };
    const bool tercera = (mascara & (1 << 4)) != 0;
    const auto t = mascara == mayor ? juce::String ("mayor") : mascara == menor ? juce::String ("menor") : tipo;
    return juce::String ((tercera ? enMayor : enMenor)[tonica % 12]) + (t.isEmpty() ? juce::String() : " " + t);
}

Tonalidad Tonalidad::calcular (const Resultado& r, int transporte)
{
    static const double perfiles[2][12] {
        { .238, .006, .111, .006, .137, .094, .016, .214, .009, .080, .008, .081 },
        { .220, .006, .104, .123, .019, .103, .012, .214, .062, .022, .061, .052 } };
    double suena[12] {};
    int notas = 0;
    for (const auto& p : r.pistas)
        if (! p.bateria && ! p.quitada)
            for (const auto& n : p.notas) { suena[((n.tono + transporte) % 12 + 12) % 12] += juce::jmax (0.0, n.fin - n.inicio); ++notas; }
    if (notas < 8 || std::count_if (std::begin (suena), std::end (suena), [] (double x) { return x > 0; }) < 4) return {};

    auto parecido = [&] (const double* perfil, int tonica)
    {
        const double ma = std::accumulate (std::begin (suena), std::end (suena), 0.0) / 12.0, mb = std::accumulate (perfil, perfil + 12, 0.0) / 12.0;
        double ab = 0, aa = 0, bb = 0;
        for (int i = 0; i < 12; ++i) { const double a = suena[(i + tonica) % 12] - ma, b = perfil[i] - mb; ab += a * b; aa += a * a; bb += b * b; }
        return aa > 0 ? ab / std::sqrt (aa * bb) : 0.0;
    };
    Tonalidad t;
    double mejor = -2, segunda = -2;
    for (int m = 0; m < 2; ++m)
        for (int k = 0; k < 12; ++k)
        {
            const double c = parecido (perfiles[m], k);
            if (c > mejor) { segunda = mejor; mejor = c; t.escala = { k, m == 0 ? Escala::mayor : Escala::menor }; }
            else segunda = juce::jmax (segunda, c);
        }
    if (mejor <= 0) return {};
    t.clara = mejor - segunda >= 0.08;
    return t;
}

Eleccion Editar::fueraDeEscala (const Resultado& r, int pista, const Escala& escala, int transporte)
{
    Eleccion e;
    if (! escala.hay()) return e;
    for (int i = 0; i < (int) r.pistas.size(); ++i)
        if ((pista < 0 || i == pista) && ! r.pistas[(size_t) i].bateria)
            for (const auto& n : r.pistas[(size_t) i].notas) if (! escala.contiene (n.tono + transporte)) e.insert ({ i, n.id });
    return e;
}

Cambios Editar::aEscala (const Resultado& r, const Eleccion& e, const std::vector<AfinacionPista>& a, const Escala& escala, int transporte)
{
    Cambios cs;
    if (! escala.hay()) return cs;
    for (const auto& c : e)
    {
        const auto* n = buscar (r, c);
        if (n == nullptr || r.pistas[(size_t) c.pista].bateria || escala.contiene (n->tono + transporte)) continue;
        const auto& centros = a[(size_t) c.pista].centro;
        const auto k = (size_t) (n - r.pistas[(size_t) c.pista].notas.data());
        const int primero = k < centros.size() && centros[k] > 0 ? 1 : -1;
        for (int d = 1, hecho = 0; d < 12 && ! hecho; ++d)
            for (int s : { primero * d, -primero * d })
                if (! hecho && juce::isPositiveAndBelow (n->tono + s, 128) && escala.contiene (n->tono + s + transporte))
                {
                    for (auto& x : mover (r, { c }, 0.0, s)) cs.push_back (std::move (x));
                    hecho = 1;
                }
    }
    return cs;
}
