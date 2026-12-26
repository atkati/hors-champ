#include "scanner.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <winver.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <iterator>
#include <utility>

namespace hc {

WindowEntry::~WindowEntry() {
    if (icon != nullptr) {
        DestroyIcon(icon);
        icon = nullptr;
    }
}

WindowEntry::WindowEntry(WindowEntry&& other) noexcept
    : hwnd(other.hwnd),
      pid(other.pid),
      appName(std::move(other.appName)),
      title(std::move(other.title)),
      meta(std::move(other.meta)),
      rect(other.rect),
      icon(other.icon) {
    other.hwnd = nullptr;
    other.icon = nullptr;
}

WindowEntry& WindowEntry::operator=(WindowEntry&& other) noexcept {
    if (this != &other) {
        if (icon != nullptr) {
            DestroyIcon(icon);
        }
        hwnd = other.hwnd;
        pid = other.pid;
        appName = std::move(other.appName);
        title = std::move(other.title);
        meta = std::move(other.meta);
        rect = other.rect;
        icon = other.icon;
        other.hwnd = nullptr;
        other.icon = nullptr;
    }
    return *this;
}

namespace {

Rect ToRect(const RECT& r) {
    return Rect{r.left, r.top, r.right, r.bottom};
}

BOOL CALLBACK MonitorProc(HMONITOR monitor, HDC, LPRECT, LPARAM lParam) {
    auto* list = reinterpret_cast<std::vector<Monitor>*>(lParam);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info)) {
        Monitor m;
        m.rect = ToRect(info.rcMonitor);
        m.work = ToRect(info.rcWork);
        m.primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
        if (IsUsableRect(m.rect)) {
            list->push_back(m);
        }
    }
    return TRUE;
}

bool IsDeniedShellClass(const wchar_t* className) {
    static const wchar_t* const kDenied[] = {
        L"Progman",
        L"WorkerW",
        L"Shell_TrayWnd",
        L"Shell_SecondaryTrayWnd",
        L"Windows.UI.Core.CoreWindow",
        L"ApplicationManager_ImmersiveShellWindow",
        L"ForegroundStaging",
        L"MultitaskingViewFrame",
        L"XamlExplorerHostIslandWindow",
        L"Shell_InputSwitchTopLevelWindow",
        L"SysShadow",
        L"TaskListThumbnailWnd",
    };
    for (const wchar_t* denied : kDenied) {
        if (wcscmp(className, denied) == 0) {
            return true;
        }
    }
    return false;
}

std::wstring Trim(const std::wstring& value) {
    size_t first = 0;
    while (first < value.size() && iswspace(value[first])) {
        ++first;
    }
    size_t last = value.size();
    while (last > first && iswspace(value[last - 1])) {
        --last;
    }
    return value.substr(first, last - first);
}

std::wstring FileStem(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    std::wstring name = slash == std::wstring::npos ? path : path.substr(slash + 1);
    const size_t dot = name.find_last_of(L'.');
    if (dot != std::wstring::npos && dot > 0) {
        name.resize(dot);
    }
    return name;
}

std::wstring QueryVersionValue(const std::vector<BYTE>& data, WORD language, WORD codePage,
                               const wchar_t* leaf) {
    wchar_t query[160];
    std::swprintf(query, std::size(query), L"\\StringFileInfo\\%04X%04X\\%ls",
                  static_cast<unsigned>(language), static_cast<unsigned>(codePage), leaf);
    const void* value = nullptr;
    UINT length = 0;
    if (VerQueryValueW(data.data(), query, const_cast<void**>(&value), &length) &&
        value != nullptr && length > 0) {
        std::wstring result(static_cast<const wchar_t*>(value));
        return Trim(result);
    }
    return L"";
}

std::wstring FriendlyName(const std::wstring& path) {
    DWORD ignored = 0;
    const DWORD size = GetFileVersionInfoSizeExW(FILE_VER_GET_NEUTRAL, path.c_str(), &ignored);
    if (size > 0) {
        std::vector<BYTE> data(size);
        if (GetFileVersionInfoExW(FILE_VER_GET_NEUTRAL, path.c_str(), 0, size, data.data())) {
            struct Translation {
                WORD language;
                WORD codePage;
            };
            Translation* translations = nullptr;
            UINT translationBytes = 0;
            std::vector<Translation> candidates;
            if (VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation",
                               reinterpret_cast<void**>(&translations), &translationBytes) &&
                translations != nullptr) {
                const size_t count = translationBytes / sizeof(Translation);
                for (size_t i = 0; i < count; ++i) {
                    candidates.push_back(translations[i]);
                }
            }
            if (candidates.empty()) {
                candidates.push_back(Translation{0x040C, 0x04B0});
                candidates.push_back(Translation{0x0409, 0x04B0});
            }
            // Préférer le français quand plusieurs traductions existent.
            std::stable_partition(candidates.begin(), candidates.end(),
                                  [](const Translation& t) { return t.language == 0x040C; });
            for (const Translation& t : candidates) {
                const std::wstring description =
                    QueryVersionValue(data, t.language, t.codePage, L"FileDescription");
                if (!description.empty()) {
                    return description;
                }
            }
            for (const Translation& t : candidates) {
                const std::wstring product =
                    QueryVersionValue(data, t.language, t.codePage, L"ProductName");
                if (!product.empty()) {
                    return product;
                }
            }
        }
    }
    const std::wstring stem = FileStem(path);
    return stem.empty() ? L"Application" : stem;
}

HICON CopyWindowIcon(HWND hwnd) {
    DWORD_PTR result = 0;
    if (SendMessageTimeoutW(hwnd, WM_GETICON, ICON_BIG, 0,
                            SMTO_ABORTIFHUNG | SMTO_BLOCK, 120, &result) != 0 &&
        result != 0) {
        HICON copy = static_cast<HICON>(CopyIcon(reinterpret_cast<HICON>(result)));
        if (copy != nullptr) {
            return copy;
        }
    }
    const ULONG_PTR classIcon = GetClassLongPtrW(hwnd, GCLP_HICON);
    if (classIcon != 0) {
        HICON copy = static_cast<HICON>(CopyIcon(reinterpret_cast<HICON>(classIcon)));
        if (copy != nullptr) {
            return copy;
        }
    }
    return nullptr;
}

HICON IconForPath(const std::wstring& path) {
    if (path.empty()) {
        return nullptr;
    }
    SHFILEINFOW info{};
    if (SHGetFileInfoW(path.c_str(), 0, &info, sizeof(info),
                       SHGFI_ICON | SHGFI_LARGEICON) != 0) {
        return info.hIcon;
    }
    return nullptr;
}

struct ScanContext {
    std::vector<Rect> screenRects;
    DWORD excludePid = 0;
    DWORD onlyPid = 0;
    std::vector<WindowEntry>* entries = nullptr;
};

BOOL CALLBACK WindowProc(HWND hwnd, LPARAM lParam) {
    auto* context = reinterpret_cast<ScanContext*>(lParam);

    if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) {
        return TRUE;
    }

    const int length = GetWindowTextLengthW(hwnd);
    if (length <= 0 || length > 2048) {
        return TRUE;
    }
    std::wstring title(static_cast<size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(hwnd, title.data(), length + 1);
    title.resize(static_cast<size_t>(std::max(0, copied)));
    title = Trim(title);
    if (title.empty()) {
        return TRUE;
    }

    const LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((exStyle & WS_EX_TOOLWINDOW) != 0 && (exStyle & WS_EX_APPWINDOW) == 0) {
        return TRUE;
    }

    wchar_t className[256] = {};
    GetClassNameW(hwnd, className, static_cast<int>(std::size(className)));
    if (IsDeniedShellClass(className)) {
        return TRUE;
    }

    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) &&
        cloaked != 0) {
        return TRUE;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0 || pid == context->excludePid) {
        return TRUE;
    }
    if (context->onlyPid != 0 && pid != context->onlyPid) {
        return TRUE;
    }

    RECT nativeRect{};
    if (!GetWindowRect(hwnd, &nativeRect)) {
        return TRUE;
    }
    Rect rect = ToRect(nativeRect);
    if (!IsUsableRect(rect) || rect.right - rect.left < 32 || rect.bottom - rect.top < 32) {
        return TRUE;
    }
    if (!IsOffscreen(rect, context->screenRects)) {
        return TRUE;
    }

    WindowEntry entry;
    entry.hwnd = hwnd;
    entry.pid = pid;
    entry.title = std::move(title);
    entry.rect = rect;
    entry.meta = DescribeOffscreen(rect, context->screenRects);

    std::wstring path;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (process != nullptr) {
        wchar_t buffer[4096] = {};
        DWORD bufferSize = static_cast<DWORD>(std::size(buffer));
        if (QueryFullProcessImageNameW(process, 0, buffer, &bufferSize) != 0 && bufferSize > 0) {
            path.assign(buffer, bufferSize);
        }
        CloseHandle(process);
    }

    entry.appName = path.empty() ? (L"Processus " + std::to_wstring(pid)) : FriendlyName(path);
    entry.icon = CopyWindowIcon(hwnd);
    if (entry.icon == nullptr) {
        entry.icon = IconForPath(path);
    }
    context->entries->push_back(std::move(entry));
    return TRUE;
}

} // namespace

std::vector<Monitor> EnumerateMonitors() {
    std::vector<Monitor> monitors;
    EnumDisplayMonitors(nullptr, nullptr, MonitorProc, reinterpret_cast<LPARAM>(&monitors));
    if (monitors.empty()) {
        Monitor fallback;
        fallback.rect = Rect{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        fallback.work = Rect{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        fallback.primary = true;
        monitors.push_back(fallback);
    }
    return monitors;
}

std::vector<WindowEntry> ScanOffscreenWindows(const std::vector<Monitor>& monitors,
                                              DWORD excludePid, DWORD onlyPid) {
    ScanContext context;
    context.excludePid = excludePid;
    context.onlyPid = onlyPid;
    context.screenRects.reserve(monitors.size());
    for (const Monitor& monitor : monitors) {
        context.screenRects.push_back(monitor.rect);
    }

    std::vector<WindowEntry> entries;
    context.entries = &entries;
    EnumWindows(WindowProc, reinterpret_cast<LPARAM>(&context));

    std::sort(entries.begin(), entries.end(), [](const WindowEntry& a, const WindowEntry& b) {
        int order = CompareStringOrdinal(a.appName.c_str(), -1, b.appName.c_str(), -1, TRUE);
        if (order == CSTR_LESS_THAN) {
            return true;
        }
        if (order == CSTR_GREATER_THAN) {
            return false;
        }
        order = CompareStringOrdinal(a.title.c_str(), -1, b.title.c_str(), -1, TRUE);
        if (order == CSTR_LESS_THAN) {
            return true;
        }
        if (order == CSTR_GREATER_THAN) {
            return false;
        }
        return reinterpret_cast<std::uintptr_t>(a.hwnd) < reinterpret_cast<std::uintptr_t>(b.hwnd);
    });
    return entries;
}

MoveStatus MoveWindowToPrimary(HWND hwnd, DWORD expectedPid, const Rect& primaryWork,
                               DWORD* windowsError) {
    if (windowsError != nullptr) {
        *windowsError = 0;
    }
    if (hwnd == nullptr || !IsWindow(hwnd)) {
        return MoveStatus::WindowGone;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != expectedPid) {
        return MoveStatus::WindowGone;
    }

    RECT rect{};
    if (!GetWindowRect(hwnd, &rect)) {
        return MoveStatus::WindowGone;
    }
    if (IsIconic(hwnd) || IsZoomed(hwnd)) {
        ShowWindow(hwnd, SW_RESTORE);
        if (!GetWindowRect(hwnd, &rect)) {
            return MoveStatus::WindowGone;
        }
    }

    const Rect target = TargetOnPrimary(ToRect(rect), primaryWork);
    const int width = static_cast<int>(target.right - target.left);
    const int height = static_cast<int>(target.bottom - target.top);
    if (width <= 0 || height <= 0) {
        if (windowsError != nullptr) {
            *windowsError = ERROR_INVALID_WINDOW_HANDLE;
        }
        return MoveStatus::Failed;
    }

    if (!SetWindowPos(hwnd, nullptr, static_cast<int>(target.left), static_cast<int>(target.top),
                      width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER)) {
        const DWORD error = GetLastError();
        if (windowsError != nullptr) {
            *windowsError = error;
        }
        return error == ERROR_ACCESS_DENIED ? MoveStatus::AccessDenied : MoveStatus::Failed;
    }

    RECT after{};
    if (!GetWindowRect(hwnd, &after)) {
        return MoveStatus::WindowGone;
    }
    // Certaines applications refusent le déplacement et se replacent aussitôt.
    if (IsOffscreen(ToRect(after), std::vector<Rect>{primaryWork})) {
        return MoveStatus::Failed;
    }
    return MoveStatus::Ok;
}

} // namespace hc
