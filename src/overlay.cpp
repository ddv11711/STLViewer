#include "renderer.h"
#include <array>
#include <algorithm>
#include <string>

using namespace D2D1;

namespace {
constexpr UINT blue=0x1465CC, white=0xFFFFFF;

std::wstring countLabel(std::size_t n, const Languages& locale)
{
    auto number = std::to_wstring(n);
    for (auto i=static_cast<int>(number.size())-3; i>0; i-=3)
        number.insert(i,locale["groupSeparator"]);
    return locale["triangles"] + std::wstring(L"   ") + number;
}
} // namespace

void Overlay::initialize()
{
    check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()),"Direct2D factory");
    check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
          reinterpret_cast<IUnknown**>(write.GetAddressOf())),"DirectWrite factory");
    auto font=[&](float size, DWRITE_FONT_WEIGHT weight, IDWriteTextFormat** result) {
        check(write->CreateTextFormat(L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,size,L"",result),"Segoe UI");
        (*result)->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        (*result)->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    };
    font(14,DWRITE_FONT_WEIGHT_SEMI_BOLD,&text);
    font(14,DWRITE_FONT_WEIGHT_NORMAL,&label);
    font(12.5f,DWRITE_FONT_WEIGHT_NORMAL,&statusFont);
    font(12.5f,DWRITE_FONT_WEIGHT_NORMAL,&pathFont);
    font(11,DWRITE_FONT_WEIGHT_BOLD,&axis);
    axis->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    check(write->CreateEllipsisTrimmingSign(text.Get(),&ellipsis),"Text trimming");
    const DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
    text->SetTrimming(&trim,ellipsis.Get());
    label->SetTrimming(&trim,ellipsis.Get());
    const DWRITE_TRIMMING pathTrim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,L'\\',1};
    pathFont->SetTrimming(&pathTrim,ellipsis.Get());
}

void Overlay::release()
{
    brush.Reset();
    canvas.Reset();
}

void Overlay::bind(ID3D11Texture2D* target)
{
    Ptr<IDXGISurface> surface;
    check(target->QueryInterface(IID_PPV_ARGS(&surface)),"DXGI surface");
    const auto props = RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
        PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
    check(factory->CreateDxgiSurfaceRenderTarget(surface.Get(),&props,&canvas),"Direct2D surface");
    check(canvas->CreateSolidColorBrush(ColorF(white),&brush),"Direct2D brush");
}

void Overlay::line(float x, float y, float x2, float y2, UINT32 color, float weight)
{
    brush->SetColor(ColorF(color));
    canvas->DrawLine({x,y},{x2,y2},brush.Get(),weight);
}

void Overlay::caption(std::wstring_view value, IDWriteTextFormat* style,
                      D2D1_RECT_F r, UINT32 color)
{
    brush->SetColor(ColorF(color));
    canvas->DrawText(value.data(),UINT32(value.size()),style,r,brush.Get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void Overlay::fileCaption(std::wstring_view name, D2D1_RECT_F r, UINT32 color)
{
    // Keep revision numbers and extensions visible, even for long, similar names.
    const float room=r.right-r.left;
    Ptr<IDWriteTextLayout> layout;
    DWRITE_TEXT_METRICS metrics{};
    if (room>80 && room<16.f*name.size() &&
        SUCCEEDED(write->CreateTextLayout(name.data(),UINT32(name.size()),
            text.Get(),1000000.f,32,&layout)) && SUCCEEDED(layout->GetMetrics(&metrics))
            && metrics.width>room) {
        const float space=room-18;
        DWRITE_HIT_TEST_METRICS left{},right{};
        BOOL trailing{},inside{};
        if (SUCCEEDED(layout->HitTestPoint(space*0.6f,16,&trailing,&inside,&left)) &&
            SUCCEEDED(layout->HitTestPoint(metrics.width-space*0.4f,16,&trailing,&inside,&right)) &&
            left.textPosition<right.textPosition && right.textPosition+right.length<name.size()) {
            std::wstring shortened(name.substr(0,left.textPosition));
            shortened+=L'…';
            shortened+=name.substr(right.textPosition+right.length);
            caption(shortened,text.Get(),r,color);
            return;
        }
    }
    caption(name,text.Get(),r,color);
}

void Overlay::drawButton(Button button, const View& state, const Layout& ui)
{
    const auto& colors=palette(state.dark);
    auto r=ui.bounds(button);
    const bool open=button==Button::open;
    const bool hover=state.hovered==button;
    const bool down=state.pressed==button && hover;
    const UINT fg=open ? white : colors.text;
    if (open) {
        const auto arrow=ui.bounds(Button::recent);
        const auto box=RoundedRect({r.left,r.top,arrow.right,r.bottom},6,6);
        brush->SetColor(ColorF(down?0x114C9A:hover?0x0F58B9:blue));
        canvas->FillRoundedRectangle(box,brush.Get());
        const bool active=state.menu==Menu::recent || state.pressed==Button::recent;
        const auto arrowColor=active ? 0x114C9A : state.hovered==Button::recent ? 0x0F58B9 : blue;
        canvas->PushAxisAlignedClip(arrow,D2D1_ANTIALIAS_MODE_ALIASED);
        brush->SetColor(ColorF(arrowColor));
        canvas->FillRoundedRectangle(box,brush.Get());
        canvas->PopAxisAlignedClip();
        line(arrow.left,19,arrow.left,41,0x78A9E9,1);
        const float mid=(arrow.left+arrow.right)/2, dy=state.menu==Menu::recent ? -2.2f : 2.2f;
        line(mid-4.5f,30-dy,mid,30+dy,white,1.8f);
        line(mid,30+dy,mid+4.5f,30-dy,white,1.8f);
    } else if (hover) {
        brush->SetColor(ColorF(down?colors.pressed:colors.hover));
        canvas->FillRoundedRectangle(RoundedRect(r,6,6),brush.Get());
    }
    const std::wstring_view openLabel=state.locale["open"];
    const float x=r.left+(open ? (openLabel.size()<=4 ? 29 : 22) : (ui.compact() ? 18 : 23)), y=30;
    std::wstring_view title;
    if (open) {
        title=openLabel;
        line(x-9,y+6,x-9,y-6,fg);   line(x-9,y-6,x-3,y-6,fg);
        line(x-3,y-6,x,y-3,fg);     line(x,y-3,x+7,y-3,fg);
        line(x+7,y-3,x+7,y,fg);     line(x-9,y+6,x+6,y+6,fg);
        line(x+6,y+6,x+9,y,fg);     line(x+9,y,x-5,y,fg);
        line(x-5,y,x-8,y+6,fg);
    } else if (button==Button::fit) {
        title=state.locale["fit"];
        for (float a : {-1.f,1.f}) for (float b : {-1.f,1.f}) {
            line(x+8*a,y+7*b,x+3*a,y+7*b,fg);
            line(x+8*a,y+7*b,x+8*a,y+2*b,fg);
        }
        brush->SetColor(ColorF(fg));
        canvas->FillEllipse(Ellipse({x,y},2,2),brush.Get());
    } else {
        title=state.locale["home"];
        float lastX=x-7, lastY=y;
        for(int i=1;i<=26;i++) {
            const float a=3.141593f-5.69f*i/26;
            const float p=x+7*std::cos(a), q=y+7*std::sin(a);
            line(lastX,lastY,p,q,fg,1.8f);lastX=p;lastY=q;
        }
        line(lastX,lastY,lastX+5,lastY+0.7f,fg);
        line(lastX,lastY,lastX+0.8f,lastY-5,fg);
    }
    if (open || !ui.compact()) {
        caption(title,open?text.Get():label.Get(),{x+17,r.top,r.right,r.bottom},fg);
    }
}

void Overlay::themeIcon(ThemeMode mode, float x, float y, UINT32 fg, UINT32 bg)
{
    brush->SetColor(ColorF(fg));
    if (mode==ThemeMode::system) {
        canvas->DrawRoundedRectangle(RoundedRect({x-8,y-6,x+8,y+4},1.6f,1.6f),brush.Get(),1.5f);
        line(x,y+4,x,y+7,fg);
        line(x-4,y+7,x+4,y+7,fg);
    } else if (mode==ThemeMode::light) {
        canvas->DrawEllipse(Ellipse({x,y},4,4),brush.Get(),1.5f);
        for (int i=0; i<8; ++i) {
            const float a=i*0.78539816f;
            const float u=std::cos(a), v=std::sin(a);
            line(x+6*u,y+6*v,x+8.5f*u,y+8.5f*v,fg,1.5f);
        }
    } else {
        canvas->FillEllipse(Ellipse({x,y},8,8),brush.Get());
        brush->SetColor(ColorF(bg));
        canvas->FillEllipse(Ellipse({x+3.5f,y-3},7.1f,7.1f),brush.Get());
    }
}

void Overlay::drawSettings(const View& state, const Layout& ui)
{
    const auto& colors=palette(state.dark);
    const auto field=[&](Button button, bool expanded, bool arrow) {
        const auto box=ui.bounds(button);
        const auto bg=state.hovered==button ? colors.hover : colors.field;
        brush->SetColor(ColorF(bg));
        canvas->FillRoundedRectangle(RoundedRect(box,6,6),brush.Get());
        brush->SetColor(ColorF(expanded ? colors.accent : colors.line));
        canvas->DrawRoundedRectangle(RoundedRect(box,6,6),brush.Get(),1);
        if (arrow) {
            const float x=box.right-15, dy=expanded ? -2.f : 2.f;
            line(x-4,30-dy,x,30+dy,colors.muted);
            line(x,30+dy,x+4,30-dy,colors.muted);
        }
        return bg;
    };

    const auto theme=ui.bounds(Button::theme);
    if (ui.themeLabel()) {
        line(theme.left-72,20,theme.left-72,40,colors.line,1);
        caption(state.locale["theme"],label.Get(),{theme.left-59,12,theme.left-4,48},colors.muted);
    }
    const auto themeBg=field(Button::theme,state.menu==Menu::theme,true);
    themeIcon(state.theme,theme.left+18,30,colors.text,themeBg);
    if (!ui.themeIconOnly()) {
        caption(state.locale[selectedTheme(state.theme).key],label.Get(),
                {theme.left+36,theme.top,theme.right-22,theme.bottom},colors.text);
    }

    const auto lang=ui.bounds(Button::language);
    field(Button::language,state.menu==Menu::language,ui.languageCode());
    const float x=lang.left+(ui.languageCode()?17.f:19.f);
    brush->SetColor(ColorF(colors.text));
    canvas->DrawEllipse(Ellipse({x,30},8,8),brush.Get(),1.4f);
    canvas->DrawEllipse(Ellipse({x,30},3.5f,8),brush.Get(),1.2f);
    line(x-8,30,x+8,30,colors.text,1.2f);
    if (ui.languageCode()) {
        caption(state.locale.name(),text.Get(),
                {lang.left+33,lang.top,lang.right-21,lang.bottom},colors.text);
    }

    const auto row=[&](Button button, D2D1_RECT_F r, const wchar_t* name, bool current,
                       const ThemeOption* themeOption=nullptr) {
        const bool hover=state.hovered==button;
        const auto fill=hover && state.pressed==button ? colors.pressed :
                        current ? colors.selected : hover ? colors.hover : colors.menu;
        const auto fg=current ? colors.accent : colors.text;
        brush->SetColor(ColorF(fill));
        canvas->FillRoundedRectangle(RoundedRect(r,5,5),brush.Get());
        const float y=(r.top+r.bottom)*0.5f;
        if (themeOption) themeIcon(themeOption->mode,r.left+19,y,fg,fill);
        caption(name,current?text.Get():label.Get(),
                {r.left+(themeOption?38.f:12.f),r.top,r.right-30,r.bottom},fg);
        if (current) {
            line(r.right-24,y,r.right-20,y+4,fg,2);
            line(r.right-20,y+4,r.right-12,y-4,fg,2);
        }
    };
    if (state.menu==Menu::theme) {
        menuBackground(ui.menuBounds(),colors);
        for (const auto& item:themes)
            row(item.button,ui.bounds(item.button),state.locale[item.key],item.mode==state.theme,&item);
    } else if (state.menu==Menu::language) {
        const auto menu=ui.languageBounds(state);
        menuBackground(menu,colors);
        caption(state.locale["language"],text.Get(),{menu.left+18,menu.top+3,menu.right-75,menu.top+35},colors.text);
        caption(L"Ctrl+L",statusFont.Get(),{menu.right-56,menu.top+3,menu.right-6,menu.top+35},colors.muted);
        const int visible=ui.visibleLanguages(state);
        for (int i=state.firstLanguage; i<state.firstLanguage+visible; ++i)
            row(languageButton(i),ui.languageRow(state,i),state.locale.label(i),i==state.locale.selected());
        if (visible<state.locale.count()) {
            const float unit=visible*Layout::languageRowHeight/state.locale.count();
            const float y=menu.top+36+unit*state.firstLanguage;
            brush->SetColor(ColorF(colors.muted,0.65f));
            canvas->FillRoundedRectangle(RoundedRect({menu.right-5,y,menu.right-2,y+unit*visible},1.5f,1.5f),brush.Get());
        }
    }
}

void Overlay::menuBackground(D2D1_RECT_F menu, const Palette& colors)
{
    for (int i=1;i<=5;++i) {
        const float k=static_cast<float>(i);
        brush->SetColor(ColorF(0x000000,0.035f));
        const auto shadow=RectF(menu.left-k,menu.top+2,menu.right+k,menu.bottom+2+k);
        canvas->FillRoundedRectangle(RoundedRect(shadow,8+k,8+k),brush.Get());
    }
    brush->SetColor(ColorF(colors.menu));
    canvas->FillRoundedRectangle(RoundedRect(menu,9,9),brush.Get());
    brush->SetColor(ColorF(colors.line));
    canvas->DrawRoundedRectangle(RoundedRect(menu,9,9),brush.Get(),1);
}

void Overlay::drawRecent(const View& state, const Layout& ui)
{
    const auto& colors=palette(state.dark);
    const auto menu=ui.recentBounds(state);
    const auto clear=ui.bounds(Button::clearRecent);
    menuBackground(menu,colors);
    caption(state.locale["recent"],text.Get(),{menu.left+16,clear.top,clear.left,clear.bottom},colors.text);
    if (!state.recent.size()) {
        caption(state.locale["empty"],label.Get(),
                {menu.left+16,menu.top+36,menu.right-12,menu.bottom-8},colors.muted);
        return;
    }
    if (state.hovered==Button::clearRecent) {
        brush->SetColor(ColorF(state.pressed==Button::clearRecent ? colors.pressed : colors.hover));
        canvas->FillRoundedRectangle(RoundedRect(clear,5,5),brush.Get());
    }
    caption(state.locale["clear"],statusFont.Get(),{clear.left+15,clear.top,clear.right,clear.bottom},colors.accent);
    const int visible=ui.visibleFiles(state);
    for (int i=state.firstVisible; i<state.firstVisible+visible; ++i) {
        const auto row=ui.recentRow(state,i);
        if (state.hovered==fileButton(i)) {
            brush->SetColor(ColorF(state.pressed==state.hovered ? colors.pressed : colors.hover));
            canvas->FillRoundedRectangle(RoundedRect(row,5,5),brush.Get());
        }
        const float x=row.left+20, y=(row.top+row.bottom)/2;
        for (const float side : {-8.f,8.f}) {
            line(x,y-9,x+side,y-5,colors.accent);
            line(x,y-1,x+side,y-5,colors.accent);
            line(x+side,y-5,x+side,y+5,colors.accent);
            line(x,y+9,x+side,y+5,colors.accent);
        }
        line(x,y-1,x,y+9,colors.accent);
        const auto& path=state.recent[i];
        fileCaption(path.filename().native(),{x+20,row.top+3,row.right-12,y+2},colors.text);
        caption(path.parent_path().native(),pathFont.Get(),{x+20,y,row.right-12,row.bottom-3},colors.muted);
    }
    if (visible<state.recent.size()) {
        const float unit=visible*Layout::recentRowHeight/state.recent.size();
        const float y=menu.top+38+unit*state.firstVisible;
        brush->SetColor(ColorF(colors.muted,0.65f));
        canvas->FillRoundedRectangle(RoundedRect({menu.right-5,y,menu.right-2,y+unit*visible},1.5f,1.5f),brush.Get());
    }
}

void Overlay::drawAxes(const View& state, const Layout& ui)
{
    using namespace DirectX;
    const auto m=state.matrix();
    struct Axis { XMFLOAT3 dir; const wchar_t* name; UINT color; };
    std::array<Axis,3> axes{{{{},L"X",0xCE4C58},{{},L"Y",0x198460},{{},L"Z",0x2F71CE}}};
    for (int i=0;i<3;i++) XMStoreFloat3(&axes[i].dir,m.r[i]);
    std::sort(axes.begin(),axes.end(),[](auto& a,auto& b){return a.dir.z<b.dir.z;});
    const float x=66,y=ui.height-Layout::bottom-65;
    for (auto& a:axes) {
        const float u=x+37*a.dir.x, v=y-37*a.dir.y;
        line(x,y,u,v,a.color,2);
        brush->SetColor(ColorF(a.color));
        canvas->FillEllipse(Ellipse({u,v},9,9),brush.Get());
        caption(a.name,axis.Get(),{u-9,v-9,u+9,v+9},white);
    }
    brush->SetColor(ColorF(palette(state.dark).muted));
    canvas->FillEllipse(Ellipse({x,y},3.5f,3.5f),brush.Get());
}

HRESULT Overlay::paint(const View& state, const Layout& ui)
{
    canvas->SetDpi(96*state.dpi,96*state.dpi);
    canvas->BeginDraw();
    const float w=ui.width;
    const auto& colors=palette(state.dark);
    brush->SetColor(ColorF(colors.panel));
    canvas->FillRectangle({0,0,w,Layout::top},brush.Get());
    line(0,Layout::top-0.5f,w,Layout::top-0.5f,colors.line,1);
    drawButton(Button::open,state,ui);
    if (state.hasModel()) drawModelInfo(state,ui);
    drawSettings(state,ui);
    if (state.menu==Menu::recent) drawRecent(state,ui);
    return canvas->EndDraw();
}

void Overlay::drawModelInfo(const View& state, const Layout& ui)
{
    const float w=ui.width,h=ui.height,bottom=h-Layout::bottom;
    const auto& colors=palette(state.dark);
    if (w>500 && h>335) drawAxes(state,ui);
    brush->SetColor(ColorF(colors.panel));
    canvas->FillRectangle({0,bottom,w,h},brush.Get());
    line(0,bottom+0.5f,w,bottom+0.5f,colors.line,1);
    drawButton(Button::fit,state,ui);
    drawButton(Button::home,state,ui);
    const float split=ui.bounds(Button::recent).right+16;
    const float end=ui.bounds(Button::fit).left-12;
    if (end>split+36) {
        line(split,20,split,40,colors.line,1);
        fileCaption(state.name,{split+16,0,end,Layout::top},colors.text);
    }
    if(w>=760) {
        caption(state.locale["controls"],statusFont.Get(),
                {18,bottom,w-285,h},colors.muted);
    } else if(w>=490) {
        caption(state.locale["rotate"],statusFont.Get(),{16,bottom,w-270,h},colors.muted);
    }
    statusFont->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
    caption(countLabel(state.triangles,state.locale),statusFont.Get(),{w-280,bottom,w-101,h},colors.muted);
    line(w-82,bottom+9,w-82,h-9,colors.line,1);
    caption(std::to_wstring(std::lround(100*state.zoom))+L" %",statusFont.Get(),
            {w-76,bottom,w-19,h},colors.text);
    statusFont->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
}
