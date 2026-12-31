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
| `code/client/cl_web.c`, `cl_main.c`, `cl_cgame.c`, `cl_parse.c`, `client.h` | Under Emscripten the engine tells the page what a HUD of its own needs, when the page has `Module.onSnap`. See [The page's HUD](#the-pages-hud). |
| `code/renderergl2/tr_warmup.c`, `tr_init.c`, `tr_local.h` | Under Emscripten a map draws every kind of surface it can show once, in one pixel, at the end of its loading. A browser's driver finishes a program at its first draw, which stopped the picture for up to a second during a game. Surfaces that bend (`deformVertexes wave` and `bulge`) are always bent on the CPU there: upstream does so in all but about one frame of 125, and that frame needed programs of its own. |
| `code/cgame/cg_draw.c` | With `cg_draw2D 0` the game's code still looks for the player under the crosshair, so that a HUD drawn by the page can name them. This one is in every build. |
| `code/game/g_relay.c`, `g_client.c`, `g_cmds.c`, `g_svcmds.c`, `cgame/cg_servercmds.c` | A server started with a secret in `nostalgia_relay` tells the program that runs it who is here and which admin commands they send, and carries out what that program says: the admins and the bans are the program's. The lines are described at the top of `g_relay.c`. Without the secret nothing changes. |
| `code/cgame/cg_signs.c`, `cg_main.c`, `cg_view.c` | Pictures on a map's walls, from the server's pack: where they hang is in `signs/<map>.txt`, described at the top of `cg_signs.c`, and the picture is the shader `nostalgia/sign`. A game without that file has none. |
| `code/sys/con_tty.c` | A server whose input is a pipe reads it a line at a time. Upstream takes up to 256 bytes at once, which may hold several lines or cut one in half. |
| `code/sys/con_win32.c` | On Windows a server whose input is a pipe reads its commands from it, a line at a time, as the other systems' servers do, and prints as they do. In a console window nothing changes. |
| `cmake/platforms/macos.cmake` | A build without the client skips the macOS app bundle step. |
| `.github/workflows/` | Upstream's `build.yml` is replaced by `engine.yml`, which builds only what Nostalgia installs and checks that each server takes commands from a pipe (`.github/pipe-check.mjs`). |

Native builds behave as upstream's do, but for the console's pipe, the admins' relay (off without its secret), the signs (none without their pack) and the crosshair's player with `cg_draw2D 0`:
the other changes to the engine's code are inside `#ifdef __EMSCRIPTEN__`.

### The page's HUD

- `Module.onSnap(values)`: once for each new snapshot in a game, 80 signed 32-bit numbers, valid only during the call. The
  first is the layout's version, 1. Then: server time, the client's own number, the number of the player shown (another
  one when following), `pm_type`, `pm_flags`, the weapon held, the weapon chosen, the player under the crosshair (-1 for
  none), `eventSequence`, `events[2]`, `eventParms[2]`, `externalEvent`, `externalEventParm`, and then `stats[16]`,
  `persistant[16]`, `powerups[16]` and `ammo[16]`.
- `Module.onEvent(event, parm, other, other2)`: once for each kill (`EV_OBITUARY`), global pickup and team sound.
- `Module.onConfig(index, text)`: each config string but the models' and sounds' names, at a new map and when one changes.
  At a new map a call with -1 comes first: forget the last map's.
- `Module.onServerCommand(text)`: each command the game's code is about to take, such as chat and scores.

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
