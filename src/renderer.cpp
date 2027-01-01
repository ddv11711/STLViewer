#include "renderer.h"
#include "resource.h"
#include <d3dcompiler.h>
#include <cstdio>
#include <stdexcept>

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace {
constexpr auto surfaceFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
constexpr auto depthFormat = DXGI_FORMAT_D32_FLOAT;
struct alignas(16) Frame {
    XMFLOAT4X4 rotation;
    XMFLOAT2 scale, shift, viewport;
    float radiusPx, darkTheme;
};
static_assert(sizeof(Frame)==96);

ComPtr<ID3DBlob> compile(const char* function, const char* profile)
{
    const auto source = resource(ID_SHADER);
    ComPtr<ID3DBlob> code, errors;
    const auto hr = D3DCompile(source.data(),source.size(),"viewer.hlsl",nullptr,nullptr,
        function,profile,D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3,
        0,&code,&errors);
    if (FAILED(hr) && errors)
        throw std::runtime_error(static_cast<const char*>(errors->GetBufferPointer()));
    check(hr,"D3DCompile");
    return code;
}
} // namespace

std::span<const std::uint8_t> resource(int id)
{
    const auto entry = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    const auto handle = entry ? LoadResource(nullptr,entry) : nullptr;
    const auto data = handle ? static_cast<const std::uint8_t*>(LockResource(handle)) : nullptr;
    if (!data) throw ViewerError("Could not load a built-in resource.",
                                 "Не удалось загрузить встроенный ресурс.");
    return {data, SizeofResource(nullptr,entry)};
}

void check(HRESULT hr, const char* action)
{
    if (FAILED(hr)) {
        char msg[256];
        std::snprintf(msg,sizeof(msg),"%s (0x%08lX)",action,static_cast<unsigned long>(hr));
        throw std::runtime_error(msg);
    }
}

void Renderer::initialize(HWND hwnd)
{
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.OutputWindow = hwnd;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    const auto create = [&](D3D_DRIVER_TYPE type) {
        return D3D11CreateDeviceAndSwapChain(nullptr,type,nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,&level,1,D3D11_SDK_VERSION,
            &desc,&swap,&device,nullptr,&context);
    };
    if (FAILED(create(D3D_DRIVER_TYPE_HARDWARE))) {
        check(create(D3D_DRIVER_TYPE_WARP),"Direct3D 11 (WARP)");
    }
    ComPtr<IDXGIFactory> dxgi;
    check(swap->GetParent(IID_PPV_ARGS(&dxgi)),"DXGI factory");
    dxgi->MakeWindowAssociation(hwnd,DXGI_MWA_NO_ALT_ENTER);
    UINT qualityColor=0, qualityDepth=0;
    device->CheckMultisampleQualityLevels(surfaceFormat,4,&qualityColor);
    device->CheckMultisampleQualityLevels(depthFormat,4,&qualityDepth);
    if (qualityColor && qualityDepth) sampleCount=4;
    createPipeline();
    overlay.initialize();
    RECT r{};
    GetClientRect(hwnd,&r);
    resize(r.right,r.bottom);
}

void Renderer::createPipeline()
{
    const auto model = compile("modelVS","vs_5_0");
    const auto screen = compile("screenVS","vs_5_0");
    const auto surfacePS = compile("surfacePS","ps_5_0");
    const auto lightingPS = compile("lightingPS","ps_5_0");
    check(device->CreateVertexShader(model->GetBufferPointer(),model->GetBufferSize(),
                                     nullptr,&vertexShader),"modelVS");
    check(device->CreateVertexShader(screen->GetBufferPointer(),screen->GetBufferSize(),
                                     nullptr,&screenShader),"screenVS");
    check(device->CreatePixelShader(surfacePS->GetBufferPointer(),surfacePS->GetBufferSize(),
                                    nullptr,&pixelShader),"surfacePS");
    check(device->CreatePixelShader(lightingPS->GetBufferPointer(),lightingPS->GetBufferSize(),
                                    nullptr,&lightingShader),"lightingPS");
    D3D11_INPUT_ELEMENT_DESC element{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,
                                    D3D11_INPUT_PER_VERTEX_DATA,0};
    check(device->CreateInputLayout(&element,1,model->GetBufferPointer(),model->GetBufferSize(),
                                     &layout),"Input layout");
    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = sizeof(Frame);
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    check(device->CreateBuffer(&cb,nullptr,&constants),"Frame constants");
    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.DepthClipEnable = TRUE;
    raster.MultisampleEnable = sampleCount>1;
    check(device->CreateRasterizerState(&raster,&rasterizer),"Rasterizer");
}

void Renderer::setMesh(const Mesh& mesh)
{
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = UINT(mesh.vertices.size()*sizeof(XMFLOAT3));
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA data{mesh.vertices.data(),0,0};
    ComPtr<ID3D11Buffer> buffer;
    check(device->CreateBuffer(&desc,&data,&buffer),"Direct3D vertex buffer");
    vertices = std::move(buffer);
    vertexCount = static_cast<UINT>(mesh.vertices.size());
}

void Renderer::resize(UINT w, UINT h)
{
    if (!w || !h || !swap || (width==w && height==h)) return;
    context->ClearState();
    overlay.release();
    back.Reset(); geometry.Reset(); input.Reset(); depth.Reset();
    surface.Reset(); samples.Reset();
    check(swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0),"ResizeBuffers");
    width=w; height=h;
    createTargets();
}

void Renderer::createTargets()
{
    ComPtr<ID3D11Texture2D> target;
    check(swap->GetBuffer(0,IID_PPV_ARGS(&target)),"Back buffer");
    check(device->CreateRenderTargetView(target.Get(),nullptr,&back),"Render target");
    overlay.bind(target.Get());

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=width; desc.Height=height;
    desc.MipLevels=desc.ArraySize=1;
    desc.Format=surfaceFormat;
    desc.SampleDesc.Count=sampleCount;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    if (sampleCount==1) desc.BindFlags |= D3D11_BIND_SHADER_RESOURCE;
    check(device->CreateTexture2D(&desc,nullptr,&samples),"Geometry texture");
    check(device->CreateRenderTargetView(samples.Get(),nullptr,&geometry),"Geometry target");

    desc.Format=depthFormat;
    desc.BindFlags=D3D11_BIND_DEPTH_STENCIL;
    ComPtr<ID3D11Texture2D> z;
    check(device->CreateTexture2D(&desc,nullptr,&z),"Depth buffer");
    check(device->CreateDepthStencilView(z.Get(),nullptr,&depth),"Depth view");
    if (sampleCount>1) {
        desc.SampleDesc.Count=1;
        desc.Format=surfaceFormat;
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        check(device->CreateTexture2D(&desc,nullptr,&surface),"Resolved texture");
    } else {
        surface = samples;
    }
    check(device->CreateShaderResourceView(surface.Get(),nullptr,&input),"Geometry input");
}

void Renderer::draw(const View& view)
{
    if (!back) return;
    const Layout ui{width/view.dpi, height/view.dpi};
    const float w=float(width), h=float(height);
    Frame frame{};
    XMStoreFloat4x4(&frame.rotation,view.matrix());
    frame.radiusPx=ui.radius()*view.zoom*view.dpi;
    frame.darkTheme=view.dark ? 1.f : 0.f;
    frame.viewport={w,h};
    frame.scale={2*frame.radiusPx/w,2*frame.radiusPx/h};
    frame.shift={2*view.panX/ui.width,1-2*(ui.centerY()+view.panY)/ui.height};
    context->UpdateSubresource(constants.Get(),0,nullptr,&frame,0,0);

    // Pass 1: a depth-tested surface description. No per-frame CPU vertex transforms.
    const D3D11_VIEWPORT viewport{0,0,w,h,0,1};
    context->RSSetViewports(1,&viewport);
    context->RSSetState(rasterizer.Get());
    context->OMSetRenderTargets(1,geometry.GetAddressOf(),depth.Get());
    constexpr float clear[4]{};
    context->ClearRenderTargetView(geometry.Get(),clear);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    // An empty surface still produces the themed background in the lighting pass.
    if (vertices) {
        context->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
        context->IASetInputLayout(layout.Get());
        UINT stride=sizeof(XMFLOAT3), offset=0;
        context->IASetVertexBuffers(0,1,vertices.GetAddressOf(),&stride,&offset);
        context->VSSetConstantBuffers(0,1,constants.GetAddressOf());
        context->VSSetShader(vertexShader.Get(),nullptr,0);
        context->PSSetShader(pixelShader.Get(),nullptr,0);
        context->Draw(vertexCount,0);
    }

    // Pass 2: shade visible pixels only, then draw the native Direct2D overlay.
    context->OMSetRenderTargets(1,back.GetAddressOf(),nullptr);
    if (sampleCount>1)
        context->ResolveSubresource(surface.Get(),0,samples.Get(),0,surfaceFormat);
    context->IASetInputLayout(nullptr);
    context->VSSetShader(screenShader.Get(),nullptr,0);
    context->PSSetShader(lightingShader.Get(),nullptr,0);
    context->PSSetConstantBuffers(0,1,constants.GetAddressOf());
    context->PSSetShaderResources(0,1,input.GetAddressOf());
    context->Draw(3,0);
    ID3D11ShaderResourceView* none = nullptr;
    context->PSSetShaderResources(0,1,&none);
    context->OMSetRenderTargets(0,nullptr,nullptr);

    HRESULT hr=overlay.paint(view,ui);
    if (hr==D2DERR_RECREATE_TARGET) {
        ComPtr<ID3D11Texture2D> target;
        check(swap->GetBuffer(0,IID_PPV_ARGS(&target)),"Back buffer");
        overlay.release();
        overlay.bind(target.Get());
        hr=overlay.paint(view,ui);
    }
    check(hr,"Direct2D");
    check(swap->Present(1,0),"Present");
}

