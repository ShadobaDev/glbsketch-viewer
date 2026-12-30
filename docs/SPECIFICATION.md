# Specification

What glbsketch-viewer does and what must not break. It describes the program as it is; what is planned is in [TODO.md](TODO.md).

## What it is

A program an MCP client starts, for an AI assistant. It has no tools yet: it tells the client who it is and that its list of tools is empty.

- It writes no file and opens no network.
- It has the rights of whoever started it, and asks for no others.
- It is one file: on Windows it needs no other but the system's.

## The command line

| | |
|---|---|
| `glbsketch-viewer mcp` | the MCP server, on the standard streams |
| `glbsketch-viewer --version`, `--help` | the version; what can be said |

Anything else tells what can be said on stderr and ends with 2.

## The protocol

[MCP](https://modelcontextprotocol.io/specification/2026-07-28) over stdio: one JSON-RPC message a line, in UTF-8. stdout carries messages of the protocol only.
The program ends when its input does.

| Client | Version | Begins with |
|---|---|---|
| tells its version on every request | `2026-07-28` | any request; `server/discover` tells of the server |
| makes a handshake | `2025-11-25`, `2025-06-18` | `initialize`; asked for another version, it answers with `2025-11-25` |

Both may be served by one process. A request that neither tells its version nor follows an `initialize` is refused, as the protocol demands.

- **Answered:** `server/discover`, `tools/list`; after a handshake `tools/list`; `ping` and `initialize` without a version on the request.
- **Not offered:** `subscriptions/listen`, as nothing here changes while the program runs; prompts and resources. They are unknown methods.
- **A line that is no request** gets an error and the next is read. With no id to be read, the error has none, as MCP has it, where plain JSON-RPC would put null.
- **Notifications** get no answer. Requests are answered one at a time in their order, so a cancellation comes too late and is passed over.

## Third-party code

Downloaded when the program is configured, at a fixed version checked by its hash (`CMakeLists.txt`).

| | Version | Licence | For |
|---|---|---|---|
| [glbsketch](https://github.com/ShadobaDev/glbsketch) | 0.1.2 | MIT | reading and drawing scenes |
| [cgltf](https://github.com/jkuhlmann/cgltf) | what glbsketch asks for | MIT | inside glbsketch |
| [JSON for Modern C++](https://github.com/nlohmann/json) | 3.12.0 | MIT | the messages |
