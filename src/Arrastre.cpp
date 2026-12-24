#include "Arrastre.h"

#if JUCE_WINDOWS
#include <windows.h>
#include <process.h>
#include <shlobj.h>
#include <atomic>

namespace
{
struct Estado
{
    juce::File archivo;
    std::function<void()> alAcabar;
    bool prueba = false;
    DWORD interfaz = 0;                     // hilo de la ventana de la que sale
    std::atomic<int> preguntas { 0 };       // veces que Windows ha preguntado si seguir: 0 es que el arrastre no ha empezado de verdad
    std::atomic<bool> rescatado { false }, decidido { false };
};

bool botonPulsado() { return (GetAsyncKeyState (GetSystemMetrics (SM_SWAPBUTTON) != 0 ? VK_RBUTTON : VK_LBUTTON) & 0x8000) != 0; }

template <typename Interfaz> struct Com : Interfaz
{
    virtual ~Com() = default;
    HRESULT __stdcall QueryInterface (REFIID id, void** p) override
    {
        if (p == nullptr) return E_POINTER;
        *p = id == __uuidof (IUnknown) || id == __uuidof (Interfaz) ? static_cast<Interfaz*> (this) : nullptr;
        if (*p == nullptr) return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    ULONG __stdcall AddRef() override { return (ULONG) ++usos; }
    ULONG __stdcall Release() override { const auto n = --usos; if (n == 0) delete this; return (ULONG) n; }
    std::atomic<long> usos { 1 };
};

struct Fuente final : Com<IDropSource>
{
    explicit Fuente (Estado& e) : estado (e) {}
    HRESULT __stdcall QueryContinueDrag (BOOL escape, DWORD teclas) override
    {
        ++estado.preguntas;
        const bool suelto = (teclas & (MK_LBUTTON | MK_RBUTTON)) == 0;
        if (! escape && ! suelto && ! estado.rescatado) return S_OK;
        estado.decidido = true;
        // Rescatado: el botón se soltó hace rato y el ratón puede estar ya en otro sitio. Mejor nada que soltarlo donde no era.
        return escape || estado.rescatado || estado.prueba ? DRAGDROP_S_CANCEL : DRAGDROP_S_DROP;
    }
    HRESULT __stdcall GiveFeedback (DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
    Estado& estado;
};

/** El archivo, como lo ofrece el Explorador (CF_HDROP). */
struct Datos final : Com<IDataObject>
{
    explicit Datos (const juce::File& f) : ruta (f.getFullPathName().toWideCharPointer()) {}
    static FORMATETC formato() { return { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; }

    HRESULT __stdcall QueryGetData (FORMATETC* f) override
    {
        if (f == nullptr) return E_INVALIDARG;
        return f->cfFormat == CF_HDROP && (f->tymed & TYMED_HGLOBAL) != 0 && f->dwAspect == DVASPECT_CONTENT ? S_OK : DV_E_FORMATETC;
    }
    HRESULT __stdcall GetData (FORMATETC* f, STGMEDIUM* m) override
    {
        if (m == nullptr) return E_INVALIDARG;
        if (const auto r = QueryGetData (f); r != S_OK) return r;
        const auto texto = (ruta.size() + 1) * sizeof (wchar_t);
        auto h = GlobalAlloc (GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof (DROPFILES) + texto + sizeof (wchar_t));   // acaba en dos ceros
        if (h == nullptr) return E_OUTOFMEMORY;
        auto* d = static_cast<DROPFILES*> (GlobalLock (h));
        if (d == nullptr) { GlobalFree (h); return E_OUTOFMEMORY; }
        d->pFiles = sizeof (DROPFILES);
        d->fWide = TRUE;
        memcpy (d + 1, ruta.c_str(), texto);
        GlobalUnlock (h);
        m->tymed = TYMED_HGLOBAL; m->hGlobal = h; m->pUnkForRelease = nullptr;
        return S_OK;
    }
    HRESULT __stdcall EnumFormatEtc (DWORD sentido, IEnumFORMATETC** e) override
    {
        if (e == nullptr) return E_POINTER;
        *e = nullptr;
        const auto f = formato();
        return sentido == DATADIR_GET ? SHCreateStdEnumFmtEtc (1, &f, e) : E_NOTIMPL;
    }
    HRESULT __stdcall GetCanonicalFormatEtc (FORMATETC*, FORMATETC* f) override { if (f != nullptr) f->ptd = nullptr; return E_NOTIMPL; }
    HRESULT __stdcall GetDataHere (FORMATETC*, STGMEDIUM*) override { return DATA_E_FORMATETC; }
    HRESULT __stdcall SetData (FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }
    HRESULT __stdcall DAdvise (FORMATETC*, DWORD, IAdviseSink*, DWORD*) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT __stdcall DUnadvise (DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT __stdcall EnumDAdvise (IEnumSTATDATA**) override { return OLE_E_ADVISENOTSUPPORTED; }
    const std::wstring ruta;
};

unsigned __stdcall arrastrar (void* p)
{
    auto& e = *static_cast<Estado*> (p);
    if (SUCCEEDED (OleInitialize (nullptr)))
    {
        auto* fuente = new Fuente (e);
        auto* datos = new Datos (e.archivo);
        DWORD efecto = DROPEFFECT_NONE;
        // El ratón lo tiene cogido el hilo de la ventana: sin compartir su entrada, este puede no enterarse ni de que se mueve ni de que se suelta.
        const bool unidos = AttachThreadInput (GetCurrentThreadId(), e.interfaz, TRUE) != 0;
        if (e.prueba || botonPulsado()) DoDragDrop (datos, fuente, DROPEFFECT_COPY, &efecto);
        if (unidos) AttachThreadInput (GetCurrentThreadId(), e.interfaz, FALSE);
        datos->Release();
        fuente->Release();
        OleUninitialize();
    }
    return 0;
}

/** Por si aun así se pierde el aviso: vigila desde fuera (dentro, Windows no atiende relojes) y, si el botón lleva rato suelto, lo despierta. */
void vigilar (std::unique_ptr<Estado> e)
{
    unsigned hilo = 0;
    if (auto h = (HANDLE) _beginthreadex (nullptr, 0, arrastrar, e.get(), 0, &hilo))
    {
        for (DWORD suelto = 0; WaitForSingleObject (h, 50) == WAIT_TIMEOUT;)
        {
            suelto = botonPulsado() || e->decidido ? 0 : suelto + 50;
            if (suelto < (e->preguntas == 0 ? 300u : 5000u)) continue;   // ya empezado, puede ser que el otro programa tarde en contestar
            e->rescatado = true;
            PostThreadMessageW (hilo, WM_MOUSEMOVE, 0, 0);
        }
        CloseHandle (h);
    }
    if (e->alAcabar) juce::MessageManager::callAsync (std::move (e->alAcabar));
}

HMODULE sujetar()   // el DAW no puede descargar el plugin mientras quede un arrastre en marcha
{
    HMODULE m = nullptr;
    GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR> (&arrastrar), &m);
    return m;
}

unsigned __stdcall vigia (void* p)
{
    vigilar (std::unique_ptr<Estado> (static_cast<Estado*> (p)));
    HMODULE m = nullptr;
    GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR> (&arrastrar), &m);
    FreeLibraryAndExitThread (m, 0);
}

void empezar (const juce::File& f, std::function<void()> alAcabar, bool prueba)
{
    auto e = std::make_unique<Estado>();
    e->archivo = f; e->alAcabar = std::move (alAcabar); e->prueba = prueba; e->interfaz = GetCurrentThreadId();
    const auto m = sujetar();
    if (auto h = (HANDLE) _beginthreadex (nullptr, 0, vigia, e.get(), 0, nullptr)) { e.release(); CloseHandle (h); return; }
    if (m != nullptr) FreeLibrary (m);
    if (e->alAcabar) juce::MessageManager::callAsync (std::move (e->alAcabar));
}
}

void Arrastre::llevar (const juce::File& f, std::function<void()> alAcabar) { empezar (f, std::move (alAcabar), false); }
void Arrastre::llevarTarde (const juce::File& f, std::function<void()> alAcabar) { empezar (f, std::move (alAcabar), true); }

#else

void Arrastre::llevar (const juce::File& f, std::function<void()> alAcabar)
{
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, nullptr, std::move (alAcabar));
}
void Arrastre::llevarTarde (const juce::File&, std::function<void()> alAcabar) { juce::MessageManager::callAsync (std::move (alAcabar)); }

#endif
