#pragma once
#include "language.h"
#include <windows.h>
#include <filesystem>

enum class ThemeMode { system, light, dark };

std::filesystem::path settingsPath();
ThemeMode readTheme(const std::filesystem::path& file);
bool writeTheme(const std::filesystem::path& file, ThemeMode mode);
Language readLanguage(const std::filesystem::path& file);
bool writeLanguage(const std::filesystem::path& file, Language preference);

inline Language resolveLanguage(Language preference, LANGID windowsLanguage = GetUserDefaultUILanguage())
{
    if (preference != Language::system) return preference;
    return PRIMARYLANGID(windowsLanguage) == LANG_RUSSIAN ? Language::russian : Language::english;
}

inline void setDialogLanguage(Language language)
{
    SetThreadUILanguage(language == Language::russian ? MAKELANGID(LANG_RUSSIAN, SUBLANG_RUSSIAN_RUSSIA)
                                                     : MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US));
}
