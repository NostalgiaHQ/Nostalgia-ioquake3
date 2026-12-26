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
| `code/sdl/sdl_glimp.c` | Under Emscripten the window and the WebGL context are kept across renderer restarts, because a canvas has one context for its whole life. |
| `cmake/platforms/macos.cmake` | A build without the client skips the macOS app bundle step. |
| `.github/workflows/` | Upstream's `build.yml` is replaced by `engine.yml`, which builds only what Nostalgia installs. |

Native builds behave as upstream's do: the first two changes are inside `#ifdef __EMSCRIPTEN__`.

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
