---
name: Bug report
about: Something in the emulator does not work as documented
title: "[bug] "
labels: bug
assignees: ""
---

## What happened

A clear description of the bug. What did you run, and what went wrong?

## Steps to reproduce

1. Build command used (e.g. `cmake -S . -B build && cmake --build build -j`)
2. Command run (e.g. `./build/ps5emu --elf ... --dump --run`)
3. What you saw (paste the output or the error message)

## Expected behaviour

What should have happened instead, and why (link a doc or a source
if the behaviour is documented somewhere).

## Environment

- OS and version:
- Compiler and version (`g++ --version` / `clang++ --version`):
- CPU / GPU (if relevant):
- Commit or branch tested:

## Notes

- Did you test on a clean checkout? (`rm -rf build` and rebuild)
- If the bug involves a game file: **do not attach the file.**
  Describe the file (format, size, what tool produced it) instead.
  Game files, firmware dumps and keys must never be posted here.
