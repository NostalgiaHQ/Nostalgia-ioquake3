# Nostalgia's fork of ioquake3

This is [ioquake3](https://github.com/ioquake/ioq3) with the few changes
[Nostalgia](https://github.com/NostalgiaHQ/Nostalgia) needs to run Quake III Arena servers and to play on them in a
browser. It stays under ioquake3's licence, the GNU General Public License version 2 (`COPYING.txt`). Everything else
about the engine is in `README.md`.

## What is changed

The branch `feat/nostalgia` is upstream's `main` at commit 2d3151f (15 December 2026) plus these changes, all made in
December 2026:

| File | Change |
|---|---|
| `code/qcommon/net_ip.c` | Under Emscripten the engine opens no socket. Packets go out through `Module.netSend(bytes)` and come in from `Module.netRecv(heap, at, max)`, so the page can carry them over WebTransport to a bridge beside the server. The server is always seen at 192.0.2.1:27960. |
| `code/sdl/sdl_glimp.c` | Under Emscripten the window and the WebGL context are kept across renderer restarts, because a canvas has one context for its whole life. A restart gives the canvas the size `r_customwidth` and `r_customheight` ask for (with `r_mode -1`), so the page can change the picture's size during a game. |
| `code/sdl/sdl_input.c` | Under Emscripten a resize of the window changes nothing: the page chooses the picture's size, and shows the canvas at any size it likes. |
| `code/client/cl_main.c` | Under Emscripten the engine asks the page for console commands once a frame, `Module.nextCommand()` (a string, or nothing when none waits; at most 64 a frame, each under 1024 bytes), and tells it the connection's state and ping when either changes, `Module.onState(state, ping)`. The state is `connstate_t`: 1 disconnected, 3 connecting, 4 challenging, 5 connected, 6 loading, 7 primed, 8 in the game. The ping is 0 outside a game. |
| `code/sys/con_win32.c` | On Windows a server whose input is a pipe reads its commands from it, a line at a time, as the other systems' servers do, and prints as they do. In a console window nothing changes. |
| `cmake/platforms/macos.cmake` | A build without the client skips the macOS app bundle step. |
| `.github/workflows/` | Upstream's `build.yml` is replaced by `engine.yml`, which builds only what Nostalgia installs and checks that each server takes commands from a pipe (`.github/pipe-check.mjs`). |

Native builds behave as upstream's do, but for the Windows console's pipe: the other changes to the engine's code are
inside `#ifdef __EMSCRIPTEN__`.

## Builds

`.github/workflows/engine.yml` builds, on every push to `feat/nostalgia`:

- `ioq3ded-<system>.tar.gz` for Linux x64, macOS (one file for arm64 and x64) and Windows x64: the dedicated server
  and the game code it runs (`baseq3/vm/*.qvm`);
- `ioquake3-web.tar.gz`: the browser client (`ioquake3.js`, `ioquake3.wasm`).

A tag that starts with `engine-` (for example `engine-2026-12-26`) publishes them as a release with a `SHA256SUMS`
file. Nostalgia installs a release by its tag and checks each file's size and SHA-256, so a release must never be
changed or deleted once a version of Nostalgia names it.

## Taking upstream's changes

Merge `ioquake/ioq3`'s `main` into `feat/nostalgia`, let the workflow build it, test the builds with Nostalgia, then
tag a new release. No game data is in this repository or its releases.
