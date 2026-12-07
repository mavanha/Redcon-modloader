#include <windows.h>

void init_modloader_once();

extern "C" {

int WINAPI proxy_crInstallA(void* /*pInfo*/) {
    init_modloader_once();
    return 0;
}

int WINAPI proxy_crUninstall() {
    return 0;
}

int WINAPI proxy_crAddPropertyW(LPCWSTR /*pszPropName*/, LPCWSTR /*pszPropValue*/) {
    init_modloader_once();
    return 0;
}

int WINAPI proxy_crAddPropertyA(LPCSTR /*pszPropName*/, LPCSTR /*pszPropValue*/) {
    init_modloader_once();
    return 0;
}

} // extern "C"
