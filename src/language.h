#pragma once
#include <stdexcept>

enum class Language { system, english, russian };

struct Translation {
    const wchar_t* english;
    const wchar_t* russian;

    constexpr const wchar_t* operator()(Language language) const
    {
        return language == Language::russian ? russian : english;
    }
};

// Keep the model loader independent of Windows and the current UI language.
class ViewerError final : public std::runtime_error {
    const char* russian;
public:
    ViewerError(const char* en, const char* ru) : std::runtime_error(en), russian(ru) {}
    const char* message(Language language) const
    {
        return language == Language::russian ? russian : what();
    }
};
