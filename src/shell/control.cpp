#include "identity.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>

namespace {
namespace fs=std::filesystem;
constexpr wchar_t title[]=L"Эскизы STL и OBJ в Проводнике";
constexpr wchar_t fileName[]=L"STLThumbnail.dll";
constexpr wchar_t setupOwner[]=L"STLViewerSetupSource";
constexpr wchar_t slot[]=L"{E357FCCD-A995-4576-B01F-234630154E96}";
constexpr wchar_t classes[]=L"Software\\Classes\\";
// Only the explicit machine-wide setup commands change this process's target.
HKEY root=HKEY_CURRENT_USER;

std::wstring classId(REFCLSID guid)
{
    wchar_t result[40]{};
    StringFromGUID2(guid,result,ARRAYSIZE(result));
    return result;
}

enum class Result { ok, conflict, missingDll, failed };

struct Provider {
    const wchar_t* extension;
    const wchar_t* overlayOwner;
    std::wstring id;
    std::wstring typeKey=std::wstring(classes)+L"SystemFileAssociations\\"+extension;
    std::wstring binding=typeKey+L"\\ShellEx\\"+slot;
    std::wstring classKey=std::wstring(classes)+L"CLSID\\"+id;
    std::wstring serverKey=classKey+L"\\InprocServer32";

    void hideTypeOverlay() const;
    void restoreTypeOverlay() const;
    bool enabled() const;
    Result enable(bool fromSetup) const;
    void disable() const;
};

const Provider providers[]={
    {L".stl",L"OwnsStlTypeOverlay",classId(CLSID_STLViewerThumbnail)},
    {L".obj",L"OwnsObjTypeOverlay",classId(CLSID_OBJViewerThumbnail)}
};

fs::path sourcePath()
{
    std::wstring exe(32768,L'\0');
    DWORD n=GetModuleFileNameW(nullptr,exe.data(),DWORD(exe.size()));
    if (n==0 || n>=exe.size()) throw std::runtime_error("Module path");
    exe.resize(n);
    return fs::path(exe).parent_path()/fileName;
}

fs::path installPath()
{
    // Machine-wide COM registration must never refer to the installing user's profile.
    if (root==HKEY_LOCAL_MACHINE) return sourcePath();
    PWSTR local=nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DEFAULT,nullptr,&local)))
        throw std::runtime_error("LocalAppData");
    fs::path directory(local);
    CoTaskMemFree(local);
    return directory/L"STLViewer"/L"Shell"/fileName;
}

void checked(LSTATUS code)
{
    if (code!=ERROR_SUCCESS) throw std::system_error(int(code),std::system_category());
}

std::wstring getValue(const std::wstring& key, const wchar_t* name=nullptr)
{
    std::wstring value(32768,L'\0');
    DWORD size=DWORD(value.size()*sizeof(wchar_t));
    const auto rc=RegGetValueW(root,key.c_str(),name,RRF_RT_REG_SZ,
                               nullptr,value.data(),&size);
    if (rc==ERROR_FILE_NOT_FOUND || rc==ERROR_PATH_NOT_FOUND) return {};
    checked(rc);
    value.resize(wcslen(value.c_str()));
    return value;
}

void put(const std::wstring& key,const wchar_t* name,const std::wstring& value)
{
    checked(RegSetKeyValueW(root,key.c_str(),name,REG_SZ,
                            value.c_str(),DWORD((value.size()+1)*sizeof(wchar_t))));
}

bool same(const std::wstring& a, const std::wstring& b)
{
    return _wcsicmp(a.c_str(),b.c_str())==0;
}

void removeEmpty(const std::wstring& path)
{
    HKEY key{};
    if (RegOpenKeyExW(root,path.c_str(),0,KEY_READ,&key)!=ERROR_SUCCESS) return;
    DWORD children{},values{};
    const auto rc=RegQueryInfoKeyW(key,nullptr,nullptr,nullptr,&children,nullptr,nullptr,
                                  &values,nullptr,nullptr,nullptr,nullptr);
    RegCloseKey(key);
    if (rc==ERROR_SUCCESS && !children && !values)
        RegDeleteKeyW(root,path.c_str());
}

void notifyShell()
{
    SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
}

// Explorer adds the associated application's icon after requesting the bitmap.
// An explicit empty string suppresses that badge for this file type only.
void Provider::hideTypeOverlay() const
{
    DWORD size=0;
    const auto rc=RegGetValueW(root,typeKey.c_str(),L"TypeOverlay",
                               RRF_RT_ANY,nullptr,nullptr,&size);
    if (rc==ERROR_SUCCESS) return; // Preserve a previously configured value, even if empty.
    if (rc!=ERROR_FILE_NOT_FOUND && rc!=ERROR_PATH_NOT_FOUND) checked(rc);
    put(classKey,overlayOwner,L"1");
    put(typeKey,L"TypeOverlay",L"");
}

void Provider::restoreTypeOverlay() const
{
    if (getValue(classKey,overlayOwner)!=L"1") return;
    wchar_t current[4]{};
    DWORD type=0,size=sizeof(current);
    const auto rc=RegGetValueW(root,typeKey.c_str(),L"TypeOverlay",
                               RRF_RT_ANY|RRF_NOEXPAND,&type,current,&size);
    if (rc==ERROR_SUCCESS && type==REG_SZ && current[0]==L'\0') {
        checked(RegDeleteKeyValueW(root,typeKey.c_str(),L"TypeOverlay"));
    }
    checked(RegDeleteKeyValueW(root,classKey.c_str(),overlayOwner));
}

bool Provider::enabled() const
{
    const auto path=installPath();
    return same(getValue(binding),id) && same(getValue(serverKey),path.wstring())
        && fs::is_regular_file(path);
}

bool identical(const fs::path& first,const fs::path& second)
{
    if (!fs::is_regular_file(second) || fs::file_size(first)!=fs::file_size(second)) return false;
    std::ifstream a(first,std::ios::binary), b(second,std::ios::binary);
    std::array<char,16384> left{},right{};
    while (a && b) {
        a.read(left.data(),left.size());
        b.read(right.data(),right.size());
        if (a.gcount()!=b.gcount() ||
            !std::equal(left.begin(),left.begin()+a.gcount(),right.begin())) return false;
    }
    return a.eof() && b.eof();
}

bool usesLibrary(const fs::path& path)
{
    for (const auto& provider:providers)
        if (same(getValue(provider.serverKey),path.wstring())) return true;
    return false;
}

void Provider::disable() const
{
    const auto destination=installPath();
    if (!same(getValue(serverKey),destination.wstring())) return;
    if (same(getValue(binding),id)) {
        checked(RegDeleteKeyValueW(root,binding.c_str(),nullptr));
        removeEmpty(binding);
    }
    restoreTypeOverlay();
    if (!getValue(classKey,setupOwner).empty())
        checked(RegDeleteKeyValueW(root,classKey.c_str(),setupOwner));
    if (getValue(serverKey,L"ThreadingModel")==L"Apartment")
        checked(RegDeleteKeyValueW(root,serverKey.c_str(),L"ThreadingModel"));
    checked(RegDeleteKeyValueW(root,serverKey.c_str(),nullptr));
    removeEmpty(serverKey);
    removeEmpty(classKey);
    // Both classes share this copy. A shell surrogate can still have it mapped.
    if (root==HKEY_CURRENT_USER && !usesLibrary(destination)) DeleteFileW(destination.c_str());
}

Result Provider::enable(bool fromSetup) const
{
    const auto destination=installPath();
    const auto file=sourcePath();
    // Leave a working provider installed separately by the user under their control.
    if (fromSetup && enabled() && !same(getValue(classKey,setupOwner),file.wstring()))
        return Result::ok;
    if (!fs::is_regular_file(file)) return Result::missingDll;

    const auto bound=getValue(binding);
    const auto server=getValue(serverKey);
    if ((!bound.empty() && !same(bound,id)) ||
        (!server.empty() && !same(server,destination.wstring()))) return Result::conflict;
    // A personal override in the administrator's profile is irrelevant to other users.
    if (root==HKEY_CURRENT_USER) {
        wchar_t current[128]{};
        DWORD len=ARRAYSIZE(current);
        HRESULT hr=AssocQueryStringW(ASSOCF_NONE,ASSOCSTR_SHELLEXTENSION,extension,slot,current,&len);
        if (SUCCEEDED(hr) && *current && !same(current,id)) return Result::conflict;
    }
    // Re-enabling while a surrogate still holds our exact DLL requires no write.
    if (root==HKEY_CURRENT_USER && !identical(file,destination)) {
        const bool owned=usesLibrary(destination);
        if (!owned && fs::exists(destination)) return Result::conflict;
        fs::create_directories(destination.parent_path());
        if (!CopyFileW(file.c_str(),destination.c_str(),owned ? FALSE : TRUE))
            throw std::system_error(int(GetLastError()),std::system_category());
    }
    if (enabled()) {
        hideTypeOverlay();
        return Result::ok;
    }
    try {
        put(serverKey,nullptr,destination.wstring());
        put(serverKey,L"ThreadingModel",L"Apartment");
        put(binding,nullptr,id);
        hideTypeOverlay();
        if (fromSetup) put(classKey,setupOwner,file.wstring());
    } catch (...) {
        disable();
        throw;
    }
    return Result::ok;
}

Result enable(bool fromSetup=false)
{
    Result result=Result::ok;
    // A third-party handler for one extension must not block the other.
    for (const auto& provider:providers)
        result=std::max(result,provider.enable(fromSetup));
    notifyShell();
    return result;
}

void disable(bool fromSetup=false)
{
    for (const auto& provider:providers) {
        if (!fromSetup || same(getValue(provider.classKey,setupOwner),sourcePath().wstring()))
            provider.disable();
    }
    notifyShell();
}
} // namespace

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR command,int)
{
    const bool interactive=!*command;
    const auto co=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    Result result=Result::ok;
    bool enableRequested=false;
    try {
        const bool installAll=same(command,L"--setup-enable-all");
        const bool removeAll=same(command,L"--setup-disable-all");
        if (installAll || removeAll || same(command,L"--status-all")) root=HKEY_LOCAL_MACHINE;
        const bool active=std::all_of(std::begin(providers),std::end(providers),
                                      [](const Provider& p) { return p.enabled(); });
        if (interactive) {
            const auto question=active ?
                L"Эскизы STL и OBJ включены. Отключить их для текущего пользователя?" :
                L"Показывать на значках файлов STL и OBJ изображения деталей? Программа для открытия файлов останется прежней.";
            if (MessageBoxW(nullptr,question,title,MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)==IDYES) {
                enableRequested=!active;
                if (enableRequested) result=enable(); else disable();
            } else {
                if (SUCCEEDED(co)) CoUninitialize();
                return 0;
            }
        } else if (same(command,L"--enable")) {
            result=enable();
        } else if (installAll || same(command,L"--setup-enable")) {
            result=enable(true);
        } else if (removeAll || same(command,L"--setup-disable")) {
            disable(true);
        } else if (same(command,L"--disable")) {
            disable();
        } else if (same(command,L"--status") || same(command,L"--status-all")) {
            result=active ? Result::ok : Result::failed;
        } else result=Result::failed;
    } catch (...) {
        result=Result::failed;
    }
    if (SUCCEEDED(co)) CoUninitialize();
    if (interactive) {
        const wchar_t* message=L"Не удалось изменить настройку. Проверьте доступ к файлам и повторите попытку.";
        if (result==Result::ok) message=enableRequested ?
            L"Эскизы включены. В Проводнике выберите «Вид» → «Крупные значки»." :
            L"Построение эскизов отключено. Windows может временно показывать сохранённые изображения.";
        if (result==Result::conflict) message=L"Для одного или обоих форматов уже назначен другой обработчик. Его настройки сохранены.";
        if (result==Result::missingDll) message=L"Поместите STLThumbnail.dll рядом с этой программой.";
        MessageBoxW(nullptr,message,title,MB_OK|(result==Result::ok ? MB_ICONINFORMATION : MB_ICONERROR));
    }
    return static_cast<int>(result);
}

