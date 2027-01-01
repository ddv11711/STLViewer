#pragma once
#include "mesh.h"
#include "view.h"

#include <d3d11.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <string_view>

std::span<const std::uint8_t> resource(int id);
void check(HRESULT hr, const char* action);

class Overlay {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    Ptr<ID2D1Factory> factory;
    Ptr<ID2D1RenderTarget> canvas;
    Ptr<ID2D1SolidColorBrush> brush;
    Ptr<IDWriteFactory> write;
    Ptr<IDWriteTextFormat> text, label, statusFont, pathFont, axis;
    Ptr<IDWriteInlineObject> ellipsis;
    void line(float x, float y, float x2, float y2, UINT32 color, float weight=1.6f);
    void caption(std::wstring_view value, IDWriteTextFormat* style, D2D1_RECT_F r, UINT32 color);
    void fileCaption(std::wstring_view name, D2D1_RECT_F r, UINT32 color);
    void drawButton(Button button, const View& view, const Layout& layout);
    void menuBackground(D2D1_RECT_F menu, const Palette& colors);
    void drawRecent(const View& view, const Layout& layout);
    void drawModelInfo(const View& view, const Layout& layout);
    void drawAxes(const View& view, const Layout& layout);
    void themeIcon(ThemeMode mode, float x, float y, UINT32 fg, UINT32 bg);
    void drawSettings(const View& view, const Layout& layout);
public:
    void initialize();
    void release();
    void bind(ID3D11Texture2D* target);
    HRESULT paint(const View& view, const Layout& layout);
};

class Renderer {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    Ptr<ID3D11Device> device;
    Ptr<ID3D11DeviceContext> context;
    Ptr<IDXGISwapChain> swap;
    Ptr<ID3D11RenderTargetView> back, geometry;
    Ptr<ID3D11Texture2D> samples, surface;
    Ptr<ID3D11ShaderResourceView> input;
    Ptr<ID3D11DepthStencilView> depth;
    Ptr<ID3D11VertexShader> vertexShader, screenShader;
    Ptr<ID3D11PixelShader> pixelShader, lightingShader;
    Ptr<ID3D11InputLayout> layout;
    Ptr<ID3D11Buffer> constants, vertices;
    Ptr<ID3D11RasterizerState> rasterizer;
    UINT width = 0, height = 0, sampleCount = 1, vertexCount = 0;
    Overlay overlay;
    void createPipeline();
    void createTargets();
public:
    void initialize(HWND hwnd);
    void setMesh(const Mesh& mesh);
    void resize(UINT w, UINT h);
    void draw(const View& view);
};

