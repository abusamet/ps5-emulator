## What changed

A short summary of the change. One subsystem per PR — if this PR
touches several, say why they belong together.

## Why

What problem does this solve, or what does it unlock? Link the issue
number if there is one (e.g. `Closes #12`).

## How I tested it

- [ ] `ctest --test-dir build --output-on-failure` passes
- [ ] Clean build from a fresh checkout passes
- [ ] New/updated tests added (name them):
- [ ] Benchmarks run (only for performance work — paste the numbers):

## What is still missing

Anything this PR deliberately leaves out, and where it is tracked.

## Checklist

- [ ] No copyrighted material (Sony code, firmware, keys, game files)
- [ ] No code copied from other emulators (designs adapted are noted
      in the commit message / docs, code written by me)
- [ ] No real game files in tests (synthetic files only)
- [ ] Sources cited for any format / syscall / hardware behaviour
- [ ] Relevant doc under `docs/` updated (including the feature table
      in `docs/features.md` if a status changed)
- [ ] Code style matches CONTRIBUTING.md (`-Wall -Wextra -Wpedantic` clean)
