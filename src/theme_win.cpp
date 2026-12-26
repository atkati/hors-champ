#include "theme_win.h"

#include <windows.h>

#include <cwchar>
#include <string>

namespace hc {

namespace {

bool ReadDword(const wchar_t* subKey, const wchar_t* valueName, DWORD& value) {
    DWORD data = 0;
    DWORD size = sizeof(data);
    const LONG status = RegGetValueW(HKEY_CURRENT_USER, subKey, valueName,
                                     RRF_RT_REG_DWORD, nullptr, &data, &size);
    if (status != ERROR_SUCCESS) {
        return false;
    }
    value = data;
    return true;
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

bool TryParseAccent(std::wstring text, Color& out) {
    if (!text.empty() && text[0] == L'#') {
        text.erase(0, 1);
    }
    if (text.size() != 6) {
        return false;
    }
    for (const wchar_t ch : text) {
        const bool hex = (ch >= L'0' && ch <= L'9') || (ch >= L'a' && ch <= L'f') ||
                         (ch >= L'A' && ch <= L'F');
        if (!hex) {
            return false;
        }
    }
    wchar_t* end = nullptr;
    const unsigned long rgb = std::wcstoul(text.c_str(), &end, 16);
    if (end == nullptr || *end != L'\0') {
        return false;
    }
    out = Color{
        static_cast<float>((rgb >> 16) & 0xFFu) / 255.0f,
        static_cast<float>((rgb >> 8) & 0xFFu) / 255.0f,
        static_cast<float>(rgb & 0xFFu) / 255.0f,
    };
    return true;
}

Color FromSysColor(DWORD rgb) {
    return Color{
        static_cast<float>(GetRValue(rgb)) / 255.0f,
        static_cast<float>(GetGValue(rgb)) / 255.0f,
        static_cast<float>(GetBValue(rgb)) / 255.0f,
    };
}

} // namespace

ThemeState ReadSystemTheme() {
    ThemeState state;

    DWORD appsUseLight = 1;
    if (ReadDword(L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                  L"AppsUseLightTheme", appsUseLight)) {
        state.dark = appsUseLight == 0;
    }

    // AccentColor est stocké en 0xAABBGGRR (octet bas = rouge).
    DWORD accent = 0;
    if (ReadDword(L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", accent)) {
        state.accent = Color{
            static_cast<float>(accent & 0xFFu) / 255.0f,
            static_cast<float>((accent >> 8) & 0xFFu) / 255.0f,
            static_cast<float>((accent >> 16) & 0xFFu) / 255.0f,
        };
    } else if (ReadDword(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                         L"AccentColorMenu", accent)) {
        state.accent = Color{
            static_cast<float>(accent & 0xFFu) / 255.0f,
            static_cast<float>((accent >> 8) & 0xFFu) / 255.0f,
            static_cast<float>((accent >> 16) & 0xFFu) / 255.0f,
        };
    } else {
        state.accent = FromHex(0x0067C0);
    }

    const std::wstring themeOverride = ReadEnv(L"HORSCHAMP_THEME");
    if (_wcsicmp(themeOverride.c_str(), L"dark") == 0) {
        state.dark = true;
    } else if (_wcsicmp(themeOverride.c_str(), L"light") == 0) {
        state.dark = false;
    }

    Color accentOverride;
    if (TryParseAccent(ReadEnv(L"HORSCHAMP_ACCENT"), accentOverride)) {
        state.accent = accentOverride;
    }

    HIGHCONTRASTW highContrast{};
    highContrast.cbSize = sizeof(highContrast);
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(highContrast), &highContrast, 0)) {
        state.highContrast = (highContrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
    }
    return state;
}

Palette BuildSystemPalette(const ThemeState& state) {
    if (state.highContrast) {
        return MakeHighContrastPalette(
            state.dark,
            FromSysColor(GetSysColor(COLOR_WINDOW)),
            FromSysColor(GetSysColor(COLOR_WINDOWTEXT)),
            FromSysColor(GetSysColor(COLOR_HIGHLIGHT)),
            FromSysColor(GetSysColor(COLOR_HIGHLIGHTTEXT)));
    }
    return MakePalette(state.dark, state.accent);
}

} // namespace hc
