#include "theme.h"
#include <dwmapi.h>
#include <shlobj.h>
#include <string_view>

std::filesystem::path settingsPath()
{
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &local)))
        return {};
    std::filesystem::path directory(local);
    CoTaskMemFree(local);
    return directory / L"STLViewer" / L"settings.ini";
}

ThemeMode readTheme(const std::filesystem::path& file)
{
    if (file.empty()) return ThemeMode::system;
    wchar_t value[32]{};
    GetPrivateProfileStringW(L"Appearance", L"Theme", L"system", value,
                             ARRAYSIZE(value), file.c_str());
    const std::wstring_view name(value);
    if (name == L"light") return ThemeMode::light;
    if (name == L"dark") return ThemeMode::dark;
    return ThemeMode::system;
}

bool writeTheme(const std::filesystem::path& file, ThemeMode mode)
{
    if (file.empty()) return false;
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    if (error) return false;
    const auto value = mode == ThemeMode::light ? L"light" :
                       mode == ThemeMode::dark ? L"dark" : L"system";
    return WritePrivateProfileStringW(L"Appearance", L"Theme", value, file.c_str()) != FALSE;
}

bool windowsDark()
{
    // Windows can use different colors for applications and the taskbar.
    constexpr auto key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    DWORD light = 1;
    DWORD bytes = sizeof(light);
    const auto status = RegGetValueW(HKEY_CURRENT_USER, key, L"AppsUseLightTheme",
                                     RRF_RT_REG_DWORD, nullptr, &light, &bytes);
    return status == ERROR_SUCCESS && light == 0;
}

void setTitleBarTheme(HWND window, bool dark)
{
    const BOOL useDark = dark;
    DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
    // Explicit caption colors also support a manual override of the Windows setting.
    const auto toColorRef = [](UINT c) { return RGB(c >> 16, c >> 8, c); };
    const COLORREF background = toColorRef(palette(dark).panel);
    const COLORREF foreground = toColorRef(palette(dark).text);
    DwmSetWindowAttribute(window, DWMWA_CAPTION_COLOR, &background, sizeof(background));
    DwmSetWindowAttribute(window, DWMWA_TEXT_COLOR, &foreground, sizeof(foreground));
}
