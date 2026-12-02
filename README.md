# Prompt History for Claude Code (Kate)

A [Kate](https://kate-editor.org) plugin that adds a **Prompt History** tool view: your prompts to
[Claude Code](https://claude.com/claude-code) in the current project, each with the first line of
Claude's final answer.

```
▾ Fix login redirect                     14:20 · 3 · /inc
  ▾ 14:02  /plan-lite fix the redirect after login
      Plan written to TODO.md, 4 acceptance criteria
  ▾ 14:11  /inc
      Added a failing test and the fix, suite is green
  ▾ 14:20  why does the old session cookie survive?
      The cookie is set on the parent domain, so …
```

A port of the JetBrains plugin
[Prompt History for Claude Code](https://github.com/michalcampr/prompt-history-for-claude-code).

> Unofficial. Not affiliated with or endorsed by Anthropic. A personal tool shared as is:
> it reads undocumented files written by Claude Code, which may change at any time.

## Why

With several Claude Code sessions running at once, one per worktree, coming back to a window
means asking *what have I asked here so far, and what did Claude do about it?* Scrolling the
terminal back is slow, and `claude --resume` lists sessions but not what happened inside them.
The panel answers that with one line per prompt and one line per answer, and shows the last
slash command in the session row as the current phase of the task.

## What it shows

- **The most recently active session of the window's project.** With one Kate window per
  worktree, that is the Claude Code running in it.
- **All Sessions** (button on top): up to 30 sessions of the project, newest first.
- The session row ends with the last slash command (`/plan` → `/inc` → `/review` …), so the
  phase is visible even with the session collapsed.
- Slash commands and shell input (`! cmd`) are highlighted.
- Right-click: *Copy Prompt*, *Copy Resume Command* (`claude --resume <id>`).
- Noise is left out: system and meta messages, subagents, compaction summaries, agent
  notifications, local command output, `/clear`, `/exit`, interruptions, and automated
  sessions started through the SDK.

## Install

### Debian / Ubuntu package

Download the `.deb` from [Releases](https://github.com/michalcampr/kate-prompt-history/releases), then:

```bash
sudo apt install ./kate-prompt-history_*_amd64.deb
```

The package is built against the Qt and KDE Frameworks of one Ubuntu release. On another
release, build it yourself (below).

### From source

Requires Kate with KDE Frameworks 6 and Qt 6.6+. On Debian / Ubuntu:

```bash
sudo apt install cmake ninja-build qt6-base-dev extra-cmake-modules \
    libkf6texteditor-dev libkf6coreaddons-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build && ctest --test-dir build
sudo cmake --install build          # or: cd build && cpack  → .deb in build/
```

`CMAKE_INSTALL_PREFIX=/usr` puts the plugin into Qt's plugin directory, where Kate finds it.
Under any other prefix Kate sees it only with that directory in `QT_PLUGIN_PATH`.

### Upgrade

Install the newer `.deb` the same way; `apt` replaces the old version. Restart Kate.

```bash
dir=$(mktemp -d) && chmod 755 "$dir"     # apt reads the file as user _apt
gh release download -R michalcampr/kate-prompt-history -p '*.deb' -D "$dir"
sudo apt install "$dir"/kate-prompt-history_*_amd64.deb
```

The fresh directory matters: with older packages next to the new one, the glob could pick
an older version.

Maintainers publish a release with `./release.sh X.Y.Z`.

## Use

1. *Settings → Configure Kate → Plugins*: enable **Prompt History for Claude Code** and
   **Project Plugin**. Kate stores enabled plugins per session, so do this in every session.
2. Open the repository as a project: *File → Open Folder…*, or open any file inside it.
3. Start `claude` in the project root (for example in Kate's terminal panel). The panel
   refreshes every 3 seconds.

## How it works

Read-only; the plugin writes no files and needs no hooks.

- Transcripts: `~/.claude/projects/<slug>/<session>.jsonl`, where the slug is the project
  path with non-alphanumeric characters replaced by `-`. Only appended lines are read, off
  the GUI thread. `CLAUDE_CONFIG_DIR` is respected.
- The project is the base directory of Kate's Project plugin in that window.

## Limitations

- Only sessions started in the project root are found (the slug is derived from the
  project path).
- It does not follow the active terminal tab yet; the JetBrains plugin does.
- Project paths longer than 200 characters or containing characters outside the BMP (emoji)
  get a different slug in Claude Code, so their sessions are not found.
- After switching the colour scheme, highlighted rows keep the old colours until Kate restarts.
- Tested on Linux with Kate 25.12 and KDE Frameworks 6.24.

## License

[MIT](LICENSE)
