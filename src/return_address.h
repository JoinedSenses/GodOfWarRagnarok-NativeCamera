#pragma once
// MSVC intrinsic in the Windows ASI. The GCC spelling is used only
// to compile the mod sources into the portable integration test.
#if defined(NC_TEST_RETURN_ADDRESS) && !defined(_WIN32)
extern void* CameraTestReturnAddress;
#define NC_RETURN_ADDRESS() CameraTestReturnAddress
#elif defined(_MSC_VER)
#include <intrin.h>
#pragma intrinsic(_ReturnAddress)
#define NC_RETURN_ADDRESS() _ReturnAddress()
#else
#define NC_RETURN_ADDRESS() __builtin_return_address(0)
#endif
