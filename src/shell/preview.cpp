#include "preview.h"
#include "camera.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace preview {
namespace {
using Point = DirectX::XMFLOAT3;
struct Sample {
    float z=-std::numeric_limits<float>::infinity();
    unsigned color=0;
};

unsigned shade(float x, float y, float z)
{
    const float inv=1.0f/std::sqrt(x*x+y*y+z*z);
    x*=inv; y*=inv; z*=inv;
    const auto lit=[&](float a,float b,float c) {
        return std::clamp(x*a+y*b+z*c,0.f,1.f);
    };
    const float diffuse=0.43f+0.65f*lit(-0.48f,0.65f,0.59f)
                        +0.26f*lit(0.9f,0.18f,0.39f)+0.11f*y;
    const float highlight=50*std::pow(lit(-0.29f,0.38f,0.88f),16.f)
                         +28*std::pow(1-z,4.f);
    const auto channel=[&](float c){return unsigned(std::clamp(c*diffuse+highlight,0.f,255.f));};
    return (channel(52)<<16) | (channel(146)<<8) | channel(224);
}

bool rasterize(const Mesh& mesh, int side, std::vector<Sample>& pixels,
               Clock::time_point deadline, std::uint64_t& budget)
{
    const auto& points=mesh.vertices;
    for (size_t i=0; i<points.size(); i+=3) {
        if ((i & 511)==0 && Clock::now()>deadline) return false;
        const Point& a=points[i];
        const Point& b=points[i+1];
        const Point& c=points[i+2];
        const float bx=b.x-a.x, by=b.y-a.y, bz=b.z-a.z;
        const float cx=c.x-a.x, cy=c.y-a.y, cz=c.z-a.z;
        const float area=bx*cy-cx*by;
        if (std::abs(area)<1e-8f) continue;
        const int x0=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
        const int x1=std::min(side-1,int(std::floor(std::max({a.x,b.x,c.x}))));
        const int y0=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
        const int y1=std::min(side-1,int(std::floor(std::max({a.y,b.y,c.y}))));
        if (x1<x0 || y1<y0) continue;
        const auto work=std::uint64_t(x1-x0+1)*(y1-y0+1);
        if (work>budget) return false;
        budget-=work;
        const float inv=1/area;
        const float sign=area>0 ? 1.f : -1.f;
        // Y is inverted for the bitmap. Illuminate both sides regardless of STL winding.
        const auto color=shade((by*cz-bz*cy)*sign, (bx*cz-bz*cx)*sign, std::abs(area));
        for (int y=y0; y<=y1; ++y) {
            Sample* row=pixels.data()+y*side;
            for (int x=x0; x<=x1; ++x) {
                const float dx=x-a.x, dy=y-a.y;
                const float u=(dx*cy-dy*cx)*inv;
                const float v=(dy*bx-dx*by)*inv;
                if (u < -1e-5f || v < -1e-5f || u+v > 1.00001f) continue;
                const float z=a.z+u*bz+v*cz;
                if (z>row[x].z) row[x]={z,color};
            }
        }
    }
    return true;
}

HBITMAP downsample(const std::vector<Sample>& pixels, int dim, int factor)
{
    BITMAPINFO info{};
    auto& header=info.bmiHeader;
    header.biSize=sizeof(header);
    header.biWidth=dim;
    header.biHeight=-dim;
    header.biPlanes=1;
    header.biBitCount=32;
    header.biCompression=BI_RGB;
    void* bits=nullptr;
    auto image=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if (!image) return nullptr;
    auto* out=static_cast<DWORD*>(bits);
    const int stride=dim*factor;
    const unsigned count=factor*factor;
    bool visible=false;
    for (int y=0;y<dim;++y) for (int x=0;x<dim;++x) {
        unsigned a=0,r=0,g=0,b=0;
        for (int j=0;j<factor;++j) for (int i=0;i<factor;++i) {
            const auto& pixel=pixels[(y*factor+j)*stride+x*factor+i];
            if (!pixel.color) continue;
            a+=255;
            r+=(pixel.color>>16)&255;
            g+=(pixel.color>>8)&255;
            b+=pixel.color&255;
        }
        visible|=a>0;
        *out++=((a/count)<<24)|((r/count)<<16)|((g/count)<<8)|(b/count);
    }
    if (!visible) {DeleteObject(image);return nullptr;}
    return image;
}
} // namespace

HRESULT render(const Scan& scan, UINT requestedSize, Clock::time_point deadline, HBITMAP* image)
{
    if (!requestedSize) return E_INVALIDARG;
    if (Clock::now()>deadline) return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
    const int dim=int(std::min(512u,requestedSize));
    const int factor=dim<=128 ? 3 : 2;
    const int side=dim*factor;
    // Work in double precision until centering. Binary batches contain raw STL
    // coordinates, which can be very large compared to the dimensions of the part.
    struct Position { double x,y,z; };
    DirectX::XMFLOAT3X3 m;
    DirectX::XMStoreFloat3x3(&m,initialOrientation());
    const auto project=[&](const Point& p) -> Position {
        const double x=p.x,y=p.y,z=p.z;
        return {x*m._11+y*m._21+z*m._31, x*m._12+y*m._22+z*m._32, x*m._13+y*m._23+z*m._33};
    };
    constexpr double inf=std::numeric_limits<double>::infinity();
    Position lo{inf,inf,inf},hi{-inf,-inf,-inf};
    HRESULT hr=scan([&](Mesh& batch) {
        for (const auto& v:batch.vertices) {
            const auto p=project(v);
            lo.x=std::min(lo.x,p.x); hi.x=std::max(hi.x,p.x);
            lo.y=std::min(lo.y,p.y); hi.y=std::max(hi.y,p.y);
            lo.z=std::min(lo.z,p.z); hi.z=std::max(hi.z,p.z);
        }
        return true;
    });
    if (FAILED(hr)) return hr;
    const double extent=std::max(hi.x-lo.x,hi.y-lo.y);
    if (!(extent>0) || extent<1e-6*(hi.z-lo.z)) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    const double scale=0.94*side/extent, center=0.5*(side-1);
    const Position mid{(lo.x+hi.x)/2,(lo.y+hi.y)/2,(lo.z+hi.z)/2};
    std::vector<Sample> samples(size_t(side)*side);
    // Share both limits across the whole file, not just one batch.
    std::uint64_t budget=120'000'000;
    hr=scan([&](Mesh& batch) {
        for (auto& v:batch.vertices) {
            const auto p=project(v);
            // A file can be replaced while Explorer is reading it.
            if (p.x<lo.x || p.x>hi.x || p.y<lo.y || p.y>hi.y || p.z<lo.z || p.z>hi.z) return false;
            v={float((p.x-mid.x)*scale+center),float((mid.y-p.y)*scale+center),float((p.z-mid.z)*scale)};
        }
        return rasterize(batch,side,samples,deadline,budget);
    });
    if (FAILED(hr)) return hr;
    *image=downsample(samples,dim,factor);
    return *image ? S_OK : E_FAIL;
}
} // namespace preview

