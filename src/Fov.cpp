#include "return_address.h"
#include <atomic>
#include <cmath>
#include "game.h"
#include "feature_signatures.h"
#include "camera_features.h"
namespace {
using CameraSet=void (*)(void*,float);
CameraSet original=nullptr;
Features::FovAddresses addr{};
std::atomic<int> selected{0};
void CameraHook(void* camera,float fov) {
    const auto caller=reinterpret_cast<uintptr_t>(NC_RETURN_ADDRESS());
    if (caller==addr.return1 || caller==addr.return2) {
        const int requested=selected.load(std::memory_order_relaxed);
        if (requested && CameraFeatures::AllowOverrides()) fov=static_cast<float>(requested);
    }
    original(camera,fov);
}
}
void CameraFeatures::SetFov(float value,uint32_t configured) {
    selected.store(configured?static_cast<int>(std::lround(value)):0,std::memory_order_relaxed);
}
CameraFeatures::Result CameraFeatures::PrepareFov() {
    if (!Features::ResolveFov(addr)) return Result::Unavailable;
    return Game::CreateHook(addr.setter,reinterpret_cast<void*>(CameraHook),reinterpret_cast<void**>(&original))
        ? Result::Ready : Result::Failed;
}
