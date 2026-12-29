#include "pe_fixture.h"
#include "feature_signatures.h"
#include "distance.h"
#include "vertical.h"
#include "camera_settings.h"
#include <limits>
Image current;
uintptr_t Find(const char* name,const char* pattern) {
    std::size_t rva{}; std::string error;
    if (!Unique(current,*current.Text(),name,Pattern(pattern),rva,error)) {
        std::cout<<error<<"\n"; return 0;
    }
    return current.virtualBase+rva;
}
uint32_t Match(uintptr_t addr,const char* bytes) {
    Pattern p(bytes); std::size_t rva{};
    return current.AddressToRva(addr,rva) &&
        (current.Text()->ScanContains(rva,p.bytes.size()) || current.DataAt(rva,p.bytes.size())) &&
        p.Matches(current.data+rva);
}
uintptr_t Relative(uintptr_t addr,uint32_t offset,uint32_t length) {
    std::size_t rva{},target{};
    if (!current.AddressToRva(addr,rva) || !current.Text()->ScanContains(rva,length) ||
        !RelativeTarget(current,rva,offset,length,target)) return 0;
    return current.Text()->ScanContains(target,1)||current.DataAt(target,1)?current.virtualBase+target:0;
}
uintptr_t Call(uintptr_t addr) {
    std::size_t rva{};
    if (!current.AddressToRva(addr,rva) || !current.Text()->ScanContains(rva,5) ||
        current.data[rva]!=0xe8) return 0;
    return Relative(addr,1,5);
}
// Model the Windows VirtualQuery validation with a bounded PE view.
unsigned char fakeShell=0,fakePause=0;
bool fakeMenuResolver=false;
uintptr_t CameraTestResolveMenuData(uintptr_t addr,uint32_t offset,uint32_t length) {
    if (fakeMenuResolver) {
        if ((addr==3004 || addr==3029) && offset==3 && length==7)
            return reinterpret_cast<uintptr_t>(&fakeShell);
        if ((addr==3052 || addr==3088) && offset==3 && length==7)
            return reinterpret_cast<uintptr_t>(&fakePause);
        if (offset==2 && length==6) {
            if (addr==4009) return reinterpret_cast<uintptr_t>(&fakeShell);
            if (addr==4017) return reinterpret_cast<uintptr_t>(&fakePause);
        }
        return 0;
    }
    std::size_t rva{},target{};
    if (!current.AddressToRva(addr,rva) || !current.Text()->ScanContains(rva,length) ||
        !RelativeTarget(current,rva,offset,length,target)) return 0;
    const auto* section=current.DataAt(target,1,false);
    return section && (section->flags&kWrite)?current.virtualBase+target:0;
}
// Corroborate the named script-variable record in the supplied executable,
// including real relocated pointers to the accessor and the bool type name.
bool NamedVariable(const char* name,uintptr_t accessor) {
    int count=0;
    Pattern pat(name,std::strlen(name)+1);
    for (const auto& section:current.sections) {
        if (!section.IsData() || (section.flags&kWrite)) continue;
        ScanSection(current,section,pat,[&](std::size_t stringRva) {
            const auto ptr=current.virtualBase+stringRva;
            const Pattern pointer(&ptr,sizeof(ptr));
            for (const auto& data:current.sections) {
                if (!data.IsData() || !(data.flags&kWrite)) continue;
                ScanSection(current,data,pointer,[&](std::size_t entry){
                    std::uint64_t callback{},type{};
                    std::size_t typeRva{};
                    static constexpr char booleanType[]="bool";
                    if (current.Read(entry+8,callback) && callback==accessor &&
                        current.Read(entry+16,type) && current.AddressToRva(type,typeRva) &&
                        current.DataAt(typeRva,sizeof(booleanType)) &&
                        !std::memcmp(current.data+typeRva,booleanType,sizeof(booleanType))) ++count;
                    return count<2;
                });
            }
            return count<2;
        });
    }
    return count==1;
}
void Game::Log(const char* text) noexcept { std::cout<<text<<"\n"; }
void* CameraTestReturnAddress=nullptr;
std::vector<uintptr_t> hooks;
std::vector<void*> detours;
float observedFov=0;
float collisionX=0,collisionY=0,collisionZ=0,collisionRadius=0,collisionMatrixX=0,collisionMatrixY=0,collisionMatrixZ=0;
float readFloat(const unsigned char* p) { float f; std::memcpy(&f,p,sizeof(f)); return f; }
void putFloat(unsigned char* p,float f) { std::memcpy(p,&f,sizeof(f)); }
void OriginalFov(void*,float value) { observedFov=value; }
void OriginalMatrix(void* matrix,void* orbit) {
    auto* m=static_cast<unsigned char*>(matrix);
    auto* o=static_cast<unsigned char*>(orbit);
    // Synthetic identity basis; actual builder math/signature verified separately.
    std::memset(m,0,64); putFloat(m,1); putFloat(m+0x14,1); putFloat(m+0x28,1);
    putFloat(m+0x30,readFloat(o)); putFloat(m+0x34,readFloat(o+4));
    putFloat(m+0x38,readFloat(o+8)-readFloat(o+0x18));
}
void OriginalCollision(void* p) {
    const auto* b=static_cast<unsigned char*>(p);
    const auto* o=b+CameraVertical::kControllerOrbitOffset;
    const auto* m=b+CameraVertical::kControllerMatrixOffset;
    collisionX=readFloat(o); collisionY=readFloat(o+4); collisionZ=readFloat(o+8);
    collisionRadius=readFloat(o+0x18);
    collisionMatrixX=readFloat(m+0x30); collisionMatrixY=readFloat(m+0x34); collisionMatrixZ=readFloat(m+0x38);
}
CameraFeatures::Availability available;
NativeMenu::Entries entries;
bool Game::CreateHook(uintptr_t target,void* detour,void** original) {
    assert(target && detour && original);
    assert(std::find(hooks.begin(),hooks.end(),target)==hooks.end());
    hooks.push_back(target); detours.push_back(detour);
    if (Match(target,Features::Camera)) *original=reinterpret_cast<void*>(OriginalFov);
    else if (Match(target,Features::MatrixBuilder)) *original=reinterpret_cast<void*>(OriginalMatrix);
    else if (Match(target,Features::CollisionRoutine)) *original=reinterpret_cast<void*>(OriginalCollision);
    else assert(false);
    return true;
}
bool Prepare() {
    const bool result=CameraFeatures::Prepare(available);
    entries=result?MakeMenu(available):NativeMenu::Entries{};
    return result;
}
void Test(const Mapping& m,std::size_t slide,std::size_t count,std::size_t hookCount) {
    current=parse(m); hooks.clear(); detours.clear(); entries={};
    assert(Prepare());
    assert(std::count_if(entries.begin(),entries.end(),[](const auto& e){return e.enabled && !e.toggle;})==static_cast<std::ptrdiff_t>(count) && hooks.size()==hookCount && entries[4].enabled && entries[4].toggle);
    if (count==4) {
        auto base=m.base+slide;
        const auto accessor=Find("Shell accessors (test)",Features::ShellAccessors);
        assert(accessor==base+0xe03b50);
        assert(NamedVariable("inShell",accessor));
        assert(NamedVariable("inPauseMenu",accessor+0x30));
        const auto menus=Features::ResolveMenus(CameraTestResolveMenuData);
        assert(menus.shell==base+0x39bfe22 && menus.pause==base+0x39bfe27);
        // The UI's actual SetInPauseMenu registration and native setter
        // resolve to the same live pause flag, not the inShell flag.
        const auto registration=base+0xb4e883;
        assert(Match(registration,"4C 8D 05 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ??"));
        const auto setter=Relative(registration,3,7);
        assert(setter==base+0xb47720);
        const auto name=Relative(registration+7,3,7);
        std::size_t nameRva{};
        static constexpr char pauseName[]="SetInPauseMenu";
        assert(current.AddressToRva(name,nameRva) && current.DataAt(nameRva,sizeof(pauseName)) &&
            !std::memcmp(current.data+nameRva,pauseName,sizeof(pauseName)));
        assert(Match(setter,"48 83 EC 28 BA 01 00 00 00 E8 ?? ?? ?? ?? 85 C0 48 C7 05 ?? ?? ?? ?? 00 00 00 00 0F 95 C0 80 3D ?? ?? ?? ?? 00 88 05 ?? ?? ?? ??"));
        assert(CameraTestResolveMenuData(setter+0x25,2,6)==menus.pause);
        // The previous host intentionally cannot resolve virtual-only BSS.
        assert(!Relative(accessor+4,3,7));
        assert(hooks[0]==base+0x692330 && hooks[1]==base+0x771680 && hooks[2]==base+0x5073a0);
        assert(entries[3].min==-1.5f && entries[3].max==1.5f && entries[3].step==0.1f);
        for (const auto& s:CameraSettings) { s.changed(s.ui.max,1); s.changed(s.defaultValue,0); }
    }
    std::cout<<"Camera prepared "<<count<<" sliders and one toggle, "<<hooks.size()<<" unique hooks.\n";
}
// Execute the actual cinematic policy with a mock, read-only context getter.
// The native code address cannot execute under Linux; the signatures above
// are independently verified against the actual mapped Windows EXE.
std::vector<unsigned char> fakeContext(Features::CinematicCounterOffset+sizeof(int));
bool contextPresent=true;
const unsigned char* GetContext(int id) { assert(id==0x16); return contextPresent?fakeContext.data():nullptr; }
uintptr_t FakeFind(const char* name,const char*) {
    const std::string n=name;
    if (n=="Native cinematic mode query") return 1000;
    if (n=="Camera cinematic query call") return 2000;
    if (n=="Front-end and pause state accessors") return 3000;
    if (n=="Native front-end and pause checks") return 4000;
    return 0;
}
uintptr_t FakeCall(uintptr_t p) {
    if (p==1009) return reinterpret_cast<uintptr_t>(GetContext);
    return p==2009?1000:0;
}
uint32_t FakeMatch(uintptr_t p,const char*) { return p==reinterpret_cast<uintptr_t>(GetContext); }
uintptr_t Game::FindUnique(const char* name,const char* pattern) {
    return fakeMenuResolver?FakeFind(name,pattern):Find(name,pattern);
}
uint32_t Game::MatchesAt(uintptr_t address,const char* pattern) {
    return fakeMenuResolver?FakeMatch(address,pattern):Match(address,pattern);
}
uintptr_t Game::ResolveCall(uintptr_t address) {
    return fakeMenuResolver?FakeCall(address):Call(address);
}
uintptr_t Game::ResolveRelative(uintptr_t address,uint32_t offset,uint32_t length) {
    return Relative(address,offset,length);
}
void TestGate() {
    fakeMenuResolver=true; fakeShell=0; fakePause=0;
    assert(CameraFeatures::PrepareCinematics());
    CameraFeatures::SetCinematics(0,0);
    auto state=[](int count){std::memcpy(fakeContext.data()+Features::CinematicCounterOffset,&count,sizeof(count));};
    fakeShell=1; state(0); assert(!CameraFeatures::AllowOverrides());
    CameraFeatures::SetCinematics(1,1); assert(!CameraFeatures::AllowOverrides());
    fakeShell=2; assert(!CameraFeatures::AllowOverrides());
    CameraFeatures::SetCinematics(0,0); fakeShell=0; fakePause=1;
    state(0); assert(!CameraFeatures::AllowOverrides()); // weapons/map/global pause menu
    CameraFeatures::SetCinematics(1,1); assert(!CameraFeatures::AllowOverrides());
    state(1); assert(!CameraFeatures::AllowOverrides());
    fakePause=2; assert(!CameraFeatures::AllowOverrides()); // invalid state fails closed
    fakePause=0; state(0); assert(CameraFeatures::AllowOverrides());
    CameraFeatures::SetCinematics(0,0);
    state(1); assert(!CameraFeatures::AllowOverrides());
    state(2); assert(!CameraFeatures::AllowOverrides());
    CameraFeatures::SetCinematics(1,1); assert(CameraFeatures::AllowOverrides());
    CameraFeatures::SetCinematics(0,0); assert(!CameraFeatures::AllowOverrides()); // native reset restores Off
    state(0); assert(CameraFeatures::AllowOverrides());
    contextPresent=false; assert(!CameraFeatures::AllowOverrides());
}
void TestRuntime() {
    assert(detours.size()==3 && entries[4].enabled);
    contextPresent=true;
    const auto base=current.virtualBase;
    const auto fov=reinterpret_cast<void(*)(void*,float)>(detours[0]);
    const auto matrix=reinterpret_cast<void(*)(void*,void*)>(detours[1]);
    const auto collision=reinterpret_cast<void(*)(void*)>(detours[2]);
    CameraFeatures::SetFov(100,1); CameraFeatures::SetDistance(4.5f,1);
    CameraFeatures::SetVertical(0.5f,1); CameraFeatures::SetHorizontal(-1,1);
    std::vector<unsigned char> controller(0x2000);
    auto* o=controller.data()+CameraVertical::kControllerOrbitOffset;
    auto* m=controller.data()+CameraVertical::kControllerMatrixOffset;
    putFloat(o,10); putFloat(o+4,20); putFloat(o+8,30); putFloat(o+0x18,2);
    auto step=[&](int cinematic,bool expectedCustom) {
        std::memcpy(fakeContext.data()+Features::CinematicCounterOffset,&cinematic,sizeof(cinematic));
        CameraTestReturnAddress=reinterpret_cast<void*>(base+0x502201);
        fov(nullptr,73);
        assert(observedFov==(expectedCustom?100:73));
        CameraTestReturnAddress=reinterpret_cast<void*>(base+0x5082d2);
        matrix(m,o);
        CameraTestReturnAddress=reinterpret_cast<void*>(base+0x5082da);
        collision(controller.data());
        assert(collisionX==(expectedCustom?9:10));
        assert(collisionY==(expectedCustom?20.5f:20));
        assert(collisionZ==30 && collisionRadius==(expectedCustom?4.5f:2));
        assert(collisionMatrixX==collisionX && collisionMatrixY==collisionY &&
            collisionMatrixZ==collisionZ-collisionRadius);
        assert(readFloat(o)==10 && readFloat(o+4)==20 && readFloat(o+8)==30 && readFloat(o+0x18)==2);
    };
    fakeShell=1; step(0,false); // first main menu
    CameraFeatures::SetCinematics(1,1); step(0,false); step(1,false); // override opt-in cannot bypass shell guard
    fakeShell=0; CameraFeatures::SetCinematics(0,0); step(0,true);
    fakePause=1; step(0,false); // all four settings bypass the weapons/map menu
    step(1,false);
    CameraFeatures::SetCinematics(1,1); step(0,false); step(1,false);
    fakePause=2; step(0,false); // unknown menu state also fails closed
    fakePause=0; step(0,true); // all saved settings resume upon closing the menu
    CameraFeatures::SetCinematics(0,0);
    step(0,true); // no accumulated anchor or radius override
    step(1,false); step(0,true); // native cinematic, then automatic resumption
    CameraFeatures::SetCinematics(1,1); step(1,true);
    CameraFeatures::SetCinematics(0,0); step(1,false); step(0,true);
    fakeShell=1; step(0,false); // return to main menu after gameplay
    fakeShell=0; step(0,true); // re-enter gameplay
    fakeShell=2; step(0,false); // unknown flag fails closed
    fakeShell=0;
    // A non-controller setter remains untouched even in opt-in mode.
    CameraFeatures::SetCinematics(1,1);
    CameraTestReturnAddress=nullptr; fov(nullptr,55); assert(observedFov==55);
    std::cout<<"Mock native detour execution: all four overrides, coherent collision pose, no drift, cinematic bypass/resume, opt-in, reset, main-menu and pause-menu bypass/resume passed.\n";
}
int main(int argc,char** argv) {
    assert(argc==2);
    std::ifstream in(argv[1],std::ios::binary); assert(in);
    std::vector<std::uint8_t> file{std::istreambuf_iterator<char>(in),{}};
    auto original=mapPe(file,0,0);
    Test(original,0,4,3);
    Test(mapPe(file,0,0x100000000ULL),0,4,3);
    Test(mapPe(file,0x2000,0x20000000ULL),0x2000,4,3);
    auto bad=original; bad.bytes[0x1d6ce30+4]^=1; Test(bad,0,2,3);
    assert(entries[1].enabled && !entries[2].enabled && !entries[3].enabled);
    bad=original; bad.bytes[0x7717cb]^=1; Test(bad,0,3,3);
    bad=original; bad.bytes[0x692330]^=1; Test(bad,0,3,2);
    assert(!entries[0].enabled && entries[1].enabled);
    bad=original; bad.bytes[0x7718e1]^=1; Test(bad,0,1,1);
    assert(entries[0].enabled && !entries[1].enabled);
    bad=original; write(bad.bytes,0x5082d5+1,std::int32_t{0}); Test(bad,0,1,1);
    bad=original; bad.bytes[0x3f64ce]^=1; current=parse(bad);
    hooks.clear(); detours.clear(); entries={};
    assert(!Prepare() && hooks.empty() && !entries[4].enabled);
    // Reject broken shell signature and incorrect rel32 targets, rather
    // than falling back to a guessed address or ignoring main menu.
    bad=original; bad.bytes[0xe03b50]^=1; current=parse(bad);
    assert(!Prepare() && hooks.empty() && !entries[4].enabled);
    bad=original;
    // Redirect the independent shell check to inPauseMenu.
    write(bad.bytes,0x3af18d+2,std::int32_t{0x39bfe27-0x3af193});
    current=parse(bad);
    assert(!Prepare() && hooks.empty() && !entries[4].enabled);
    // A valid-looking pause check redirected to the shell flag must fail.
    bad=original;
    write(bad.bytes,0x3af195+2,std::int32_t{0x39bfe22-0x3af19b});
    current=parse(bad);
    assert(!Prepare() && hooks.empty() && !entries[4].enabled);
    // Redirect the getter into executable memory (not writable game data).
    write(bad.bytes,0xe03b54+3,std::int32_t{0x501850-0xe03b5b});
    current=parse(bad);
    assert(!Prepare() && hooks.empty() && !entries[4].enabled);
    Test(original,0,4,3);
    TestGate();
    TestRuntime();
    std::cout<<"Real camera signature preparation, axis and collision cross-checks, cinematic and front-end gating, named variable records, feature isolation passed.\n";
}
