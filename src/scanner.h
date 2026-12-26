#pragma once

#include "geometry.h"

#include <windows.h>

#include <string>
#include <vector>

namespace hc {

struct Monitor {
    Rect rect; // limites physiques complètes
    Rect work; // zone de travail (hors barre des tâches)
    bool primary = false;
};

struct WindowEntry {
    HWND hwnd = nullptr;
    DWORD pid = 0;
    std::wstring appName;
    std::wstring title;
    std::wstring meta;
    Rect rect;
    HICON icon = nullptr;

    WindowEntry() = default;
    ~WindowEntry();
    WindowEntry(const WindowEntry&) = delete;
    WindowEntry& operator=(const WindowEntry&) = delete;
    WindowEntry(WindowEntry&& other) noexcept;
    WindowEntry& operator=(WindowEntry&& other) noexcept;
};

std::vector<Monitor> EnumerateMonitors();

// Énumère les fenêtres principales visibles, non réduites, non cloisonnées
// (bureaux virtuels / applications UWP suspendues) et dont moins d'un quart
// de la surface est couverte par l'union des écrans.
// `onlyPid` != 0 restreint le résultat à un processus (tests d'intégration).
std::vector<WindowEntry> ScanOffscreenWindows(const std::vector<Monitor>& monitors,
                                              DWORD excludePid, DWORD onlyPid = 0);

enum class MoveStatus {
    Ok,
    WindowGone,
    AccessDenied,
    Failed,
};

// Restaure la fenêtre si elle est réduite ou agrandie, puis la centre dans
// la zone de travail principale (taille réduite si elle dépasse). Vérifie le
// résultat après coup. `windowsError` reçoit le code Win32 en cas d'échec.
MoveStatus MoveWindowToPrimary(HWND hwnd, DWORD expectedPid, const Rect& primaryWork,
                               DWORD* windowsError = nullptr);

} // namespace hc
