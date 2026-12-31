# Build and test

One preset per toolchain; the same name works for all three commands.

| Preset | Host | Toolchain |
|---|---|---|
| `msvc` | Windows | Visual Studio 2022 (Build Tools are enough) |
| `mingw` | Windows | MSYS2 GCC + Ninja on PATH: `C:\msys64\ucrt64\bin` or `C:\msys64\mingw64\bin` |
| `linux-gcc` | Linux / WSL | GCC + Ninja; the program is static, for any distribution |
| `linux-asan` | Linux / WSL | GCC + AddressSanitizer and UBSan |

```bash
cmake --preset mingw
cmake --build --preset mingw
ctest --preset mingw
```

The first configuration downloads glbsketch, cgltf, JSON for Modern C++ and miniz, and GoogleTest unless the system has it. The program is
`build/mingw/glbsketch-viewer`; with `msvc` it is in `build/msvc/RelWithDebInfo/`.

## As it is released

The program with its licences in a folder; a release has it from `msvc` and from `linux-gcc`:

```bash
cmake --install build/linux-gcc --component program --strip --prefix dist/glbsketch-viewer
```

With `msvc`, `--config RelWithDebInfo` too.

## With a glbsketch that is not released

Its folder in place of the pinned version, its changes compiled with each build:

```bash
cmake --preset mingw -DFETCHCONTENT_SOURCE_DIR_GLBSKETCH=../glbsketch
```

`cmake --preset mingw -UFETCHCONTENT_SOURCE_DIR_GLBSKETCH` goes back to the pinned one.

## Talking to it by hand

```bash
echo '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25"}}' | build/mingw/glbsketch-viewer mcp
```
