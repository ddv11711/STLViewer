#pragma once
#include "theme.h"
#include "translations.h"
#include "camera.h"
#include "recent.h"
#include <windows.h>
#include <d2d1.h>
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

enum class Menu { none, theme, language, recent };
enum class Button {
    none, open, recent, fit, home, theme, systemMode, lightMode, darkMode,
    language, clearRecent,
    firstFile, lastFile = firstFile + RecentFiles::limit - 1,
    firstLanguage
};

inline Button fileButton(int index)
{
    return static_cast<Button>(static_cast<int>(Button::firstFile)+index);
}

inline int fileIndex(Button button)
{
    return static_cast<int>(button)-static_cast<int>(Button::firstFile);
}

inline bool isFileButton(Button button)
{
    return button>=Button::firstFile && button<=Button::lastFile;
}

inline Button languageButton(int index)
{
    return static_cast<Button>(static_cast<int>(Button::firstLanguage)+index);
}

inline int languageIndex(Button button)
{
    return static_cast<int>(button)-static_cast<int>(Button::firstLanguage);
}

struct ThemeOption {
    Button button;
    ThemeMode mode;
    const char* key;
};

inline constexpr std::array<ThemeOption,3> themes{{
    {Button::systemMode, ThemeMode::system, "system"},
    {Button::lightMode, ThemeMode::light, "light"},
    {Button::darkMode, ThemeMode::dark, "dark"}
}};

inline const ThemeOption& selectedTheme(ThemeMode mode)
{
    for (const auto& item : themes) if (item.mode == mode) return item;
    return themes.front();
}

inline bool isThemeButton(Button button)
{
    for (const auto& item : themes) if (item.button == button) return true;
    return false;
}

struct View {
    DirectX::XMFLOAT4 rotation{};
    float zoom = 1, panX = 0, panY = 0, dpi = 1;
    std::wstring name;
    std::size_t triangles = 0;
    Button hovered = Button::none;
    Button pressed = Button::none;
    ThemeMode theme = ThemeMode::system;
    Languages locale;
    int firstLanguage = 0;
    bool dark = false;
    Menu menu = Menu::none;
    RecentFiles recent;
    int firstVisible = 0;

    View() { home(); }
    bool hasModel() const { return triangles!=0; }

    void fit()
    {
        zoom = 1;
        panX = panY = 0;
    }

    void home()
    {
        using namespace DirectX;
        XMStoreFloat4(&rotation, XMQuaternionRotationMatrix(initialOrientation()));
        fit();
    }

    DirectX::XMMATRIX matrix() const
    {
        return DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&rotation));
    }

    void orbit(float dx, float dy)
    {
        using namespace DirectX;
        const float distance = std::hypot(dx,dy);
        if (distance == 0) return;
        const auto change = XMQuaternionRotationAxis(XMVectorSet(dy,dx,0,0), distance*0.008f);
        XMStoreFloat4(&rotation, XMQuaternionNormalize(XMQuaternionMultiply(XMLoadFloat4(&rotation),change)));
    }

    void zoomAt(float x, float y, float ticks)
    {
        const float target = std::clamp(zoom*std::pow(1.15f,ticks),0.05f,40.f);
        panX = x + (panX-x)*target/zoom;
        panY = y + (panY-y)*target/zoom;
        zoom = target;
    }
};

struct Layout {
    static constexpr float top = 60, bottom = 34;
    static constexpr float recentRowHeight = 48, languageRowHeight = 38;
    float width, height;

    float centerY() const { return (height+top-bottom)*0.5f; }
    float radius() const { return 0.45f*std::min(width, std::max(1.0f,height-top-bottom)); }
    bool compact() const { return width < 950; }
    bool themeIconOnly() const { return width < 640; }
    bool themeLabel() const { return width >= 820; }
    bool languageCode() const { return width >= 500; }
    float languageLeft() const { return width-16-(languageCode() ? 84.f : 38.f); }
    D2D1_RECT_F menuBounds() const
    {
        const auto right=languageLeft()-8;
        return {right-216,54,right,180};
    }
    int visibleLanguages(const View& view) const
    {
        const int room=std::max(1,static_cast<int>((height-110)/languageRowHeight));
        return std::min(room,view.locale.count());
    }
    D2D1_RECT_F languageBounds(const View& view) const
    {
        return {width-232,54,width-16,96+visibleLanguages(view)*languageRowHeight};
    }
    D2D1_RECT_F languageRow(const View& view, int index) const
    {
        const auto box=languageBounds(view);
        const float y=box.top+36+(index-view.firstLanguage)*languageRowHeight;
        return {box.left+6,y,box.right-6,y+languageRowHeight};
    }
    int visibleFiles(const View& view) const
    {
        const int room=std::max(1,static_cast<int>((height-110)/recentRowHeight));
        return std::min(room,view.recent.size());
    }
    D2D1_RECT_F recentBounds(const View& view) const
    {
        const auto rows=std::max(visibleFiles(view),1);
        return {16,54,std::min(width-16,430.f),98+rows*recentRowHeight};
    }
    D2D1_RECT_F recentRow(const View& view, int index) const
    {
        const auto box=recentBounds(view);
        const float y=box.top+38+(index-view.firstVisible)*recentRowHeight;
        return {box.left+6,y,box.right-6,y+recentRowHeight};
    }
    D2D1_RECT_F bounds(Button button) const
    {
        const float homeWidth = compact() ? 36.0f : 153.0f;
        const float fitWidth = compact() ? 36.0f : 111.0f;
        const float themeRight = languageLeft()-8;
        const float themeLeft = themeRight-(themeIconOnly() ? 54.f : 180.f);
        const float homeLeft = themeLeft-(themeLabel() ? 80.f : 10.f)-homeWidth;
        if (button == Button::open) return {16,12,128,48};
        if (button == Button::recent) return {128,12,164,48};
        if (button == Button::clearRecent) {
            const float edge=std::min(width-16,430.f)-6;
            return {edge-84,59,edge,87};
        }
        if (button == Button::home) return {homeLeft,12,homeLeft+homeWidth,48};
        if (button == Button::fit) return {homeLeft-6-fitWidth,12,homeLeft-6,48};
        if (button == Button::theme) return {themeLeft,12,themeRight,48};
        if (button == Button::language) return {languageLeft(),12,width-16,48};
        const auto menu=menuBounds();
        float y=menu.top+6;
        for (const auto& option : themes) {
            if (button==option.button) return {menu.left+6,y,menu.right-6,y+38};
            y+=38;
        }
        return {};
    }
    Button hit(float x, float y, const View& view) const
    {
        const auto inside=[&](const D2D1_RECT_F& r) {
            return x>=r.left && x<r.right && y>=r.top && y<r.bottom;
        };
        if (view.menu==Menu::recent) {
            if (view.recent.size() && inside(bounds(Button::clearRecent))) return Button::clearRecent;
            const int end=view.firstVisible+visibleFiles(view);
            for (int i=view.firstVisible; i<end; ++i)
                if (inside(recentRow(view,i))) return fileButton(i);
        } else if (view.menu==Menu::theme) {
            for (const auto& option : themes)
                if (inside(bounds(option.button))) return option.button;
        } else if (view.menu==Menu::language) {
            const int end=view.firstLanguage+visibleLanguages(view);
            for (int i=view.firstLanguage; i<end; ++i)
                if (inside(languageRow(view,i))) return languageButton(i);
        }
        for (auto button : {Button::open,Button::recent,Button::theme,Button::language})
            if (inside(bounds(button))) return button;
        if (view.hasModel()) {
            if (inside(bounds(Button::fit))) return Button::fit;
            if (inside(bounds(Button::home))) return Button::home;
        }
        return Button::none;
    }
};
