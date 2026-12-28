#include "Live.h"
#include "Sesiones.h"

using masterlink::Clip;

namespace
{
juce::String u8 (const char* t) { return juce::String::fromUTF8 (t); }
constexpr double holgura = 0.01;                            // segundos: lo que se le perdona a un clip que usa el archivo entero
constexpr double maxPulsos = 4096.0;
constexpr size_t maxNotas = 8192;                           // por clip: los límites de MASTER LINK
}

std::optional<Live::Origen> Live::Origen::leer (const juce::File& carpeta)
{
    const auto f = carpeta.getChildFile ("live.json");
    if (! f.existsAsFile()) return {};
    const auto v = juce::JSON::parse (f);
    if (! v.isObject()) return {};
    const double b = v["bpm"], s = v["semitonos"];
    return Origen { b >= 10.0 && b <= 1000.0 ? b : 0.0, std::isfinite (s) ? juce::jlimit (-60, 60, juce::roundToInt (s)) : 0 };
}

bool Live::Origen::escribir (const juce::File& carpeta) const
{
    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty ("bpm", bpm);
    o->setProperty ("semitonos", semitonos);
    return carpeta.getChildFile ("live.json").replaceWithText (juce::JSON::toString (juce::var (o.release())));
}

Live::Estado Live::estado (bool viva, const Clip& c)
{
    if (! viva) return Estado::sinSenal;
    if (c.kind == Clip::Kind::Midi) return Estado::esMidi;
    if (c.kind != Clip::Kind::Audio) return Estado::sinClip;
    return c.path.empty() || c.end <= c.start ? Estado::sinArchivo : Estado::listo;
}

Live::Origen Live::origen (const Clip& c)
{
    return { c.warped && c.bpm >= 10.0 && c.bpm <= 1000.0 ? c.bpm : 0.0, juce::jlimit (-60, 60, juce::roundToInt (c.semitones)) };
}

juce::File Live::carpetaClips() { return Sesiones::carpeta().getSiblingFile ("clips"); }

Live::Audio Live::audio (const Clip& c, const juce::File& carpeta)
{
    const juce::File origen (juce::String::fromUTF8 (c.path.c_str()));
    if (! origen.existsAsFile()) return { {}, u8 ("No se encuentra el audio del clip: ") + origen.getFullPathName() };
    juce::AudioFormatManager formatos;
    formatos.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> l (formatos.createReaderFor (origen));
    if (l == nullptr || l->sampleRate <= 0 || l->lengthInSamples <= 0) return { {}, u8 ("No se puede leer el audio del clip: ") + origen.getFileName() };
    const double dura = (double) l->lengthInSamples / l->sampleRate;
    if (c.start >= dura || c.end <= 0.0) return { {}, u8 ("El clip está vacío: no toca ninguna parte de su audio") };
    if (std::abs (c.start) < holgura && std::abs (c.end - dura) < holgura) return { origen, {} };

    // Lo que el clip deja en silencio antes o después del audio se conserva: así la nota del primer pulso sigue en el primer pulso.
    const auto desde = (juce::int64) std::llround (c.start * l->sampleRate), hasta = (juce::int64) std::llround (juce::jmin (c.end, dura + 60.0) * l->sampleRate);
    const auto huella = juce::String::toHexString ((origen.getFullPathName() + "|" + juce::String (origen.getLastModificationTime().toMilliseconds())
                                                    + "|" + juce::String (desde) + "|" + juce::String (hasta)).hashCode64());
    auto nombre = juce::File::createLegalFileName (juce::String::fromUTF8 (c.name.c_str())).substring (0, 60).trim();
    if (nombre.isEmpty()) nombre = origen.getFileNameWithoutExtension();
    const auto destino = carpeta.getChildFile (huella).getChildFile (nombre + ".wav");
    if (destino.existsAsFile()) return { destino, {} };     // el mismo tramo, ya copiado
    const auto noSePuede = u8 ("No se puede escribir en ") + carpeta.getFullPathName();
    if (! destino.getParentDirectory().createDirectory().wasOk()) return { {}, noSePuede };
    const juce::TemporaryFile temporal (destino);
    {
        const int canales = juce::jlimit (1, 2, (int) l->numChannels);
        std::unique_ptr<juce::OutputStream> s = temporal.getFile().createOutputStream();
        const auto e = s != nullptr ? juce::WavAudioFormat().createWriterFor (s, juce::AudioFormatWriterOptions().withSampleRate (l->sampleRate).withNumChannels (canales).withBitsPerSample (24)) : nullptr;
        if (e == nullptr) return { {}, noSePuede };
        juce::AudioBuffer<float> b (canales, 1 << 16);
        for (auto i = desde; i < hasta; i += b.getNumSamples())
        {
            const int n = (int) juce::jmin ((juce::int64) b.getNumSamples(), hasta - i);
            b.clear();
            if (! l->read (b.getArrayOfWritePointers(), canales, i, n) || ! e->writeFromAudioSampleBuffer (b, 0, n)) return { {}, noSePuede };
        }
        if (! e->flush()) return { {}, noSePuede };
    }
    return temporal.overwriteTargetFileWithTemporary() ? Audio { destino, {} } : Audio { {}, noSePuede };
}

std::vector<Live::Envio> Live::envios (const juce::MidiFile& f, int semitonos)
{
    std::vector<Envio> sal;
    const double ppq = f.getTimeFormat();
    if (ppq <= 0) return sal;
    for (int k = 0; k < f.getNumTracks(); ++k)
    {
        auto s = *f.getTrack (k);
        s.updateMatchedPairs();
        Envio e;
        for (const auto* p : s)
        {
            const auto& m = p->message;
            if (m.isTrackNameEvent()) e.nombre = m.getTextFromTextMetaEvent();
            if (! m.isNoteOn() || p->noteOffObject == nullptr) continue;
            const int tono = m.getNoteNumber() + (m.getChannel() == 10 ? 0 : semitonos);   // la batería no se transporta: serían otros golpes
            const double a = m.getTimeStamp() / ppq, dura = p->noteOffObject->message.getTimeStamp() / ppq - a;
            if (tono >= 0 && tono < 128 && dura > 0) e.notas.push_back ({ tono, a, dura, m.getVelocity() });
        }
        e.pulsos = s.getEndTime() / ppq;                    // Exportador acaba todas las pistas en el mismo final de compás
        if (! e.notas.empty()) sal.push_back (std::move (e));
    }
    return sal;
}

//==============================================================================
void Live::Mensajero::tonalidad (int tonica, int mascara, const juce::String& nombre)
{
    if (ocupado()) return;                                  // Live contesta a una orden cada vez
    cola.clear(); fallo = {}; hechos = 0; escala = nombre;
    orden = linea.tonalidad (tonica, mascara);
    if (orden == 0) return acabar (u8 ("MASTER LINK no contesta. Comprueba que sigue en una pista del proyecto"));
    desde = juce::Time::getMillisecondCounter();
    startTimer (20);
}

void Live::Mensajero::enviar (const juce::String& t, std::vector<Envio> clips, const juce::String& seccion)
{
    if (ocupado()) return;
    escala = {}; sufijo = seccion.isEmpty() ? juce::String() : " - " + seccion;
    titulo = t; cola = std::move (clips); fallo = {}; hechos = 0;
    if (cola.empty()) return acabar ("No hay notas que enviar");
    for (const auto& e : cola)
        if (e.notas.size() > maxNotas || e.pulsos > maxPulsos)
            return acabar (u8 ("«") + e.nombre + u8 ("» es demasiado larga para enviarla. Arrástrala como MIDI"));
    enPista = cola.size() > 1;
    pedir();
}

void Live::Mensajero::pedir()
{
    const auto& e = cola[hechos];
    orden = enPista ? linea.pista (e.nombre) : linea.clip ((cola.size() > 1 || titulo.isEmpty() ? e.nombre : titulo) + sufijo, e);
    if (orden == 0) return acabar (u8 ("MASTER LINK no contesta. Comprueba que sigue en una pista del proyecto"));
    desde = juce::Time::getMillisecondCounter();
    startTimer (20);
}

void Live::Mensajero::timerCallback()
{
    const auto r = linea.respuesta();
    if (r.ticket != orden)
    {
        if (juce::Time::getMillisecondCounter() - desde > (juce::uint32) espera) acabar (escala.isNotEmpty() ? u8 ("Live no ha contestado. Mira si ha cambiado la escala") : u8 ("Live no ha contestado. Mira si ha llegado antes de repetirlo"));
        return;
    }
    if (! r.ok) return acabar (r.error.empty() ? u8 ("Live no lo ha aceptado") : juce::String::fromUTF8 (r.error.c_str()));
    if (escala.isNotEmpty()) { hechos = 1; return acabar ({}); }
    if (enPista) { enPista = false; return pedir(); }
    if (++hechos == cola.size()) return acabar ({});
    enPista = true;
    pedir();
}

void Live::Mensajero::acabar (const juce::String& error) { stopTimer(); fallo = error; }

juce::String Live::Mensajero::texto() const
{
    const auto n = cola.size();
    if (escala.isNotEmpty()) return ocupado() ? u8 ("Cambiando la escala de Live…") : fallo.isNotEmpty() ? fallo : hechos > 0 ? u8 ("La escala de Live es ahora ") + escala : juce::String();
    if (ocupado()) return n > 1 ? "Enviando a Live: " + juce::String (hechos + 1) + " de " + juce::String (n) : juce::String (u8 ("Enviando a Live…"));
    if (fallo.isNotEmpty()) return hechos > 0 ? "Enviadas " + juce::String (hechos) + " de " + juce::String (n) + " pistas. " + fallo : fallo;
    if (hechos == 0) return {};
    return n > 1 ? juce::String (n) + " pistas nuevas en Live, en la vista Session" : juce::String ("Clip creado en Live, en la vista Session");
}
