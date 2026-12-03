# Git Auto Refresh for Kate: notes for AI assistants

Kate plugin (C++, Qt 6, KF6): refreshes Kate's Git panel when the working tree changes.

## Build and test

```bash
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build && ctest --test-dir build --output-on-failure
```

Needs `cmake ninja-build qt6-base-dev extra-cmake-modules libkf6texteditor-dev
libkf6coreaddons-dev libkf6xmlgui-dev`. The plugin lands in `build/bin/kf6/ktexteditor/`.

Write the failing test first. `WorktreeWatcher` tests run against a throwaway git repository
in a temp dir and wait for real inotify events.

Try it in Kate without touching the real config:

```bash
T=$(mktemp -d)
QT_FORCE_STDERR_LOGGING=1 QT_LOGGING_RULES="kate.gitautorefresh.debug=true" \
XDG_CONFIG_HOME=$T/config XDG_DATA_HOME=$T/data QT_PLUGIN_PATH=$PWD/build/bin \
kate -b -n -s test /path/to/repo
```

`-b` matters: without it Kate detaches and drops stderr. Kate restores a session with the Git
panel hidden, so open it by hand; while it is hidden the log says `Git panel hidden`.

Release: `./release.sh X.Y.Z` (`--dry-run` builds and checks the package, publishes nothing).

## Architecture

| File | Role |
|---|---|
| `src/worktreewatcher.*` | inotify on every directory `git ls-files --cached --others --exclude-standard` touches, plus new directories as they appear (unless `git check-ignore` says no). Debounced `changed()`. No Kate dependency. |
| `src/gitautorefreshplugin.cpp` | Kate glue, one object per window: root from the project plugin's `projectBaseDir`, refresh by triggering its `vcs_status_refresh` action, only while a `GitWidget` is visible. |

Kate's project plugin has no public header. Everything goes through its Qt meta-object and its
action collection, so a renamed property, signal or action silences the plugin instead of
crashing Kate. Check those three names against Kate's `addons/project/` when Kate updates.

`.git` is not watched: Kate already refreshes the panel when the index file changes.
The rescan only adds watches; `git ls-files` does not list empty directories, so removing
unlisted ones would drop a directory a file is about to land in.

## Conventions

- No absolute user paths in tracked files.
- Comments and user-visible strings in English.
