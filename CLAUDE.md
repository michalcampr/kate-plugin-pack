# Kate plugin pack: notes for AI assistants

Kate plugins (C++, Qt 6, KF6) built, tested and released as one package. Each plugin lives in
`plugins/<id>/` with its own `CMakeLists.txt` (targets and tests only); the root
`CMakeLists.txt` holds the project, version, dependencies and CPack.

## Build and test

```bash
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build && ctest --test-dir build --output-on-failure
```

`cmake --install build` with that prefix puts the plugins under `~/.local/lib/<arch>/plugins/`,
which Kate finds only with that directory in `QT_PLUGIN_PATH`; to try a plugin, use the build
dir directly (below).

Needs `cmake ninja-build qt6-base-dev extra-cmake-modules libkf6texteditor-dev
libkf6coreaddons-dev libkf6xmlgui-dev libkf6widgetsaddons-dev`. Binaries land in `build/bin/`, the plugins in
`build/bin/kf6/ktexteditor/`. ctest also runs ECM's `appstreamtest`.

`-DBUILD_PLUGINS=OFF` builds only what needs no KF6 (`worktreewatcher`, prompt history's core,
UI and dump tool, the merge request button's core and UI) with their tests; without ECM's `KDECMakeSettings` each binary then lands in
its plugin's build dir, e.g. `build/plugins/prompthistory/prompthistory-dump`.

Write the failing test first. Widget tests run headless (`QT_QPA_PLATFORM=offscreen`, set by
ctest).

Try a plugin in Kate without touching the real config:

```bash
T=$(mktemp -d)
QT_FORCE_STDERR_LOGGING=1 QT_LOGGING_RULES="kate.gitautorefresh.debug=true" \
XDG_CONFIG_HOME=$T/config XDG_DATA_HOME=$T/data QT_PLUGIN_PATH=$PWD/build/bin \
kate -b -n -s test /path/to/repo
```

`-b` matters: without it Kate detaches and drops stderr. Enable the plugin in Settings →
Plugins of that session.

`include(KDECMakeSettings)` must stay: without it `kcoreaddons_add_plugin` fails on a missing
library output dir. ECM must come before `find_package(Qt6)`, see `CMakeLists.txt`.

moc skips a test class whose file has a raw string literal with unbalanced braces
(`R"({"content":")"`), and the build then fails on a missing vtable. Use escaped strings there.

## Release

`./release.sh X.Y.Z` (`--dry-run` builds and checks the package, publishes nothing). It needs a
clean `main` equal to `origin/main` and a version higher than the one in `project()`, or `apt`
would not upgrade. It bumps `VERSION`, builds with prefix `/usr` into `build-deb/`
(KDEInstallDirs then targets Qt's plugin dir, so Kate needs no `QT_PLUGIN_PATH`), runs the tests,
checks that every plugin's `.so` is in the `.deb` and that it replaces the former separate
packages, then commits, tags, pushes and creates the GitHub release with the `.deb`. Any exit
before the commit (failure, Ctrl+C) restores `VERSION`; when push or `gh` fails after it, the
script prints the commands that finish or undo the release.

A new plugin goes into the `plugins` list in `release.sh` as well as into `CMakeLists.txt`.

The package installs only the plugins; dependencies come from `dpkg-shlibdeps`. It is tied to
the Qt and KF6 of the build machine: Qt refuses a plugin built against a newer Qt.

Plugin ids and `.so` names must not change: Kate stores enabled plugins by id per session, and
a rename silently disables the plugin for every user.

## On a Kate upgrade, recheck

Kate's project plugin has no public header. The plugins reach it only by name, so a renamed
name silences a plugin instead of crashing Kate. Check these against Kate's `addons/project/`:

- `projectBaseDir` property of the `kateprojectplugin` view (Git Auto Refresh, Prompt History,
  Merge Request Button)
- `projectMapChanged` signal of that view (Git Auto Refresh; Prompt History polls instead)
- `vcs_status_refresh` action and the `GitWidget` class name (Git Auto Refresh)
- `insertWidgetInStatusbar(QWidget*)` slot of the main window (`apps/lib/katemainwindow.h`) and
  the `checkout_branch` action behind the branch button (Merge Request Button)
- `KateProjectView::checkAndRefreshGit()` still watching only `<checkout>/.git/HEAD`: while it
  does, the Merge Request Button emits `viewChanged` when `HEAD` outside `.git` changes, so Kate's
  branch button notices a checkout in a linked worktree. Once Kate watches the right file, drop
  `nudgeBranchButton()`.

## Git Auto Refresh (`plugins/gitautorefresh/`)

| File | Role |
|---|---|
| `src/worktreewatcher.*` | inotify on every directory `git ls-files --cached --others --exclude-standard` touches, plus new directories as they appear (unless `git check-ignore` says no). Debounced `changed()`. No Kate dependency. |
| `src/gitautorefreshplugin.cpp` | Kate glue, one object per window: root from the project plugin's `projectBaseDir`, refresh by triggering its `vcs_status_refresh` action, only while a `GitWidget` is visible. |

`WorktreeWatcher` tests run against a throwaway git repository in a temp dir and wait for real
inotify events. Kate restores a session with the Git panel hidden, so open it by hand when
trying the plugin; while it is hidden the log says `Git panel hidden`.

`.git` is not watched: Kate already refreshes the panel when the index file changes.
The rescan only adds watches; `git ls-files` does not list empty directories, so removing
unlisted ones would drop a directory a file is about to land in.

## Middle-Drag Carets (`plugins/middledragcarets/`)

| File | Role |
|---|---|
| `src/middledrag.*` | Event filter on one view's inner widget (`view->focusProxy()`, where mouse events go). Holds back a middle press; a drag sets carets or column selections, a plain click is replayed to the editor. |
| `src/middledragplugin.*` | Kate glue: one object per window attaches a filter to every view and deletes them all when the plugin is disabled, so no filter outlives the plugin library. |

Tests drive a real `KTextEditor::View` headless with `QTest` mouse events.

Positions go through `View::coordinatesToCursor()` per line, so tabs and short lines map the
mouse column correctly. `View::setSelections()` drops empty ranges, hence no bare carets next
to selections.

## Prompt History (`plugins/prompthistory/`)

Port of the JetBrains plugin
[prompt-history-for-claude-code](https://github.com/michalcampr/prompt-history-for-claude-code);
keep parser behaviour in sync with it.

| File | Role |
|---|---|
| `src/core/sessionparser.*` | One transcript, fed line by line; produces `Session` with `Turn`s. QtCore only. |
| `src/core/transcriptstore.*` | Project dir `<config>/projects/<slug>/`; incremental reads (offset per file, unfinished last line waits); top 30 sessions **with prompts**, by mtime. |
| `src/ui/historytree.*` | `QTreeWidget` session → prompt → answer, updated in place. No KF6, tested offscreen. |
| `src/plugin/prompthistoryplugin.*` | Kate glue: tool view, project dir from the Projects plugin, polling. Not unit tested. |
| `tools/prompthistory-dump.cpp` | Developer CLI over real transcripts; not installed. |

Most parser bugs were found only on real data: after a parsing change, also run
`build/bin/prompthistory-dump --all` (counts and suspicious prompts over every transcript) and
`build/bin/prompthistory-dump <project path>` (one project as text).

The window's project is the `projectBaseDir` property of Kate's `kateprojectplugin` view; without
an open project the panel shows nothing. Default view: the most recently active session of that
project (one Kate window per worktree, so usually the running Claude); `All Sessions` lists all.

The first `refresh()` of a busy project reads megabytes of JSONL (~250 ms), so the plugin runs it
through `QtConcurrent`, one refresh at a time; the worker keeps its own `shared_ptr` to the store.

### Transcript format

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

## Merge Request Button (`plugins/mrbutton/`)

| File | Role |
|---|---|
| `src/remote.*` | Remote URL (scp, ssh, https) → host and path; `github.com*` and `ssh.github.com` → `gh`, anything else → `glab`. |
| `src/mrpick.*` | CLI JSON → one MR: the open one updated last, else the finished one updated last; drops MRs from other people's forks. |
| `src/mrresolver.*` | Blocking: git (branch, upstream name, default branch, push remote) and `gh`/`glab` for a directory. Run off the GUI thread. |
| `src/mrbutton.*` | The `QToolButton`: `!123`/`#123`, grey when merged/closed, opens the URL. |
| `src/mrbuttonplugin.cpp` | Kate glue, one object per window: triggers (view change with 1 s debounce, `HEAD` file, window activation at most once a minute per branch), one `QtConcurrent` request at a time (a trigger during one discards its result and asks again), placement next to the branch button. |

Resolver tests put fake `gh`/`glab` shell scripts on the `PATH` of `ResolverOptions::env`;
the resolver looks programs up in that `PATH` itself, because `QProcess` would use the plugin
process's own. That `PATH` holds only the fakes and links to `git`, `cat` and `sleep`, and `HOME`
is a temp dir, so the developer's real `gh`/`glab` never answer. Git runs with
`GIT_CONFIG_GLOBAL=/dev/null`.

The queried branch is the upstream's name, unless the upstream is local or is the default branch
(a branch created from `origin/main` tracks `main`). Without `origin/HEAD`, `main` and `master`
count as default. Other people's forks are filtered against the remote the branch is pushed to.

The branch button is inserted by the project plugin only when a git project first becomes
active, possibly after this plugin's button; a `ChildAdded` filter on the widget both buttons are
inserted into moves this button right of it whenever that happens. Git replaces `HEAD` through a
rename, which drops a `QFileSystemWatcher` watch: the path is added again on every change.

The style decides which palette role an auto-raise tool button's text uses (Fusion `ButtonText`,
Breeze and Oxygen `WindowText`), so the grey of a finished MR sets both. Kate shows and hides
every status bar widget with the status bar, so `MrButton::setVisible()` only records that wish
and shows the button when there is also an MR.

## Conventions

- No absolute user paths in tracked files; resolve `$HOME` / `CLAUDE_CONFIG_DIR` at runtime.
- Comments and user-visible strings in English.
