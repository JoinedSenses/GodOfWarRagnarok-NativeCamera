#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <Psapi.h>
#include <MinHook.h>
#include <atomic>
#include <array>
#include <charconv>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <string>
#include <utility>
#include "game.h"
#include "camera_settings.h"
#include "signature_scan.h"
#include "menu_builder.h"
#include "setting_state.h"

namespace {
namespace Scan=NativeCameraScan;
namespace fs=std::filesystem;
struct lua_State;
using LuaCFunction=int (*)(lua_State*);
using LuaReader=const char* (*)(lua_State*,void*,std::size_t*);
using LuaLoad=int (*)(lua_State*,LuaReader,void*,const char*,const char*);
using SavePrefs=LuaCFunction;
using PushCClosure=void (*)(lua_State*,LuaCFunction,int);
using SetGlobal=void (*)(lua_State*,const char*);
using PushNumber=void (*)(lua_State*,float);
using PushBoolean=void (*)(lua_State*,int);
using ToBoolean=int (*)(lua_State*,int);
using CheckNumber=float (*)(lua_State*,int);
using CheckStack=int (*)(lua_State*,int);
using SetTop=void (*)(lua_State*,int);
struct ReaderData { std::uint32_t length,padding; const char* bytes; };
static_assert(sizeof(void*)==8 && sizeof(ReaderData)==16 && offsetof(ReaderData,bytes)==8);

struct Slider {
    Range range{};
    SettingState state;
    std::atomic<bool> placementWarning{false};
};
std::uintptr_t base=0;
Scan::Image image;
Scan::Addresses addresses;
LuaLoad originalLoad=nullptr;
SavePrefs originalSave=nullptr;
std::array<Slider,NativeMenu::SettingCount> sliders;
NativeMenu::Entries menuEntries{};
std::atomic<bool> initialized{false}, menuPatched{false};
fs::path iniPath, logPath;
bool debugLog=true;
template<class T> T At(std::size_t rva) { return reinterpret_cast<T>(base+rva); }

} // namespace
void Game::Log(const char* msg) noexcept {
    if (!msg || !debugLog) return;
    if (logPath.empty()) { OutputDebugStringA(msg); return; }
    const HANDLE file=CreateFileW(logPath.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
        nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file==INVALID_HANDLE_VALUE) { OutputDebugStringA(msg); return; }
    DWORD written{};
    WriteFile(file,msg,static_cast<DWORD>(std::strlen(msg)),&written,nullptr);
    WriteFile(file,"\r\n",2,&written,nullptr);
    CloseHandle(file);
}
namespace {
using Game::Log;
void LogStatus(const char* context,MH_STATUS s) noexcept {
    char line[256]{};
    std::snprintf(line,sizeof(line),"%s: %s",context,MH_StatusToString(s)); Log(line);
}
bool InitPaths() {
    wchar_t root[32768]{},exe[32768]{};
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,32768);
    DWORD m=GetModuleFileNameW(nullptr,exe,32768);
    if (!n || n>=32768 || !m || m>=32768) return false;
    fs::path game(exe);
    if (_wcsicmp(game.filename().c_str(),L"GoWR.exe")!=0) return false;
    const auto folder=fs::path(root)/L"GoWRNativeCamera";
    fs::create_directories(folder);
    iniPath=folder/L"NativeCamera.ini";
    logPath=folder/L"NativeCamera.log";
    const bool newConfig=!fs::exists(iniPath);
    debugLog=GetPrivateProfileIntW(L"General",L"DebugLog",1,iniPath.c_str())!=0;
    if (debugLog) DeleteFileW(logPath.c_str());
    if (newConfig && !WritePrivateProfileStringW(L"General",L"DebugLog",L"1",iniPath.c_str()))
        Log("NativeCamera.ini creation failed; preference writes will be retried.");
    return true;
}

bool IsReadable(const void* memory,std::size_t length) {
    auto cursor=reinterpret_cast<std::uintptr_t>(memory);
    if (length>UINTPTR_MAX-cursor) return false;
    const auto end=cursor+length;
    while (cursor<end) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (!VirtualQuery(reinterpret_cast<const void*>(cursor),&mbi,sizeof(mbi)) ||
            mbi.State!=MEM_COMMIT || (mbi.Protect & PAGE_GUARD)) return false;
        DWORD protect=mbi.Protect&0xff;
        if (protect!=PAGE_READONLY && protect!=PAGE_READWRITE && protect!=PAGE_WRITECOPY &&
            protect!=PAGE_EXECUTE_READ && protect!=PAGE_EXECUTE_READWRITE &&
            protect!=PAGE_EXECUTE_WRITECOPY) return false;
        const auto region=reinterpret_cast<std::uintptr_t>(mbi.BaseAddress);
        if (mbi.RegionSize>UINTPTR_MAX-region) return false;
        const auto next=region+mbi.RegionSize;
        if (cursor<region || next<=cursor) return false;
        cursor=std::min(next,end);
    }
    return true;
}
bool ResolveGame() {
    HMODULE mod=GetModuleHandleW(nullptr); MODULEINFO info{};
    if (!mod || !GetModuleInformation(GetCurrentProcess(),mod,&info,sizeof(info)) ||
        info.lpBaseOfDll!=mod || info.SizeOfImage<4096 || !IsReadable(info.lpBaseOfDll,4096))
        return false;
    base=reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll);
    std::string error;
    if (!Scan::ParseMappedImage(info.lpBaseOfDll,info.SizeOfImage,base,image,error)) {
        Log(error.c_str()); return false;
    }
    for (const auto& s:image.sections)
        if ((s.IsText()||s.IsData()) && s.scanSize && !IsReadable(image.data+s.rva,s.scanSize)) {
            Log("Unreadable game scan section; refusing initialization."); return false;
        }
    if (!Scan::Resolve(image,addresses,error)) { Log(error.c_str()); return false; }
    return true;
}

bool ToRva(uintptr_t address,std::size_t n,std::size_t& rva) {
    auto* text=image.Text();
    if (!text || address<base || address-base>=image.size) return false;
    rva=static_cast<std::size_t>(address-base);
    return text->ScanContains(rva,n);
}
} // namespace
uintptr_t Game::FindUnique(const char* name,const char* pattern) {
    if (!name || !pattern) return 0;
    try {
        std::size_t rva{}; std::string error;
        if (!Scan::Unique(image,*image.Text(),name,Scan::Pattern(pattern),rva,error)) {
            Log(error.c_str()); return 0;
        }
        return base+rva;
    } catch (...) { Log("Invalid camera signature."); return 0; }
}
uint32_t Game::MatchesAt(uintptr_t address,const char* pattern) {
    if (!pattern) return 0;
    try {
        Scan::Pattern p(pattern); std::size_t rva{};
        if (address<base || address-base>=image.size) return 0;
        rva=static_cast<std::size_t>(address-base);
        const bool bounded=image.Text()->ScanContains(rva,p.bytes.size()) || image.DataAt(rva,p.bytes.size())!=nullptr;
        return bounded && p.Matches(image.data+rva);
    } catch (...) { return 0; }
}
uintptr_t Game::ResolveCall(uintptr_t address) {
    std::size_t rva{},target{};
    if (!ToRva(address,5,rva) || image.data[rva]!=0xe8 ||
        !Scan::RelativeTarget(image,rva,1,5,target) || !image.Text()->ScanContains(target,1)) return 0;
    return base+target;
}
uintptr_t Game::ResolveRelative(uintptr_t address,uint32_t offset,uint32_t length) {
    if (length<5 || length>15 || offset>length-4) return 0;
    std::size_t rva{},target{};
    if (!ToRva(address,length,rva) || !Scan::RelativeTarget(image,rva,offset,length,target)) return 0;
    return image.Text()->ScanContains(target,1)||image.DataAt(target,1)!=nullptr ? base+target : 0;
}
bool Game::CreateHook(uintptr_t target,void* detour,void** original) {
    std::size_t rva{};
    if (!detour || !original || !ToRva(target,5,rva)) {
        Log("Invalid hook target; initialization aborted."); return false;
    }
    const auto status=MH_CreateHook(reinterpret_cast<void*>(target),detour,original);
    if (status!=MH_OK) { LogStatus("Hook creation failed",status); return false; }
    return true;
}
namespace {
std::wstring WideAscii(const std::string& s) { return std::wstring(s.begin(),s.end()); }
int ReadTick(const Slider& s,const wchar_t* key,bool& persisted) {
    persisted=false;
    wchar_t text[64]{};
    DWORD n=GetPrivateProfileStringW(L"Settings",key,L"",text,64,iniPath.c_str());
    if (!n || n>=63) return SettingState::Missing;
    if (_wcsicmp(text,L"default")==0) { persisted=true; return SettingState::Reset; }
    char narrow[64]{};
    for (std::size_t i=0;i<n;++i) {
        if (text[i]>127) return SettingState::Missing;
        narrow[i]=static_cast<char>(text[i]);
    }
    const auto saved=s.range.Parse(narrow,narrow+n);
    // Keep valid old values; mark noncanonical numbers for one rewrite on
    // the next native preference save (not on every slider movement).
    persisted=saved.canonical;
    return saved.tick>=0?saved.tick:SettingState::Missing;
}
bool WriteValue(std::size_t i,int tick) {
    const auto key=CameraSettings[i].key;
    if (tick==SettingState::Reset)
        return WritePrivateProfileStringW(L"Settings",key,L"default",iniPath.c_str())!=FALSE;
    char ascii[64]{};
    const auto result=sliders[i].range.Format(ascii,ascii+sizeof(ascii),tick);
    if (result.ec!=std::errc{}) return false;
    const auto text=WideAscii(std::string(ascii,result.ptr));
    return WritePrivateProfileStringW(L"Settings",key,text.c_str(),iniPath.c_str())!=FALSE;
}
bool InitializeSettings() {
    for (std::size_t i=0;i<sliders.size();++i) {
        auto& s=sliders[i];
        const auto& def=CameraSettings[i];
        if (!Range::Make(def.ui.min,def.ui.max,def.defaultValue,def.ui.step,def.ui.decimals,s.range)) return false;
        bool persisted=false;
        const int tick=ReadTick(s,def.key,persisted);
        s.state.Initialize(tick,persisted);
        if (menuEntries[i].enabled) def.changed(s.range.Value(tick),tick>=0?1u:0u);
    }
    return true;
}
template<std::size_t I> int Get(lua_State* L) {
    auto& s=sliders[I];
    const float v=s.range.Value(s.state.Get());
    if (CameraSettings[I].ui.toggle) At<PushBoolean>(addresses.pushBoolean)(L,v!=0);
    else At<PushNumber>(addresses.pushNumber)(L,v);
    return 1;
}
template<std::size_t I> int Default(lua_State* L) {
    const auto& s=sliders[I];
    if (CameraSettings[I].ui.toggle) At<PushBoolean>(addresses.pushBoolean)(L,s.range.def!=0);
    else At<PushNumber>(addresses.pushNumber)(L,s.range.def);
    return 1;
}
template<std::size_t I> int Normalize(lua_State* L) {
    const auto& s=sliders[I];
    const int tick=s.range.Tick(At<CheckNumber>(addresses.checkNumber)(L,1));
    At<PushNumber>(addresses.pushNumber)(L,s.range.Value(tick<0?s.state.Get():tick));
    return 1;
}
template<std::size_t I> int Set(lua_State* L) {
    auto& s=sliders[I];
    const float input=CameraSettings[I].ui.toggle?static_cast<float>(At<ToBoolean>(addresses.toBoolean)(L,1)!=0)
                                 :At<CheckNumber>(addresses.checkNumber)(L,1);
    int tick=s.range.Tick(input);
    if (tick<0) return 0;
    try { s.state.Set(tick,[&](int t){CameraSettings[I].changed(s.range.Value(t),1u);}); }
    catch (...) { Log("Camera setting callback failed."); }
    return 0;
}
template<std::size_t I> int Reset(lua_State*) {
    auto& s=sliders[I];
    try { s.state.Set(SettingState::Reset,[&](int){CameraSettings[I].changed(s.range.def,0u);}); }
    catch (...) { Log("Camera reset callback failed."); }
    return 0;
}
template<std::size_t I> int Missing(lua_State*) {
    auto& s=sliders[I];
    if (!s.placementWarning.exchange(true)) {
        char line[256]{};
        std::snprintf(line,sizeof(line),"%s: Camera header missing, ambiguous or reset method unavailable; row skipped.",
            CameraSettings[I].ui.name); Log(line);
    }
    return 0;
}
template<std::size_t... I> constexpr auto Resets(std::index_sequence<I...>) {
    return std::array<LuaCFunction,sizeof...(I)>{&Reset<I>...};
}
template<std::size_t... I> constexpr auto Missings(std::index_sequence<I...>) {
    return std::array<LuaCFunction,sizeof...(I)>{&Missing<I>...};
}
constexpr auto resets=Resets(std::make_index_sequence<NativeMenu::SettingCount>{});
constexpr auto missings=Missings(std::make_index_sequence<NativeMenu::SettingCount>{});
template<std::size_t... I> constexpr auto Getters(std::index_sequence<I...>) {
    return std::array<LuaCFunction,sizeof...(I)>{&Get<I>...};
}
template<std::size_t... I> constexpr auto Setters(std::index_sequence<I...>) {
    return std::array<LuaCFunction,sizeof...(I)>{&Set<I>...};
}
template<std::size_t... I> constexpr auto Defaults(std::index_sequence<I...>) {
    return std::array<LuaCFunction,sizeof...(I)>{&Default<I>...};
}
constexpr auto getters=Getters(std::make_index_sequence<NativeMenu::SettingCount>{});
constexpr auto setters=Setters(std::make_index_sequence<NativeMenu::SettingCount>{});
constexpr auto defaults=Defaults(std::make_index_sequence<NativeMenu::SettingCount>{});
template<std::size_t... I> constexpr auto Normalizers(std::index_sequence<I...>) {
    return std::array<LuaCFunction,sizeof...(I)>{&Normalize<I>...};
}
constexpr auto normalizers=Normalizers(std::make_index_sequence<NativeMenu::SettingCount>{});
void Register(lua_State* L,const std::string& name,LuaCFunction fn) {
    At<PushCClosure>(addresses.pushCClosure)(L,fn,0);
    At<SetGlobal>(addresses.setGlobal)(L,name.c_str());
}
int LoadHook(lua_State* L,LuaReader reader,void* data,const char* name,const char* mode) {
    if (reader!=At<LuaReader>(addresses.gameReader) || !data)
        return originalLoad(L,reader,data,name,mode);
    auto* original=static_cast<ReaderData*>(data);
    if (original->length<MenuLayout::originalSize || original->length>MenuLayout::originalSize+65536)
        return originalLoad(L,reader,data,name,mode);
    NativeMenu::Bytes patched;
    // Prebuild callback names before passing modified bytecode to the game.
    std::array<std::array<std::string,6>,NativeMenu::SettingCount> globals;
    try {
        if (!NativeMenu::Build(reinterpret_cast<const unsigned char*>(original->bytes),
                               original->length,menuEntries,patched)) {
            // Other Lua chunks may have similar sizes. Only patch the verified menu.
            return originalLoad(L,reader,data,name,mode);
        }
        for (std::size_t i=0;i<sliders.size();++i)
            if (menuEntries[i].enabled)
                globals[i]={NativeMenu::Global(i,"Get"),NativeMenu::Global(i,"Set"),NativeMenu::Global(i,"Default"),NativeMenu::Global(i,"Reset"),NativeMenu::Global(i,"Missing"),NativeMenu::Global(i,"Normalize")};
    } catch (...) { Log("Menu allocation failed; loading original."); return originalLoad(L,reader,data,name,mode); }
    if (!At<CheckStack>(addresses.checkStack)(L,4)) {
        Log("Menu stack check failed; loading original."); return originalLoad(L,reader,data,name,mode);
    }
    ReaderData replacement{static_cast<std::uint32_t>(patched.size()),0,reinterpret_cast<const char*>(patched.data())};
    const int result=originalLoad(L,reader,&replacement,name,mode);
    if (result!=0 || !At<CheckStack>(addresses.checkStack)(L,4)) {
        Log("Menu patch parse/stack check failed; loading original.");
        At<SetTop>(addresses.setTop)(L,-2); // discard error or compiled replacement
        return originalLoad(L,reader,data,name,mode);
    }
    for (std::size_t i=0;i<sliders.size();++i) {
        if (!menuEntries[i].enabled) continue;
        Register(L,globals[i][0],getters[i]); Register(L,globals[i][1],setters[i]);
        Register(L,globals[i][2],defaults[i]);
        Register(L,globals[i][3],resets[i]); Register(L,globals[i][4],missings[i]);
        if (!CameraSettings[i].ui.toggle) Register(L,globals[i][5],normalizers[i]);
    }
    original->length=0;
    if (!menuPatched.exchange(true)) Log("Native Camera settings menu patched.");
    return result;
}
int SaveHook(lua_State* L) {
    const int result=originalSave(L);
    unsigned saved=0;
    for (std::size_t i=0;i<sliders.size();++i) {
        try {
            const auto status=sliders[i].state.PersistIfChanged([&](int t){return WriteValue(i,t);});
            if (status.status==SettingState::SaveStatus::Saved) ++saved;
            else if (status.status==SettingState::SaveStatus::Failed) {
                char line[160]{};
                std::snprintf(line,sizeof(line),"%s preference save failed; will retry.",CameraSettings[i].ui.name);
                Log(line);
            }
        } catch (...) { Log("Preference save failed; will retry next save."); }
    }
    if (saved) {
        char line[96]{};
        std::snprintf(line,sizeof(line),"Saved %u changed camera setting(s).",saved); Log(line);
    }
    return result;
}

void CleanupHooks() {
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
}
void Initialize() {
    if (!InitPaths()) { Log("NativeCamera: invalid game or config path."); return; }
    Log("NativeCamera: initializing.");
    const auto start=GetTickCount64();
    if (!ResolveGame()) { Log("Shared game signatures incompatible; no hooks installed."); return; }
    auto status=MH_Initialize();
    if (status!=MH_OK) { LogStatus("MinHook initialization failed",status); return; }
    try {
        CameraFeatures::Availability available;
        if (!CameraFeatures::Prepare(available)) {
            Log("Camera hooks or required state unavailable; no hooks enabled."); CleanupHooks(); return;
        }
        menuEntries=MakeMenu(available);
        if (!InitializeSettings() ||
            !Game::CreateHook(base+addresses.luaLoad,reinterpret_cast<void*>(LoadHook),reinterpret_cast<void**>(&originalLoad)) ||
            !Game::CreateHook(base+addresses.savePrefs,reinterpret_cast<void*>(SaveHook),reinterpret_cast<void**>(&originalSave))) {
            CleanupHooks(); return;
        }
        status=MH_QueueEnableHook(MH_ALL_HOOKS);
        if (status==MH_OK) status=MH_ApplyQueued();
        if (status!=MH_OK) { LogStatus("Hook activation failed",status); CleanupHooks(); return; }
        char line[192]{};
        std::snprintf(line,sizeof(line),"Enabled camera hooks; %zu settings; startup %llu ms.",
            static_cast<std::size_t>(std::count_if(menuEntries.begin(),menuEntries.end(),[](const auto& e){return e.enabled;})),static_cast<unsigned long long>(GetTickCount64()-start));
        Log(line);
    } catch (...) { Log("Initialization failed; disabling prepared hooks."); CleanupHooks(); }
}
} // namespace

extern "C" __declspec(dllexport) void InitializeASI() {
    if (!initialized.exchange(true)) {
        try { Initialize(); } catch (...) { Log("Unexpected startup error."); }
    }
}
BOOL WINAPI DllMain(HINSTANCE,DWORD,LPVOID) { return TRUE; }
