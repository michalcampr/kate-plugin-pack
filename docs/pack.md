# Kate plugin pack: design

## Intent

One repository and one Debian package for all of the author's Kate plugins. The plugins share
the build, the packaging and the release script; keeping each in its own repository meant every
fix to that skeleton was made once per plugin.

Each plugin stays independent inside Kate: it has its own entry in Kate's plugin settings and
does nothing until enabled there, so installing the whole pack forces nothing on the user.

## Layout

```
CMakeLists.txt          project, version, ECM/Qt/KF6, CPack, add_subdirectory per plugin
release.sh              one release for the pack
README.md               what the pack is, install, one section per plugin
CLAUDE.md               build/test, conventions, Kate internals each plugin relies on
docs/                   design documents
plugins/
  gitautorefresh/       src/ tests/ CMakeLists.txt
  middledragcarets/     src/ tests/ CMakeLists.txt
  prompthistory/        src/ tests/ tools/ CMakeLists.txt
```

Plugin ids, `.so` names, library and test target names stay as they are, so a Kate session that
had a plugin enabled keeps it enabled after the switch.

## Build

- Top level: `project(kate-plugin-pack VERSION ...)` (`release.sh` bumps it), ECM, Qt 6.6,
  KF6 found once with the union of components; each plugin's `CMakeLists.txt` only declares its targets and tests.
- `BUILD_PLUGINS` (default ON), the pack-wide successor of prompt-history's `BUILD_PLUGIN`: OFF
  builds only the Kate-free libraries, tools and their tests.
- `prompthistory-dump` keeps being built and not installed.
- Tests that need a display keep `QT_QPA_PLATFORM=offscreen`.

## Package

- Name `kate-plugin-pack`, first release 0.2.0, MIT, `Depends: kate, git`.
- `Conflicts`, `Replaces` and `Provides` the three old packages (`kate-git-autorefresh`,
  `kate-middle-drag-carets`, `kate-prompt-history`): the `.so` files keep their paths, and apt
  removes the old packages when the pack is installed.
- `release.sh` checks that every plugin's `.so` is in the package and that it replaces the
  former packages.

## History and the former repositories

- Each former repository's history is kept: it was imported with `git subtree add
  --prefix=plugins/<id>` (no squash). Their tags were not carried over; they would collide
  (`v0.1.0` three times).
- The former repositories are archived on GitHub with a README pointing here; their releases
  and `.deb` files stay downloadable.

## Approaches considered

1. **One repository, one package** (chosen). One release, one version, shared build.
2. One repository, one package per plugin (CPack components): per-plugin install and versions,
   at the cost of a more complex build and release; little gain while a disabled plugin is inert.
3. Separate repositories: the former setup, with the skeleton maintained once per plugin.

## Non-goals

- Renaming plugins or changing their behaviour.
