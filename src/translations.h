#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

std::filesystem::path languageDirectory();

class Languages {
    using Dictionary = std::map<std::string, std::wstring, std::less<>>;
    struct Entry {
        std::wstring name;
        Dictionary strings;
    };
    std::vector<Entry> entries;
    int choice = 0;
    int active = 0;

    int windowsOption() const { return static_cast<int>(entries.size()); }
    int find(std::wstring_view name) const;

public:
    explicit Languages(const std::filesystem::path& directory = languageDirectory());

    // EN comes first. The final option follows the Windows display language.
    int count() const { return windowsOption() + 1; }
    int selected() const { return choice; }
    const std::wstring& name() const { return entries[active].name; }
    const wchar_t* label(int index) const;
    std::wstring preference() const;
    void select(int index);
    void restore(std::wstring_view preference);
    bool refreshSystemLanguage();
    void setDialogLanguage() const;
    const wchar_t* operator[](const char* key) const;
};
