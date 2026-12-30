# God of War Ragnarök — NativeCamera

NativeCamera adds adjustable camera settings directly to the game's native **Graphics & Camera → Camera** menu. No need for any external applications or frameworks when launching the game.

**Windows x64 only.** Requires [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases) (Win64, using `version.dll`).

<img width="800" alt="image" src="https://github.com/user-attachments/assets/b78704aa-05ba-4e2a-9682-b3c3d5507bf2" />

## Video Demo

<a href="https://youtu.be/OI8OkWJJn4w">
  <img src="https://github.com/user-attachments/assets/8dfd713d-aa0b-45e0-9f6c-15138274f43a" alt="NativeCamera Mod Demonstration" width="800">
</a>

## Features

| Setting | Range | Step |
| --- | --- | --- |
| Field of View | 60–140° | 1° |
| Camera Distance | 0–8 game units | 0.5 |
| Camera Vertical Offset | −1.5 to +1.5 game units | 0.1 |
| Camera Horizontal Offset | −1.5 to +1.5 game units | 0.1 |
| Apply Camera Settings in Cutscenes | Off / On | — |

- FOV is a requested field of view, not an offset. Unconfigured/reset FOV uses the game's default value (73 is shown in the menu).
- Distance is the requested orbit radius; 0 restores the game's native distance. Vertical and horizontal offset are additive; 0 restores the native position.
- Cutscene overrides default to **Off**. The main menu and in-game pause menu (weapons, armor, skills, map, and settings) always use the native camera, even when cutscene overrides are On.
- Camera changes take effect as soon as gameplay resumes; all five options save automatically on the game's native preferences-save event. Native reset-to-default actions are supported.
- Code signatures are resolved once at startup, not continuously during gameplay.


## Installation

1. Download the Windows x64 ZIP from [Releases](https://github.com/JoinedSenses/GodOfWarRagnarok-NativeCamera/releases).
2. Install the Win64 Ultimate ASI Loader as `version.dll` beside `GoWR.exe`, if not already installed.
3. Extract `NativeCamera.asi` beside `GoWR.exe`. Merge the supplied `version.ini` entries into the loader's existing file if necessary.
4. Start the game normally through Steam. Open Settings → Graphics & Camera → Camera.

Disable other camera or menu mods that modify the same game functionality to avoid conflicting hooks. See [INSTALL.md](INSTALL.md).

## Preferences

The mod uses:

```
%LOCALAPPDATA%\GoWRNativeCamera\NativeCamera.ini
%LOCALAPPDATA%\GoWRNativeCamera\NativeCamera.log
```

On first launch, the mod creates its own INI and uses the native camera defaults. Only settings changed in the menu are written during the game's normal preference-save event and restored on subsequent launches.

To disable the mod's diagnostic logging:

```ini
[General]
DebugLog=0
```

Restart the game after editing the file. The ASI loader's logging is configured separately.

## Build

Visual Studio 2022 with Desktop development with C++, Windows SDK, and CMake 3.21+ are required. Run `build.cmd` to build and stage the single ASI. MinHook is fetched from its pinned official commit and linked statically.

- [Build and test instructions](docs/BUILDING.md)
- [Technical notes](docs/TECHNICAL.md)
- [Automated GitHub releases](docs/RELEASING.md)

## Compatibility

NativeCamera has passed offline checks using the reference executable and UI archive. In-game validation of the release build is still required.

Game updates may change code signatures or menu bytecode. Incompatible features are skipped when possible; required signatures must validate before hooks are enabled. Cinematic detection uses the game's native cinematic state; it is not a universal detector for every scripted camera. Large offsets may affect composition or clipping.

## Credits and license

- The original **[Dynamic FOV FIX](https://www.nexusmods.com/godofwarragnarok/mods/18)** by **tHEfIREMAN18287** provided the starting point for identifying the FOV setter.
- [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu.
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) by ThirteenAG.
- Developed with AI assistance using OpenAI's GPT-6.2 (Sol). Project direction, requirements, and in-game testing were provided by the maintainer.

[GPL-3.0-only](LICENSE). See [third-party notices](THIRD_PARTY_NOTICES.md). Each binary release includes a matching corresponding-source archive and SHA-256 checksums.

Independent community project; not affiliated with Santa Monica Studio, Jetpack Interactive or Sony Interactive Entertainment. No game executable, game assets, complete game scripts, or third-party mod binaries are included.
