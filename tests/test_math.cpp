#include "distance.h"
#include "vertical.h"
#include "horizontal.h"
#include <cassert>
#include <limits>
#include <iostream>
int main() {
    int units=-1;
    assert(CameraDistance::FromSlider(4.5f,units) && units==9);
    assert(CameraDistance::Requested(2,units)==4.5f);
    assert(CameraDistance::Requested(4.5f,units)==4.5f);
    assert(CameraDistance::Requested(4.5f,0)==4.5f);
    assert(CameraDistance::Requested(0,units)==0);
    assert(CameraVertical::FromSlider(1.5f)==15 && CameraVertical::FromSlider(-9)==-15);
    assert(CameraVertical::FromSlider(-0.5f)==-5 && CameraVertical::FromSlider(0)==0);
    assert(CameraVertical::FromSlider(std::numeric_limits<float>::infinity())==0);
    float dx{},dz{};
    assert(CameraHorizontal::Delta(1,0,15,dx,dz) && dx==1.5f && dz==0);
    assert(CameraHorizontal::Delta(0,-1,10,dx,dz) && dx==0 && dz==-1);
    assert(CameraHorizontal::Delta(0,-1,-10,dx,dz) && dx==0 && dz==1);
    assert(CameraHorizontal::Delta(0.3f,0.4f,10,dx,dz) && std::abs(dx-0.6f)<1e-6f && std::abs(dz-0.8f)<1e-6f);
    assert(!CameraHorizontal::Delta(0,0,10,dx,dz));
    assert(!CameraHorizontal::Delta(1,0,0,dx,dz));
    assert(!CameraHorizontal::Delta(1,0,16,dx,dz));
    assert(!CameraHorizontal::Delta(std::numeric_limits<float>::infinity(),0,10,dx,dz));
    std::cout<<"Camera math: range, absolute distance idempotence, vertical offset, horizontal offset, and native values passed.\n";
}
