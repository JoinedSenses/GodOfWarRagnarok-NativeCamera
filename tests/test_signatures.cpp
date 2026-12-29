#include "pe_fixture.h"
void Common(const Image& current,std::size_t slide) {
    Addresses a; std::string error;
    if (!Resolve(current,a,error)) { std::cerr<<error<<"\n"; std::abort(); }
    const std::pair<std::size_t,std::size_t> values[]={
        {a.luaLoad,0x14f0530},{a.gameReader,0x7285c0},
        {a.pushCClosure,0x14efa10},{a.setGlobal,0x14eff10},{a.pushNumber,0x14ef7f0},
        {a.pushBoolean,0x14efaf0},{a.toBoolean,0x14ef2d0},{a.checkNumber,0x14f1400},{a.checkStack,0x14eef50},{a.setTop,0x14eed40},{a.savePrefs,0xb47a70}
    };
    for (auto item:values) assert(item.first==item.second+slide);
}

int main(int argc,char** argv) {
    assert(argc==2);
    std::ifstream in(argv[1],std::ios::binary); assert(in);
    std::vector<std::uint8_t> file{std::istreambuf_iterator<char>(in),{}};
    auto original=mapPe(file,0,0);
    Common(parse(original),0);
    Common(parse(mapPe(file,0,0x100000000ULL)),0);
    Common(parse(mapPe(file,0x2000,0x20000000ULL)),0x2000);
    // Corrupting the old command-table binding must not affect the UI scan.
    auto bad=original; bad.bytes[0xc9b6d0]^=1;
    Common(parse(bad),0);
    // A corrupt native wrapper or its registration must be rejected, not
    // silently replaced with the legacy SavePrefs callback.
    Addresses result; std::string error;
    bad=original; bad.bytes[0xb47a70]^=1;
    assert(!Resolve(parse(bad),result,error));
    bad=original; bad.bytes[0xb4e929]^=1;
    assert(!Resolve(parse(bad),result,error));
    bad=original; bad.bytes[0xb4e940]^=1;
    assert(!Resolve(parse(bad),result,error));
    bad=original; bad.bytes[0x14efaf0]^=1;
    assert(!Resolve(parse(bad),result,error));
    std::cout<<"Shared UI signatures, relocation, and rejection passed.\n";
}
