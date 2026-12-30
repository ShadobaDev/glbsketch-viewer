# Cutting a release

**The model:** a release is a pushed git tag `X.Y.Z` (bare semver, no `v` prefix), never moved once pushed, and a GitHub Release with that version's
section of the changelog as its notes. There is no workflow for it yet, so it is made by hand.

## 0. Pre-flight

- `VERSION` in `CMakeLists.txt` is the one you are releasing.
- `docs/CHANGELOG.md` has `## [X.Y.Z] — YYYY-MM-DD` with what a user notices.
- The tests pass on every preset of [CHEATSHEET.md](CHEATSHEET.md), from an empty `build/`.
- glbsketch is pinned to a published version.

## 1. Publish

```bash
git checkout main
git pull
git tag -a 0.1.0 -m "glbsketch-viewer 0.1.0"
git push origin 0.1.0
```

On GitHub: **Releases** → **Draft a new release** → the tag, with the changelog's section as its notes.

## 2. Verify

A fresh clone of the tag configures, builds and passes its tests.

## Rollback

A tag somebody already fetched cannot be taken back: fix it and publish the next patch version. Delete a tag only if it was pushed by
mistake minutes ago, and delete its Release on GitHub too.
