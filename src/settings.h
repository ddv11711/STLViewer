#pragma once
#include <windows.h>
#include <filesystem>
#include <string>

enum class ThemeMode { system, light, dark };

std::filesystem::path settingsPath();
ThemeMode readTheme(const std::filesystem::path& file);
bool writeTheme(const std::filesystem::path& file, ThemeMode mode);
std::wstring readLanguage(const std::filesystem::path& file);
bool writeLanguage(const std::filesystem::path& file, const std::wstring& preference);
