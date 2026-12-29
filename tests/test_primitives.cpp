#include "signature_scan.h"
#include "menu_builder.h"
#include <cassert>
#include <iostream>

using namespace NativeCameraScan;

int main() {
    // A synthetic mapped image, not game code or assets. Construct the
    // registration shape and verify the named binding, helper and rel32.
    std::vector<std::uint8_t> bytes(0x1000,0x90);
    Image img{bytes.data(),bytes.size(),0x140000000ULL,{
        {".text",0x100,0x600,0x600,kRead|kExecute},
        {".rdata",0x800,0x100,0x100,kRead},
        {".data",0x900,0x100,0x40,kRead|kWrite}
    }};
    const auto& text=*img.Text();
    auto put=[&](std::size_t rva,const Pattern& p){
        std::copy(p.bytes.begin(),p.bytes.end(),bytes.begin()+rva);
    };
    auto relative=[&](std::size_t rva,std::size_t operand,std::size_t len,std::size_t dest){
        auto rel=static_cast<std::int32_t>(static_cast<std::int64_t>(dest)-static_cast<std::int64_t>(rva+len));
        std::memcpy(bytes.data()+rva+operand,&rel,4);
    };
    auto str=[&](std::size_t rva,const char* name){
        std::memcpy(bytes.data()+rva,name,std::strlen(name)+1);
    };
    auto reg=[&](std::size_t rva,std::size_t callback,std::size_t name,std::size_t storage){
        put(rva,Pattern(PrefsRegistration));
        relative(rva,3,7,callback); relative(rva+7,3,7,name);
        relative(rva+14,3,7,storage); relative(rva+21,1,5,0x600);
    };
    str(0x800,"SaveGame"); str(0x820,"SavePrefs"); str(0x840,"HasDLCSaveGame");
    reg(0x200,0x400,0x800,0x920);
    reg(0x21a,0x420,0x820,0x938);
    reg(0x234,0x440,0x840,0x950);
    put(0x420,Pattern(PrefsWrapper));
    relative(0x424,1,5,0x500);
    put(0x500,Pattern(PrefsHelper)); relative(0x500,2,7,0x980);
    std::string error;
    std::size_t resolved{};
    assert(ResolvePrefs(img,text,resolved,error) && resolved==0x420);
    img.virtualBase=0x7ff000000000ULL;
    assert(ResolvePrefs(img,text,resolved,error) && resolved==0x420);
    bytes[0x429]^=1; assert(!ResolvePrefs(img,text,resolved,error)); bytes[0x429]^=1;
    bytes[0x840]^=1; assert(!ResolvePrefs(img,text,resolved,error)); bytes[0x840]^=1;
    relative(0x500,2,7,0x880); assert(!ResolvePrefs(img,text,resolved,error)); relative(0x500,2,7,0x980);
    assert(Unique(img,text,"helper",Pattern(PrefsHelper),resolved,error) && resolved==0x500);
    put(0x520,Pattern(PrefsHelper)); assert(!Unique(img,text,"helper",Pattern(PrefsHelper),resolved,error));
    assert(!RelativeTarget(img,0x1000,1,5,resolved));

    using namespace NativeMenu;
    Entries entries{};
    entries[0]={"FOV","",60,140,1,0,false,true};
    Bytes out;
    assert(!Build(bytes.data(),bytes.size(),entries,out));
    assert(!Build(nullptr,0,entries,out));
    std::cout<<"Signature primitives, native SavePrefs validation and menu input rejection passed.\n";
}
