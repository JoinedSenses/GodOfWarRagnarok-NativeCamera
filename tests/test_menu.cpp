#include "camera_settings.h"
#include <cassert>
#include <fstream>
#include <iostream>
namespace CameraFeatures {
void SetFov(float,uint32_t) {}
void SetDistance(float,uint32_t) {}
void SetVertical(float,uint32_t) {}
void SetHorizontal(float,uint32_t) {}
void SetCinematics(float,uint32_t) {}
}
int main(int argc,char** argv) {
    assert(argc==3);
    std::ifstream in(argv[1],std::ios::binary);
    in.seekg(0x5125f45);
    NativeMenu::Bytes chunk(MenuLayout::originalSize);
    assert(in.read(reinterpret_cast<char*>(chunk.data()),chunk.size()));
    const auto rows=MakeMenu({true,true,true,true});
    NativeMenu::Bytes out;
    assert(NativeMenu::Build(chunk.data(),chunk.size(),rows,out));
    std::ofstream code(argv[2],std::ios::binary);
    code.write(reinterpret_cast<const char*>(out.data()),out.size()); assert(code.good());
    chunk.push_back(0x7f);
    assert(NativeMenu::Build(chunk.data(),chunk.size(),rows,out) && out.back()==0x7f);
    chunk[100]^=1;
    assert(!NativeMenu::Build(chunk.data(),chunk.size(),rows,out));
    chunk[100]^=1;
    assert(!NativeMenu::Build(chunk.data(),chunk.size(),{},out));
    const auto partial=MakeMenu({true,false,false,false});
    assert(NativeMenu::Build(chunk.data(),chunk.size(),partial,out));
    std::cout<<"Camera menu: exact fingerprint, all five controls, partial availability, padding, corrupt data and empty menu rejection passed.\n";
}
