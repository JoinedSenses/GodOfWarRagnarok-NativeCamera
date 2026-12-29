# Changelog

- GitHub releases now publish only when a new stable version tag is pushed.
  Main-branch commits still build and test without creating pre-releases.

- Fixed negative-zero slider displays and floating-point precision artifacts
  in saved preferences. Previously saved valid values are retained and
  normalized on the next preferences save.

- Fixed camera distortion in the weapons, armor, skills, and map menu by
  bypassing camera overrides while the game's native pause-menu flag is active.
  Gameplay settings resume automatically when the menu closes.

- Renamed the camera's Vertical Offset setting consistently in the menu,
  code and documentation. The preference key is now `VerticalOffset`.
- Camera ranges, defaults and behavior are unchanged.

- Standalone camera mod distributed as a single NativeCamera.asi.
- Four camera sliders, cutscene toggle, main-menu guard, native
  reset actions, signature checks, and deferred preference saving.
- Fixed camera menu placement and concise diagnostic logging.
- Independent preferences file at GoWRNativeCamera/NativeCamera.ini.
- Automated GitHub release builds and matching GPL corresponding source.

Offline reference and regression tests passed. Windows build and live game
testing are required before tagging a stable release.
