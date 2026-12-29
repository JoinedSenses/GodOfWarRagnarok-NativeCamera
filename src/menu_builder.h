#pragma once
#include "menu_layout.h"
#include <array>
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <string>
#include <variant>
#include <vector>

namespace NativeMenu {
struct Entry {
    const char* name;
    const char* description;
    float min, max, step;
    unsigned decimals;
    bool toggle=false;
    bool enabled=false;
};
inline constexpr std::size_t SettingCount=5;
using Entries=std::array<Entry,SettingCount>;
inline std::string Global(std::size_t slot,const char* verb) {
    return "NativeCamera_" + std::string(verb) + "_" + std::to_string(slot);
}
inline std::string Item(std::size_t slot) { return "nativeCameraSlider_" + std::to_string(slot); }

inline std::uint64_t Hash(const unsigned char* bytes,std::size_t n) {
    std::uint64_t h=14695981039346656037ULL;
    for (std::size_t i=0;i<n;++i) h=(h^bytes[i])*1099511628211ULL;
    return h;
}
using Bytes=std::vector<unsigned char>;
inline void U32(Bytes& dst,std::uint32_t n) {
    for (unsigned i=0;i<4;++i) dst.push_back(static_cast<unsigned char>(n>>(8*i)));
}
inline Bytes Count(std::size_t value) { Bytes b; U32(b,static_cast<std::uint32_t>(value)); return b; }
using Constant=std::variant<float,std::string>;
enum Op : unsigned {
    MOVE=0, LOADK=1, GETUPVAL=5, GETTABUP=6, GETTABLE=7, SETTABLE=10, NEWTABLE=11,
    ADD=13, LEN=21, JMP=23, EQ=24, TEST=27, CALL=29, RETURN=31, FORLOOP=32, FORPREP=33, SETLIST=36, CLOSURE=37
};
struct Program {
    std::vector<std::uint32_t> code;
    std::vector<Constant> constants;
    void ABC(Op op,unsigned a,unsigned b=0,unsigned c=0) {
        code.push_back(op|(a<<6)|(b<<23)|(c<<14));
    }
    void ABx(Op op,unsigned a,unsigned bx) { code.push_back(op|(a<<6)|(bx<<14)); }
    void K(unsigned r,Constant v) {
        auto it=std::find(constants.begin(),constants.end(),v);
        std::size_t k=static_cast<std::size_t>(it-constants.begin());
        if (it==constants.end()) constants.push_back(std::move(v));
        ABx(LOADK,r,static_cast<unsigned>(MenuLayout::constCount+k));
    }
    void Get(unsigned r,unsigned t,const char* key) { K(79,std::string(key)); ABC(GETTABLE,r,t,79); }
    void Up(unsigned r,unsigned up,const std::string& key) { K(79,key); ABC(GETTABUP,r,up,79); }
    void Field(unsigned t,const char* key,Constant value) {
        K(78,std::string(key)); K(77,std::move(value)); ABC(SETTABLE,t,78,77);
    }
    void SetReg(unsigned t,const char* key,unsigned r) {
        K(78,std::string(key)); ABC(SETTABLE,t,78,r);
    }
    std::size_t Branch(Op op=JMP,unsigned a=0) {
        auto i=code.size(); ABx(op,a,0); return i;
    }
    void Link(std::size_t from,std::size_t to) {
        auto delta=static_cast<std::int64_t>(to)-static_cast<std::int64_t>(from)-1;
        code[from]=(code[from]&0x3fff)|(static_cast<unsigned>(delta+131071)<<14);
    }
    void TestType(unsigned reg,const char* type,std::vector<std::size_t>& fail) {
        Up(76,3,"type"); ABC(MOVE,77,reg); ABC(CALL,76,2,2);
        K(77,std::string(type)); ABC(EQ,0,76,77); fail.push_back(Branch());
    }
    void Slider(std::size_t slot,const Entry& e) {
        // Keep original registers 0..67 untouched. Lua CALL uses the
        // shared VM stack: the callee may overwrite the call base and ALL
        // higher registers. Values live across CALL must lie below its A
        // operand (except the explicitly returned result).
        // 68=list; 69=anchor position; 70..73=FOR state; 74=row;
        // type() calls at 76, preserving all live loop state.
        std::vector<std::size_t> skip, missing;
        for (auto verb:{"Get","Set","Default","Reset","Missing"}) {
            Up(68,3,Global(slot,verb)); ABC(TEST,68,0,0); skip.push_back(Branch());
        }
        if (!e.toggle) {
            Up(68,3,Global(slot,"Normalize")); ABC(TEST,68,0,0); skip.push_back(Branch());
        }
        Get(68,0,"_allSettingsInfoEntries"); Get(68,68,"CameraSettings");
        TestType(68,"table",missing);
        K(69,0.0f); // matched position; zero means no match
        K(70,1.0f); ABC(LEN,71,68); K(72,1.0f);
        auto prep=Branch(FORPREP,70);
        const auto body=code.size();
        ABC(GETTABLE,74,68,73); // list[i]
        std::vector<std::size_t> continueLoop;
        TestType(74,"table",continueLoop);
        Get(74,74,"Item"); K(77,std::string("CameraSettings")); ABC(EQ,0,74,77);
        continueLoop.push_back(Branch()); // not a match
        K(77,0.0f); ABC(EQ,0,69,77); missing.push_back(Branch()); // second match: ambiguous
        ABC(MOVE,69,73);
        auto loop=Branch(FORLOOP,70);
        Link(prep,loop); Link(loop,body);
        for (auto j:continueLoop) Link(j,loop);
        K(77,0.0f); ABC(EQ,1,69,77); missing.push_back(Branch());
        K(77,1.0f); ABC(ADD,69,69,77);

        // With the loop finished, 70 and 71 become the activation list
        // and unique item key. The constructor call starts at 72 so that
        // these, the target list, and the position survive the call.
        const auto item=e.toggle?"nativeCameraToggle_"+std::to_string(slot):Item(slot);
        Get(70,0,"_activationListItems"); K(71,item);
        Up(72,e.toggle?9:10,e.toggle?"Toggle":"Slider"); Get(72,72,"New");
        ABC(MOVE,73,0); ABC(NEWTABLE,74,0,e.toggle?4:8);
        Field(74,"Name",item);
        if (!e.toggle) Field(74,"TextFormat",std::string(e.decimals==0?"%d":e.decimals==1?"%0.1f":"%0.2f"));
        for (auto verb:{"Default","Get","Set"}) {
            Up(77,3,Global(slot,verb)); SetReg(74,verb,77);
        }
        if (!e.toggle) { Field(74,"MinValue",e.min); Field(74,"MaxValue",e.max); Field(74,"Delta",e.step); }
        ABC(CALL,72,3,2);
        // Wrap (not replace) native Slider:SetDefault. It still executes
        // its native animation and SetValue. Only a real reset invokes the
        // Reset callback, NOT the default getter used by the UI tooltip.
        Get(76,72,"SetDefault"); Up(77,3,Global(slot,"Reset"));
        ABC(TEST,76,0,0); missing.push_back(Branch());
        ABx(CLOSURE,75,static_cast<unsigned>(MenuLayout::protoCount));
        SetReg(72,"SetDefault",75);
        // Lua 5.2 JMP with nonzero A closes captures >= R(A-1).
        // This snapshots 76/77 before reuse by the next slider.
        ABx(JMP,77,131071);
        if (!e.toggle) {
            // Canonicalize each numeric value before native SetValue stores
            // or formats it (including mouse and accelerated pad input).
            Get(76,72,"SetValue"); Up(77,3,Global(slot,"Normalize"));
            ABC(TEST,76,0,0); missing.push_back(Branch());
            ABx(CLOSURE,75,static_cast<unsigned>(MenuLayout::protoCount+1));
            SetReg(72,"SetValue",75);
            ABx(JMP,77,131071);
        }
        ABC(SETTABLE,70,71,72);
        ABC(NEWTABLE,73,0,6);
        Field(73,"Item",item); Field(73,"Text",std::string(e.name)); Field(73,"ToolTip",std::string(e.description));
        ABC(NEWTABLE,74,1,0); ABC(NEWTABLE,75,0,1);
        SetReg(75,"Item",72); ABC(SETLIST,74,1,1); SetReg(73,"ActivationList",74);
        Up(77,4,"SettingAvailabilityLocations"); Get(77,77,"All"); SetReg(73,"AvailabilityLocation",77);
        Up(77,8,"Video_SettingsList_IsDisabled"); SetReg(73,"IsDisabledFunc",77);
        Up(80,3,"table"); Get(80,80,"insert");
        ABC(MOVE,81,68); ABC(MOVE,82,69); ABC(MOVE,83,73); ABC(CALL,80,4,1);
        skip.push_back(Branch());
        auto missingLabel=code.size();
        Up(68,3,Global(slot,"Missing")); ABC(CALL,68,1,1);
        for (auto j:missing) Link(j,missingLabel);
        for (auto j:skip) Link(j,code.size());
    }
    Bytes Instructions() const {
        Bytes b; for (const auto w:code) U32(b,w); return b;
    }
    Bytes Constants() const {
        Bytes b;
        for (const auto& k:constants) {
            if (const auto* f=std::get_if<float>(&k)) {
                b.push_back(3); std::uint32_t bits{}; static_assert(sizeof(bits)==sizeof(*f));
                std::memcpy(&bits,f,sizeof(bits)); U32(b,bits);
            } else {
                const auto& s=std::get<std::string>(k); b.push_back(4);
                U32(b,static_cast<std::uint32_t>(s.size()+1)); U32(b,0);
                b.insert(b.end(),s.begin(),s.end()); b.push_back(0);
            }
        }
        return b;
    }
};

// Serialize a new original Lua 5.2 child prototype:
// function(self) originalSetDefault(self); resetCallback() end
// Parent registers 76 and 77 become the two closed upvalues.
inline Bytes ResetPrototype() {
    Program p;
    p.ABC(GETUPVAL,1,0); p.ABC(MOVE,2,0); p.ABC(CALL,1,2,1);
    p.ABC(GETUPVAL,1,1); p.ABC(CALL,1,1,1); p.ABC(RETURN,0,1,0);
    Bytes b;
    U32(b,0); U32(b,0); b.push_back(1); b.push_back(0); b.push_back(3); // one arg, not vararg
    U32(b,static_cast<std::uint32_t>(p.code.size())); auto code=p.Instructions();
    b.insert(b.end(),code.begin(),code.end());
    U32(b,0); // constants
    U32(b,0); // nested prototypes
    U32(b,2); b.insert(b.end(),{1,76,1,77}); // two instack upvalues
    U32(b,0); U32(b,0); // zero-length source string (size_t)
    U32(b,0); U32(b,0); U32(b,0); // debug lines, locals, upvalue names (stripped)
    return b;
}
// Numeric slider wrapper: originalSetValue(self, normalize(value),
// animationTime, suppressSet, force). Preserve native callbacks/animation.
inline Bytes NormalizePrototype() {
    Program p;
    p.ABC(GETUPVAL,5,1); p.ABC(MOVE,6,1); p.ABC(CALL,5,2,2);
    p.ABC(GETUPVAL,6,0); p.ABC(MOVE,7,0); p.ABC(MOVE,8,5);
    p.ABC(MOVE,9,2); p.ABC(MOVE,10,3); p.ABC(MOVE,11,4);
    p.ABC(CALL,6,6,1); p.ABC(RETURN,0,1,0);
    Bytes b;
    U32(b,0); U32(b,0); b.push_back(5); b.push_back(0); b.push_back(12);
    U32(b,static_cast<std::uint32_t>(p.code.size())); auto code=p.Instructions();
    b.insert(b.end(),code.begin(),code.end());
    U32(b,0); U32(b,0);
    U32(b,2); b.insert(b.end(),{1,76,1,77});
    U32(b,0); U32(b,0);
    U32(b,0); U32(b,0); U32(b,0);
    return b;
}
inline bool Build(const unsigned char* original,std::size_t len,
                  const Entries& entries,Bytes& out) {
    if (!original || std::none_of(entries.begin(),entries.end(),[](const Entry& e){return e.enabled;}) ||
        len<MenuLayout::originalSize || len>MenuLayout::originalSize+65536 ||
        Hash(original,MenuLayout::originalSize)!=MenuLayout::originalHash) return false;
    Program p;
    // Repeated insertion after the Camera header reverses insertion order.
    for (std::size_t i=entries.size();i-- > 0;)
        if (entries[i].enabled) p.Slider(i,entries[i]);
    auto prototypes=ResetPrototype();
    const auto normalize=NormalizePrototype();
    prototypes.insert(prototypes.end(),normalize.begin(),normalize.end());
    const auto n=p.code.size();
    Bytes lines; for (std::size_t i=0;i<n;++i) U32(lines,static_cast<std::uint32_t>(MenuLayout::lineValue));
    struct Edit { std::size_t offset,remove; Bytes data; };
    const Edit edits[]={
        {MenuLayout::stackOffset,1,{86}},
        {MenuLayout::codeCountOffset,4,Count(MenuLayout::codeCount+n)},
        {MenuLayout::codeInsertOffset,0,p.Instructions()},
        {MenuLayout::constCountOffset,4,Count(MenuLayout::constCount+p.constants.size())},
        {MenuLayout::constInsertOffset,0,p.Constants()},
        {MenuLayout::protoCountOffset,4,Count(MenuLayout::protoCount+2)},
        {MenuLayout::protoInsertOffset,0,std::move(prototypes)},
        {MenuLayout::lineCountOffset,4,Count(MenuLayout::lineCount+n)},
        {MenuLayout::lineInsertOffset,0,std::move(lines)}
    };
    out.clear(); out.reserve(len+n*8+4096);
    std::size_t cursor=0;
    for (const auto& e:edits) {
        if (e.offset<cursor || e.offset>MenuLayout::originalSize ||
            e.remove>MenuLayout::originalSize-e.offset) return false;
        out.insert(out.end(),original+cursor,original+e.offset);
        out.insert(out.end(),e.data.begin(),e.data.end());
        cursor=e.offset+e.remove;
    }
    out.insert(out.end(),original+cursor,original+len);
    return true;
}
} // namespace NativeMenu
