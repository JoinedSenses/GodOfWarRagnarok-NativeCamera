#pragma once
#include "game.h"
#include <cstddef>
namespace Features {
inline constexpr char Camera[] =
    "80 B9 88 01 00 00 00 75 0B 0F B6 41 52 C0 E8 04 A8 01 74 16 "
    "48 8B 81 80 01 00 00 F3 0F 11 88 EC 00 00 00 C6 80 E1 02 00 00 00 "
    "F3 0F 11 89 A0 01 00 00 C3";
inline constexpr char Controller1[] =
    "F3 0F 10 8F 20 0C 00 00 48 8B 8F 88 08 00 00 E8 ?? ?? ?? ?? 48 8B 87 88 08 00 00 "
    "48 8D 97 C0 0E 00 00 48 8B 88 80 01 00 00 8B 87 24 0C 00 00 89 81 C8 01 00 00";
inline constexpr char Controller2[] =
    "F3 0F 10 8F 20 0C 00 00 48 8B 8F 88 08 00 00 E8 ?? ?? ?? ?? 48 8B 87 88 08 00 00 "
    "48 8B 90 80 01 00 00 8B 87 24 0C 00 00 89 82 C8 01 00 00 C6 82 E2 02 00 00 00";

struct FovAddresses { uintptr_t setter{}, return1{}, return2{}; };
inline bool ResolveFov(FovAddresses& out) {
    out={};
    const auto setter=Game::FindUnique("FOV setter",Camera);
    const auto call1=Game::FindUnique("FOV controller 1",Controller1);
    const auto call2=Game::FindUnique("FOV controller 2",Controller2);
    if (!setter||!call1||!call2||call1==call2||
        Game::ResolveCall(call1+15)!=setter||Game::ResolveCall(call2+15)!=setter) {
        Game::Log("FOV signature cross-check failed."); return false;
    }
    out={setter,call1+20,call2+20}; return true;
}

// Normal orbit-state to camera matrix conversion. The distance field is
// explicitly loaded from orbit+0x18 and used to calculate translation.
inline constexpr char MatrixBuilder[] =
    "48 8B C4 48 89 58 08 57 48 81 EC D0 00 00 00 0F 10 02 48 8B DA 48 8B F9 "
    "0F 29 70 E8 F3 0F 10 72 20 0F 29 78 D8 44 0F 29 40 C8 44 0F 29 48 B8";
inline constexpr char DistanceTail[] =
    "F3 0F 10 43 18 49 8B 5B 10 0F C6 C0 00 0F C6 DB FF 0F 59 1D ?? ?? ?? ?? "
    "0F 58 D1 0F 58 D3 0F 59 D0 0F 28 44 24 20 0F 5C C2 0F 11 47 30 49 8B E3 5F C3";
inline constexpr char FirstMatrixCall[] =
    "4C 8D B7 F0 0B 00 00 48 8D 9F C0 0E 00 00 49 8B D6 48 8B CB E8 ?? ?? ?? ?? "
    "0F 10 87 F0 0E 00 00 0F 11 87 50 0F 00 00";
inline constexpr char PreCollisionCall[] =
    "0F 28 45 90 41 0F 11 06 49 8B D6 48 8B CB E8 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ?? "
    "0F 10 03 0F 11 87 00 0F 00 00";
inline constexpr char CollisionRoutine[] =
    "40 53 41 55 48 81 EC D8 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 70 "
    "83 B9 44 08 00 00 00 48 8B D9 75 0C";
// Check the known collision routine's dispatch path too. It receives
// the orbit state and the matrix that the previous call just built.
inline constexpr char CollisionDispatch[] =
    "44 0F B6 8B 6D 08 00 00 4C 8B C6 49 8B D7 48 8B CF E8 ?? ?? ?? ?? "
    "45 32 E4 49 8B 4D 08 48 8D 54 24 60";
struct DistanceAddresses { uintptr_t builder{}, preCollisionReturn{}, collision{}, collisionReturn{}, firstMatrixSite{}; };
inline bool ResolveDistance(DistanceAddresses& out) {
    out={};
    const auto builder=Game::FindUnique("Orbit matrix builder",MatrixBuilder);
    const auto first=Game::FindUnique("Controller first matrix call",FirstMatrixCall);
    const auto second=Game::FindUnique("Controller pre-collision matrix call",PreCollisionCall);
    const auto collision=Game::FindUnique("Controller collision routine",CollisionRoutine);
    const auto dispatch=Game::FindUnique("Controller collision dispatch",CollisionDispatch);
    if (!builder||!first||!second||!collision||!dispatch ||
        !Game::MatchesAt(builder+0x261,DistanceTail) ||
        Game::ResolveCall(first+20)!=builder ||
        Game::ResolveCall(second+14)!=builder || Game::ResolveCall(second+22)!=collision ||
        second<=first || second-first>0x300 || dispatch<=collision || dispatch-collision>0x300 ||
        !Game::ResolveCall(dispatch+17)) {
        Game::Log("Distance signature cross-check failed."); return false;
    }
    out={builder,second+19,collision,second+27,first}; return true;
}
// The normal controller builds a yaw-only basis for position smoothing.
// Its middle basis vector, loaded from .rdata, is the world vertical axis.
inline constexpr char UpBasis[] =
    "0F 28 DF 0F 14 D9 0F 57 C9 0F 14 D9 0F 29 5D A0 0F 28 0D ?? ?? ?? ?? "
    "0F 29 4D B0 0F 28 D8 0F 14 DF 0F 57 C0 0F 14 D8 0F 29 5D C0";
inline constexpr char YUpConstant[] = "00 00 00 00 00 00 80 3F 00 00 00 00 00 00 00 00";
inline constexpr char CollisionInputs[] =
    "48 8D B3 C0 0E 00 00 41 B4 01 48 8D BB 20 1D 00 00 4C 8B C6 "
    "4C 8D BB F0 0B 00 00 48 8B CF 49 8B D7 E8 ?? ?? ?? ??";
inline bool ResolveVertical(const DistanceAddresses& d) {
    const auto basis=Game::FindUnique("Camera world-up basis",UpBasis);
    const auto inputs=Game::FindUnique("Camera collision orbit/matrix inputs",CollisionInputs);
    if (!basis || !inputs || basis<=d.firstMatrixSite || basis>=d.preCollisionReturn ||
        inputs<=d.collision || inputs-d.collision>0x300) {
        Game::Log("Vertical offset basis or collision scope not verified."); return false;
    }
    const auto y=Game::ResolveRelative(basis+16,3,7);
    if (!y || !Game::MatchesAt(y,YUpConstant)) {
        Game::Log("Vertical offset world-up constant is not verified Y-up."); return false;
    }
    return true;
}
// Native Cinematics.IsInCinematicMode queries subsystem 0x16 and
// compares its signed nesting counter to zero. Validate both the named
// binding's native query (identified offline) and a camera-side caller,
// then validate the exact TLS getter before calling it ourselves.
inline constexpr char CinematicQuery[] =
    "48 83 EC 28 B9 16 00 00 00 E8 ?? ?? ?? ?? 83 B8 38 2E 12 00 00 0F 9F C0 48 83 C4 28 C3";
inline constexpr char CameraCinematicCall[] =
    "E8 ?? ?? ?? ?? 44 0F B6 F0 E8 ?? ?? ?? ?? 0F B6 E8 E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? "
    "0F B6 F0 48 85 C9 74 48 48 8B 49 08 48 8B B9 F8 79 00 00";
inline constexpr char CinematicContextGetter[] =
    "4C 8B 05 ?? ?? ?? ?? 44 8B 15 ?? ?? ?? ?? 4C 63 C9 41 BB 70 11 00 00 4D 85 C0 74 22 "
    "65 48 8B 14 25 58 00 00 00 4A 8B 14 D2 4A 8D 04 CA 4A 83 3C 18 00 74 05 "
    "83 F9 19 75 05 4B 8B 04 C8 C3 65 48 8B 14 25 58 00 00 00 4A 8B 14 D2 "
    "4A 8D 04 CA 4A 8B 04 18 C3";
inline constexpr std::size_t CinematicCounterOffset=0x122e38;
inline uintptr_t ResolveCinematic() {
    const auto query=Game::FindUnique("Native cinematic mode query",CinematicQuery);
    const auto caller=Game::FindUnique("Camera cinematic query call",CameraCinematicCall);
    if (!query || !caller || Game::ResolveCall(caller+9)!=query) return 0;
    const auto getter=Game::ResolveCall(query+9);
    if (!getter || !Game::MatchesAt(getter,CinematicContextGetter)) return 0;
    return getter;
}
// Native script variables inShell and inPauseMenu each have a registered
// boolean getter/setter. The UI sets inPauseMenu for the GlobalPauseMenu
// (weapons, skills, map, etc.) and in-game settings. Resolve and validate
// both distinct flags against the independent native menu-state check.
inline constexpr char ShellAccessors[] =
    "84 D2 74 10 0F B6 05 ?? ?? ?? ?? 49 89 00 B8 02 00 00 00 C3 "
    "49 83 38 00 B8 02 00 00 00 0F 95 05 ?? ?? ?? ?? C3 "
    "CC CC CC CC CC CC CC CC CC CC CC "
    "84 D2 74 10 0F B6 05 ?? ?? ?? ?? 49 89 00 B8 02 00 00 00 C3 "
    "49 83 38 00 B8 02 00 00 00 48 C7 05 ?? ?? ?? ?? 00 00 00 00 "
    "0F 95 05 ?? ?? ?? ?? C3";
inline constexpr char ShellChecks[] =
    "E8 ?? ?? ?? ?? 84 C0 75 6A 38 05 ?? ?? ?? ?? 75 5E 38 05 ?? ?? ?? ?? 75 56 "
    "38 05 ?? ?? ?? ?? 75 4E 38 05 ?? ?? ?? ?? 75 46 38 05 ?? ?? ?? ?? 75 3E "
    "38 05 ?? ?? ?? ?? 75 36 45 84 F6 75 31";
using ResolveDataReference=uintptr_t (*)(uintptr_t,uint32_t,uint32_t);
struct MenuAddresses { uintptr_t shell{}, pause{}; };
inline MenuAddresses ResolveMenus(ResolveDataReference data) {
    const auto access=Game::FindUnique("Front-end and pause state accessors",ShellAccessors);
    const auto check=Game::FindUnique("Native front-end and pause checks",ShellChecks);
    if (!access || !check || !data) return {};
    // All six references are inside the validated instruction signatures.
    const auto shellRead=data(access+4,3,7);
    const auto shellWrite=data(access+0x1d,3,7);
    const auto pauseRead=data(access+0x34,3,7);
    const auto pauseWrite=data(access+0x58,3,7);
    const auto checkShell=data(check+9,2,6);
    const auto checkPause=data(check+17,2,6);
    if (!shellRead || !pauseRead || shellRead==pauseRead ||
        shellRead!=shellWrite || shellRead!=checkShell ||
        pauseRead!=pauseWrite || pauseRead!=checkPause) return {};
    return {shellRead,pauseRead};
}

// Builder's first orientation basis is local camera +X. It is stored at
// matrix+0 (XYZW), confirmed against the game's yaw-only basis. Preserve
// the exact instruction layout before reading this vector.
inline constexpr char RightStore[] =
    "44 0F 16 EA 44 0F 11 2F F3 0F 58 C6 F3 45 0F 59 C2 F3 45 0F 59 CA";
inline bool ResolveHorizontal(const DistanceAddresses& d) {
    if (!Game::MatchesAt(d.builder+0x14b,RightStore)) {
        Game::Log("Horizontal camera basis not verified; offset skipped."); return false;
    }
    return true;
}
} // namespace Features
