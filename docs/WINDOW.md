# glbsketch-window

A window in which a 3D scene (GLB) is drawn by [glbsketch](https://github.com/ShadobaDev/glbsketch) while you walk about in it. It is made for
developing glbsketch: it measures how long a picture takes, compares versions of the library, and shows why a line is where it is, or is not.

Nobody needs it to use [glbsketch-viewer](https://github.com/ShadobaDev/glbsketch-viewer), the program for an AI assistant; that one is a package of its own.

## Starting it

Unpack it anywhere; nothing is installed. Start it and press *Open...*, drop a GLB file on it, or name the file:

```bash
glbsketch-window scene.glb
```

- **Windows,** x64. It is not signed, so Windows may warn of it when it is started.
- **Linux,** x64, with X11 or Wayland and glibc 2.38 or newer: Ubuntu 24.04, Debian 13, and what came after them.

## Moving

| | |
|---|---|
| drag | look round |
| W A S D, arrows | walk |
| E, Q, or Shift with W and S | up and down |
| wheel | nearer to what is under the pointer, and back |
| drag with the middle button | go round what is under the pointer |
| the same with Shift | slide along the picture |
| Ctrl and the wheel | enlarge the picture, pixel by pixel |
| Ctrl and drag | slide the enlarged picture |
| right click on a thing | hide it, let it shine, tell it apart, choose its version |

While you move, the picture is coarser and without shade and occlusion; once you stand it is drawn whole. The line at the bottom tells what is under the pointer.
Export the scene again and it is read again; you stay where you are.

## Measuring

*Compare* opens a strip below the picture. It tells how long the picture took and where the time went, as a bar: looking, lines, pixels. *Measure* draws the picture as many times as you say;
the time is then the median, and what the shade and the occlusion cost is told too. Hold the pointer on a number or a bar for more. To compare times of different days, choose a fixed
*Size*, under *Drawing*.

## Seeing the inside

*Show*, under *Drawing*, shows one part of the picture alone. Three of them are what glbsketch found its lines from:

- **Distance:** the darker, the nearer.
- **Facing:** a colour for each way a surface may face.
- **Lines taken away:** found and then left out, red with a stray ray, blue for being too near to a stronger line.

With a line missing, hold the pointer where it should be: the line at the bottom tells the turn and the step there, and how much of either makes a line.

## Comparing versions of glbsketch

One version is built in. Others are plug-ins, each with one glbsketch in it. Build them from the folder `plugin` beside this file, with CMake 3.25 and a C++20 compiler:

```bash
cmake -S plugin -B build/plugin-0.2.0 -DGLBSKETCH=0.2.0           # a tag, a branch or a commit, since 0.2.0
cmake --build build/plugin-0.2.0 --config Release
cmake -S plugin -B build/plugin-mine -DGLBSKETCH=/path/to/glbsketch   # a folder, with your changes
cmake --build build/plugin-mine --config Release
```

Each makes a `glbsketch-plugin.dll`, or `.so` on Linux, in its folder; with Visual Studio in `Release` there. Load them with *+ Add a version...* in the strip that *Compare* opens, drop them on the window, or name them after the scene.

Each version is a row. *A* is the one the others are held against, the built-in one at first, and *B* the one loaded last. With more than two, a click on a row makes it B, and a right click can make it A.
*Show*, or the keys 1, 2 and 3, shows A, B, or what differs: red where B has more, blue where it has less. *Measure* draws with all of them in
turns, and *Against A* tells how much longer each takes; before that it has a question mark, as one picture alone says little.

Build a plug-in again while the window is open, and it is loaded again.

**A plug-in is a program, and does what it likes with your rights:** load only what you built or trust.

Without the window, for a script:

```bash
glbsketch-compare scene.glb built-in build/plugin-mine/glbsketch-plugin.so
```

It draws the shots you kept under *Shots*, or ten of its own. It ends with 0 when all pictures are the same, 1 when any differs, and 2 when something is wrong.

## What it writes

The shots you keep, in a file beside the scene (`scene.glb.shots.json`), and a copy of each plug-in in the system's folder for temporary files while it is loaded. It opens no network.

## Licence

[GPL-3.0](https://github.com/ShadobaDev/glbsketch-viewer/blob/main/LICENSE). What is built into it, and under which licence, is told in the
[specification](https://github.com/ShadobaDev/glbsketch-viewer/blob/main/docs/SPECIFICATION.md#third-party-code); a package has the texts in `licenses`.
