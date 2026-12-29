#include "return_address.h"
#include <atomic>
#include <cstring>
#include "game.h"
#include "feature_signatures.h"
#include "camera_features.h"
#include "distance.h"
#include "vertical.h"
#include "horizontal.h"

namespace {
using MatrixBuilder=void (*)(void*,void*);
using Collision=void (*)(void*);
MatrixBuilder originalMatrix=nullptr;
Collision originalCollision=nullptr;
Features::DistanceAddresses addr{};
std::atomic<int> distance{0},verticalOffset{0},horizontal{0};
std::atomic<bool> verticalUnsafe{false};
bool verticalAvailable=false,horizontalAvailable=false; // set before hooks enabled
std::atomic<bool> horizontalUnsafe{false},radiusWarned{false};
struct RadiusChange { unsigned char* field=nullptr; float original=0,request=0; };
// The checked call site invokes collision immediately after the matrix
// builder on this same thread/controller. Never retain a game pointer
// beyond that pair of calls; do not let a custom radius become native state.
thread_local RadiusChange pendingRadius{};
float ReadFloat(const unsigned char* p) noexcept { float v; std::memcpy(&v,p,sizeof(v)); return v; }
void WriteFloat(unsigned char* p,float v) noexcept { std::memcpy(p,&v,sizeof(v)); }
void MatrixHook(void* matrix,void* orbit) {
    if (reinterpret_cast<uintptr_t>(NC_RETURN_ADDRESS())==addr.preCollisionReturn && orbit) {
        pendingRadius={};
        auto* bytes=static_cast<unsigned char*>(orbit);
        auto* field=bytes+CameraDistance::kOrbitDistanceOffset;
        const float native=ReadFloat(field);
        const int units=distance.load(std::memory_order_relaxed);
        if (std::isfinite(native) && native>=0.1f && native<=1000.0f) {
            const float request=CameraDistance::Requested(native,units);
            if (units>0 && request!=native && CameraFeatures::AllowOverrides()) {
                pendingRadius={field,native,request};
                WriteFloat(field,request);
            }
        }
    }
    originalMatrix(matrix,orbit);
}
struct AxisShift {
    unsigned char* anchor=nullptr;
    unsigned char* matrix=nullptr;
    float nativeAnchor{},nativeMatrix{},shiftedAnchor{},shiftedMatrix{};
    bool Prepare(unsigned char* a,unsigned char* m,float delta) noexcept {
        anchor=a; matrix=m;
        nativeAnchor=ReadFloat(a); nativeMatrix=ReadFloat(m);
        shiftedAnchor=nativeAnchor+delta; shiftedMatrix=nativeMatrix+delta;
        return std::isfinite(nativeAnchor) && std::isfinite(nativeMatrix) &&
            std::isfinite(shiftedAnchor) && std::isfinite(shiftedMatrix);
    }
    void Apply() const noexcept { WriteFloat(anchor,shiftedAnchor); WriteFloat(matrix,shiftedMatrix); }
    bool Restore() const noexcept {
        if (ReadFloat(anchor)!=shiftedAnchor) return false;
        WriteFloat(anchor,nativeAnchor); return true;
    }
};
void CollisionHook(void* controller) {
    if (reinterpret_cast<uintptr_t>(NC_RETURN_ADDRESS())!=addr.collisionReturn || !controller) {
        originalCollision(controller); return;
    }
    auto* bytes=static_cast<unsigned char*>(controller);
    auto* orbit=bytes+CameraVertical::kControllerOrbitOffset;
    auto* matrix=bytes+CameraVertical::kControllerMatrixOffset;
    auto* field=orbit+CameraDistance::kOrbitDistanceOffset;
    const auto radius=pendingRadius;
    pendingRadius={};
    const int vertical=verticalAvailable && !verticalUnsafe.load(std::memory_order_relaxed)?
        verticalOffset.load(std::memory_order_relaxed):0;
    const int side=horizontalAvailable && !horizontalUnsafe.load(std::memory_order_relaxed)?
        horizontal.load(std::memory_order_relaxed):0;
    AxisShift x,y,z;
    bool useY=false,useSide=false;
    const float nativeDistance=ReadFloat(field);
    if ((vertical || side) && std::isfinite(nativeDistance) &&
        nativeDistance>=0.1f && nativeDistance<=1000.0f && CameraFeatures::AllowOverrides()) {
        if (vertical) {
            const float dy=static_cast<float>(vertical)*CameraVertical::kStep;
            useY=y.Prepare(orbit+CameraVertical::kOrbitYOffset,matrix+CameraVertical::kMatrixTranslationYOffset,dy);
            if (useY) y.Apply();
        }
        float dx{},dz{};
        if (side && CameraHorizontal::Delta(ReadFloat(matrix+CameraHorizontal::kRightX),
            ReadFloat(matrix+CameraHorizontal::kRightZ),side,dx,dz)) {
            useSide=x.Prepare(orbit,matrix+0x30,dx) && z.Prepare(orbit+8,matrix+0x38,dz);
            if (useSide) { x.Apply(); z.Apply(); }
        }
    }
    originalCollision(controller);
    // Native collision produces the final corrected matrix. Undo only the
    // exact temporary fields we wrote, retaining legitimate engine writes.
    if (useY && !y.Restore() && !verticalUnsafe.exchange(true))
        Game::Log("NativeCamera: collision changed orbit Y unexpectedly; vertical offset disabled for this session.");
    if (useSide) {
        const bool restoredX=x.Restore(), restoredZ=z.Restore();
        if ((!restoredX || !restoredZ) && !horizontalUnsafe.exchange(true))
            Game::Log("NativeCamera: collision changed orbit X/Z unexpectedly; horizontal disabled for this session.");
    }
    if (radius.field==field) {
        if (ReadFloat(field)==radius.request) WriteFloat(field,radius.original);
        else if (!radiusWarned.exchange(true)) Game::Log("NativeCamera: collision updated orbit radius; preserving engine write.");
    }
}
}
void CameraFeatures::SetDistance(float value,uint32_t configured) {
    int units=0;
    if (!configured || !CameraDistance::FromSlider(value,units)) units=0;
    distance.store(units,std::memory_order_relaxed);
}
void CameraFeatures::SetVertical(float value,uint32_t configured) {
    verticalOffset.store(configured?CameraVertical::FromSlider(value):0,std::memory_order_relaxed);
}
void CameraFeatures::SetHorizontal(float value,uint32_t configured) {
    horizontal.store(configured?CameraHorizontal::FromSlider(value):0,std::memory_order_relaxed);
}
CameraFeatures::Result CameraFeatures::PrepareOrbit(Availability& available) {
    if (!Features::ResolveDistance(addr)) return Result::Unavailable;
    verticalAvailable=Features::ResolveVertical(addr);
    horizontalAvailable=verticalAvailable && Features::ResolveHorizontal(addr);
    if (!Game::CreateHook(addr.builder,reinterpret_cast<void*>(MatrixHook),reinterpret_cast<void**>(&originalMatrix))
        || !Game::CreateHook(addr.collision,reinterpret_cast<void*>(CollisionHook),reinterpret_cast<void**>(&originalCollision)))
        return Result::Failed;
    available.distance=true;
    available.vertical=verticalAvailable;
    available.horizontal=horizontalAvailable;
    return Result::Ready;
}
