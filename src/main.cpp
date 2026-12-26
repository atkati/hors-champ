#include "app.h"

#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <shobjidl.h>

namespace {

constexpr wchar_t kSingleInstanceMutex[] = L"Local\\Atkati.HorsChamp.SingleInstance.v1";
constexpr wchar_t kMainWindowClass[] = L"HorsChampMainWindow";

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    HANDLE mutex = CreateMutexW(nullptr, TRUE, kSingleInstanceMutex);
    if (mutex != nullptr && GetLastError() == ERROR_ALREADY_EXISTS) {
        // Une seule instance par session : on ramène la fenêtre existante.
        const HWND existing = FindWindowW(kMainWindowClass, nullptr);
        if (existing != nullptr) {
            if (IsIconic(existing)) {
                ShowWindow(existing, SW_RESTORE);
            }
            SetForegroundWindow(existing);
        }
        CloseHandle(mutex);
        return 0;
    }

    SetCurrentProcessExplicitAppUserModelID(L"Atkati.HorsChamp");

    const HRESULT comResult =
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool comInitialized = SUCCEEDED(comResult);

    int exitCode = 0;
    {
        hc::App app(instance);
        if (!app.Initialize()) {
            MessageBoxW(nullptr,
                        L"Hors-champ n’a pas pu démarrer son interface graphique.",
                        L"Hors-champ", MB_OK | MB_ICONERROR);
            exitCode = 1;
        } else {
            exitCode = app.Run(showCommand);
        }
    }

    if (comInitialized) {
        CoUninitialize();
    }
    if (mutex != nullptr) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
    }
    return exitCode;
}
