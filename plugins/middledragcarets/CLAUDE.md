# Middle-Drag Carets for Kate: notes for AI assistants

Kate plugin (C++, Qt 6, KF6): middle-button drag puts a caret on every line.

## Build and test

```bash
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build && ctest --test-dir build --output-on-failure
```

Needs `cmake ninja-build qt6-base-dev extra-cmake-modules libkf6texteditor-dev
libkf6coreaddons-dev`. Binaries land in `build/bin/`, the plugin in `build/bin/kf6/ktexteditor/`.
Try it without installing: `QT_PLUGIN_PATH=$PWD/build/bin kate -n`, then enable it in Settings → Plugins.

Write the failing test first. Tests drive a real `KTextEditor::View` headless
(`QT_QPA_PLATFORM=offscreen`, set by ctest) with `QTest` mouse events.

Release: `./release.sh X.Y.Z` (`--dry-run` builds and checks the package, publishes nothing).
It needs a clean `main` equal to `origin/main` and a version higher than the one in `project()`.
Any exit before the release commit restores `VERSION`; when push or `gh` fails after it, the
script prints the commands that finish or undo the release.

## Architecture

| File | Role |
|---|---|
| `src/middledrag.*` | Event filter on one view's inner widget (`view->focusProxy()`, where mouse events go). Holds back a middle press; a drag sets carets or column selections, a plain click is replayed to the editor. |
| `src/middledragplugin.*` | Kate glue: one object per window attaches a filter to every view and deletes them all when the plugin is disabled, so no filter outlives the plugin library. |

Positions go through `View::coordinatesToCursor()` per line, so tabs and short lines map the
mouse column correctly. `View::setSelections()` drops empty ranges, hence no bare carets next
to selections.

`include(KDECMakeSettings)` must stay, and ECM must come before `find_package(Qt6)`, see
`CMakeLists.txt`.

## Conventions

- No absolute user paths in tracked files.
- Comments and user-visible strings in English.
