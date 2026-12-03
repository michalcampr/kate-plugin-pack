# Git Auto Refresh (Kate)

A [Kate](https://kate-editor.org) plugin: the **Git panel refreshes itself** when files in the
working tree change, for example when a terminal tool or another editor writes them.

Kate already refreshes the panel when the git index changes (`git add`, commit, checkout) and
when you save in Kate. A file edited, created or deleted outside Kate shows up only after you
press Refresh. This plugin presses it for you.

- Watches only directories git cares about: those holding tracked files or untracked files
  that are not ignored. `vendor/`, `node_modules/` and other ignored trees cost nothing.
- A burst of changes (a build, a checkout, a formatter) is one refresh.
- Does nothing while the Git panel is hidden; Kate refreshes it when you show it.
- Follows the active project, git worktrees included.

## Install

### Debian / Ubuntu package

Download the `.deb` from [Releases](https://github.com/michalcampr/kate-git-autorefresh/releases), then:

```bash
dir=$(mktemp -d) && chmod 755 "$dir"     # apt reads the file as user _apt
gh release download -R michalcampr/kate-git-autorefresh -p '*.deb' -D "$dir"
sudo apt install "$dir"/kate-git-autorefresh_*_amd64.deb
```

The package is built against the Qt and KDE Frameworks of one Ubuntu release. On another
release, build it yourself (below). Upgrade the same way; restart Kate afterwards.

### From source

Requires Kate with KDE Frameworks 6 and Qt 6.6+, Linux (inotify). On Debian / Ubuntu:

```bash
sudo apt install cmake ninja-build qt6-base-dev extra-cmake-modules \
    libkf6texteditor-dev libkf6coreaddons-dev libkf6xmlgui-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build && ctest --test-dir build
sudo cmake --install build          # or: cd build && cpack  → .deb in build/
```

Then *Settings → Configure Kate → Plugins*: enable **Git Auto Refresh** (and **Project
Plugin**, which owns the Git panel). Kate stores enabled plugins per session, so do this in
every session.

Maintainers publish a release with `./release.sh X.Y.Z`.

## How it works

The plugin talks to Kate's project plugin only through what that plugin publishes: the
`projectBaseDir` property, the `projectMapChanged` signal and the `vcs_status_refresh` action
behind the panel's Refresh button. If a Kate release renames them, the plugin stops refreshing
and nothing else breaks.

Debug output: `QT_LOGGING_RULES="kate.gitautorefresh.debug=true" kate -b`.

## Limitations

- One inotify watch per directory. A huge tree can run out of
  `fs.inotify.max_user_watches`; the plugin then warns once and watches what it could.
- Tested on Linux with Kate 25.12 and KDE Frameworks 6.24.

## License

[MIT](LICENSE)
