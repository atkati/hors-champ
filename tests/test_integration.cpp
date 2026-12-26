#include "geometry.h"
#include "scanner.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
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

constexpr wchar_t kFixtureClass[] = L"HorsChampTestFixtureWindow";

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

hc::Rect ToRect(const RECT& r) {
    return hc::Rect{r.left, r.top, r.right, r.bottom};
}

bool Contains(const hc::Rect& outer, const RECT& inner, int tolerance = 2) {
    return inner.left >= outer.left - tolerance && inner.top >= outer.top - tolerance &&
           inner.right <= outer.right + tolerance && inner.bottom <= outer.bottom + tolerance;
}

const hc::WindowEntry* Find(const std::vector<hc::WindowEntry>& entries, HWND hwnd) {
    for (const hc::WindowEntry& entry : entries) {
        if (entry.hwnd == hwnd) {
            return &entry;
        }
    }
    return nullptr;
}

} // namespace

int main() {
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &FixtureProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kFixtureClass;
    CHECK(RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS);

    const std::vector<hc::Monitor> monitors = hc::EnumerateMonitors();
    CHECK(!monitors.empty());

    hc::Rect primaryWork{};
    for (const hc::Monitor& monitor : monitors) {
        if (monitor.primary) {
            primaryWork = monitor.work;
        }
    }
    if (!hc::IsUsableRect(primaryWork) && !monitors.empty()) {
        primaryWork = monitors.front().work;
    }
    CHECK(hc::IsUsableRect(primaryWork));

    const int virtualLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int virtualTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int windowWidth = 740;
    const int windowHeight = 430;
    const int offscreenX = virtualLeft - windowWidth - 160;
    const int offscreenY = virtualTop + 90;

    HWND fixture = CreateWindowExW(WS_EX_APPWINDOW, kFixtureClass,
                                   L"Hors-champ — fenêtre de test", WS_OVERLAPPEDWINDOW,
                                   offscreenX, offscreenY, windowWidth, windowHeight,
                                   nullptr, nullptr, windowClass.hInstance, nullptr);
    CHECK(fixture != nullptr);
    if (fixture == nullptr) {
        std::cerr << "Impossible de créer la fenêtre de test.\n";
        return 1;
    }
    SetWindowPos(fixture, nullptr, offscreenX, offscreenY, windowWidth, windowHeight,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(fixture, SW_SHOWNOACTIVATE);
    PumpFor(150);

    RECT nativeRect{};
    GetWindowRect(fixture, &nativeRect);
    const hc::Rect initialRect = ToRect(nativeRect);
    CHECK(hc::IsOffscreen(initialRect, [&]() {
        std::vector<hc::Rect> r;
        for (const hc::Monitor& m : monitors) r.push_back(m.rect);
        return r;
    }()));

    // 1. Détection d'une fenêtre réellement hors écran.
    std::vector<hc::WindowEntry> entries =
        hc::ScanOffscreenWindows(monitors, 0, GetCurrentProcessId());
    const hc::WindowEntry* found = Find(entries, fixture);
    CHECK(found != nullptr);
    if (found != nullptr) {
        CHECK(found->pid == GetCurrentProcessId());
        CHECK(found->title == L"Hors-champ — fenêtre de test");
        CHECK(!found->appName.empty());
        CHECK(found->meta.find(L"gauche") != std::wstring::npos);
        CHECK(found->rect.right == initialRect.right);
    }

    // 2. Une fenêtre d'outil (WS_EX_TOOLWINDOW) n'est pas listée.
    HWND tool = CreateWindowExW(WS_EX_TOOLWINDOW, kFixtureClass, L"Outil caché",
                                WS_POPUP | WS_VISIBLE, offscreenX - 30, offscreenY + 550, 360, 160,
                                nullptr, nullptr, windowClass.hInstance, nullptr);
    CHECK(tool != nullptr);
    if (tool != nullptr) {
        PumpFor(40);
        entries = hc::ScanOffscreenWindows(monitors, 0, GetCurrentProcessId());
        CHECK(Find(entries, tool) == nullptr);
        DestroyWindow(tool);
    }

    // 3. Une fenêtre réduite n'est pas listée...
    ShowWindow(fixture, SW_MINIMIZE);
    PumpFor(120);
    entries = hc::ScanOffscreenWindows(monitors, 0, GetCurrentProcessId());
    CHECK(Find(entries, fixture) == nullptr);

    // ... mais MoveWindowToPrimary sait la restaurer avant de la déplacer.
    DWORD error = 12345;
    hc::MoveStatus status = hc::MoveWindowToPrimary(fixture, GetCurrentProcessId(), primaryWork, &error);
    CHECK(status == hc::MoveStatus::Ok);
    CHECK(error == 0);
    RECT afterMove{};
    CHECK(GetWindowRect(fixture, &afterMove));
    CHECK(hc::IsUsableRect(primaryWork));
    CHECK(Contains(primaryWork, afterMove));
    CHECK(!IsIconic(fixture));

    // 4. Elle n'est plus détectée comme hors écran.
    PumpFor(80);
    entries = hc::ScanOffscreenWindows(monitors, 0, GetCurrentProcessId());
    CHECK(Find(entries, fixture) == nullptr);

    // 5. Vérification de la cible calculée et des erreurs attendues.
    SetWindowPos(fixture, nullptr, offscreenX, offscreenY, windowWidth, windowHeight,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    PumpFor(60);
    RECT backOffscreen{};
    GetWindowRect(fixture, &backOffscreen);
    const hc::Rect expected = hc::TargetOnPrimary(ToRect(backOffscreen), primaryWork);

    CHECK(hc::MoveWindowToPrimary(fixture, GetCurrentProcessId() + 1, primaryWork, &error) ==
          hc::MoveStatus::WindowGone);
    CHECK(hc::MoveWindowToPrimary(nullptr, GetCurrentProcessId(), primaryWork, &error) ==
          hc::MoveStatus::WindowGone);

    const DWORD pid = GetCurrentProcessId();
    status = hc::MoveWindowToPrimary(fixture, pid, primaryWork, &error);
    CHECK(status == hc::MoveStatus::Ok);
    CHECK(GetWindowRect(fixture, &afterMove));
    CHECK(afterMove.left == expected.left && afterMove.top == expected.top);
    CHECK(afterMove.right == expected.right && afterMove.bottom == expected.bottom);

    // 6. Fenêtre agrandie : on la restaure puis on la replace sur l'écran principal.
    ShowWindow(fixture, SW_MAXIMIZE);
    PumpFor(100);
    CHECK(IsZoomed(fixture));
    SetWindowPos(fixture, nullptr, static_cast<int>(primaryWork.left) + 40,
                 static_cast<int>(primaryWork.top) + 40, 640, 400,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    PumpFor(60);
    status = hc::MoveWindowToPrimary(fixture, pid, primaryWork, &error);
    CHECK(status == hc::MoveStatus::Ok);
    CHECK(!IsZoomed(fixture));
    CHECK(GetWindowRect(fixture, &afterMove));
    CHECK(Contains(primaryWork, afterMove));

    // 7. Fenêtre disparue entre l'analyse et le clic.
    const HWND gone = fixture;
    DestroyWindow(fixture);
    fixture = nullptr;
    PumpFor(40);
    CHECK(hc::MoveWindowToPrimary(gone, pid, primaryWork, &error) == hc::MoveStatus::WindowGone);

    std::cout << gChecks << " verifications, " << gFailures << " echec(s).\n";
    if (gFailures == 0) {
        std::cout << "OK\n";
    }
    return gFailures == 0 ? 0 : 1;
}
