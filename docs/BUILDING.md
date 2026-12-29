# Building and testing NativeCamera

Install Visual Studio 2022 with Desktop development with C++, MSVC x64,
Windows SDK and CMake 3.21+; Git is needed for release packaging.
MinHook is fetched at the pinned commit. Source releases bundle the same dependency for offline rebuilding. No game files are needed for compilation.

Run `build.cmd` or:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix "%CD%\build\package"
```

Staged output: `build/package/NativeCamera.asi`.

## Portable unit tests

CI builds with assertions enabled even in Release. The game-independent
tests cover state persistence, native save registration, signature scanning and fixed settings and menu input guards.
For Linux with a C++17 compiler and CMake:

```sh
cmake -S . -B build-tests -DNATIVECAMERA_BUILD_MOD=OFF -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests --parallel
ctest --test-dir build-tests --output-on-failure
```

## Local reference-build checks

The full reference-game tests exercise executable signatures, relocated addresses,
the real UI-chunk fingerprint, mock menu construction/reset, and settings
state. The executable and WAD are not committed or uploaded.

Decompress your own supported r_ui.wad to a raw file first (the archive
contains an LZ4 frame). To verify and regenerate layout metadata, use
`python -m pip install lz4` followed by
`python tools/generate_layout.py /path/to/r_ui.wad`; this only emits
validated offsets/fingerprints, never the game script.

```sh
tests/run_portable.sh /path/to/GoWR.exe /path/to/decompressed_r_ui.wad
```

Passing these tests or automated CI does not prove live game compatibility.
Test the actual game before publishing a stable version tag.
