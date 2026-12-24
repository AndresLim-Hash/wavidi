#include "Sintesis.h"
#include <random>

namespace
{
double golpe (int tono)
{
    switch (tono) { case 36: return 0.18; case 38: return 0.12; case 47: return 0.2; case 42: case 37: return 0.04; case 39: return 0.1; case 51: return 0.35; case 49: return 0.5; default: return 0.25; }
}

// Ciclos entre dos puntos cuando el tono va en línea recta de a a b semitonos: la integral exacta de 2^(c/12).
double tramo (double a, double b, double dt)
{
    const double k = (b - a) * std::log (2.0) / 12.0;
    return std::exp2 (a / 12.0) * dt * (std::abs (k) < 1.0e-6 ? 1.0 + k * 0.5 : std::expm1 (k) / k);
}
}

Sintesis::Sintesis (const Resultado& r, double frecuencia, const std::function<bool (int)>& cuales) : sr (frecuencia)
{
    static const auto unico = []
    {
        auto v = std::make_shared<std::vector<float>> (96000);
        std::mt19937 g (1); std::normal_distribution<float> d;
        for (auto& x : *v) x = d (g);
        return std::shared_ptr<const std::vector<float>> (v);
    }();
    ruido = unico;
    for (const auto& p : r.pistas)
        if (! cuales || cuales ((int) (&p - r.pistas.data())))
        for (const auto& n : p.notas)
        {
            Voz v;
            v.inicio = (juce::int64) (n.inicio * sr);
            v.ganancia = (float) (std::pow (n.vel / 127.0, 1.5) * 0.2);
            if (p.bateria)
            {
                v.golpe = n.tono;
                v.dura = golpe (n.tono);
                v.largo = juce::jmin ((int) (v.dura * sr), (int) ruido->size());
            }
            else
            {
                v.f = 440.0 * std::exp2 ((n.tono - 69) / 12.0);
                v.largo = (int) ((juce::jmin (n.fin - n.inicio, 12.0) + 0.04) * sr);
                while (v.armonicos > 0 && v.armonicos * v.f >= sr / 2.2) --v.armonicos;
                for (const auto& q : n.curva)
                {
                    const double t = q.t - n.inicio;
                    v.ciclos.push_back (v.curva.empty() ? std::exp2 (q.semitonos / 12.0) * t : v.ciclos.back() + tramo (v.curva.back().second, q.semitonos, t - v.curva.back().first));
                    v.curva.push_back ({ t, q.semitonos });
                }
            }
            masLarga = juce::jmax (masLarga, v.largo);
            voces.push_back (std::move (v));
        }
    std::stable_sort (voces.begin(), voces.end(), [] (const Voz& a, const Voz& b) { return a.inicio < b.inicio; });
}

double Sintesis::fase (const Voz& v, double t, size_t& k)
{
    if (v.curva.empty()) return v.f * t;
    while (k < v.curva.size() && v.curva[k].first <= t) ++k;                          // k: el primer punto después de t
    if (k == 0) return v.f * (v.ciclos[0] - std::exp2 (v.curva[0].second / 12.0) * (v.curva[0].first - t));
    const auto& [ta, a] = v.curva[k - 1];
    if (k == v.curva.size()) return v.f * (v.ciclos[k - 1] + std::exp2 (a / 12.0) * (t - ta));
    const auto& [tb, b] = v.curva[k];
    return v.f * (v.ciclos[k - 1] + tramo (a, a + (b - a) * (t - ta) / (tb - ta), t - ta));
}

void Sintesis::sumar (float* salida, juce::int64 desde, int n) const
{
    const auto hasta = desde + n;
    auto v = std::lower_bound (voces.begin(), voces.end(), desde - masLarga, [] (const Voz& a, juce::int64 x) { return a.inicio < x; });
    for (; v != voces.end() && v->inicio < hasta; ++v)
    {
        const int a = (int) juce::jmax ((juce::int64) 0, desde - v->inicio), b = (int) juce::jmin ((juce::int64) v->largo, hasta - v->inicio);
        if (a >= b) continue;
        auto* y = salida + (v->inicio - desde);
        if (v->golpe >= 0)
        {
            const bool grave = v->golpe == 36 || v->golpe == 47;
            for (int i = a; i < b; ++i)
            {
                const double t = i / sr;
                const double onda = grave ? std::sin (juce::MathConstants<double>::twoPi * ((v->golpe == 36 ? 55.0 : 110.0) * t + 3.0 * (1.0 - std::exp (-40.0 * t)))) * 2.0 : (*ruido)[(size_t) i] * 0.6;
                y[i] += v->ganancia * (float) (onda * std::exp (-t * 5.0 / v->dura));
            }
            continue;
        }
        // Con curva, el motor suma muestra a muestra empezando por la primera; medio paso de margen a cada lado da lo mismo.
        const double medio = v->curva.empty() ? 0.0 : 0.5 / sr, fin = (v->largo - 1) / sr;
        size_t k = 0, cero = 0;
        const double previa = v->curva.empty() ? 0.0 : fase (*v, -medio, cero);
        for (int i = a; i < b; ++i)
        {
            const double t = i / sr, w = juce::MathConstants<double>::twoPi * (fase (*v, t + medio, k) - previa);
            const double s = std::sin (w), c = std::cos (w), s2 = 2.0 * s * c, c2 = 1.0 - 2.0 * s * s;
            double onda = v->armonicos > 0 ? s : 0.0;
            if (v->armonicos > 1) onda += 0.5 * s2;
            if (v->armonicos > 2) onda += 0.25 * (s2 * c + c2 * s);
            if (v->armonicos > 3) onda += 0.125 * 2.0 * s2 * c2;
            y[i] += v->ganancia * (float) (onda * juce::jmin (1.0, t / 0.004) * std::exp (-1.2 * t) * juce::jlimit (0.0, 1.0, (fin - t) / 0.04));
        }
    }
}

std::vector<juce::int64> Sintesis::muestreo (int cuantos) const
{
    std::vector<juce::int64> s;
    for (int i = 0; i < cuantos && ! voces.empty(); ++i) s.push_back (voces[voces.size() * (size_t) i / (size_t) cuantos].inicio);
    return s;
}
