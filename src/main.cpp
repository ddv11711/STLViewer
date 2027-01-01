#include "renderer.h"
#include "language.h"
#include "resource.h"
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <exception>
#include <string>

namespace {
constexpr wchar_t windowClass[] = L"STLViewer.MainWindow";
constexpr wchar_t windowTitle[] = L"STL Viewer " STLVIEWER_VERSION;

void showError(HWND owner, const std::exception& e, const Languages& locale)
{
    if (dynamic_cast<const ViewerError*>(&e)) {
        MessageBoxW(owner,locale[e.what()],locale["errorTitle"],MB_ICONERROR | MB_OK);
        return;
    }
    const auto message=e.what();
    const int count=MultiByteToWideChar(CP_UTF8,0,message,-1,nullptr,0);
    std::wstring msg(count,L'\0');
    MultiByteToWideChar(CP_UTF8,0,message,-1,msg.data(),count);
    MessageBoxW(owner,msg.c_str(),locale["errorTitle"],MB_ICONERROR | MB_OK);
}

struct App {
    HWND window{};
    Renderer renderer;
    View view;
    std::filesystem::path settings;
    bool ready = false;
    bool tracking = false;
    UINT drag = 0;
    POINT previous{};

    Layout layout() const
    {
        RECT r{};
        GetClientRect(window,&r);
        return {r.right/view.dpi,r.bottom/view.dpi};
    }

    void redraw() { InvalidateRect(window,nullptr,FALSE); }

    void refreshTheme(bool force = false)
    {
        const bool dark = view.theme==ThemeMode::dark ||
                          (view.theme==ThemeMode::system && windowsDark());
        if (!force && view.dark==dark) return;
        view.dark=dark;
        setTitleBarTheme(window,dark);
        redraw();
    }

    void refreshLanguage(bool force=false)
    {
        if (!force && !view.locale.refreshSystemLanguage()) return;
        view.locale.setDialogLanguage();
        redraw();
    }

    void initializeSettings(const std::filesystem::path& path)
    {
        settings=path;
        view.locale.restore(readLanguage(settings));
        refreshLanguage(true);
        view.theme=readTheme(settings);
        view.recent.initialize(settings);
        refreshTheme(true);
    }

    void closeMenu()
    {
        if (view.menu==Menu::none) return;
        view.menu=Menu::none;
        view.hovered=Button::none;
        redraw();
    }

    void toggleRecent(bool keyboard=false)
    {
        if (view.menu==Menu::recent) {
            closeMenu();
            return;
        }
        view.recent.reload();
        view.firstVisible=0;
        view.menu=Menu::recent;
        view.hovered=keyboard && view.recent.size() ? Button::firstFile : Button::recent;
        redraw();
    }

    void scrollRecent(int first)
    {
        const int last=view.recent.size()-layout().visibleFiles(view);
        view.firstVisible=std::clamp(first,0,last);
    }

    void selectTheme(ThemeMode mode)
    {
        closeMenu();
        view.theme=mode;
        refreshTheme();
        if (!writeTheme(settings,mode)) {
            MessageBoxW(window,view.locale["themeNotSaved"],
                        L"STL Viewer",MB_ICONWARNING | MB_OK);
        }
    }

    void scrollLanguages(int first)
    {
        view.firstLanguage=std::clamp(first,0,view.locale.count()-layout().visibleLanguages(view));
    }

    void revealLanguage(int index)
    {
        const int rows=layout().visibleLanguages(view);
        scrollLanguages(std::clamp(view.firstLanguage,index-rows+1,index));
    }

    void selectLanguage(int index)
    {
        closeMenu();
        view.locale.select(index);
        refreshLanguage(true);
        if (!writeLanguage(settings,view.locale.preference())) {
            MessageBoxW(window,view.locale["languageNotSaved"],
                        L"STL Viewer",MB_ICONWARNING | MB_OK);
        }
    }

    bool recentKey(WPARAM key)
    {
        const int count=view.recent.size();
        const int active=isFileButton(view.hovered) ? fileIndex(view.hovered) : -1;
        if (key==VK_RETURN || key==VK_SPACE) {
            if (view.hovered==Button::clearRecent || active>=0) action(view.hovered);
            else if (count) action(Button::firstFile);
            return true;
        }
        if (key==VK_TAB && count) {
            view.hovered=view.hovered==Button::clearRecent ? fileButton(view.firstVisible)
                                                          : Button::clearRecent;
            redraw();
            return true;
        }
        if (key!=VK_DOWN && key!=VK_UP && key!=VK_HOME && key!=VK_END) return false;
        if (!count) return true;
        int next=0;
        if (key==VK_END) next=count-1;
        if (key==VK_DOWN) next=(active+1)%count;
        if (key==VK_UP) next=active<=0 ? count-1 : active-1;
        view.hovered=fileButton(next);
        const int rows=layout().visibleFiles(view);
        scrollRecent(std::clamp(view.firstVisible,next-rows+1,next));
        redraw();
        return true;
    }

    bool menuKey(WPARAM key)
    {
        if (key==VK_F4) {
            toggleRecent(true);
            return true;
        }
        if ((key==VK_OEM_COMMA || key=='L') && (GetKeyState(VK_CONTROL)&0x8000)) {
            view.menu=key=='L' ? Menu::language : Menu::theme;
            if (view.menu==Menu::language) {
                revealLanguage(view.locale.selected());
                view.hovered=languageButton(view.locale.selected());
            } else view.hovered=selectedTheme(view.theme).button;
            redraw();
            return true;
        }
        if (view.menu==Menu::none) return false;
        if (key==VK_ESCAPE) {
            closeMenu();
            return true;
        }
        if (view.menu==Menu::recent) {
            if (recentKey(key)) return true;
            closeMenu();
            return false;
        }
        const bool language=view.menu==Menu::language;
        const int count=language ? view.locale.count() : static_cast<int>(themes.size());
        const auto button=[&](int i) { return language ? languageButton(i) : themes[i].button; };
        int active=0;
        if (language) {
            active=view.hovered>=Button::firstLanguage ? languageIndex(view.hovered) : view.locale.selected();
        } else {
            const auto focused=isThemeButton(view.hovered) ? view.hovered : selectedTheme(view.theme).button;
            for (int i=0; i<count; ++i) if (themes[i].button==focused) active=i;
        }
        if (key==VK_RETURN || key==VK_SPACE) {
            action(button(active));
            return true;
        }
        if (key==VK_HOME || key==VK_END || key==VK_UP || key==VK_DOWN || key==VK_TAB) {
            const bool back=key==VK_UP || (key==VK_TAB && (GetKeyState(VK_SHIFT)&0x8000));
            int next=(active+(back ? count-1 : 1))%count;
            if (key==VK_HOME) next=0;
            if (key==VK_END) next=count-1;
            view.hovered=button(next);
            if (language) revealLanguage(next);
            redraw();
            return true;
        }
        closeMenu();
        return false;
    }

    void showModel(const std::filesystem::path& path)
    {
        const auto mesh=readModel(path);
        auto name=path.filename().wstring();
        renderer.setMesh(mesh);
        view.name=std::move(name);
        view.triangles=mesh.vertices.size()/3;
        view.home();
        redraw();
    }

    void load(std::filesystem::path path, bool fromList=false)
    {
        closeMenu();
        try {
            SetCursor(LoadCursorW(nullptr,IDC_WAIT));
            showModel(path);
            view.recent.remember(path);
        } catch (const std::exception& e) {
            std::error_code ec;
            if (fromList && !std::filesystem::exists(path,ec) && !ec) {
                view.recent.forget(path);
                MessageBoxW(window,view.locale["missingFile"],
                            L"STL Viewer",MB_ICONINFORMATION | MB_OK);
            } else {
                showError(window,e,view.locale);
            }
        }
        SetCursor(LoadCursorW(nullptr,IDC_ARROW));
    }

    void openInitialModel(const wchar_t* requested)
    {
        if (requested && *requested) {
            load(requested);
            return;
        }
        if (!view.recent.size()) return;

        // Restoring a session must not reorder history or show errors on every launch.
        const auto& last=view.recent[0];
        std::error_code ec;
        if (!std::filesystem::is_regular_file(last,ec)) return;
        try {
            showModel(last);
        } catch (const std::exception&) {
            // The file may have changed since it was opened. Leave the canvas empty.
        }
    }

    void open()
    {
        std::wstring buffer(32768,L'\0');
        OPENFILENAMEW dialog{};
        dialog.lStructSize=sizeof(dialog);
        dialog.hwndOwner=window;
        // Keep the NUL-delimited filter syntax and file patterns out of translations.
        constexpr wchar_t patterns[]=L" (*.stl, *.obj)\0*.stl;*.obj\0STL (*.stl)\0*.stl\0Wavefront OBJ (*.obj)\0*.obj\0";
        std::wstring filter=view.locale["modelFilter"];
        filter.append(patterns,std::size(patterns)-1);
        dialog.lpstrFilter=filter.c_str();
        dialog.lpstrTitle=view.locale["openModel"];
        dialog.lpstrFile=buffer.data();
        dialog.nMaxFile=static_cast<DWORD>(buffer.size());
        dialog.Flags=OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
        if (GetOpenFileNameW(&dialog)) load(buffer.c_str());
    }

    void action(Button button)
    {
        if (button==Button::theme || button==Button::language) {
            const Menu target=button==Button::language ? Menu::language : Menu::theme;
            view.menu=view.menu==target ? Menu::none : target;
            if (view.menu==Menu::language) revealLanguage(view.locale.selected());
            redraw();
            return;
        }
        if (button==Button::recent) {
            toggleRecent();
            return;
        }
        if (button==Button::clearRecent) {
            view.recent.clear();
            closeMenu();
            return;
        }
        if (isFileButton(button)) {
            const int index=fileIndex(button);
            if (index<view.recent.size()) load(view.recent[index],true);
            return;
        }
        for (const auto& option : themes) {
            if (button==option.button) {
                selectTheme(option.mode);
                return;
            }
        }
        if (button>=Button::firstLanguage) {
            selectLanguage(languageIndex(button));
            return;
        }
        closeMenu();
        if (button==Button::open) open();
        if (button==Button::fit && view.hasModel()) view.fit();
        if (button==Button::home && view.hasModel()) view.home();
        redraw();
    }

    void mouseMove(POINT pt)
    {
        if (!tracking) {
            TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,window,0};
            tracking=TrackMouseEvent(&t)!=FALSE;
        }
        const float dx=(pt.x-previous.x)/view.dpi;
        const float dy=(pt.y-previous.y)/view.dpi;
        previous=pt;
        if (drag && view.pressed==Button::none) {
            if (drag==WM_LBUTTONDOWN) view.orbit(dx,dy);
            else {view.panX+=dx; view.panY+=dy;}
            redraw();
        } else {
            const Button b=layout().hit(pt.x/view.dpi,pt.y/view.dpi,view);
            if (view.hovered!=b) {view.hovered=b; redraw();}
        }
    }

    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam)
    {
        const POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        switch (message) {
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
        case WM_THEMECHANGED:
            if (ready) {
                refreshTheme(message==WM_THEMECHANGED);
                if (message==WM_SETTINGCHANGE) refreshLanguage();
            }
            break;
        case WM_ACTIVATEAPP:
            if (wParam && ready) {
                refreshTheme();
                refreshLanguage();
            }
            if (!wParam) closeMenu();
            break;
        case WM_KILLFOCUS:
        case WM_CANCELMODE:
            closeMenu();
            break;
        case WM_GETMINMAXINFO: {
            auto* info=reinterpret_cast<MINMAXINFO*>(lParam);
            info->ptMinTrackSize={LONG(395*view.dpi),LONG(320*view.dpi)};
            return 0;
        }
        case WM_DPICHANGED: {
            view.dpi=HIWORD(wParam)/96.f;
            const auto* r=reinterpret_cast<RECT*>(lParam);
            SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            redraw();
            return 0;
        }
        case WM_SIZE:
            if (ready && wParam!=SIZE_MINIMIZED) {
                renderer.resize(LOWORD(lParam),HIWORD(lParam));
                if (view.menu==Menu::recent) scrollRecent(view.firstVisible);
                if (view.menu==Menu::language) scrollLanguages(view.firstLanguage);
                redraw();
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            BeginPaint(window,&paint);
            EndPaint(window,&paint);
            if (ready && !IsIconic(window)) renderer.draw(view);
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lParam)==HTCLIENT) {
                SetCursor(LoadCursorW(nullptr,view.hovered!=Button::none ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_KEYDOWN:
            if (menuKey(wParam)) return 0;
            if (wParam=='O' && (GetKeyState(VK_CONTROL)&0x8000)) action(Button::open);
            else if (wParam=='F') action(Button::fit);
            else if (wParam==VK_HOME) action(Button::home);
            else break;
            return 0;
        case WM_LBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_RBUTTONDOWN: {
            if (drag) return 0;
            const auto ui=layout();
            const float x=pt.x/view.dpi, y=pt.y/view.dpi;
            const auto hit=ui.hit(x,y,view);
            const bool insideMenu=view.menu==Menu::theme ? hit==Button::theme || isThemeButton(hit)
                : view.menu==Menu::language ? hit==Button::language || hit>=Button::firstLanguage
                : hit==Button::recent || isFileButton(hit) || hit==Button::clearRecent;
            if (view.menu!=Menu::none && (message!=WM_LBUTTONDOWN || !insideMenu)) {
                closeMenu();
                if (hit==Button::none || message!=WM_LBUTTONDOWN) return 0;
            }
            if (hit!=Button::none && message==WM_LBUTTONDOWN) {
                view.pressed=view.hovered=hit;
            } else if (!view.hasModel() || y<Layout::top || y>=ui.height-Layout::bottom) return 0;
            previous=pt;
            drag=message;
            SetCapture(window);
            redraw();
            return 0;
        }
        case WM_MOUSEMOVE:
            mouseMove(pt);
            return 0;
        case WM_MOUSELEAVE:
            tracking=false;
            view.hovered=Button::none;
            redraw();
            return 0;
        case WM_LBUTTONUP:
        case WM_MBUTTONUP:
        case WM_RBUTTONUP: {
            if (!drag || message!=drag+1) return 0;
            const Button button=view.pressed;
            ReleaseCapture();
            if (button!=Button::none && button==layout().hit(pt.x/view.dpi,pt.y/view.dpi,view))
                action(button);
            return 0;
        }
        case WM_CAPTURECHANGED:
            drag=0;
            view.pressed=Button::none;
            redraw();
            return 0;
        case WM_MOUSEWHEEL: {
            POINT cursor=pt;
            ScreenToClient(window,&cursor);
            const auto ui=layout();
            if (view.menu==Menu::recent || view.menu==Menu::language) {
                const int delta=GET_WHEEL_DELTA_WPARAM(wParam);
                if (delta && !drag) {
                    const int step=delta>0 ? -1 : 1;
                    if (view.menu==Menu::recent) scrollRecent(view.firstVisible+step);
                    else scrollLanguages(view.firstLanguage+step);
                    view.hovered=ui.hit(cursor.x/view.dpi,cursor.y/view.dpi,view);
                    redraw();
                }
                return 0;
            }
            if (view.menu!=Menu::none || !view.hasModel()) return 0;
            view.zoomAt(cursor.x/view.dpi-ui.width/2,cursor.y/view.dpi-ui.centerY(),
                        GET_WHEEL_DELTA_WPARAM(wParam)/float(WHEEL_DELTA));
            redraw();
            return 0;
        }
        case WM_DROPFILES: {
            const auto drop=reinterpret_cast<HDROP>(wParam);
            const auto n=DragQueryFileW(drop,0,nullptr,0);
            std::wstring path(n+1,L'\0');
            const auto copied=DragQueryFileW(drop,0,path.data(),n+1);
            DragFinish(drop);
            if (copied) load(path.c_str());
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(window,message,wParam,lParam);
    }
};

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if (message==WM_NCCREATE) {
        app=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        app->window=hwnd;
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(app));
    }
    if (!app) return DefWindowProcW(hwnd,message,wParam,lParam);
    try {
        return app->handle(message,wParam,lParam);
    } catch (const std::exception& e) {
        app->ready=false;
        showError(hwnd,e,app->view.locale);
        PostQuitMessage(1);
        return 0;
    }
}

int run(HINSTANCE instance, int showCommand)
{
    WNDCLASSW wc{};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance,MAKEINTRESOURCEW(ID_ICON));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = windowClass;
    if (!RegisterClassW(&wc)) return 1;

    App app;
    const UINT dpi=GetDpiForSystem();
    // Keep a useful restore size when the user leaves the maximized view.
    const int w=std::min(MulDiv(1100,dpi,96),GetSystemMetrics(SM_CXSCREEN)-60);
    const int h=std::min(MulDiv(780,dpi,96),GetSystemMetrics(SM_CYSCREEN)-90);
    const bool maximize = showCommand != SW_HIDE && showCommand != SW_SHOWMINIMIZED
        && showCommand != SW_SHOWMINNOACTIVE && showCommand != SW_MINIMIZE;
    const DWORD style = WS_OVERLAPPEDWINDOW | (maximize ? WS_MAXIMIZE : 0);
    HWND window=CreateWindowExW(0,windowClass,windowTitle,style,
        CW_USEDEFAULT,CW_USEDEFAULT,w,h,nullptr,nullptr,instance,&app);
    if (!window) return 1;

    app.view.dpi=GetDpiForWindow(window)/96.f;
    app.initializeSettings(settingsPath());
    app.renderer.initialize(window);
    app.ready=true;
    DragAcceptFiles(window,TRUE);
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    app.openInitialModel(argv && argc>1 ? argv[1] : nullptr);
    if (argv) LocalFree(argv);
    ShowWindow(window,maximize ? SW_SHOWMAXIMIZED : showCommand);
    // A launcher can override the first ShowWindow call via STARTUPINFO.
    if (maximize && !IsZoomed(window)) ShowWindow(window,SW_SHOWMAXIMIZED);
    UpdateWindow(window);

    MSG msg{};
    while (true) {
        const BOOL status=GetMessageW(&msg,nullptr,0,0);
        if (status==-1) return 1;
        if (status==0) return static_cast<int>(msg.wParam);
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int showCommand)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int result=1;
    try {
        result=run(instance,showCommand);
    } catch (const std::exception& e) {
        Languages locale;
        locale.restore(readLanguage(settingsPath()));
        showError(nullptr,e,locale);
    }
    if (SUCCEEDED(init)) CoUninitialize();
    return result;
}
