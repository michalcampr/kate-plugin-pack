#!/usr/bin/env bash
# Builds, tests and publishes a new version as a GitHub release with the .deb attached.
#   ./release.sh 0.2.0            release
#   ./release.sh 0.2.0 --dry-run  build and test the package, commit and publish nothing
set -euo pipefail

cd "$(dirname "$0")"

die() { echo "release.sh: $*" >&2; exit 1; }

plugins=(gitautorefresh middledragcarets prompthistoryplugin mrbutton)
former_packages=(kate-git-autorefresh kate-middle-drag-carets kate-prompt-history)

usage="usage: ./release.sh X.Y.Z [--dry-run]"
dry_run=false
case $# in
    1) ;;
    2) [[ $2 == --dry-run ]] || die "$usage"; dry_run=true ;;
    *) die "$usage" ;;
esac
version=$1
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "$usage"

current=$(sed -n -E 's/^\s*VERSION ([0-9.]+)$/\1/p' CMakeLists.txt | head -1)
[[ -n $current ]] || die "no VERSION line in project() of CMakeLists.txt"
# apt installs a package over the old one only when its version is higher.
[[ $(printf '%s\n%s\n' "$current" "$version" | sort -V | tail -1) == "$version" && $version != "$current" ]] \
    || die "$version is not higher than the current $current"

if ! $dry_run; then
    [[ $(git branch --show-current) == main ]] || die "not on main"
    [[ -z $(git status --porcelain) ]] || die "working tree is not clean"
    git fetch --quiet origin
    [[ $(git rev-parse HEAD) == $(git rev-parse origin/main) ]] || die "main differs from origin/main"
    ! git rev-parse -q --verify "refs/tags/v$version" >/dev/null || die "tag v$version already exists"
    command -v gh >/dev/null || die "gh is not installed"
    gh auth status >/dev/null 2>&1 || die "gh is not logged in (gh auth login)"
fi

# Any exit before the release commit, including die and Ctrl+C, puts the old version back.
bumped=false
restore_version() {
    if $bumped; then
        sed -i -E "0,/^(\s*VERSION )[0-9.]+$/s//\1$current/" CMakeLists.txt
        bumped=false
    fi
}
trap restore_version EXIT
trap 'exit 130' INT TERM
sed -i -E "0,/^(\s*VERSION )[0-9.]+$/s//\1$version/" CMakeLists.txt
bumped=true

rm -rf build-deb
cmake -S . -B build-deb -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build-deb
ctest --test-dir build-deb --output-on-failure
cpack --config build-deb/CPackConfig.cmake -B build-deb/package

deb=build-deb/package/kate-plugin-pack_${version}_amd64.deb
[[ -f $deb ]] || die "package $deb was not built"
[[ $(dpkg-deb -f "$deb" Version) == "$version" ]] || die "package version does not match $version"
contents=$(dpkg-deb -c "$deb")
for plugin in "${plugins[@]}"; do
    grep -q "qt6/plugins/kf6/ktexteditor/$plugin.so$" <<<"$contents" \
        || die "plugin $plugin is not in Qt's plugin dir inside the package"
done
# Without Replaces, dpkg refuses to install over a former package that owns the same files.
replaces=$(dpkg-deb -f "$deb" Replaces)
for former in "${former_packages[@]}"; do
    grep -qw -- "$former" <<<"$replaces" || die "the package does not replace $former"
done

if $dry_run; then
    restore_version
    echo "dry run OK: $deb (CMakeLists.txt left at $current)"
    exit 0
fi

previous=$(git describe --tags --abbrev=0 2>/dev/null || true)
notes=build-deb/release-notes.md
if [[ -n $previous ]]; then
    git log --format='- %s' "$previous"..HEAD >"$notes"
else
    # Before the first tag, git log would list the imported history of the former repositories.
    echo "First release of the pack. It replaces the packages ${former_packages[*]}." >"$notes"
fi
[[ -s $notes ]] || echo "Release $version" >"$notes"

git commit -q -am "Release $version"
bumped=false
git tag -a "v$version" -m "Release $version"

create="gh release create v$version $deb --title v$version --notes-file $notes"
git push --quiet origin main "v$version" \
    || die "push failed; commit and tag v$version are only local. Finish with:
  git push origin main v$version && $create
or undo with:
  git tag -d v$version && git reset --hard HEAD~1"
$create || die "v$version is pushed but the GitHub release was not created. Finish with:
  $create"
echo "released v$version"
