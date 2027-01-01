# Specification

What glbsketch-viewer does and what must not break. It describes the program as it is; what is planned is in [TODO.md](TODO.md).

## What it is

A program an MCP client starts, for an AI assistant that reviews a scene it has modelled. It reads GLB files and answers with words and pictures.

- It writes no file and opens no network.
- It has the rights of whoever started it, and asks for no others.
- It is one file: on Windows it needs no other but the system's, and on Linux none.

## The command line

| | |
|---|---|
| `glbsketch-viewer mcp` | the MCP server, on the standard streams |
| `glbsketch-viewer --version`, `--help` | the version; what can be said |

Anything else tells what can be said on stderr and ends with 2.

## The tools

What an assistant is told of them, word for word, with every argument, is in one file, [mcp/tools.json](../mcp/tools.json). It is built into the program.

Metres and degrees, z up, as in glbsketch and Blender. What a scene is, how its things and their versions are named, and how it is drawn is
[glbsketch's specification](https://github.com/ShadobaDev/glbsketch/blob/main/docs/SPECIFICATION.md).

| Tool | Given | Answers |
|---|---|---|
| `scene` | `file` | each thing's name, size and place, up to 500 of them |
| `check` | `file`; which versions, how little only touches | which things go through each other, how far and which way one has to move to come free, the smaller or the one that is lifted, and where they meet; which hang in the air, how far from the nearest; which versions were not checked |
| `look` | `file`; from where, which versions, what to hide, the size, a grid, things to colour; or several `views` | a PNG; where the camera stood; what is seen, how much of the picture it takes and where; what is not seen; what was left out |
| `at` | the same, and up to 50 `points` of the picture | what thing is at each, where in the scene, how far |

- **`check` tells what is so,** by glbsketch's *A check*, and leaves it to the assistant what is a mistake. It checks what is seen together: of each thing one version.
- **The file is read at each call** and nothing of it is kept, so the answer is always of the file as it is.
- **From where:** `start`, one of glbsketch's starting shots, or `from`, a place. Not told, it is the whole scene, or eye level when a `subject` is told. The way it looks
  is the shot's, or `to`, or `yaw` and `pitch`; with `from` and a `subject`, the middle of that thing.
- **A `subject` told with its version,** `door@open`, is shown in that version.
- **A `start` with `yaw` or `pitch`** is the same shot from the side from which it looks that way: the camera goes round. `whole` then has all of the scene in the picture.
  Walls and a ceiling in the way are hidden, and told as left out: things that are thin, take more than half of the scene's length and height, and stand between the
  camera and the scene's middle.
- **`views`** puts up to six pictures on one sheet, row by row. What a view does not say is as said beside `views`; its own `from` stands in place of a `start` said there, its `to` of
  a `yaw` and `pitch`, and the other way round. For each view it is told what is seen, the largest first; for all of them together, what none shows.
- **`hide` and `colour`** take a thing's name, for whichever version is shown, or a name with its version, `door@open`, for that version only: where another is shown, it is
  neither hidden nor filled.
- **`colour`** fills up to twelve things with a colour each, told by its name. Where a picture is grey the colour is darker.
- **The answer to `look` tells the camera in numbers** that can be given back, changed a little.
- **Grey tells what is close together,** a corner, the floor under a table: it is glbsketch's *occlusion* at full strength. No light is drawn, so no shadow either: a scene need not say which of its things
  shine, and one with no lamp is not dark.
- **The same call on the same file gives the same picture.**
- **How much of the picture** a thing takes is counted from its pixels. Past the first 255 things it is counted from a rougher drawing.
- **What is wrong with a call is told in a sentence** the assistant can act on, as an answer with `isError`: a name that is not in the scene, an argument that does
  not exist, two that contradict each other. None is passed over.
- **Bounds:** a picture, or a whole sheet, has 64 to 2000 pixels a side; a file is within glbsketch's `Limits`.
- **Materials, textures, colours and transparency are not drawn,** and the assistant is told so.

## The window

`glbsketch-window [scene] [plug-in...]` is a second program, for those who develop glbsketch; no assistant reaches it. It shows a scene as glbsketch draws it, a pixel of the drawing to a pixel of the
screen, and how long the drawing took. A scene or a plug-in is opened by choosing it or by dropping it on the window. It opens no network, and writes only the
shots it is told to keep and, while a plug-in is loaded, a copy of it.

- **A time** is glbsketch's work alone, told apart from the colouring. *Measure* draws the same picture so many times and tells the best, the median and the worst.
  Which glbsketch and compiler it is is told beside them, with a warning when it is not a `Release` build.
- **Where the time goes:** looking (what each ray meets, and the light and the occlusion there), finding the lines, and gathering the pixels. *Measure* also draws the picture without shade and without
  occlusion, in turns with the whole, and tells what each costs; of the small work the two share it tells nothing.
- **The inside of a drawing can be seen:** how far each pixel is, which way the surface there faces, and the lines that were found and taken away, red with a stray ray and blue for being too near to a
  stronger one. Under the pointer stand the greatest turn and step between the rays there, each with the limit from which there is a line. These pictures take some time of their own, which *Measure* leaves out.
- **All of glbsketch's options** can be set, and the lights: the sun, and the things that shine. The picture is as large as the window, or of a fixed size, for times to be compared.
- **A part of the drawing can be seen alone:** the ink, the shade, the occlusion and the grid as their bytes, the darker the more; whose surface and whose line in a colour for each thing told
  apart. For the pixel under the pointer the bytes are told in numbers.
- **With Ctrl the picture is meant, not the camera:** the wheel enlarges it up to 32 times round the pointer, pixel by pixel, and dragging slides it.
- **The camera is moved as in a game:** dragging looks round, W A S D or the arrows walk, E and Q go up and down (so do W and S with Shift), the wheel comes nearer to what is under the pointer. The middle
  button goes round it, and with Shift slides along the picture.
- **While the camera moves** the picture is drawn without shade and occlusion, but for the one looked at alone, and as coarsely as it takes to keep up; once it stands it is drawn whole. *Draw whole while moving* shows the real cost.
- **What is under the pointer** is told with its distance. A click of the right button on it, there or in the list, hides it, lets it shine, tells it apart or chooses its version.
- **Versions of glbsketch are compared** in a strip below the picture, a row for each: the one built in, and any number of plug-ins. Two are chosen, A and B, and A, B or their difference is shown, red where
  B has more and blue where less, however little. Of every version it is told how much longer it takes than A, its time as a bar on a scale all share, and how many pixels differ from A's and by how
  much at most. What was not measured, but drawn once, is marked as uncertain. They draw one after another and in turns, never at once.
- **A plug-in built again** is loaded again, and the camera stays.
- **Shots are kept** beside the scene, in its file's name with `.shots.json` after it: the camera, the light, what is hidden, the versions and the drawing's options.
- **The file is followed:** written again, it is read again once the writing is done, and the camera, what is hidden and the versions stay. When it cannot be read, that is told and the last
  scene stays.
- **Drawing and reading** go on beside the window, which does not wait for them, except when it is closed while a file is read.
- **Nothing is drawn while nothing happens,** so that it takes no time from what is measured.

It is not built unless asked for (`GLBSKETCH_VIEWER_WINDOW`), and is released in a package of its own, a `Release` build: the program for the assistant has nothing of it. It takes scenes of up to 4 GB and a hundred million triangles.

### Plug-ins

A plug-in is a shared library with one glbsketch in it, built by `plugin/` from any version since 0.2.0, or from a folder. The window's package has `plugin/` too, so that what is built from it fits.

- **Its edge is plain C** (`plugin/glbsketch_plugin.h`), so each may be made by another compiler. The version built in is reached the same way: none has an advantage.
- **A part a version does not have** is left out, and not compared. Its inside is told by a version that has `src/inside.hpp`; glbsketch promises nothing of that file, so the plug-in's source follows it.
- **It is code, and runs with the program's rights.** Only what the user names is loaded; none is looked for.
- **Each has its own copy of the scene** in memory.

### glbsketch-compare

`glbsketch-compare [--times N] SCENE PLUGIN PLUGIN...` does the same for a command line, without a window: each of the shots kept beside the scene, or ten of glbsketch's own, is drawn by each
version, N times in turns. It tells the median times and what differs from the first version, which may be the word `built-in`. It ends with 0 when all pictures are the same, 1 when any
differs, and 2 when something is wrong.

## The protocol

[MCP](https://modelcontextprotocol.io/specification/2026-07-28) over stdio: one JSON-RPC message a line, in UTF-8. stdout carries messages of the protocol only.
The program ends when its input does.

| Client | Version | Begins with |
|---|---|---|
| tells its version on every request | `2026-07-28` | any request; `server/discover` tells of the server |
| makes a handshake | `2025-11-25`, `2025-06-18` | `initialize`; asked for another version, it answers with `2025-11-25` |

Both may be served by one process. A request that neither tells its version nor follows an `initialize` is refused, as the protocol demands.

- **Answered:** `server/discover`, `tools/list`, `tools/call`; after a handshake `tools/list`, `tools/call`; `ping` and `initialize` without a version on the request.
- **Not offered:** `subscriptions/listen`, as nothing here changes while the program runs; prompts and resources. They are unknown methods.
- **A line that is no request** gets an error and the next is read. With no id to be read, the error has none, as MCP has it, where plain JSON-RPC would put null.
- **Notifications** get no answer. Requests are answered one at a time in their order, so a cancellation comes too late and is passed over.

## Third-party code

Downloaded when the program is configured, at a fixed version checked by its hash (`CMakeLists.txt`).

| | Version | Licence | For |
|---|---|---|---|
| [glbsketch](https://github.com/ShadobaDev/glbsketch) | 0.2.2 | MIT | reading and drawing scenes |
| [cgltf](https://github.com/jkuhlmann/cgltf) | what glbsketch asks for | MIT | inside glbsketch |
| [JSON for Modern C++](https://github.com/nlohmann/json) | 3.12.0 | MIT | the messages |
| [miniz](https://github.com/richgel999/miniz) | 3.1.2 | MIT | packing the PNG |
| [SDL](https://github.com/libsdl-org/SDL) | 3.4.22 | Zlib | the window only: opening it, the mouse and the keys |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.93.1 | MIT | the window only: what is in its panel |
| [Roboto](https://fonts.google.com/specimen/Roboto) Medium | what Dear ImGui comes with | Apache-2.0 | the window only: its letters |

Parts of SDL are by others; their notices, taken from its files, follow its licence in `licenses/sdl.txt`.

On Linux the assistant's program also has the [GNU C Library](https://www.gnu.org/software/libc/) in it (LGPL-2.1 or later), that of the system it is built on. The texts of all these licences
are released with it, in `licenses`.
