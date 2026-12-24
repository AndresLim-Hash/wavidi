// El MIDI hecho sonido, para escuchar las notas corregidas. El mismo timbre que escribe el motor en la escucha (motor/convertir.py).
#pragma once
#include "Musica.h"

/** No guarda nada entre bloques: cualquier trozo se puede pedir en cualquier orden y sale siempre igual. */
class Sintesis final
{
public:
    Sintesis (const Resultado&, double frecuencia, const std::function<bool (int pista)>& cuales = {});   // sin decir cuáles, todas
    void sumar (float* salida, juce::int64 desde, int n) const;
    /** Dónde suena algo, repartido por todo el audio. */
    std::vector<juce::int64> muestreo (int cuantos) const;
    juce::int64 fin() const { return voces.empty() ? 0 : voces.back().inicio + masLarga; }

private:
    struct Voz
    {
        juce::int64 inicio = 0;
        int largo = 0, golpe = -1, armonicos = 4;             // golpe: nota de batería, o -1
        double f = 0, dura = 0;
        float ganancia = 0;
        std::vector<std::pair<double, double>> curva;         // segundos desde el inicio y semitonos
        std::vector<double> ciclos;                           // los que lleva dados en cada punto de la curva
    };
    static double fase (const Voz&, double t, size_t& k);     // en ciclos
    double sr;
    std::vector<Voz> voces;                                   // por orden de inicio
    int masLarga = 0;
    std::shared_ptr<const std::vector<float>> ruido;
};
