# Contributing

Thank you for your interest in contributing to glbsketch-viewer!

## Before you start

Read [docs/SPECIFICATION.md](docs/SPECIFICATION.md) (the contract) and the coding style in `docs/`.
glbsketch-viewer is maintained by one person: open an issue to discuss anything significant before writing it.

## Licensing of contributions

Contributions are accepted under the same licence as the project, the [GNU General Public License v3.0](LICENSE). There is no
contributor agreement to sign.

## Submitting a pull request

1. Fork the repository and create a branch from `main`.
2. Make your changes; the build and the tests must pass (see [docs/CHEATSHEET.md](docs/CHEATSHEET.md)).
3. Open a pull request saying what changed and why, and how you verified it.

Everything in the repository — code, comments, documentation, commit messages — is in English.

## What a change includes

A change is complete when, in the same pull request, its Doxygen comments match it, the specification
describes it, its tests cover it, and `docs/CHANGELOG.md` has its entry if a user of a release would
notice it.

## Commit messages

- Subject: `type(scope): summary`, the scope always given — `feat(tools): …`, `fix(mcp): …`, `docs(readme): …`.
- The body says what changed in behaviour or architecture, and why. A comment brought in line with the
  code is not a change, and tests are part of the change they cover: mention them only when the
  commit is about tests.

## The CHANGELOG

It lists what changed for a user between two **published** releases.

- One bullet per change. The title is often enough; add one or two sentences only when it is not.
- A fix may take up to three sentences — how it was, what changed, how it is now — when it needs them.
- Never list a fix for a bug that no published release had.
- One feature serving several scenarios is one bullet.
- No rationale and no options considered: those belong in `docs/`.
- No file names, internal functions, tests or CI unless a user sees or must act on them.
- Breaking changes come first, each with what the user must change.

## Documentation

The specification describes the current state. History lives only in the CHANGELOG, and only relative
to published releases: something that never shipped has no "used to".

## AI-assisted contributions

Contributions written with an AI assistant are welcome; the author answers for every line. Commits
made with one say so in a `Co-Authored-By` trailer. [CLAUDE.md](CLAUDE.md) gives an agent the map
of this repository.
