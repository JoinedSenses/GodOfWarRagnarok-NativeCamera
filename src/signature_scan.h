#pragma once

#include "pe_image.h"
#include <array>
#include <initializer_list>
#include <stdexcept>
#include <string_view>

namespace NativeCameraScan {

struct Pattern {
    std::vector<std::uint8_t> bytes;
    std::vector<bool> fixed;
    std::size_t anchor = 0, anchorLength = 0;
    std::array<std::size_t, 256> shift{};

    // Longest fixed substring is searched with a Boyer-Moore-Horspool
    // skip table. Wildcards are only checked after this anchor matches.
    void Prepare() {
        std::size_t start = 0, run = 0;
        for (std::size_t i=0; i<fixed.size(); ++i) {
            if (!fixed[i]) { run = 0; continue; }
            if (!run) start = i;
            if (++run > anchorLength) { anchor = start; anchorLength = run; }
        }
        if (!anchorLength) throw std::invalid_argument("empty signature anchor");
        shift.fill(anchorLength);
        for (std::size_t i=0; i+1<anchorLength; ++i)
            shift[bytes[anchor+i]] = anchorLength-i-1;
    }

    explicit Pattern(std::string_view s) {
        auto hex = [](char c) -> int {
            if (c >= '0' && c <= '9') return c-'0';
            if (c >= 'A' && c <= 'F') return c-'A'+10;
            if (c >= 'a' && c <= 'f') return c-'a'+10;
            return -1;
        };
        while (!s.empty()) {
            if (s.front() == ' ') { s.remove_prefix(1); continue; }
            if (s.size() < 2) throw std::invalid_argument("invalid signature token");
            if (s[0]=='?' && s[1]=='?') {
                bytes.push_back(0); fixed.push_back(false);
            } else {
                const int a=hex(s[0]), b=hex(s[1]);
                if (a<0 || b<0) throw std::invalid_argument("invalid signature hex");
                bytes.push_back(static_cast<std::uint8_t>((a<<4)|b));
                fixed.push_back(true);
            }
            s.remove_prefix(2);
            if (!s.empty() && s.front()!=' ') throw std::invalid_argument("missing signature separator");
        }
        Prepare();
    }

    Pattern(const void* ptr, std::size_t n) {
        const auto* p=static_cast<const std::uint8_t*>(ptr);
        bytes.assign(p,p+n); fixed.assign(n,true); Prepare();
    }

    bool Matches(const std::uint8_t* ptr) const {
        for (std::size_t i=0; i<bytes.size(); ++i)
            if (fixed[i] && ptr[i]!=bytes[i]) return false;
        return true;
    }
};

template<class Callback>
inline void ScanSection(const Image& image, const Section& s, const Pattern& p, Callback&& accept) {
    if (p.bytes.size() > s.scanSize || !image.Contains(s.rva,s.scanSize)) return;
    const std::size_t last = s.scanSize-p.bytes.size();
    const auto* start = image.data+s.rva;
    for (std::size_t i=0; i<=last;) {
        const auto* at = start+i+p.anchor;
        if (std::memcmp(at,p.bytes.data()+p.anchor,p.anchorLength)==0) {
            if (p.Matches(start+i) && !accept(s.rva+i)) return;
            ++i;
        } else {
            i += p.shift[at[p.anchorLength-1]];
        }
    }
}

struct Addresses {
    std::size_t luaLoad{}, gameReader{}, pushCClosure{}, setGlobal{},
                pushNumber{}, checkNumber{}, checkStack{}, setTop{}, savePrefs{}, pushBoolean{}, toBoolean{};
};

// Only relative addresses/displacements that move when the executable
// is relinked are wildcards. Keep object layout, stack layout, numeric
// representation, callback arguments and instruction forms constrained.
inline constexpr char LuaLoad[] =
    "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 50 49 8B D9 48 8B F9 4D 8B C8 4C 8B C2 "
    "48 8D 54 24 20 E8 ?? ?? ?? ?? 4C 8B 8C 24 80 00 00 00 4C 8D 05 ?? ?? ?? ?? "
    "48 85 DB 48 8D 54 24 20 48 8B CF 4C 0F 45 C3 E8 ?? ?? ?? ?? 8B F0 85 C0 75 54 "
    "48 8B 4F 10 48 8B 59 F0 80 7B 0A 01 75 46";
inline constexpr char GameReader[] =
    "8B 02 85 C0 75 03 33 C0 C3 49 89 00 48 8B 42 08 C7 02 00 00 00 00 C3";
inline constexpr char PushCClosure[] =
    "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 63 F8 48 8B F2 48 8B D9 "
    "45 85 C0 75 23 48 8B 41 10 48 89 10 C7 40 08 16 00 00 00 48 83 41 10 10 "
    "48 8B 5C 24 30 48 8B 74 24 38 48 83 C4 20 5F C3";
inline constexpr char SetGlobal[] =
    "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 48 8B 41 18 48 8B FA "
    "48 8B E9 BA 02 00 00 00 48 8B 48 40 E8 ?? ?? ?? ?? 48 8B 5D 10 48 8B D7 48 8B CD "
    "48 8B F0 4C 8D 43 10 4C 89 45 10 E8 ?? ?? ?? ?? 48 89 03 48 8B D6 0F B6 48 08 "
    "83 C9 40 89 4B 08 48 8B CD 4C 8B 45 10 4D 8D 48 E0 49 83 C0 F0";
inline constexpr char PushNumber[] =
    "48 8B 41 10 F3 0F 11 08 C7 40 08 03 00 00 00 48 83 41 10 10 C3";
// Lua boolean representation verified via the game's Get/SetCineSkipEnabled bindings.
inline constexpr char PushBoolean[] =
    "4C 8B 41 10 33 C0 85 D2 0F 95 C0 41 89 00 41 C7 40 08 01 00 00 00 48 83 41 10 10 C3";
inline constexpr char ToBoolean[] =
    "48 83 EC 28 E8 ?? ?? ?? ?? 8B 48 08 85 C9 74 14 83 F9 01 75 05 83 38 00 74 0A "
    "B8 01 00 00 00 48 83 C4 28 C3 33 C0 48 83 C4 28 C3";
inline constexpr char CheckNumber[] =
    "48 89 74 24 10 57 48 83 EC 30 4C 8D 44 24 50 0F 29 74 24 20 8B F2 48 8B F9 "
    "E8 ?? ?? ?? ?? 83 7C 24 50 00 0F 28 F0 75 53";
inline constexpr char CheckStack[] =
    "48 89 5C 24 08 89 54 24 10 57 48 83 EC 20 4C 8B 49 10 48 8B D9 4C 8B 41 30 "
    "48 8B 79 20 4D 2B C1 49 C1 F8 04 4C 63 D2 4D 3B C2 7E 07 BA 01 00 00 00";
inline constexpr char SetTop[] =
    "85 D2 78 34 48 8B 41 20 48 63 D2 48 FF C2 48 C1 E2 04 48 03 10 48 39 51 10 "
    "73 18 45 33 C0 66 90 48 8B 41 10 44 89 40 08 48 83 41 10 10 48 39 51 10 "
    "72 ED 48 89 51 10 C3 48 63 C2 48 FF C0 48 C1 E0 04 48 01 41 10 C3";
// Native Lua C callbacks return the number of Lua results (zero for SavePrefs).
// Do not resolve the legacy script-command table callback, which returns 1.
inline constexpr char PrefsWrapper[] = "48 83 EC 28 E8 ?? ?? ?? ?? 33 C0 48 83 C4 28 C3";
inline constexpr char PrefsRegistration[] =
    "4C 8D 05 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ??";
inline constexpr char PrefsHelper[] = "C6 05 ?? ?? ?? ?? 01 C3";
inline constexpr char ReaderToLoad[] = "48 8D 15 ?? ?? ?? ?? E8 ?? ?? ?? ??";

inline bool RelativeTarget(const Image& image, std::size_t instruction,
                           std::size_t displacementOffset, std::size_t length, std::size_t& target) {
    if (!image.Contains(instruction,length) || displacementOffset+4 > length) return false;
    std::int32_t rel{};
    if (!image.Read(instruction+displacementOffset,rel)) return false;
    const std::int64_t dest=static_cast<std::int64_t>(instruction+length)+rel;
    if (dest<0 || static_cast<std::uint64_t>(dest)>=image.size) return false;
    target=static_cast<std::size_t>(dest);
    return true;
}

inline bool Unique(const Image& image, const Section& text, const char* name,
                   const Pattern& pattern, std::size_t& out, std::string& error) {
    int count=0;
    ScanSection(image,text,pattern,[&](std::size_t rva){
        out=rva; return ++count<2;
    });
    if (count==1) return true;
    error=std::string(name)+ (count==0 ? ": signature not found" : ": signature is ambiguous");
    return false;
}

inline bool ResolvePrefs(const Image& image, const Section& text,
                         std::size_t& out, std::string& error) {
    // Follow the actual UI Lua binding registration:
    // lea r8, callback; lea rdx, name; lea rcx, entry; call register.
    // SavePrefs is surrounded by SaveGame and HasDLCSaveGame in this group.
    // All three must call the same registration function. Resolve relative
    // operands at runtime instead of assuming any particular RVA.
    constexpr std::size_t entrySize=26;
    constexpr char name[]="SavePrefs", before[]="SaveGame", after[]="HasDLCSaveGame";
    const Pattern reg(PrefsRegistration), wrapper(PrefsWrapper), helper(PrefsHelper);
    auto named=[&](std::size_t entry,const char* expected,std::size_t len,
                   std::size_t& callback,std::size_t& registrar) {
        std::size_t nameRva{}, storage{};
        if (!text.ScanContains(entry,entrySize) || !reg.Matches(image.data+entry) ||
            !RelativeTarget(image,entry,3,7,callback) || !text.ScanContains(callback,1) ||
            !RelativeTarget(image,entry+7,3,7,nameRva) || !image.DataAt(nameRva,len) ||
            std::memcmp(image.data+nameRva,expected,len)!=0 ||
            !RelativeTarget(image,entry+14,3,7,storage) ||
            !RelativeTarget(image,entry+21,1,5,registrar) || !text.ScanContains(registrar,1))
            return false;
        const auto* section=image.DataAt(storage,1,false);
        return section && (section->flags&kWrite);
    };
    int matches=0;
    ScanSection(image,text,reg,[&](std::size_t entry){
        std::size_t code{}, registrar{}, neighbor{}, neighborRegistrar{}, helperRva{}, flagRva{};
        if (!named(entry,name,sizeof(name),code,registrar) ||
            entry<entrySize ||
            !named(entry-entrySize,before,sizeof(before),neighbor,neighborRegistrar) ||
            neighborRegistrar!=registrar ||
            !named(entry+entrySize,after,sizeof(after),neighbor,neighborRegistrar) ||
            neighborRegistrar!=registrar ||
            !text.ScanContains(code,wrapper.bytes.size()) ||
            !wrapper.Matches(image.data+code) ||
            !RelativeTarget(image,code+4,1,5,helperRva) ||
            !text.ScanContains(helperRva,helper.bytes.size()) ||
            !helper.Matches(image.data+helperRva) ||
            !RelativeTarget(image,helperRva,2,7,flagRva)) return true;
        const auto* flagSection=image.DataAt(flagRva,1,false);
        if (!flagSection || !(flagSection->flags&kWrite)) return true;
        out=code; return ++matches<2;
    });
    if (matches==1) return true;
    error=matches==0 ? "UI.SavePrefs: no validated native Lua binding"
                     : "UI.SavePrefs: native Lua binding is ambiguous";
    return false;
}

inline bool Resolve(const Image& image, Addresses& result, std::string& error) {
    result={}; error.clear();
    Addresses found{};
    const Section* text=image.Text();
    if (!text) { error="no unique text section"; return false; }
    struct Entry { const char* name; const char* bytes; std::size_t Addresses::*field; };
    const Entry entries[]={
        {"lua_load",LuaLoad,&Addresses::luaLoad},
        {"game reader",GameReader,&Addresses::gameReader},
        {"lua_pushcclosure",PushCClosure,&Addresses::pushCClosure},
        {"lua_setglobal",SetGlobal,&Addresses::setGlobal},
        {"lua_pushnumber",PushNumber,&Addresses::pushNumber},
        {"luaL_checknumber",CheckNumber,&Addresses::checkNumber},
        {"lua_checkstack",CheckStack,&Addresses::checkStack},
        {"lua_settop",SetTop,&Addresses::setTop},
        {"lua_pushboolean",PushBoolean,&Addresses::pushBoolean},
        {"lua_toboolean",ToBoolean,&Addresses::toBoolean}
    };
    for (const auto& e:entries)
        if (!Unique(image,*text,e.name,Pattern(e.bytes),found.*(e.field),error)) return false;

    // Corroborate the separately matched reader and Lua loader using an
    // existing game path that loads the reader pointer then calls Lua.
    bool linked=false;
    ScanSection(image,*text,Pattern(ReaderToLoad),[&](std::size_t rva){
        std::size_t reader{}, load{};
        if (RelativeTarget(image,rva,3,7,reader) && reader==found.gameReader &&
            RelativeTarget(image,rva+7,1,5,load) && load==found.luaLoad) {
            linked=true; return false;
        }
        return true;
    });
    if (!linked) { error="game reader and Lua loader cross-reference not verified"; return false; }
    if (!ResolvePrefs(image,*text,found.savePrefs,error)) return false;

    std::array<std::size_t,11> all={found.luaLoad,found.gameReader,found.pushCClosure,
        found.setGlobal,found.pushNumber,found.checkNumber,found.checkStack,found.setTop,
        found.savePrefs,found.pushBoolean,found.toBoolean};
    std::sort(all.begin(),all.end());
    if (all.front()==0 || std::adjacent_find(all.begin(),all.end())!=all.end()) {
        error="resolved addresses overlap or are invalid"; return false;
    }
    result=found;
    return true;
}

} // namespace NativeCameraScan
