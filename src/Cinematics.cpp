#include "camera_features.h"
#include "feature_signatures.h"
#include <atomic>
#include <cstring>
#include <cstdint>
#include <limits>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#elif defined(NC_TEST_RETURN_ADDRESS)
extern uintptr_t CameraTestResolveMenuData(uintptr_t,uint32_t,uint32_t);
#endif

namespace {
using ContextGetter=const unsigned char* (*)(int);
ContextGetter context=nullptr;
const volatile unsigned char* shellFlag=nullptr;
const volatile unsigned char* pauseFlag=nullptr;
std::atomic<bool> menuWarned{false};

// The flags are in the zero-initialized (virtual-only) part of the game's
// writable PE data section. Use a narrowly scoped startup resolver for the
// already matched RIP-relative operands, including virtual-only data.
// The target must be writable, non-executable, committed game image memory.
uintptr_t ResolveMenuData(uintptr_t instruction,uint32_t offset,uint32_t length) noexcept {
#if defined(_WIN32)
    if (length>15 || length<4 || offset>length-4 ||
        instruction>std::numeric_limits<uintptr_t>::max()-length) return 0;
    std::int32_t displacement{};
    std::memcpy(&displacement,reinterpret_cast<const void*>(instruction+offset),sizeof(displacement));
    const auto end=instruction+length;
    uintptr_t target{};
    if (displacement>=0) {
        const auto delta=static_cast<uintptr_t>(displacement);
        if (end>std::numeric_limits<uintptr_t>::max()-delta) return 0;
        target=end+delta;
    } else {
        const auto delta=static_cast<uintptr_t>(-static_cast<std::int64_t>(displacement));
        if (end<delta) return 0;
        target=end-delta;
    }
    MEMORY_BASIC_INFORMATION region{};
    const auto game=GetModuleHandleW(nullptr);
    if (!game || !VirtualQuery(reinterpret_cast<const void*>(target),&region,sizeof(region)) ||
        region.AllocationBase!=game || region.Type!=MEM_IMAGE ||
        region.State!=MEM_COMMIT || (region.Protect&PAGE_GUARD)) return 0;
    const auto protection=region.Protect&0xffu;
    return protection==PAGE_READWRITE || protection==PAGE_WRITECOPY ? target : 0;
#elif defined(NC_TEST_RETURN_ADDRESS)
    return CameraTestResolveMenuData(instruction,offset,length);
#else
    (void)instruction; (void)offset; (void)length;
    return 0;
#endif
}

std::atomic<bool> allowCinematics{false};
std::atomic<bool> contextWarned{false};
}
void CameraFeatures::SetCinematics(float value,uint32_t configured) {
    allowCinematics.store(configured && value!=0,std::memory_order_relaxed);
}
bool CameraFeatures::PrepareCinematics() {
    const auto menus=Features::ResolveMenus(ResolveMenuData);
    if (!menus.shell || !menus.pause) {
        Game::Log("Menu states not verified; camera mod disabled.");
        return false;
    }
    shellFlag=reinterpret_cast<const volatile unsigned char*>(menus.shell);
    pauseFlag=reinterpret_cast<const volatile unsigned char*>(menus.pause);
    const auto getter=Features::ResolveCinematic();
    if (!getter) {
        Game::Log("Cinematic state could not be verified; camera mod disabled.");
        return false;
    }
    context=reinterpret_cast<ContextGetter>(getter);
    return true;
}
bool CameraFeatures::AllowOverrides() noexcept {
    // Both menus always use the native camera, even when cinematic
    // overrides are enabled. Read the two live flags; no extra hooks/scans.
    const unsigned int shell=shellFlag?*shellFlag:255u;
    const unsigned int pause=pauseFlag?*pauseFlag:255u;
    if ((shell>1 || pause>1) && !menuWarned.load(std::memory_order_relaxed) &&
        !menuWarned.exchange(true,std::memory_order_relaxed))
        Game::Log("Menu state unavailable; using native camera.");
    if (shell!=0 || pause!=0) return false;
    // The identified getter is used by the game on the camera update path.
    // It reads a thread-local subsystem pointer; unlike the game's own
    // query wrapper, check for null before reading the counter.
    if (allowCinematics.load(std::memory_order_relaxed)) return true;
    if (!context) return false;
    const auto* state=context(0x16);
    int count=0, mode=-1;
    if (state) {
        std::memcpy(&count,state+Features::CinematicCounterOffset,sizeof(count));
        mode=count>0?1:0;
    }
    if (mode<0 && !contextWarned.load(std::memory_order_relaxed) &&
        !contextWarned.exchange(true,std::memory_order_relaxed))
        Game::Log("Cinematic context unavailable; using native camera.");
    return mode==0;
}
