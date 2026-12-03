# Middle-Drag Carets (Kate)

A [Kate](https://kate-editor.org) plugin: drag with the **middle mouse button** (pressed wheel)
to put a caret on every line between the press and the mouse, like column selection in
JetBrains IDEs.

- **Drag up or down:** one caret per line, in the column under the mouse. A line too short
  for that column gets its caret at the line end. Then type, delete or move with the keyboard;
  every caret follows.
- **Drag sideways too:** that column is selected on every line.
- **Click without dragging:** unchanged, pastes the selection clipboard.

Kate's own way to the same result is block selection (`Ctrl+Shift+B`, then drag) followed by
`Alt+Shift+I`; this plugin does it in one gesture.

## Install

### Debian / Ubuntu package

Download the `.deb` from [Releases](https://github.com/michalcampr/kate-middle-drag-carets/releases), then:

```bash
dir=$(mktemp -d) && chmod 755 "$dir"     # apt reads the file as user _apt
gh release download -R michalcampr/kate-middle-drag-carets -p '*.deb' -D "$dir"
sudo apt install "$dir"/kate-middle-drag-carets_*_amd64.deb
```

The package is built against the Qt and KDE Frameworks of one Ubuntu release. On another
release, build it yourself (below). Upgrade the same way; restart Kate afterwards.

### From source

Requires Kate with KDE Frameworks 6 and Qt 6.6+. On Debian / Ubuntu:

```bash
sudo apt install cmake ninja-build qt6-base-dev extra-cmake-modules \
    libkf6texteditor-dev libkf6coreaddons-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build && ctest --test-dir build
sudo cmake --install build          # or: cd build && cpack  → .deb in build/
```

Then *Settings → Configure Kate → Plugins*: enable **Middle-Drag Carets**. Kate stores enabled
plugins per session, so do this in every session.

Maintainers publish a release with `./release.sh X.Y.Z`.

## Limitations

- With a sideways drag, a line that does not reach the selected column is left out:
  KTextEditor cannot mix selections with bare carets.
- Lines scrolled out of view during the drag are left out; the view does not scroll with the mouse.
- Tested on Linux with Kate 25.12 and KDE Frameworks 6.24.

## License

[MIT](LICENSE)
