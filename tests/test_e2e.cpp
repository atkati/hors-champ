#include "layout.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

int gChecks = 0;
int gFailures = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        ++gChecks;                                                              \
        if (!(condition)) {                                                     \
            ++gFailures;                                                        \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  "         \
                      << #condition << "\n";                                    \
        }                                                                       \
    } while (0)

constexpr wchar_t kFixtureClass[] = L"HorsChampE2EFixtureWindow";
constexpr wchar_t kAppClass[] = L"HorsChampMainWindow";

LRESULT CALLBACK FixtureProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(hwnd, &paint);
        RECT rect{};
        GetClientRect(hwnd, &rect);
        FillRect(dc, &rect, GetSysColorBrush(COLOR_WINDOW));
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    default:
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

void Pump() {
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

void PumpFor(int milliseconds) {
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(milliseconds);
    do {
        Pump();
        Sleep(10);
    } while (GetTickCount64() < end);
}

struct WindowSearch {
    DWORD pid = 0;
    HWND hwnd = nullptr;
};

BOOL CALLBACK FindAppWindowProc(HWND hwnd, LPARAM lParam) {
    auto* search = reinterpret_cast<WindowSearch*>(lParam);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != search->pid || !IsWindowVisible(hwnd)) {
        return TRUE;
    }
    wchar_t className[128] = {};
    if (GetClassNameW(hwnd, className, static_cast<int>(std::size(className))) > 0 &&
        wcscmp(className, kAppClass) == 0) {
        search->hwnd = hwnd;
        return FALSE;
    }
    return TRUE;
}

HWND WaitForAppWindow(DWORD pid, int timeoutMilliseconds) {
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(timeoutMilliseconds);
    do {
        WindowSearch search;
        search.pid = pid;
        EnumWindows(FindAppWindowProc, reinterpret_cast<LPARAM>(&search));
        if (search.hwnd != nullptr) {
            return search.hwnd;
        }
        PumpFor(25);
    } while (GetTickCount64() < end);
    return nullptr;
}

std::wstring ReadEnv(const wchar_t* name) {
    const DWORD needed = GetEnvironmentVariableW(name, nullptr, 0);
    if (needed == 0) {
        return L"";
    }
    std::wstring value(needed, L'\0');
    const DWORD written = GetEnvironmentVariableW(name, value.data(), needed);
    value.resize(written);
    return value;
}

void RestoreEnv(const wchar_t* name, const std::wstring& previous) {
    if (previous.empty()) {
        SetEnvironmentVariableW(name, nullptr);
    } else {
        SetEnvironmentVariableW(name, previous.c_str());
    }
}

float PixelsToDips(int pixels, UINT dpi) {
    return static_cast<float>(pixels) * 96.0f / static_cast<float>(dpi == 0 ? 96 : dpi);
}

bool IsInside(const RECT& rect, const RECT& area) {
    return rect.left >= area.left - 2 && rect.top >= area.top - 2 &&
           rect.right <= area.right + 2 && rect.bottom <= area.bottom + 2;
}

bool WaitForWindowInside(HWND hwnd, const RECT& area, int timeoutMilliseconds) {
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(timeoutMilliseconds);
    do {
        PumpFor(30);
        RECT rect{};
        if (GetWindowRect(hwnd, &rect) && IsInside(rect, area)) {
            return true;
        }
    } while (GetTickCount64() < end);
    return false;
}

int CountInside(const std::vector<HWND>& windows, const RECT& area) {
    int count = 0;
    for (HWND window : windows) {
        RECT rect{};
        if (GetWindowRect(window, &rect) && IsInside(rect, area)) {
            ++count;
        }
    }
    return count;
}

bool WaitForInsideCount(const std::vector<HWND>& windows, const RECT& area, int target,
                        int timeoutMilliseconds) {
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(timeoutMilliseconds);
    do {
        PumpFor(30);
        if (CountInside(windows, area) >= target) {
            return true;
        }
    } while (GetTickCount64() < end);
    return false;
}

void PostKey(HWND hwnd, WPARAM key) {
    PostMessageW(hwnd, WM_KEYDOWN, key, 0x00000001);
    PostMessageW(hwnd, WM_KEYUP, key, 0xC0000001);
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) {
        std::cerr << "Usage : horschamp_e2e <chemin-vers-HorsChamp.exe>\n";
        return 2;
    }
    const std::wstring appPath = argv[1];

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &FixtureProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kFixtureClass;
    CHECK(RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS);

    HMONITOR primary =
        MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO primaryInfo{};
    primaryInfo.cbSize = sizeof(primaryInfo);
    CHECK(GetMonitorInfoW(primary, &primaryInfo) != 0);
    const RECT work = primaryInfo.rcWork;

    const int virtualLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int virtualTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int fixtureWidth = 760;
    const int fixtureHeight = 440;
    const int offscreenX = virtualLeft - fixtureWidth - 140;
    const int offscreenY = virtualTop + 100;

    constexpr int kFixtureCount = 10;
    std::vector<HWND> fixtures;
    fixtures.reserve(kFixtureCount);
    for (int i = 0; i < kFixtureCount; ++i) {
        std::wstring title;
        if (i == 0) {
            title = L"Aaa — fixture principale";
        } else {
            title = L"Fixture secondaire 0" + std::to_wstring(i);
        }
        const int x = offscreenX - i * 8;
        const int y = offscreenY + i * 12;
        HWND fixture = CreateWindowExW(WS_EX_APPWINDOW, kFixtureClass, title.c_str(),
                                       WS_OVERLAPPEDWINDOW, x, y, fixtureWidth, fixtureHeight,
                                       nullptr, nullptr, windowClass.hInstance, nullptr);
        CHECK(fixture != nullptr);
        if (fixture == nullptr) {
            for (HWND existing : fixtures) {
                DestroyWindow(existing);
            }
            return 1;
        }
        SetWindowPos(fixture, nullptr, x, y, fixtureWidth, fixtureHeight,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        ShowWindow(fixture, SW_SHOWNOACTIVATE);
        fixtures.push_back(fixture);
    }
    PumpFor(200);
    const HWND fixture = fixtures.front();

    RECT before{};
    CHECK(GetWindowRect(fixture, &before));
    CHECK(before.right <= primaryInfo.rcMonitor.left || before.left >= primaryInfo.rcMonitor.right ||
          before.bottom <= primaryInfo.rcMonitor.top || before.top >= primaryInfo.rcMonitor.bottom);
    CHECK(CountInside(fixtures, work) == 0);

    const std::wstring previousOnlyPid = ReadEnv(L"HORSCHAMP_ONLY_PID");
    const std::wstring previousTheme = ReadEnv(L"HORSCHAMP_THEME");
    SetEnvironmentVariableW(L"HORSCHAMP_ONLY_PID", std::to_wstring(GetCurrentProcessId()).c_str());
    SetEnvironmentVariableW(L"HORSCHAMP_THEME", L"light");

    std::wstring commandLine = L"\"" + appPath + L"\"";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    const BOOL created = CreateProcessW(appPath.c_str(), commandLine.data(), nullptr, nullptr,
                                        FALSE, 0, nullptr, nullptr, &startup, &process);
    CHECK(created != FALSE);
    RestoreEnv(L"HORSCHAMP_THEME", previousTheme);
    RestoreEnv(L"HORSCHAMP_ONLY_PID", previousOnlyPid);

    HWND appWindow = nullptr;
    if (created) {
        appWindow = WaitForAppWindow(process.dwProcessId, 6000);
        CHECK(appWindow != nullptr);
        if (appWindow != nullptr) {
            PumpFor(350);
            ShowWindow(appWindow, SW_SHOWNORMAL);
            SetForegroundWindow(appWindow);
            BringWindowToTop(appWindow);
            PumpFor(300);

            RECT client{};
            CHECK(GetClientRect(appWindow, &client));
            const UINT dpi = GetDpiForWindow(appWindow);
            CHECK(dpi != 0);
            const float widthDip = PixelsToDips(client.right - client.left, dpi);
            const float heightDip = PixelsToDips(client.bottom - client.top, dpi);
            const hc::ContentLayout content = hc::ComputeContent(widthDip, heightDip, false);
            const hc::RowLayout row = hc::ComputeRowLayout(widthDip, content.list.top);
            const float buttonCx = row.button.CenterX();
            const float buttonCy = row.button.CenterY();
            const float scale = static_cast<float>(dpi) / 96.0f;
            const int clickX = static_cast<int>(std::lround(buttonCx * scale));
            const int clickY = static_cast<int>(std::lround(buttonCy * scale));
            CHECK(clickX > 0 && clickX < client.right);
            CHECK(clickY > 0 && clickY < client.bottom);
            const LPARAM point = MAKELPARAM(clickX, clickY);

            PostMessageW(appWindow, WM_MOUSEMOVE, 0, point);
            PostMessageW(appWindow, WM_LBUTTONDOWN, MK_LBUTTON, point);
            PostMessageW(appWindow, WM_LBUTTONUP, 0, point);

            const bool moved = WaitForWindowInside(fixture, work, 4000);
            CHECK(moved);
            RECT after{};
            CHECK(GetWindowRect(fixture, &after));
            if (moved) {
                // La taille d'origine tient dans l'écran : elle doit être conservée.
                CHECK(after.right - after.left == before.right - before.left);
                CHECK(after.bottom - after.top == before.bottom - before.top);
            }
            CHECK(CountInside(fixtures, work) == 1);

            // Laisser l'application terminer sa propre analyse (elle interroge
            // notamment l'icône des fenêtres fixture par message fenêtré) :
            // notre file de messages doit rester pompée pendant cette attente.
            PumpFor(300);

            // Clavier : Fin cible la dernière ligne, qui est hors de la zone
            // visible avec 10 fenêtres, puis Entrée la déplace. Le défilement
            // et le recentrage du focus sont ainsi exercés.
            PostKey(appWindow, VK_END);
            PumpFor(60);
            PostKey(appWindow, VK_RETURN);
            CHECK(WaitForInsideCount(fixtures, work, 2, 5000));
            PumpFor(300);

            // Tab place le focus sur le bouton de la première ligne restante,
            // Entrée le déplace. Le focus revient ensuite sur « Actualiser »,
            // ce qui permet de répéter sans risquer de déplacer une autre ligne.
            for (int target = 3; target <= kFixtureCount; ++target) {
                PostKey(appWindow, VK_TAB);
                PumpFor(40);
                PostKey(appWindow, VK_RETURN);
                const bool advanced = WaitForInsideCount(fixtures, work, target, 5000);
                CHECK(advanced);
                if (!advanced) {
                    break;
                }
                PumpFor(220);
            }
            CHECK(CountInside(fixtures, work) == kFixtureCount);
            CHECK(WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT);

            PumpFor(300);
            PostMessageW(appWindow, WM_CLOSE, 0, 0);
            DWORD waitResult = WAIT_TIMEOUT;
            const ULONGLONG closeDeadline = GetTickCount64() + 3000;
            do {
                PumpFor(20);
                waitResult = WaitForSingleObject(process.hProcess, 0);
            } while (waitResult == WAIT_TIMEOUT && GetTickCount64() < closeDeadline);
            CHECK(waitResult == WAIT_OBJECT_0);
            if (waitResult == WAIT_OBJECT_0) {
                DWORD exitCode = 99;
                GetExitCodeProcess(process.hProcess, &exitCode);
                CHECK(exitCode == 0);
            } else {
                TerminateProcess(process.hProcess, 91);
            }
        } else {
            TerminateProcess(process.hProcess, 90);
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }

    for (HWND window : fixtures) {
        if (window != nullptr) {
            DestroyWindow(window);
        }
    }
    PumpFor(50);

    std::cout << gChecks << " verifications, " << gFailures << " echec(s).\n";
    if (gFailures == 0) {
        std::cout << "OK\n";
    }
    return gFailures == 0 ? 0 : 1;
}
