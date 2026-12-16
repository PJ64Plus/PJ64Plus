# Changelog

All notable changes to **PJ64+ (pj64plus-64bit branch)** are documented here.

This branch is the **experimental 64-bit / x64 recompiler** line of PJ64+, based on Project64.
It carries the PJ64+ shell/cover-art front end from the 3.5.1 line, plus x64 recompiler and
debugger work. The stable 32-bit release remains on the `pj64plus-release` branch (PJ64+ 3.5.1).

## [Unreleased] (pj64plus-64bit)

### Core / Recompiler
- x64 recompiler: complete remaining recompiler paths and fix store argument order.
- x64 recompiler: enable `DumpFunctionTimes` and implement `Map_MemoryStack` explicit-GPR path.
- Core: fix x64 store argument aliasing and address-error bad vaddr.
- Core: only use special TLB vector outside exception handlers.
- Core: canonicalize program counter in recompiler dispatch loops.
- Core: restore 32-bit PC handling in x86 `SPECIAL_JR`.
- Core: RSP/timer/overflow delay-slot fixes from upstream Project64 changes included in this line.

### Debugger
- Debugger: add memory read/write watchpoints to the x64 recompiler.

### Shell / UI
- Port the PJ64Plus shell and theme to the x64 tree (cover-art library, dark theme, grid/table views,
  search/filter, favorites/recents, play time/statistics).
- Shell/menu/window behavior and ROM-browser polish carried over from the PJ64+ shell work.

### Project / Cleanup
- Remove the Android and Discord integration.
- Remove unused upstream artwork, docs, and GitHub templates.
- Ignore bundled ROM covers so they stay out of version control.
- Align top-level docs/layout with the PJ64+ 3.5.1 release (README/BUILD/apidoc/Github assets).
