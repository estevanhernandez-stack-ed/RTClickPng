#include "pch.h"
#include "ConvertToPngCommand.h"
#include "ShowInMainMenuCommand.h"

// WRL's Module<InProc> StaticStorage is over-aligned by design; the SDK header raises C4324 when
// instantiated, and /WX would fail the build on it.  Scoped to this file, the only Module user.
#pragma warning(disable: 4324)
#include "ParentCommand.h"

using namespace rtclick;

std::atomic<long> g_dllRefCount = 0;
HMODULE g_hModule = nullptr;

// Classic COM class factory — one template instantiation per IExplorerCommand CLSID.
template <typename TCommand>
class CommandClassFactory :
    public RuntimeClass<RuntimeClassFlags<ClassicCom>, IClassFactory>
{
public:
    IFACEMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** out) noexcept override
    {
        *out = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        auto cmd = Microsoft::WRL::Make<TCommand>();
        if (!cmd) return E_OUTOFMEMORY;
        return cmd->QueryInterface(riid, out);
    }
    IFACEMETHODIMP LockServer(BOOL lock) noexcept override
    {
        if (lock) ++g_dllRefCount;
        else      --g_dllRefCount;
        return S_OK;
    }
};

extern "C" BOOL WINAPI DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_hModule = hModule;
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}

extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, LPVOID* ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = nullptr;

    // Create the WRL module before any object exists: RuntimeClass objects only count themselves
    // toward DllCanUnloadNow once the module singleton is alive.
    Microsoft::WRL::Module<Microsoft::WRL::InProc>::GetModule();

    if (IsEqualCLSID(clsid, CLSID_ConvertToPngCommand))
    {
        auto f = Microsoft::WRL::Make<CommandClassFactory<ConvertToPngCommand>>();
        return f ? f->QueryInterface(riid, ppv) : E_OUTOFMEMORY;
    }
    if (IsEqualCLSID(clsid, CLSID_CopyAsPngCommand))
    {
        auto f = Microsoft::WRL::Make<CommandClassFactory<CopyAsPngCommand>>();
        return f ? f->QueryInterface(riid, ppv) : E_OUTOFMEMORY;
    }
    if (IsEqualCLSID(clsid, CLSID_ConvertToJpegCommand))
    {
        auto f = Microsoft::WRL::Make<CommandClassFactory<ConvertToJpegCommand>>();
        return f ? f->QueryInterface(riid, ppv) : E_OUTOFMEMORY;
    }
    if (IsEqualCLSID(clsid, CLSID_CopyAsJpegCommand))
    {
        auto f = Microsoft::WRL::Make<CommandClassFactory<CopyAsJpegCommand>>();
        return f ? f->QueryInterface(riid, ppv) : E_OUTOFMEMORY;
    }
    if (IsEqualCLSID(clsid, CLSID_OpenSettingsCommand))
    {
        auto f = Microsoft::WRL::Make<CommandClassFactory<OpenSettingsCommand>>();
        return f ? f->QueryInterface(riid, ppv) : E_OUTOFMEMORY;
    }
    if (IsEqualCLSID(clsid, CLSID_ShowInMainMenuCommand))
    {
        auto f = Microsoft::WRL::Make<CommandClassFactory<ShowInMainMenuCommand>>();
        return f ? f->QueryInterface(riid, ppv) : E_OUTOFMEMORY;
    }
    if (IsEqualCLSID(clsid, CLSID_RightClickPngParent))
    {
        auto f = Microsoft::WRL::Make<CommandClassFactory<RightClickPngParentCommand>>();
        return f ? f->QueryInterface(riid, ppv) : E_OUTOFMEMORY;
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}

extern "C" HRESULT WINAPI DllCanUnloadNow()
{
    // Live objects (commands, the submenu enumerator, factories) plus explicit LockServer locks.
    // dllhost calls CoFreeUnusedLibraries; unloading under a live object crashes the surrogate.
    auto& module = Microsoft::WRL::Module<Microsoft::WRL::InProc>::GetModule();
    return (module.GetObjectCount() == 0 && g_dllRefCount.load() == 0) ? S_OK : S_FALSE;
}
