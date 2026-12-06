# Agent instructions

Instructions for AI coding agents working in this repository.

> `AGENTS.md` and `CLAUDE.md` MUST stay identical. When you change one,
> make the same change to the other in the same commit.

## Required: follow the shared rules

This project follows the shared rule set in
[`.claude/rules/shared/`](.claude/rules/shared/). **Read those rules before
making changes and follow them for all work in this repository.** This
applies to every agent (Claude Code, Codex, Cursor, Copilot, and others),
including agents started from a parent or external directory, which will not
load `.claude/rules/` automatically.

- Start with [`governance.md`](.claude/rules/shared/governance.md). It explains
  which rule wins when rules conflict.
- Then read the rest of the files in `.claude/rules/shared/`.
- Some rules target stacks this project doesn't use (for example React or
  Redux). Apply every rule that fits this project's stack: C++ firmware for
  the ESP32, built with PlatformIO.
- If the project's own rules in `.claude/rules/` (outside `shared/`) conflict
  with the shared rules, the project's rules win.

## The rules are a git submodule

`.claude/rules/shared/` is a git submodule of
[`JamesClark123/claude_rules`](https://github.com/JamesClark123/claude_rules).
If the directory is empty, initialize it before you start:

```bash
git submodule update --init --recursive
```

Do not edit files under `.claude/rules/shared/` from this repository. To
change a shared rule, change it in `claude_rules` and then update the
submodule pointer here.

## Project overview

- Firmware source: `src/`, `include/`
- Build configuration: `platformio.ini`; partition tables: `partitions/`
- Filesystem data: `data/`
- Helper scripts: `scripts/`
- See [`README.md`](README.md) for hardware, setup, and usage.
