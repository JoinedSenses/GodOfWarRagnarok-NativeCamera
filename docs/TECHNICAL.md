# Implementation

The project builds one NativeCamera.asi with statically linked MinHook.
Ultimate ASI Loader invokes InitializeASI outside DllMain. Initialization
is guarded against repetition; DllMain does no work.

- NativeCamera.cpp owns startup, shared Lua signatures, the menu patch,
  five fixed preference states, and native SavePrefs hook.
- camera_settings.h defines the five fixed controls in their display order.
- Fov.cpp changes the requested FOV only at the two verified controller call sites.
- Orbit.cpp temporarily changes the orbit radius and vertical/horizontal
  anchors at verified matrix/collision call sites. Native collision still
  runs, and only the mod's temporary changes are restored; legitimate game
  writes are preserved. Unexpected anchor writes disable that axis.
- Cinematics.cpp checks both validated, live inShell and inPauseMenu
  states before checking the game's native cinematic context/counter.
  The game's GlobalPauseMenu (weapons, skills, map) and in-game settings
  set the pause flag through UI.SetInPauseMenu. Both menu bypasses are
  unconditional, including when the cutscene override is enabled.
  Both flag addresses are resolved by the existing startup signatures;
  there are no additional scans or hooks.

There is no plugin directory scanning, DLL loading, public plugin SDK,
dynamic descriptor registration, arbitrary menu placement or sorting.

## Compatibility and state

Executable signatures are scanned once during initialization, with
uniqueness and cross-reference validation. All hooks are prepared before
batched activation. Required UI and camera-state signatures must resolve;
optional camera features with failed cross-checks are omitted. Hook
creation/activation failure aborts initialization.

The settings Lua bytecode must match the verified fingerprint. The
in-memory patch inserts controls immediately after the runtime Camera
header (after checking it exists exactly once), preserving the original
register stack and native UI construction. Unrecognized chunks are
untouched. Native SetDefault is wrapped, not replaced: the original runs
first, then the matching setting is marked reset. Default getters used by
tooltips do not mutate state. A reset is distinct from selecting 73° manually.

Each setting stores integer step indices on an integer decimal grid.
Numeric slider instances wrap native SetValue so the displayed and
applied values share that grid, including a positive zero. Atomic values
are used by the camera hot path; slider changes do not perform disk I/O.
The native UI.SavePrefs hook preserves its original behavior and writes
only changed settings or valid noncanonical saved numbers, using the
slider's fixed decimal precision. Explicit default markers are preserved;
failed writes are retried.
The named Lua C callback registration and request helper are verified,
rather than hooking the older command-table callback.

The reference EXE and WAD are private test inputs, never distributed.
The offline suite tests relocated signatures, incompatible signatures,
Lua bytecode recovery, correct row order and reset closures, state saving,
and mock detours for all camera settings and cinematic/main-menu/pause-menu guards.
It does not execute the real game or validate the Windows ASI in-game.
