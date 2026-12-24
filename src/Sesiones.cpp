#include "Sesiones.h"

#if JUCE_WINDOWS
#include <windows.h>
#include <shellapi.h>
#endif

namespace
{
const char *const archivoFicha = "sesion.json", *const archivoCambios = "correcciones.dat";

/** Las carpetas se llaman «2026-12-23 154446 cancion». */
juce::Time fecha (const juce::File& c)
{
    const auto n = c.getFileName();
    if (n.length() < 17 || ! n.substring (0, 17).containsOnly ("0123456789- ")) return c.getCreationTime();
    auto num = [&] (int a, int b) { return n.substring (a, b).getIntValue(); };
    return { num (0, 4), num (5, 7) - 1, num (8, 10), num (11, 13), num (13, 15), num (15, 17), 0, true };
}

juce::int64 peso (const juce::File& c)
{
    juce::int64 s = 0;
    for (const auto& f : juce::RangedDirectoryIterator (c, true, "*", juce::File::findFiles)) s += f.getFileSize();
    return s;
}

bool deWindows (const juce::File& f)
{
   #if JUCE_WINDOWS
    // Si no cupiera en la papelera, Windows avisa antes de borrarla del todo: por eso no se usa File::moveToTrash, que calla.
    std::wstring ruta (f.getFullPathName().toWideCharPointer());
    ruta.push_back (0);
    SHFILEOPSTRUCTW o {};
    o.wFunc = FO_DELETE;
    o.pFrom = ruta.c_str();
    o.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOF_WANTNUKEWARNING;
    return SHFileOperationW (&o) == 0 && ! o.fAnyOperationsAborted && ! f.exists();
   #else
    return f.moveToTrash();
   #endif
}
}

void Sesion::contar (const Resultado& r)
{
    duracion = r.duracion;
    pistas.clear();
    for (const auto& p : r.pistas) if (! p.quitada) pistas.push_back ({ p.nombre, p.instrumento, p.bateria, (int) p.notas.size() });
}

std::optional<Sesion> Sesion::leer (const juce::File& c)
{
    Sesion s;
    s.carpeta = c;
    if (! s.resultado().existsAsFile()) return {};
    s.cuando = fecha (c);
    s.ocupa = peso (c);
    const auto v = juce::JSON::parse (c.getChildFile (archivoFicha));
    if (const auto* a = v["pistas"].getArray())
    {
        if (const auto r = v["audio"].toString(); juce::File::isAbsolutePath (r)) s.audio = juce::File (r);
        s.modo = v.getProperty ("modo", "auto").toString();
        s.duracion = v["duracion"];
        for (const auto& p : *a) s.pistas.push_back ({ p["nombre"].toString(), p["instrumento"].toString(), (bool) p["bateria"], (int) p["notas"] });
        s.cambios = v["cambios"]; s.pistasCambiadas = v["pistasCambiadas"];
        s.tempo = v["tempo"]; s.tempoUsado = v["tempoUsado"]; s.bend = v.getProperty ("bend", 2); s.division = v["division"]; s.fuerza = v.getProperty ("fuerza", 1.0);
        if (s.audio != juce::File()) return s;
    }
    const auto r = Resultado::leer (s.resultado());
    if (r == nullptr) return {};
    s.contar (*r);
    // Del audio solo queda el nombre, en el de la carpeta.
    s.audio = c.getChildFile (c.getFileName().substring (18).trim());
    s.escribirFicha();
    return s;
}

bool Sesion::escribirFicha() const
{
    auto o = std::make_unique<juce::DynamicObject>();
    juce::Array<juce::var> ps;
    for (const auto& p : pistas)
    {
        auto q = std::make_unique<juce::DynamicObject>();
        q->setProperty ("nombre", p.nombre); q->setProperty ("instrumento", p.instrumento); q->setProperty ("bateria", p.bateria); q->setProperty ("notas", p.notas);
        ps.add (q.release());
    }
    o->setProperty ("audio", audio.getFullPathName()); o->setProperty ("modo", modo); o->setProperty ("duracion", duracion); o->setProperty ("pistas", ps);
    o->setProperty ("cambios", cambios); o->setProperty ("pistasCambiadas", pistasCambiadas);
    o->setProperty ("tempo", tempo); o->setProperty ("tempoUsado", tempoUsado); o->setProperty ("bend", bend); o->setProperty ("division", division); o->setProperty ("fuerza", fuerza);
    const auto t = juce::JSON::toString (juce::var (o.release()));
    return carpeta.getChildFile (archivoFicha).replaceWithText (t, false, false, "\n");
}

juce::ValueTree Sesion::correcciones (const juce::File& c)
{
    juce::MemoryBlock b;
    return c.getChildFile (archivoCambios).loadFileAsData (b) && b.getSize() > 0 ? juce::ValueTree::readFromData (b.getData(), b.getSize()) : juce::ValueTree ("WAVIDI");
}

juce::ValueTree Sesion::correcciones (const Resultado& d, const Resultado& a)
{
    juce::ValueTree t ("WAVIDI");
    if (const auto b = Edicion::guardar (d, a); ! b.isEmpty()) t.setProperty ("correcciones", b, nullptr);
    if (const auto p = Edicion::guardarPistas (d, a); p.isValid()) t.appendChild (p, nullptr);
    return t;
}

bool Sesion::escribir (const Resultado& d, const Resultado& a, int cuantas)
{
    if (! resultado().existsAsFile()) return false;            // la han borrado entre tanto: no se deja una carpeta a medias
    contar (a);
    cambios = cuantas;
    const auto t = correcciones (d, a);
    pistasCambiadas = t.getNumChildren() > 0;
    const auto f = carpeta.getChildFile (archivoCambios);
    bool bien = true;
    if (t.getNumProperties() == 0 && t.getNumChildren() == 0) bien = f.deleteFile();
    else
    {
        juce::MemoryOutputStream m;
        t.writeToStream (m);
        bien = f.replaceWithData (m.getData(), m.getDataSize());
    }
    return bien && escribirFicha();
}

//==============================================================================
void Autoguardado::apuntar (Nota n)
{
    { const juce::ScopedLock l (cerrojo); pendiente = std::move (n); desde = juce::Time::getMillisecondCounter(); }
    if (! isThreadRunning()) startThread (juce::Thread::Priority::low);
    notify();
}

bool Autoguardado::acabar()
{
    const juce::ScopedLock e (escribiendo);
    std::optional<Nota> n;
    { const juce::ScopedLock l (cerrojo); std::swap (n, pendiente); }
    if (n) bien = n->sesion.escribir (*n->detectado, *n->actual, n->cambiadas);
    return bien;
}

void Autoguardado::run()
{
    while (! threadShouldExit())
    {
        int falta = -1;
        { const juce::ScopedLock l (cerrojo); if (pendiente) falta = juce::jmax (0, espera - (int) (juce::Time::getMillisecondCounter() - desde)); }
        if (falta == 0) acabar();
        else wait (falta);
    }
}

//==============================================================================
std::function<bool (const juce::File&)> Sesiones::papelera = deWindows;

juce::File Sesiones::carpeta()
{
    if (const auto e = juce::SystemStats::getEnvironmentVariable ("WAVIDI_SESIONES", {}); juce::File::isAbsolutePath (e)) return juce::File (e);   // para las pruebas
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Blackpanda/WAVIDI/sesiones");
}

void Sesiones::mirar()
{
    ++pedidas;
    if (! isThreadRunning()) startThread (juce::Thread::Priority::low);
    notify();
}

void Sesiones::run()
{
    while (! threadShouldExit())
    {
        const int turno = pedidas.load();
        if (turno == leidas.load()) { wait (-1); continue; }
        auto carpetas = carpeta().findChildFiles (juce::File::findDirectories, false);
        std::sort (carpetas.begin(), carpetas.end(), [] (const auto& a, const auto& b) { return a.getFileName() > b.getFileName(); });
        std::vector<Sesion> v;
        auto poner = [&] { { const juce::ScopedLock l (cerrojo); hechas = v; } ++cuenta; };
        const bool primera = cuenta.load() == 0;
        auto ultima = juce::Time::getMillisecondCounter();
        for (const auto& c : carpetas)
        {
            if (threadShouldExit()) return;
            if (auto s = Sesion::leer (c)) v.push_back (std::move (*s));
            // La primera vez se van enseñando; después, la lista de antes sigue ahí hasta tener la nueva.
            if (primera && juce::Time::getMillisecondCounter() - ultima > 200) { poner(); ultima = juce::Time::getMillisecondCounter(); }
        }
        poner();
        leidas = turno;
    }
}

juce::File Sesiones::laDeAqui (const juce::String& ruta)
{
    const auto partes = juce::StringArray::fromTokens (ruta.replaceCharacter ('\\', '/'), "/", {});
    if (partes.size() < 2) return {};
    const auto c = carpeta().getChildFile (partes[partes.size() - 2]);
    return c.getParentDirectory() == carpeta() ? c.getChildFile ("resultado.json") : juce::File();
}

bool Sesiones::aPapelera (const Sesion& s)
{
    // Solo una conversión de las nuestras, nunca otra carpeta.
    return s.carpeta.getParentDirectory() == carpeta() && s.resultado().existsAsFile() && papelera (s.carpeta);
}
