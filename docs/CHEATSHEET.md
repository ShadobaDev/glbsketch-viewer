# Build and test

One preset per toolchain; the same name works for all three commands.

| Preset | Host | Toolchain |
|---|---|---|
| `msvc` | Windows | Visual Studio 2022 (Build Tools are enough) |
| `msvc-window` | Windows | as `msvc`, with the window, a `Release` build |
| `mingw` | Windows | MSYS2 GCC + Ninja on PATH: `C:\msys64\ucrt64\bin` or `C:\msys64\mingw64\bin` |
| `linux-gcc` | Linux / WSL | GCC + Ninja; the program is static, for any distribution |
| `linux-asan` | Linux / WSL | GCC + AddressSanitizer and UBSan |
| `linux-window` | Linux / WSL | GCC + Ninja, with the window, a `Release` build; it needs the system's C library |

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

With `msvc`, `--config RelWithDebInfo` too. The window's package is `--component window`, from `msvc-window` (`--config Release`) and from `linux-window`.

## With a glbsketch that is not released

Its folder in place of the pinned version, its changes compiled with each build:

```bash
cmake --preset mingw -DFETCHCONTENT_SOURCE_DIR_GLBSKETCH=../glbsketch
```

`cmake --preset mingw -UFETCHCONTENT_SOURCE_DIR_GLBSKETCH` goes back to the pinned one.

## With the window

`glbsketch-window`, for those who develop glbsketch, is built only when asked for; it downloads SDL and Dear ImGui:

```bash
cmake --preset msvc-window
cmake --build --preset msvc-window
build/msvc-window/Release/glbsketch-window scene.glb
```

How it is used is in [WINDOW.md](WINDOW.md). Times are worth reading in a `Release` build only. With `mingw`, configure it with `-DGLBSKETCH_VIEWER_WINDOW=ON -DCMAKE_BUILD_TYPE=Release`.

On Linux the preset is `linux-window`, and SDL needs the headers of the system's window libraries; on Ubuntu and Debian:

```bash
sudo apt-get install libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
    libxkbcommon-dev libwayland-dev libegl1-mesa-dev libdecor-0-dev
```

## The window's icon

`icons/icon-source.png` is the picture it is made of. Changed, with [ImageMagick](https://imagemagick.org) 7:

```bash
sh icons/make.sh
```

## Comparing versions of glbsketch

A plug-in with one glbsketch in it is built apart from the window, by any compiler: a tag, a branch or a commit of its repository, or a folder.

```bash
cmake -S plugin -B build/plugin-0.2.0 -DGLBSKETCH=0.2.0
cmake --build build/plugin-0.2.0 --config Release
cmake -S plugin -B build/plugin-mine -DGLBSKETCH=../glbsketch     # its changes compiled with each build
cmake --build build/plugin-mine --config Release
```

With Visual Studio the library is in the folder's `Release/`. Then, in the window or without it:

```bash
glbsketch-window scene.glb build/plugin-0.2.0/glbsketch-plugin.dll build/plugin-mine/glbsketch-plugin.dll
glbsketch-compare scene.glb build/plugin-0.2.0/glbsketch-plugin.dll build/plugin-mine/glbsketch-plugin.dll
```

While the window is open, building `plugin-mine` again is enough: it is loaded again.

## Talking to it by hand

```bash
echo '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25"}}' | build/mingw/glbsketch-viewer mcp
```
