# Security Policy

## Supported versions

glbsketch-viewer is a small project maintained by one person. Only the **latest release** receives fixes.

| Version | Supported |
|---|---|
| Latest release | ✅ |
| Anything older | ❌ — please update first |

## Reporting a vulnerability

**Please report security issues privately, not as a public issue.**

Use GitHub's private reporting form:
**<https://github.com/ShadobaDev/glbsketch-viewer/security/advisories/new>**

Please include, as far as you can: what the issue is, the version, the platform, and the message or the file that shows it.

This is a hobby project, so please allow a few days for a first response. You will get credit in
the advisory and release notes unless you prefer to stay anonymous.

## What is in scope

- Any network connection, or any file written. (`glbsketch-window` writes those [told here](docs/WINDOW.md#what-it-writes).)
- A crash or an endless loop from a message a client sends.

Out of scope: what a client may ask for. The client starts the program, which has the rights of whoever runs that client.

Problems of reading or drawing a scene belong to [glbsketch](https://github.com/ShadobaDev/glbsketch/security/advisories/new).
