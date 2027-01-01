#include "identity.h"
#include "preview.h"
#include <propsys.h>
#include <thumbcache.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <new>
#include <vector>

namespace {
std::atomic<long> moduleLocks{0};
constexpr ULONGLONG maxTextBytes=64ull*1024*1024;
constexpr std::size_t batchTriangles=16*1024;

HRESULT readExact(IStream& stream, std::span<std::uint8_t> bytes, preview::Clock::time_point deadline)
{
    while (!bytes.empty()) {
        if (preview::Clock::now()>deadline) return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        ULONG read=0;
        const auto count=static_cast<ULONG>(std::min<std::size_t>(bytes.size(),1024*1024));
        const HRESULT hr=stream.Read(bytes.data(),count,&read);
        if (FAILED(hr)) return hr;
        if (!read || read>count) return STG_E_READFAULT;
        bytes=bytes.subspan(read);
    }
    return S_OK;
}

HRESULT renderBinary(IStream& stream, std::uint32_t count, UINT size,
                     preview::Clock::time_point deadline, HBITMAP* image)
{
    const auto capacity=std::min<std::size_t>(count,batchTriangles);
    std::vector<std::uint8_t> bytes(capacity*binaryStl::recordBytes);
    Mesh batch;
    const auto scan=[&](const preview::Visit& visit) -> HRESULT {
        LARGE_INTEGER start{};
        start.QuadPart=binaryStl::headerBytes;
        HRESULT hr=stream.Seek(start,STREAM_SEEK_SET,nullptr);
        if (FAILED(hr)) return hr;
        for (std::size_t left=count; left;) {
            const auto n=std::min(left,capacity);
            auto records=std::span(bytes).first(n*binaryStl::recordBytes);
            hr=readExact(stream,records,deadline);
            if (FAILED(hr)) return hr;
            batch.vertices.clear();
            binaryStl::appendTriangles(batch,records);
            if (!visit(batch)) return E_FAIL;
            left-=n;
        }
        return S_OK;
    };
    return preview::render(scan,size,deadline,image);
}

HRESULT renderStream(IStream& stream, bool obj, UINT size, preview::Clock::time_point deadline, HBITMAP* image)
{
    STATSTG stat{};
    HRESULT hr=stream.Stat(&stat,STATFLAG_NONAME);
    if (FAILED(hr)) return hr;
    const auto length=stat.cbSize.QuadPart;
    if (!length) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    if (length>maxModelBytes) return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    hr=stream.Seek({},STREAM_SEEK_SET,nullptr);
    if (FAILED(hr)) return hr;
    std::array<std::uint8_t,binaryStl::headerBytes> header{};
    const auto prefix=std::span(header).first(std::min<std::size_t>(header.size(),length));
    hr=readExact(stream,prefix,deadline);
    if (FAILED(hr)) return hr;
    // Compiler object files share the .obj extension. Reject binary streams up front.
    if (obj) {
        if (std::find(prefix.begin(),prefix.end(),0)!=prefix.end())
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    } else if (const auto count=binaryStl::triangleCount(prefix,length)) {
        return renderBinary(stream,count,size,deadline,image);
    }

    // Text formats have variable-length records and use the full-file parser.
    if (length>maxTextBytes) return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    Mesh mesh;
    {
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
        std::copy(prefix.begin(),prefix.end(),bytes.begin());
        hr=readExact(stream,std::span(bytes).subspan(prefix.size()),deadline);
        if (FAILED(hr)) return hr;
        mesh=obj ? parseObj(bytes,deadline) : parseStl(bytes);
    }
    return preview::render([&](const preview::Visit& visit) {
        return visit(mesh) ? S_OK : E_FAIL;
    },size,deadline,image);
}

template<class First, class... Other>
class ComObject : public First, public Other... {
    std::atomic<ULONG> references{1};
protected:
    ComObject() { ++moduleLocks; }
    virtual ~ComObject() { --moduleLocks; }
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override
    {
        if (!out) return E_POINTER;
        *out=nullptr;
        if (id==IID_IUnknown || id==__uuidof(First)) *out=static_cast<First*>(this);
        else if constexpr (sizeof...(Other)>0) {
            ((id==__uuidof(Other) ? *out=static_cast<Other*>(this) : nullptr), ...);
        }
        if (!*out) return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG left=--references;
        if (!left) delete this;
        return left;
    }
};

class Thumbnail final : public ComObject<IThumbnailProvider,IInitializeWithStream> {
    Microsoft::WRL::ComPtr<IStream> stream;
    const bool obj;
public:
    explicit Thumbnail(bool isObj) : obj(isObj) {}

    HRESULT STDMETHODCALLTYPE Initialize(IStream* source,DWORD) override
    {
        if (!source) return E_INVALIDARG;
        if (stream) return HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED);
        stream=source;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetThumbnail(UINT size,HBITMAP* image,WTS_ALPHATYPE* alpha) override
    {
        if (!image || !alpha) return E_POINTER;
        *image=nullptr;
        *alpha=WTSAT_UNKNOWN;
        if (!stream || !size) return E_INVALIDARG;
        try {
            const auto deadline=preview::Clock::now()+std::chrono::milliseconds(2500);
            const HRESULT hr=renderStream(*stream.Get(),obj,size,deadline,image);
            if (FAILED(hr)) return hr;
            *alpha=WTSAT_ARGB;
            return S_OK;
        } catch (const std::bad_alloc&) {
            return E_OUTOFMEMORY;
        } catch (...) {
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        }
    }
};

class Factory final : public ComObject<IClassFactory> {
    const bool obj;
public:
    explicit Factory(bool isObj) : obj(isObj) {}

    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID id,void** out) override
    {
        if (!out) return E_POINTER;
        *out=nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        auto* object=new(std::nothrow) Thumbnail(obj);
        if (!object) return E_OUTOFMEMORY;
        HRESULT hr=object->QueryInterface(id,out);
        object->Release();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override
    {
        if (lock) ++moduleLocks;
        else --moduleLocks;
        return S_OK;
    }
};
} // namespace

STDAPI DllCanUnloadNow()
{
    return moduleLocks.load()==0 ? S_OK : S_FALSE;
}

STDAPI DllGetClassObject(REFCLSID clsid,REFIID id,void** out)
{
    if (!out) return E_POINTER;
    *out=nullptr;
    if (clsid!=CLSID_STLViewerThumbnail && clsid!=CLSID_OBJViewerThumbnail)
        return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory=new(std::nothrow) Factory(clsid==CLSID_OBJViewerThumbnail);
    if (!factory) return E_OUTOFMEMORY;
    HRESULT hr=factory->QueryInterface(id,out);
    factory->Release();
    return hr;
}

