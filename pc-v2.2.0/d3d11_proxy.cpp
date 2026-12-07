#include <windows.h>
#include <cstdint>

void init_modloader_once();

namespace {

HMODULE g_real_d3d11 = nullptr;
INIT_ONCE g_d3d11_once = INIT_ONCE_STATIC_INIT;

BOOL CALLBACK load_real_d3d11_cb(PINIT_ONCE, PVOID, PVOID*) {
    char sys_dir[MAX_PATH] = {};
    UINT n = GetSystemDirectoryA(sys_dir, MAX_PATH);
    if (n > 0 && n < MAX_PATH - 16) {
        lstrcatA(sys_dir, "\\d3d11.dll");
        g_real_d3d11 = LoadLibraryA(sys_dir);
    }
    return TRUE;
}

HMODULE get_real_d3d11() {
    InitOnceExecuteOnce(&g_d3d11_once, load_real_d3d11_cb, nullptr, nullptr);
    return g_real_d3d11;
}

} // namespace

extern "C" {

using FnD3D11CreateDevice = HRESULT(WINAPI*)(
    void*, UINT, HMODULE, UINT, const UINT*, UINT, UINT, void**, UINT*, void**);

using FnD3D11CreateDeviceAndSwapChain = HRESULT(WINAPI*)(
    void*, UINT, HMODULE, UINT, const UINT*, UINT, UINT, const void*, void**, void**, UINT*, void**);

HRESULT WINAPI proxy_D3D11CreateDevice(
    void* pAdapter, UINT DriverType, HMODULE Software, UINT Flags,
    const UINT* pFeatureLevels, UINT FeatureLevels, UINT SDKVersion,
    void** ppDevice, UINT* pFeatureLevel, void** ppImmediateContext)
{
    init_modloader_once();
    HMODULE mod = get_real_d3d11();
    if (!mod) return E_FAIL;
    auto fn = reinterpret_cast<FnD3D11CreateDevice>(GetProcAddress(mod, "D3D11CreateDevice"));
    if (!fn) return E_FAIL;
    return fn(pAdapter, DriverType, Software, Flags, pFeatureLevels, FeatureLevels, SDKVersion,
              ppDevice, pFeatureLevel, ppImmediateContext);
}

HRESULT WINAPI proxy_D3D11CreateDeviceAndSwapChain(
    void* pAdapter, UINT DriverType, HMODULE Software, UINT Flags,
    const UINT* pFeatureLevels, UINT FeatureLevels, UINT SDKVersion,
    const void* pSwapChainDesc, void** ppSwapChain, void** ppDevice,
    UINT* pFeatureLevel, void** ppImmediateContext)
{
    init_modloader_once();
    HMODULE mod = get_real_d3d11();
    if (!mod) return E_FAIL;
    auto fn = reinterpret_cast<FnD3D11CreateDeviceAndSwapChain>(
        GetProcAddress(mod, "D3D11CreateDeviceAndSwapChain"));
    if (!fn) return E_FAIL;
    return fn(pAdapter, DriverType, Software, Flags, pFeatureLevels, FeatureLevels, SDKVersion,
              pSwapChainDesc, ppSwapChain, ppDevice, pFeatureLevel, ppImmediateContext);
}

} // extern "C"
