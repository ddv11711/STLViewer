#pragma once
#include <windows.h>
#include <filesystem>

enum class ThemeMode { system, light, dark };

struct Palette {
    UINT panel, text, muted, line, field, hover, pressed, accent, menu, selected;
};

inline constexpr Palette lightColors{
    0xFFFFFF, 0x203045, 0x58687B, 0xD5DDE7, 0xF7F9FC,
    0xEAF0F8, 0xD6E4F6, 0x1465CC, 0xFFFFFF, 0xE6F1FF
};
inline constexpr Palette darkColors{
    0x101114, 0xF3F5F9, 0xB7C0CD, 0x30333A, 0x1C1E23,
    0x282C33, 0x363C45, 0x77B8FF, 0x191B20, 0x213B5C
};

inline const Palette& palette(bool dark) { return dark ? darkColors : lightColors; }

std::filesystem::path settingsPath();
ThemeMode readTheme(const std::filesystem::path& file);
bool writeTheme(const std::filesystem::path& file, ThemeMode mode);
bool windowsDark();
void setTitleBarTheme(HWND window, bool dark);
