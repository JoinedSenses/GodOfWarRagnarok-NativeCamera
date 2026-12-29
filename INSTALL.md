# Installation (Windows x64)

Download GoWR-NativeCamera-win64.zip from Releases, not the source archive.
Install the separate Win64 [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases) (compatible v10.1.1 or later) as `version.dll` next to `GoWR.exe`. If your existing loader works, do not replace it.

The game directory should contain:

```
God of War Ragnarok/
├── GoWR.exe
├── version.dll          # Ultimate ASI Loader, downloaded separately
├── version.ini          # merge supplied configuration into existing file
└── NativeCamera.asi     # only camera mod binary
```

The release's NativeCamera-docs directory is informational and can stay in
the game directory. The supplied loader configuration enables ASI loading
outside DllMain and disables loader debug logging and hot reload.
Do not replace an unrelated version.dll; if another mod already provides
an ASI loader, use its compatible configuration rather than a second loader.

Launch normally through Steam and open Graphics & Camera → Camera.
Adjust the desired settings, then leave the settings menu normally so the
game requests a preference save.

## Preferences

NativeCamera creates its own configuration at
`%LOCALAPPDATA%\GoWRNativeCamera\NativeCamera.ini` on first launch.
The game's native defaults are used until a camera setting is changed.
Changed values are saved on the game's native preference-save event and
restored on future launches.

To avoid conflicting hooks, disable other mods that alter the same camera
or settings-menu functionality before launching the game.

## Uninstall

Close the game and remove NativeCamera.asi and NativeCamera-docs.
Leave version.dll and version.ini if other mods use them. Optional:
remove the GoWRNativeCamera directory under LOCALAPPDATA to erase
preferences and logs. No game archive or executable is modified on disk.

## Troubleshooting

Check NativeCamera.log in the above preferences directory. If no extra
camera rows appear, verify the ASI loader first, then look for signature or
menu errors (the normal initialization log includes a successful menu-patch
message). Enable mod logging by setting DebugLog=1 under [General] and
relaunch. Disable competing camera/menu mods before testing.
