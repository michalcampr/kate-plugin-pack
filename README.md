# Kate plugin pack

[Kate](https://kate-editor.org) plugins in one package:

- **[Git Auto Refresh](#git-auto-refresh)**: the Git panel refreshes itself when files in the
  working tree change.
- **[Middle-Drag Carets](#middle-drag-carets)**: drag with the middle mouse button to put a
  caret on every line.
- **[Prompt History for Claude Code](#prompt-history-for-claude-code)**: a tool view with your
  Claude Code prompts and the first line of each answer.
- **[Merge Request Button](#merge-request-button)**: the merge request of the current branch next
  to the branch in the status bar, one click to open it.

Each plugin is enabled separately in *Settings → Configure Kate → Plugins* and does nothing until
then. Kate stores enabled plugins per session, so enable them in every session.

## Install

### Debian / Ubuntu package

Download the `.deb` from [Releases](https://github.com/michalcampr/kate-plugin-pack/releases), then:

```bash
dir=$(mktemp -d) && chmod 755 "$dir"     # apt reads the file as user _apt
gh release download -R michalcampr/kate-plugin-pack -p '*.deb' -D "$dir"
sudo apt install "$dir"/kate-plugin-pack_*_amd64.deb
```

The fresh directory matters: with older packages next to the new one, the glob could pick an
older version. Upgrade the same way and restart Kate.

The package replaces the plugins' former separate packages (`kate-git-autorefresh`,
`kate-middle-drag-carets`, `kate-prompt-history`); apt removes them, and plugins enabled in
your sessions stay enabled.

It is built against the Qt and KDE Frameworks of one Ubuntu release. On another release, build
it yourself.

### From source

Requires Kate with KDE Frameworks 6 and Qt 6.6+, Linux. On Debian / Ubuntu:

```bash
sudo apt install cmake ninja-build qt6-base-dev extra-cmake-modules \
    libkf6texteditor-dev libkf6coreaddons-dev libkf6xmlgui-dev libkf6widgetsaddons-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build && ctest --test-dir build
sudo cmake --install build          # or: cd build && cpack  → .deb in build/
```

`CMAKE_INSTALL_PREFIX=/usr` puts the plugins into Qt's plugin directory, where Kate finds them.
Under any other prefix Kate sees them only with that directory in `QT_PLUGIN_PATH`.

Maintainers publish a release with `./release.sh X.Y.Z`.

## Git Auto Refresh

Kate already refreshes the Git panel when the git index changes (`git add`, commit, checkout)
and when you save in Kate. A file edited, created or deleted outside Kate, for example by a
terminal tool or another editor, shows up only after you press Refresh. This plugin presses it
for you.

- Watches only directories git cares about: those holding tracked files or untracked files
  that are not ignored. `vendor/`, `node_modules/` and other ignored trees cost nothing.
- A burst of changes (a build, a checkout, a formatter) is one refresh.
- Does nothing while the Git panel is hidden; Kate refreshes it when you show it.
- Follows the active project, git worktrees included.

Needs Kate's **Project Plugin** enabled too; it owns the Git panel.

### How it works

The plugin talks to Kate's project plugin only through what that plugin publishes: the
`projectBaseDir` property, the `projectMapChanged` signal and the `vcs_status_refresh` action
behind the panel's Refresh button. If a Kate release renames them, the plugin stops refreshing
and nothing else breaks.

Debug output: `QT_LOGGING_RULES="kate.gitautorefresh.debug=true" kate -b`.

### Limitations

- One inotify watch per directory. A huge tree can run out of
  `fs.inotify.max_user_watches`; the plugin then warns once and watches what it could.

## Middle-Drag Carets

Drag with the **middle mouse button** (pressed wheel) to put a caret on every line between the
press and the mouse, like column selection in JetBrains IDEs.

- **Drag up or down:** one caret per line, in the column under the mouse. A line too short
  for that column gets its caret at the line end. Then type, delete or move with the keyboard;
  every caret follows.
- **Drag sideways too:** that column is selected on every line.
- **Click without dragging:** unchanged, pastes the selection clipboard.

Kate's own way to the same result is block selection (`Ctrl+Shift+B`, then drag) followed by
`Alt+Shift+I`; this plugin does it in one gesture.

### Limitations

- With a sideways drag, a line that does not reach the selected column is left out:
  KTextEditor cannot mix selections with bare carets.
- Lines scrolled out of view during the drag are left out; the view does not scroll with the mouse.

## Prompt History for Claude Code

A **Prompt History** tool view: your prompts to [Claude Code](https://claude.com/claude-code)
in the current project, each with the first line of Claude's final answer.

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

### Why

With several Claude Code sessions running at once, one per worktree, coming back to a window
means asking *what have I asked here so far, and what did Claude do about it?* Scrolling the
terminal back is slow, and `claude --resume` lists sessions but not what happened inside them.
The panel answers that with one line per prompt and one line per answer, and shows the last
slash command in the session row as the current phase of the task.

### What it shows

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

### Use

1. Enable **Prompt History for Claude Code** and **Project Plugin**.
2. Open the repository as a project: *File → Open Folder…*, or open any file inside it.
3. Start `claude` in the project root (for example in Kate's terminal panel). The panel
   refreshes every 3 seconds.

### How it works

Read-only; the plugin writes no files and needs no hooks.

- Transcripts: `~/.claude/projects/<slug>/<session>.jsonl`, where the slug is the project
  path with non-alphanumeric characters replaced by `-`. Only appended lines are read, off
  the GUI thread. `CLAUDE_CONFIG_DIR` is respected.
- The project is the base directory of Kate's Project plugin in that window.

### Limitations

- Only sessions started in the project root are found (the slug is derived from the
  project path).
- It does not follow the active terminal tab yet; the JetBrains plugin does.
- Project paths longer than 200 characters or containing characters outside the BMP (emoji)
  get a different slug in Claude Code, so their sessions are not found.
- After switching the colour scheme, highlighted rows keep the old colours until Kate restarts.

## Merge Request Button

Kate shows the current branch in the status bar. This plugin puts the branch's merge request
(GitLab) or pull request (GitHub) right next to it: `!123` or `#123`. Click opens it in the browser.

- An open MR is shown in normal colour, its title in the tooltip.
- Without an open one, the last merged or closed MR is shown greyed out, with its state in the
  tooltip: the branch is done.
- No MR, a detached HEAD or the repository's default branch: no button.
- MRs from other people's forks are left out; with a fork of your own, the MR of the branch you
  push there is shown.
- The number is asked for when you switch documents, when the branch changes, and when the Kate
  window gets focus (at most once a minute per branch), so an MR created in the browser shows up.
- In a linked git worktree Kate's own branch button misses a branch switch made outside Kate;
  this plugin makes it look again.

It asks [`gh`](https://cli.github.com) for repositories whose `origin` is on `github.com` and
[`glab`](https://gitlab.com/gitlab-org/cli) for everything else, self-hosted GitLab included.
Install and log in to the one you need (`gh auth login`, `glab auth login`); the plugin has no
settings and stores no tokens. When the tool is missing or fails, the button stays hidden.

Debug output: `QT_LOGGING_RULES="kate.mrbutton.debug=true" kate -b`.

### Limitations

- GitHub Enterprise, Gitea and Bitbucket are not supported.
- Kate installed as a Flatpak cannot run `gh`/`glab` from the host.

## Tested on

Linux with Kate 25.12 and KDE Frameworks 6.24.

## License

[MIT](LICENSE)
