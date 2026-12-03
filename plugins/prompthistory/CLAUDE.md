# Prompt History for Kate: notes for AI assistants

Kate plugin (C++, Qt 6, KF6) showing Claude Code prompts with the first line of each answer.
Port of the JetBrains plugin
[prompt-history-for-claude-code](https://github.com/michalcampr/prompt-history-for-claude-code);
keep parser behaviour in sync with it.

## Build and test

```bash
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build && ctest --test-dir build --output-on-failure
```

Needs `cmake ninja-build qt6-base-dev extra-cmake-modules libkf6texteditor-dev
libkf6coreaddons-dev`. Binaries land in `build/bin/`, the plugin in `build/bin/kf6/ktexteditor/`.
`-DBUILD_PLUGIN=OFF` builds the rest without KF6; without ECM's `KDECMakeSettings` the binaries
then land directly in `build/`.

Try the plugin without installing: `QT_PLUGIN_PATH=$PWD/build/bin kate -n`, then enable it in
Settings → Plugins. `cmake --install build` puts it under `~/.local/lib/<arch>/plugins/`, which
Kate finds only with that directory in `QT_PLUGIN_PATH`.

Release: `./release.sh X.Y.Z` (`--dry-run` builds and checks the package, publishes nothing).
It needs a clean `main` equal to `origin/main` and a version higher than the one in `project()`,
or `apt` would not upgrade. It bumps `VERSION`, builds with prefix `/usr` into `build-deb/`
(KDEInstallDirs then targets Qt's plugin dir, so Kate needs no `QT_PLUGIN_PATH`), runs the tests,
checks the `.deb`, then commits, tags, pushes and creates the GitHub release with the `.deb`.
Any exit before the commit (failure, Ctrl+C) restores `VERSION`; when push or `gh` fails after
it, the script prints the commands that finish or undo the release.

The package installs only the plugin; dependencies come from `dpkg-shlibdeps`. It is tied to
the Qt and KF6 of the build machine: Qt refuses a plugin built against a newer Qt.

Write the failing test first. Tests run headless (`QT_QPA_PLATFORM=offscreen`, set by ctest).
Most parser bugs were found only on real data: after a parsing change, also run
`build/bin/prompthistory-dump --all` (counts and suspicious prompts over every transcript) and
`build/bin/prompthistory-dump <project path>` (one project as text).

## Architecture

| File | Role |
|---|---|
| `src/core/sessionparser.*` | One transcript, fed line by line; produces `Session` with `Turn`s. QtCore only. |
| `src/core/transcriptstore.*` | Project dir `<config>/projects/<slug>/`; incremental reads (offset per file, unfinished last line waits); top 30 sessions **with prompts**, by mtime. |
| `src/ui/historytree.*` | `QTreeWidget` session → prompt → answer, updated in place. No KF6, tested offscreen. |
| `src/plugin/prompthistoryplugin.*` | Kate glue: tool view, project dir from the Projects plugin, polling. Not unit tested. |
| `tools/prompthistory-dump.cpp` | Developer CLI over real transcripts; not installed. |

The window's project is the `projectBaseDir` property of Kate's `kateprojectplugin` view; without
an open project the panel shows nothing. Default view: the most recently active session of that
project (one Kate window per worktree, so usually the running Claude); `All Sessions` lists all.

The first `refresh()` of a busy project reads megabytes of JSONL (~250 ms), so the plugin runs it
through `QtConcurrent`, one refresh at a time; the worker keeps its own `shared_ptr` to the store.

`include(KDECMakeSettings)` must stay: without it `kcoreaddons_add_plugin` fails on a missing
library output dir, and ECM must come before `find_package(Qt6)`, see `CMakeLists.txt`.

moc skips a test class whose file has a raw string literal with unbalanced braces
(`R"({"content":")"`), and the build then fails on a missing vtable. Use escaped strings there.

## Transcript format

Undocumented, can change with any Claude Code release.

- A prompt typed while Claude works is not a `user` entry but `attachment` with
  `attachment.type == "queued_command"`; only `origin.kind == "human"` is the user.
- Pasted text arrives wrapped in `<pasted_content …>…</pasted_content …>` and must be
  unwrapped before the "starts with `<` = system message" rule.
- SDK sessions (`entrypoint` `sdk-*`, `promptSource: "sdk"`) are automation, not the user.
- `model: "<synthetic>"` assistant messages ("No response requested.") must not overwrite
  the real answer; `isApiErrorMessage` ones should.
- A line may be valid JSON with unexpected shapes (`"message": null`); one bad line must
  never stop reading the file or duplicate turns. Log once per session, not per line.
- The project slug is the path with every non-alphanumeric character replaced by `-`.

## Conventions

- No absolute user paths in tracked files; resolve `$HOME` / `CLAUDE_CONFIG_DIR` at runtime.
- Comments and user-visible strings in English.
