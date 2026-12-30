# glbsketch-viewer

[![License: GPL v3](https://img.shields.io/badge/license-GPL--3.0-blue)](LICENSE)

> Shows an AI assistant what a 3D scene looks like, so that it can review what it has modelled.

An assistant that makes a scene in Blender, Sculta or a script of its own exports a GLB file and asks this program what it looks like: from eye
level, from above, from where a camera stands. The answer is a sketch, lines and a pale shadow, drawn by
[glbsketch](https://github.com/ShadobaDev/glbsketch) without a graphics card or a window. The assistant talks to it over MCP, the Model Context Protocol.

It is for judging shape, proportion and placement. Materials, textures and transparency are not drawn.

## Status

Not released, and of no use yet: the server starts and answers an MCP client, but has no tools. What comes first is in [TODO](docs/TODO.md).

## Building it

It needs CMake 3.25 and a C++20 compiler (MSVC 2022, GCC 13); CMake downloads the rest.

```bash
cmake --preset mingw          # or msvc, linux-gcc
cmake --build --preset mingw
```

## Giving it to an assistant

A client starts it with the word `mcp`. In Claude Code:

```bash
claude mcp add glbsketch-viewer -- /path/to/glbsketch-viewer mcp
```

## Documentation

| | |
|---|---|
| [SPECIFICATION](docs/SPECIFICATION.md) | what it does and guarantees |
| [CHEATSHEET](docs/CHEATSHEET.md) | building and testing it |
| [CHANGELOG](docs/CHANGELOG.md), [TODO](docs/TODO.md) | what changed, what is planned |
| [CODING_STYLE_CPP](docs/CODING_STYLE_CPP.md) | how its code is written |

## Licence

[GPL-3.0](LICENSE). Built into it, under the MIT licence, are [glbsketch](https://github.com/ShadobaDev/glbsketch) with
[cgltf](https://github.com/jkuhlmann/cgltf) by Johannes Kuhlmann, and [JSON for Modern C++](https://github.com/nlohmann/json) by Niels Lohmann.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Security problems: [SECURITY.md](SECURITY.md).
