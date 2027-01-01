# glbsketch-viewer — notes for coding agents

A C++20 program that shows an AI assistant what a 3D scene (GLB) looks like, over MCP. The drawing is done by the library glbsketch, a repository
of its own. Default branch: `main`.

How to contribute — what a change must include, commit messages, the CHANGELOG — is in
[CONTRIBUTING.md](CONTRIBUTING.md). Read it before proposing a commit message or a CHANGELOG entry.

## Always
- stdout carries MCP messages and nothing else; anything to be told to a person goes to stderr (`docs/SPECIFICATION.md`, *The protocol*).
- It writes no file and opens no network. (`glbsketch-window` is a program of its own: `docs/SPECIFICATION.md`, *The window*.)
- Nothing is kept between requests: a client may mix those of several conversations.
- What draws or reads a scene is changed in glbsketch, not worked round here.
- Any change of `plugin/glbsketch_plugin.h` changes `GLBSKETCH_PLUGIN_EDGE`, once it is released.

## Where to look

| When you… | Read (`docs/`) |
|---|---|
| need the contract: what it does, what must not break | `SPECIFICATION.md` |
| write code | `CODING_STYLE_CPP.md` |
| change what an assistant is told, or a tool's arguments | `../mcp/tools.json`; a test holds the code against it |
| change what the window does, or its keys | `WINDOW.md`, for its users |
| plan work by its semver impact | `TODO.md` |
| build, test, try an unreleased glbsketch | `CHEATSHEET.md` |
| release | `GITHUB-RELEASE.md` |
| hit a known past bug | `ISSUES.md` |

## Build and test

Presets `msvc`, `mingw`, `linux-gcc` and `linux-asan`, and with the window `msvc-window` and `linux-window`; the commands are in `docs/CHEATSHEET.md`.
