# TODO

Roadmap grouped by **which semver position a change forces**, not by priority or by the order
work happens in.

**How to read this**
- The version numbers are provisional, non-binding hints — a *kind of bump*, not a schedule.
- A section is the **minimum bump the change forces**. This project is pre-1.0, so the shifted
  scale applies: a **breaking** change bumps the **MINOR**, additions and fixes bump the
  **PATCH**. "Breaking" means **removing or modifying** an existing public symbol — a changed
  signature, field, default, or semantics — not only deleting it, and it is judged over the
  *whole* change.
- A change that only forces a patch may still be **bundled into a higher release** if it ships
  alongside bigger work. The header is the floor, not an assignment.
- **Cascade.** Whichever section releases first takes its slot; the rest re-derive from the new
  baseline.

---

## Before the first release: 0.1.0

- **What is in a scene:** its things by name and version, their sizes and where they stand.
- **What it looks like:** a picture from a starting shot of a thing or from a camera told in full, with what is seen in it and how much of the picture
  each thing takes. Needs a small library to write a compressed PNG.
- **What is at a point of a picture,** and how far.
- **Several views on one sheet,** so that one question is enough for a review.
- **Colours by thing,** with their names, so that an assistant knows what it is looking at.
- **CI** on every toolchain, and **programs ready to run** for Windows and Linux with each release.

## Later

- A window that follows the file, to watch an assistant work.
