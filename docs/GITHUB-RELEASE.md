# Cutting a release

**The model:** a release is a pushed git tag `X.Y.Z` (bare semver, no `v` prefix), never moved once pushed. The programs it offers are not built for
it: [`CI`](../.github/workflows/ci.yml) packs them on every run, and the release takes those of the run on the tagged commit, so what is published is what was tested.

Pushing the tag starts the [`Release`](../.github/workflows/release.yml) workflow:

1. a check that the tag equals the `VERSION` in `CMakeLists.txt`, and that `docs/CHANGELOG.md` has a section for it;
2. a check that the tagged commit is on `main` and that CI passed on it: it waits for that run to end, and fails if the run does;
3. a GitHub Release with that section as its notes and four packages, each for `windows-x64` (built with MSVC) and `linux-x64`:
   `glbsketch-viewer` (on Linux static, for any distribution) and `glbsketch-window` (on Linux for glibc 2.38 or newer).

GitHub keeps the packages of a CI run for 90 days: to release an older commit, re-run its CI run first (**Re-run all jobs**).

## 0. Pre-flight

- `VERSION` in `CMakeLists.txt` is the one you are releasing.
- `docs/CHANGELOG.md` has `## [X.Y.Z] — date` with what a user notices.
- glbsketch is pinned to a published version.
- Everything is on `main`. CI may still be running there: the release waits for it.

## 1. Dry run (recommended)

GitHub → **Actions** → **Release** → **Run workflow** on `main`. It does everything except publish. A red run costs nothing; a
red tag points at a commit that is no release.

## 2. Publish

```bash
git checkout main
git pull
git tag -a 0.1.0 -m "glbsketch-viewer 0.1.0"
git push origin 0.1.0
```

## 3. Verify

- **Actions** → the Release run is green, and **Releases** has the version with its notes and all four packages.
- The program from the package for your system tells its version with `--version`, and an assistant can use it.
- The window opens from its package, and its title tells the version.

## Rollback

A tag somebody already fetched cannot be taken back: fix it and publish the next patch version. Delete a tag only if it was pushed by
mistake minutes ago, and delete its Release on GitHub too:

```bash
git tag -d 0.1.0
git push origin :refs/tags/0.1.0
```
