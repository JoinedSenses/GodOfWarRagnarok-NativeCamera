#pragma once
#include "signature_scan.h"
#include <cassert>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>

using namespace NativeCameraScan;
template<class T> T read(const std::vector<std::uint8_t>& bytes, std::size_t off) {
    assert(off <= bytes.size() && sizeof(T) <= bytes.size()-off);
    T value{}; std::memcpy(&value,bytes.data()+off,sizeof(T)); return value;
}
template<class T> void write(std::vector<std::uint8_t>& bytes,std::size_t off,T value) {
    assert(off<=bytes.size() && sizeof(T)<=bytes.size()-off);
    std::memcpy(bytes.data()+off,&value,sizeof(T));
}

struct Mapping { std::vector<std::uint8_t> bytes; std::uintptr_t base; };

// Reconstruct a loader-style image from the user's on-disk PE. For the
// movement tests, slide all sections by an RVA delta and/or rebase the image,
// and apply the executable's own DIR64 base relocations to its pointers.
Mapping mapPe(const std::vector<std::uint8_t>& file,
              std::uint32_t slide, std::uint64_t rebase) {
    const auto pe=read<std::uint32_t>(file,0x3c);
    const auto opt=pe+24;
    const auto sectionCount=read<std::uint16_t>(file,pe+6);
    const auto sectionTable=opt+read<std::uint16_t>(file,pe+20);
    const auto originalBase=read<std::uint64_t>(file,opt+24);
    const auto size=read<std::uint32_t>(file,opt+56);
    const auto headers=read<std::uint32_t>(file,opt+60);
    Mapping result{std::vector<std::uint8_t>(size+slide),originalBase+rebase};
    std::memcpy(result.bytes.data(),file.data(),std::max<std::size_t>(headers,sectionTable+sectionCount*40));
    write(result.bytes,opt+56,size+slide);
    write(result.bytes,opt+24,originalBase+rebase);
    for (std::size_t i=0;i<sectionCount;++i) {
        const auto off=sectionTable+i*40;
        const auto vs=read<std::uint32_t>(file,off+8);
        const auto rva=read<std::uint32_t>(file,off+12);
        const auto raw=read<std::uint32_t>(file,off+16);
        const auto source=read<std::uint32_t>(file,off+20);
        const auto n=std::min(vs?vs:raw,raw);
        assert(source<=file.size() && n<=file.size()-source);
        assert(rva+slide<=result.bytes.size() && n<=result.bytes.size()-rva-slide);
        if (n) std::memcpy(result.bytes.data()+rva+slide,file.data()+source,n);
        write(result.bytes,off+12,rva+slide);
    }
    if (slide||rebase) {
        const auto dir=opt+112+5*8;
        const auto relocRva=read<std::uint32_t>(file,dir)+slide;
        const auto relocSize=read<std::uint32_t>(file,dir+4);
        std::size_t pos=relocRva;
        std::size_t fixed=0;
        while (pos+8<=relocRva+relocSize) {
            const auto page=read<std::uint32_t>(result.bytes,pos);
            const auto block=read<std::uint32_t>(result.bytes,pos+4);
            if (!block) break;
            assert(block>=8 && block%2==0 && pos+block<=relocRva+relocSize);
            for (std::size_t i=pos+8;i<pos+block;i+=2) {
                const auto entry=read<std::uint16_t>(result.bytes,i);
                if ((entry>>12)==0) continue;
                assert((entry>>12)==10); // DIR64
                const auto address=std::size_t(page)+slide+(entry&0xfff);
                const auto value=read<std::uint64_t>(result.bytes,address);
                write(result.bytes,address,value+rebase+slide);
                ++fixed;
            }
            pos+=block;
        }
        assert(fixed>0);
        std::cout<<"Applied "<<fixed<<" DIR64 relocations.\n";
    }
    return result;
}

Image parse(const Mapping& m) {
    Image image; std::string error;
    if (!ParseMappedImage(m.bytes.data(),m.bytes.size(),m.base,image,error)) {
        std::cerr<<error<<"\n"; std::abort();
    }
    return image;
}


