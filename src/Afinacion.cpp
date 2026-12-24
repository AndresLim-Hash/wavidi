#include "Afinacion.h"

namespace
{
constexpr double paso = 0.005;
constexpr float minVibrato = 0.12f, minRecorrido = 0.5f, minVelocidad = 1.5f;   // semitonos, semitonos y semitonos por segundo

/** Un tramo de afinación sin interrupciones, en alturas absolutas y a paso fijo. Puede abarcar varias notas ligadas. */
struct Tramo
{
    double t0 = 0;
    std::vector<float> p;
    double t (double i) const { return t0 + i * paso; }
    double fin() const { return t ((double) p.size() - 1.0); }
};

std::vector<Tramo> tramos (const PistaVista& pista)
{
    std::vector<std::pair<double, float>> pts;
    for (const auto& n : pista.notas)
        for (const auto& c : n.curva)
            if (c.t >= n.inicio - 0.01 && c.t <= n.fin + 0.01) pts.emplace_back (c.t, (float) (n.tono + c.semitonos));
    std::stable_sort (pts.begin(), pts.end(), [] (const auto& x, const auto& y) { return x.first < y.first; });
    std::vector<Tramo> sal;
    for (size_t i = 0; i < pts.size();)
    {
        size_t j = i + 1;
        while (j < pts.size() && pts[j].first - pts[j - 1].first < 0.03 && std::abs (pts[j].second - pts[j - 1].second) < 1.0f) ++j;
        Tramo tr;
        tr.t0 = pts[i].first;
        const int n = (int) std::floor ((pts[j - 1].first - tr.t0) / paso + 1e-6) + 1;
        for (size_t k = i; (int) tr.p.size() < n;)
        {
            const double t = tr.t ((double) tr.p.size());
            while (k + 1 < j - 1 && pts[k + 1].first < t) ++k;
            const auto& [ta, a] = pts[k];
            const auto& [tb, b] = pts[juce::jmin (k + 1, j - 1)];
            tr.p.push_back (tb > ta ? a + (b - a) * (float) juce::jlimit (0.0, 1.0, (t - ta) / (tb - ta)) : a);
        }
        if (tr.p.size() >= 8) sal.push_back (std::move (tr));
        i = j;
    }
    return sal;
}

/** Media en una ventana centrada, de ancho distinto en cada punto. En los bordes se estrecha por los dos lados, para no inventar pendiente. */
std::vector<float> media (const std::vector<float>& x, const std::vector<int>& lado)
{
    std::vector<double> s { 0.0 };
    for (float v : x) s.push_back (s.back() + v);
    std::vector<float> y (x.size());
    const int n = (int) x.size();
    for (int i = 0; i < n; ++i)
    {
        const int l = juce::jmin (lado[(size_t) i], i, n - 1 - i);
        y[(size_t) i] = (float) ((s[(size_t) (i + l + 1)] - s[(size_t) (i - l)]) / (2 * l + 1));
    }
    return y;
}
std::vector<float> media (const std::vector<float>& x, int lado) { return media (x, std::vector<int> (x.size(), lado)); }

struct Ondulacion { double a, b; float hz, fondo; };

/** Vibrato: subidas y bajadas alternas, regulares en tiempo y en tamaño, entre 3 y 10 por segundo. */
std::vector<Ondulacion> vibratos (const std::vector<float>& p)
{
    const auto lento = media (p, juce::roundToInt (0.1 / paso));
    std::vector<float> d (p.size());
    for (size_t i = 0; i < p.size(); ++i) d[i] = p[i] - lento[i];

    // Picos y valles que destacan al menos la mitad del vibrato más pequeño que se admite.
    std::vector<int> e;
    int alto = 0, bajo = 0, sentido = 0;
    for (int i = 1; i < (int) d.size(); ++i)
    {
        const auto v = d[(size_t) i];
        if (v > d[(size_t) alto]) alto = i;
        if (v < d[(size_t) bajo]) bajo = i;
        if (sentido >= 0 && d[(size_t) alto] - v > minVibrato) { if (sentido > 0 || alto > 0) e.push_back (alto); sentido = -1; bajo = i; }
        else if (sentido <= 0 && v - d[(size_t) bajo] > minVibrato) { if (sentido < 0 || bajo > 0) e.push_back (bajo); sentido = 1; alto = i; }
    }
    auto fondo = [&] (size_t k)   // medido contra los dos vecinos: una subida lenta de la voz no cuenta
        { return std::abs (p[(size_t) e[k]] - 0.5f * (p[(size_t) e[k - 1]] + p[(size_t) e[k + 1]])) * 0.5f; };
    auto medio = [&] (size_t k) { return (e[k + 1] - e[k]) * paso; };

    std::vector<Ondulacion> sal;
    for (size_t i = 0; i + 1 < e.size();)
    {
        size_t j = i;                                       // de e[i] a e[j] es regular
        std::vector<double> tiempos;
        std::vector<float> fondos;
        while (j + 1 < e.size())
        {
            const double m = medio (j);
            if (m < 0.05 || m > 0.165) break;
            if (! tiempos.empty())
            {
                auto o = tiempos; std::nth_element (o.begin(), o.begin() + (std::ptrdiff_t) o.size() / 2, o.end());
                if (const double q = m / o[o.size() / 2]; q < 0.6 || q > 1.65) break;
                const float f = fondo (j);
                if (f < minVibrato) break;
                if (! fondos.empty() && (f < 0.35f * fondos.back() || f > 2.8f * fondos.back())) break;
                fondos.push_back (f);
            }
            tiempos.push_back (m);
            ++j;
        }
        if (tiempos.size() >= 4)                            // dos ondulaciones enteras
        {
            std::nth_element (fondos.begin(), fondos.begin() + (std::ptrdiff_t) fondos.size() / 2, fondos.end());
            const float f = fondos[fondos.size() / 2];
            // Uno pequeño tiene que durar más para creérselo: una voz recta también tiembla (medido con VocalSet, wavidi_fase5_informe.md).
            if (0.5 * (double) (tiempos.size() + 1) < juce::jlimit (2.0, 5.0, 0.6 / f)) { ++i; continue; }
            // Al quitar la media aparece un pico de más justo antes de empezar y después de acabar: ahí la voz aún no se ha movido.
            auto entero = [&] (size_t k) { return std::abs (p[(size_t) e[k]] - p[(size_t) e[k + 1]]) > 1.4f * f; };
            size_t x = i, y = j;
            while (x + 1 < y && ! entero (x)) ++x;
            while (y > x + 1 && ! entero (y - 1)) --y;
            const size_t borde = y - x > 5 ? 1 : 0;         // la primera y la última caen algo movidas: para la velocidad no cuentan si hay más
            const double medio1 = (e[y - borde] - e[x + borde]) * paso / (double) (y - x - 2 * borde);
            sal.push_back ({ e[x] * paso - medio1 * 0.5, e[y] * paso + medio1 * 0.5, (float) (0.5 / medio1), f });
            i = j;
        }
        else ++i;
    }
    return sal;
}

struct Recorrido { int a, b; float x0, x1; };

/** Cambios de altura sostenidos en un mismo sentido, recortados a donde de verdad empiezan y acaban. */
std::vector<Recorrido> recorridos (const std::vector<float>& s)
{
    const int n = (int) s.size(), l = juce::roundToInt (0.03 / paso);
    auto vel = [&] (int i) { const int a = juce::jmax (0, i - l), b = juce::jmin (n - 1, i + l); return (float) ((s[(size_t) b] - s[(size_t) a]) / ((b - a) * paso)); };
    std::vector<Recorrido> sal;
    for (int i = 0; i < n;)
    {
        const float v = vel (i);
        if (std::abs (v) < minVelocidad) { ++i; continue; }
        int j = i + 1;
        while (j < n && vel (j) * v > 0 && std::abs (vel (j)) >= minVelocidad) ++j;
        int a = i, b = j - 1;
        while (a > 0 && vel (a - 1) * v > 0 && std::abs (vel (a - 1)) > 0.4f) --a;   // los principios y finales suaves
        while (b + 1 < n && vel (b + 1) * v > 0 && std::abs (vel (b + 1)) > 0.4f) ++b;
        i = b + 1;                                          // si afloja a medio camino sin pararse, sigue siendo el mismo
        const float x0 = s[(size_t) a], x1 = s[(size_t) b], total = std::abs (x1 - x0), nada = juce::jmin (0.12f, 0.06f * total);
        while (a < b && std::abs (s[(size_t) (a + 1)] - x0) < nada) ++a;
        while (b > a && std::abs (s[(size_t) (b - 1)] - x1) < nada) --b;
        if (total >= minRecorrido) sal.push_back ({ a, b, x0, x1 });
    }
    return sal;
}

float mediana (std::vector<float> v)
{
    if (v.empty()) return 0.0f;
    std::nth_element (v.begin(), v.begin() + (std::ptrdiff_t) v.size() / 2, v.end());
    return v[v.size() / 2];
}
}

AfinacionPista AfinacionPista::analizar (const PistaVista& pista)
{
    constexpr double cerca = 0.045;                         // margen con el principio o el final de la nota
    const auto& notas = pista.notas;
    AfinacionPista r;
    r.centro.assign (notas.size(), 0.0f);
    std::vector<int> orden;                                 // las que tienen curva, por tiempo
    for (int i = 0; i < (int) notas.size(); ++i) if (! notas[(size_t) i].curva.empty()) orden.push_back (i);
    std::stable_sort (orden.begin(), orden.end(), [&] (int a, int b) { return notas[(size_t) a].inicio < notas[(size_t) b].inicio; });
    r.hay = ! orden.empty();
    auto nota = [&] (int k) -> const NotaVista& { return notas[(size_t) orden[(size_t) k]]; };
    std::vector<std::vector<float>> sostenido (notas.size()), todo (notas.size());

    int primera = 0;
    for (const auto& tr : tramos (pista))
    {
        while (primera + 1 < (int) orden.size() && nota (primera).fin < tr.t0 + 1e-6) ++primera;
        int ultima = primera;
        while (ultima + 1 < (int) orden.size() && nota (ultima + 1).inicio < tr.fin()) ++ultima;

        const auto p = media (media (tr.p, 1), 1);
        const auto ondas = vibratos (p);
        std::vector<int> lado (p.size(), 1);
        for (const auto& o : ondas)
            for (int i = juce::jmax (0, (int) (o.a / paso)); i < juce::jmin ((int) p.size(), (int) (o.b / paso) + 1); ++i)
                lado[(size_t) i] = juce::roundToInt (0.5 / o.hz / paso);
        const auto s = media (p, lado);                     // la afinación sin el vibrato

        for (const auto& o : ondas)
            for (int k = primera; k <= ultima; ++k)
            {
                const double a = juce::jmax (tr.t0 + o.a, nota (k).inicio, tr.t0), b = juce::jmin (tr.t0 + o.b, nota (k).fin, tr.fin());
                if ((b - a) * o.hz >= 1.5) r.gestos.push_back ({ Gesto::vibrato, orden[(size_t) k], a, b, o.fondo, o.hz });
            }

        std::vector<bool> moviendo (p.size(), false);
        for (const auto& m : recorridos (s))
        {
            const double a = tr.t (m.a), b = tr.t (m.b);
            const float x0 = m.x0, x1 = m.x1;
            bool ondula = false;                            // restos de un vibrato que no se han quitado del todo
            for (const auto& o : ondas)
                ondula = ondula || (juce::jmin (b, tr.t0 + o.b + 0.25 / o.hz) - juce::jmax (a, tr.t0 + o.a - 0.25 / o.hz) > 0.5 * (b - a) && std::abs (x1 - x0) < 2.0f * o.fondo);
            if (ondula) continue;
            for (int i = m.a; i <= m.b; ++i) moviendo[(size_t) i] = true;

            int i = primera, j = primera;                   // en qué notas empieza y acaba
            while (i < ultima && nota (i + 1).inicio <= a + 1e-6) ++i;
            while (j < ultima && nota (j + 1).inicio <= b + 1e-6) ++j;
            auto ligadas = [&] (int k) { return nota (k + 1).inicio - nota (k).fin < 0.05; };
            auto mas = [&] (float x, int k, int otra) { return std::abs (x - (float) nota (k).tono) < std::abs (x - (float) nota (otra).tono); };
            // El corte entre dos notas ligadas puede caer al principio o al final del recorrido: manda a qué tono se parece cada extremo.
            if (i == j && i > primera && a - nota (i).inicio < 0.06 && ligadas (i - 1) && mas (x0, i - 1, i)) --i;
            else if (i == j && j < ultima && nota (j).fin - b < 0.06 && ligadas (j) && mas (x1, j + 1, j)) ++j;

            const float recorre = x1 - x0;
            if (nota (i).tono == nota (j).tono && i != j)   // la misma nota otra vez no es un enlace: el gesto es de la que lo hace casi todo
                (nota (j).inicio - a > b - nota (j).inicio ? j = i : i = j);
            if (i != j) { r.gestos.push_back ({ Gesto::enlace, orden[(size_t) i], a, b, recorre, 0.0f, orden[(size_t) j] }); continue; }
            const bool alPrincipio = a - juce::jmax (nota (i).inicio, tr.t0) < cerca, alFinal = juce::jmin (nota (i).fin, tr.fin()) - b < cerca;
            r.gestos.push_back ({ alPrincipio == alFinal ? Gesto::desliza : alPrincipio ? Gesto::entrada : Gesto::salida, orden[(size_t) i], a, b, recorre });
        }
        for (int k = primera, i = 0; i < (int) p.size(); ++i)
        {
            while (k < ultima && nota (k + 1).inicio <= tr.t (i)) ++k;
            const float d = s[(size_t) i] - (float) nota (k).tono;
            todo[(size_t) orden[(size_t) k]].push_back (d);
            if (! moviendo[(size_t) i]) sostenido[(size_t) orden[(size_t) k]].push_back (d);
        }
    }
    for (size_t i = 0; i < notas.size(); ++i)
        r.centro[i] = ! todo[i].empty() ? mediana (sostenido[i].size() >= 6 ? sostenido[i] : todo[i])
                    : notas[i].exacto >= 0.0f ? notas[i].exacto - (float) notas[i].tono : 0.0f;
    std::stable_sort (r.gestos.begin(), r.gestos.end(), [] (const auto& x, const auto& y) { return x.a < y.a; });
    return r;
}

int notasRecortadas (const std::vector<PistaVista>& pistas, int bend)
{
    int n = 0;
    for (const auto& p : pistas)
        for (const auto& x : p.notas)
            n += std::any_of (x.curva.begin(), x.curva.end(), [&] (const auto& c) { return c.t < x.fin && std::abs (c.semitonos) > bend + 0.05; });
    return n;
}
