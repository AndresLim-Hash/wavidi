#ifdef _WIN32
// Suelta archivos sobre una ventana por el mecanismo real de Windows (OLE), con el objeto de datos que crea el Explorador. Sin mover el ratón.
#include <windows.h>
#include <shlobj.h>
#include <psapi.h>
#include <string>
#include <vector>

/** Lo que llega a una ventana cuando alguien escribe en ella. Solo a las de este programa. */
void mandarTeclas (void* ventana, const std::string& texto) { for (const char c : texto) PostMessageW ((HWND) ventana, WM_CHAR, (WPARAM) (unsigned char) c, 1); }

/** Como estaría esa tecla al atender un mensaje; no toca el teclado. 0 = ninguna. */
extern const int teclaCtrl = VK_CONTROL, teclaMayus = VK_SHIFT;
void ponerTecla (int tecla, bool pulsada)
{
    BYTE t[256] {};
    if (tecla == 0 || ! GetKeyboardState (t)) return;
    t[tecla] = pulsada ? 0x80 : 0;
    SetKeyboardState (t);
}

/** Lo que tiene ocupado este programa: memoria propia, asas del sistema, objetos de dibujo y ventanas. */
struct Recursos { double memoriaMB; int asas, graficos, ventanas; };
Recursos recursosDelProceso()
{
    PROCESS_MEMORY_COUNTERS_EX m {}; m.cb = sizeof (m);
    GetProcessMemoryInfo (GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &m, sizeof (m));
    DWORD asas = 0; GetProcessHandleCount (GetCurrentProcess(), &asas);
    return { (double) m.PrivateUsage / 1048576.0, (int) asas, (int) GetGuiResources (GetCurrentProcess(), GR_GDIOBJECTS), (int) GetGuiResources (GetCurrentProcess(), GR_USEROBJECTS) };
}

/** accion: 0 = entrar y salir, 1 = soltar. Devuelve el efecto que ofrece la ventana (0 = no lo acepta), o -1 si algo falla. */
int arrastrarSobre (void* ventana, const std::vector<std::wstring>& archivos, const std::wstring& texto, int accion, void (*mientras)())
{
    const auto w = (HWND) ventana;
    auto* destino = (IDropTarget*) GetPropW (w, L"OleDropTargetInterface");
    if (destino == nullptr) return -1;
    std::vector<PIDLIST_ABSOLUTE> ids;
    for (const auto& a : archivos)
    {
        PIDLIST_ABSOLUTE p = nullptr;
        if (FAILED (SHParseDisplayName (a.c_str(), nullptr, &p, 0, nullptr))) return -1;
        ids.push_back (p);
    }
    IDataObject* datos = nullptr;
    HRESULT hr = E_FAIL;
    if (ids.empty()) hr = SHCreateDataObject (nullptr, 0, nullptr, nullptr, IID_PPV_ARGS (&datos));
    else
    {
        IShellItemArray* lista = nullptr;   // así se obtiene el mismo objeto que arrastra el Explorador
        hr = SHCreateShellItemArrayFromIDLists ((UINT) ids.size(), (PCIDLIST_ABSOLUTE_ARRAY) ids.data(), &lista);
        if (SUCCEEDED (hr)) { hr = lista->BindToHandler (nullptr, BHID_DataObject, IID_PPV_ARGS (&datos)); lista->Release(); }
        FORMATETC f { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        if (SUCCEEDED (hr) && datos->QueryGetData (&f) != S_OK) hr = E_FAIL;
    }
    for (auto* p : ids) CoTaskMemFree (p);
    if (FAILED (hr)) return -1;
    if (! texto.empty())
    {
        FORMATETC f { CF_UNICODETEXT, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        STGMEDIUM m {};
        m.tymed = TYMED_HGLOBAL;
        m.hGlobal = GlobalAlloc (GMEM_MOVEABLE, (texto.size() + 1) * sizeof (wchar_t));
        memcpy (GlobalLock (m.hGlobal), texto.c_str(), (texto.size() + 1) * sizeof (wchar_t));
        GlobalUnlock (m.hGlobal);
        if (FAILED (datos->SetData (&f, &m, TRUE))) return -1;
    }
    RECT r;
    GetWindowRect (w, &r);
    const POINTL p { (r.left + r.right) / 2, (r.top + r.bottom) / 2 };
    DWORD efecto = DROPEFFECT_COPY | DROPEFFECT_LINK;
    destino->DragEnter (datos, MK_LBUTTON, p, &efecto);
    DWORD encima = DROPEFFECT_COPY | DROPEFFECT_LINK;
    destino->DragOver (MK_LBUTTON, p, &encima);
    if (mientras != nullptr) mientras();
    if (accion == 1 && encima != DROPEFFECT_NONE)   // si la ventana no lo acepta, Windows sale de ella en vez de soltar
    {
        DWORD e = DROPEFFECT_COPY | DROPEFFECT_LINK; destino->Drop (datos, 0, p, &e);
    }
    else destino->DragLeave();
    datos->Release();
    return (int) encima;
}

#else
// En Mac: las teclas se entregan a la ventana por JUCE. Lo demás (arrastrar como el Explorador, medir recursos) solo se prueba en Windows.
#include <juce_gui_basics/juce_gui_basics.h>
#include <string>

void mandarTeclas (void* ventana, const std::string& texto)
{
    juce::MessageManager::callAsync ([ventana, texto]
    {
        for (const char c : texto)
            for (int i = 0; i < juce::ComponentPeer::getNumPeers(); ++i)
                if (auto* p = juce::ComponentPeer::getPeer (i); p->getNativeHandle() == ventana)
                    { p->handleKeyPress (juce::KeyPress (c == '\r' ? juce::KeyPress::returnKey : (int) c, {}, (juce::juce_wchar) (unsigned char) c)); break; }
    });
}
extern const int teclaCtrl = 1, teclaMayus = 2;
void ponerTecla (int, bool) {}
struct Recursos { double memoriaMB; int asas, graficos, ventanas; };
Recursos recursosDelProceso() { return {}; }
#endif
