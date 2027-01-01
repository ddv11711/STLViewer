#include "theme.h"
#include <dwmapi.h>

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
