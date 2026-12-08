# Vendored GLideN64

This directory contains a vendored copy of GLideN64 so a normal
`git clone` builds without submodules or network access.

- Upstream: https://github.com/gonetz/GLideN64
- Vendored revision: `c8ef81c7`
- Vendored on: 2026-11-30 (commit `12c9c519f`)
- License: GNU General Public License version 2. See `Source/LICENSE`.

## Local modifications

GLideN64 is licensed under the GPLv2, which permits modification. The GPLv2
asks that modified files carry a notice of the change. This project modifies
the following files relative to the vendored revision:

### 2026-12-02 - `Source/src/Graphics/OpenGLContext/windows/windows_DisplayWindow.cpp`

- Added shell menu bar height reservation and runtime client-area sizing
  (`_windowMetrics`, `m_bUseConfiguredWindowSize`) in commit `1ffa5227e`.
- Keep an already-maximized PJ64Plus window maximized when a game starts, so
  the game fills the existing client area instead of shrinking to the
  configured windowed resolution.

## Updating

When moving to a newer upstream revision, diff the files above against the new
revision and reapply the PJ64Plus changes. Keep the local changes small and
behaviour-focused so they remain easy to carry forward. Update this file with
the new upstream revision and the applied changes.
