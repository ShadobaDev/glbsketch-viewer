# glbsketch-viewer

[![License: GPL v3](https://img.shields.io/badge/license-GPL--3.0-blue)](LICENSE)

> Shows an AI assistant what a 3D scene looks like, so that it can review what it has modelled.

An assistant that makes a scene in Blender, Sculta or a script of its own exports a GLB file and asks this program what it looks like: from eye
level, from above, from where a camera stands. The answer is a sketch, lines, and grey where things are close together, drawn by
[glbsketch](https://github.com/ShadobaDev/glbsketch) without a graphics card or a window. The assistant talks to it over MCP, the Model Context Protocol.

It is for judging shape, proportion and placement. Materials, textures and transparency are not drawn.

## Status

Young: it is before 1.0, and what a tool takes or answers may still change. It has four tools.

| Tool | Tells |
|---|---|
| `scene` | what is in a file: each thing's name, size and place |
| `check` | what goes through what, and what hangs in the air |
| `look` | what it looks like, from one side or from several on one sheet, and what is seen in the picture |
| `at` | what is at points of that picture, and how far |

## Getting it

Each [release](https://github.com/ShadobaDev/glbsketch-viewer/releases/latest) has it ready to run on Windows and Linux, x64. Unpack it anywhere: it is one file and needs nothing
installed. It is not signed, so Windows may warn of it when it is started by hand.

The package named `glbsketch-window` is for those who develop glbsketch: [a window](docs/WINDOW.md) that measures and compares its versions. An assistant does not need it.

## Building it

It needs CMake 3.25 and a C++20 compiler (MSVC 2022, GCC 13); CMake downloads the rest.

```bash
cmake --preset mingw          # or msvc, linux-gcc
cmake --build --preset mingw
```

## Giving it to an assistant

A client starts it with the word `mcp`. In Claude Code, for every folder you work in:

```bash
claude mcp add --scope user glbsketch-viewer -- /path/to/glbsketch-viewer mcp
```

## Documentation

| | |
|---|---|
| [SPECIFICATION](docs/SPECIFICATION.md) | what it does and guarantees |
| [tools.json](mcp/tools.json) | the tools as an assistant is told of them, with every argument |
| [WINDOW](docs/WINDOW.md) | the window for developing glbsketch |
| [CHEATSHEET](docs/CHEATSHEET.md) | building and testing it |
| [CHANGELOG](docs/CHANGELOG.md), [TODO](docs/TODO.md) | what changed, what is planned |
| [CODING_STYLE_CPP](docs/CODING_STYLE_CPP.md) | how its code is written |

## Licence

[GPL-3.0](LICENSE). Built into it, under the MIT licence, are [glbsketch](https://github.com/ShadobaDev/glbsketch) with
[cgltf](https://github.com/jkuhlmann/cgltf) by Johannes Kuhlmann, [JSON for Modern C++](https://github.com/nlohmann/json) by Niels Lohmann, and
[miniz](https://github.com/richgel999/miniz) by Rich Geldreich and others. What the window has besides is in the [specification](docs/SPECIFICATION.md#third-party-code).

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Security problems: [SECURITY.md](SECURITY.md).
