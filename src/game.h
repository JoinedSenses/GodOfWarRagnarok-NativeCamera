#pragma once
#include <cstdint>

// Internal game binding helpers, used only during initialization except Log.
namespace Game {
uintptr_t FindUnique(const char* name,const char* pattern);
uint32_t MatchesAt(uintptr_t address,const char* pattern);
uintptr_t ResolveCall(uintptr_t address);
uintptr_t ResolveRelative(uintptr_t address,uint32_t offset,uint32_t length);
bool CreateHook(uintptr_t target,void* detour,void** original);
void Log(const char* message) noexcept;
}
