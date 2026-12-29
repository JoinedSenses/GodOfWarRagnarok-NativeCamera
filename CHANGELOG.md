# Changelog

## Unreleased

- Renamed the camera's Vertical Offset setting consistently in the menu,
  code and documentation. The preference key is now `VerticalOffset`.
- Camera ranges, defaults and behavior are unchanged.

## 3.0.0 (standalone candidate)

- Standalone camera mod distributed as a single NativeCamera.asi.
- Four camera sliders, cutscene toggle, main-menu guard, native
  reset actions, signature checks, and deferred preference saving.
- Fixed camera menu placement and concise diagnostic logging.
- Independent preferences file at GoWRNativeCamera/NativeCamera.ini.
- Automated GitHub release builds and matching GPL corresponding source.

Offline reference and regression tests passed. Windows build and live game
testing are required before tagging a stable release.
