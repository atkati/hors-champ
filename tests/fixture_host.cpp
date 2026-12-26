// Hôte de fenêtres hors écran pour la revue visuelle manuelle.
// Usage : horschamp_fixture_host.exe [nombre] [préfixe de titre]
// Les fenêtres sont créées à gauche de tous les écrans. Arrêter le processus
// avec Stop-Process -Name horschamp_fixture_host (ou le gestionnaire de tâches).

#include <windows.h>
#include <shellapi.h>

#include <cstdlib>
#include <cwchar>
#include <string>

namespace {

LRESULT CALLBACK FixtureProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(hwnd, &paint);
        RECT rect{};
        GetClientRect(hwnd, &rect);
        FillRect(dc, &rect, GetSysColorBrush(COLOR_WINDOW));
        SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, L"Fenêtre de démonstration Hors-champ", -1, &rect,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    default:
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    int count = 5;
    std::wstring prefix = L"Fenêtre de démonstration";
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv != nullptr) {
        if (argc > 1) {
            const int parsed = _wtoi(argv[1]);
            if (parsed > 0 && parsed <= 30) {
                count = parsed;
            }
        }
        if (argc > 2 && argv[2] != nullptr && argv[2][0] != L'\0') {
            prefix = argv[2];
        }
        LocalFree(argv);
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = &FixtureProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = L"HorsChampFixtureHostWindow";
    if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return 1;
    }

    const int virtualLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int virtualTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
    for (int i = 0; i < count; ++i) {
        const std::wstring title = prefix + L" " + std::to_wstring(i + 1);
        const int width = 780 - (i % 3) * 40;
        const int height = 460 + (i % 2) * 30;
        const int x = virtualLeft - width - 160 - i * 6;
        const int y = virtualTop + 90 + i * 18;
        HWND window = CreateWindowExW(WS_EX_APPWINDOW, windowClass.lpszClassName, title.c_str(),
                                      WS_OVERLAPPEDWINDOW, x, y, width, height, nullptr, nullptr,
                                      instance, nullptr);
        if (window != nullptr) {
            ShowWindow(window, SW_SHOWNOACTIVATE);
        }
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}
