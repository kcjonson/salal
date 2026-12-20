# CLAUDE.md

Guidance for Claude Code working in this repository.

## What this is

**Salal** is a small 2D game engine in C++20 and OpenGL. It owns the window, the
frame, input and the scene graph, so the games on top of it only have to be
games. See [README.md](README.md).

**The renderer and the component library are their own repositories**, which
salal fetches, pinned to a tag each: [cedar](https://github.com/kcjonson/cedar)
(`cedar::core`, `cedar::renderer`, namespace `cedar`, headers under
`<cedar/...>`) and [sitka](https://github.com/kcjonson/sitka) (`sitka::input`,
`sitka::ui`, namespace `sitka`, headers under `<sitka/...>`). What is here is
`foundation` (the game PRNG, deterministic math, hash noise, arenas, the task
pool, tunables), `app` and the sandbox. A change to drawing is a change in
cedar and a change to a component is a change in sitka, each its own branch and
PR there, followed by a pin bump here. Where the text below says `renderer` or
`ui`, it means `cedar::renderer` and `sitka::ui`.
[docs/architecture.md](docs/architecture.md), "Three repositories", has the map.

It is being **extracted from worldsim**, which has already implemented this
architecture and is where the code comes from. `foundation`, `renderer`,
`app` and `ui` are in, and worldsim runs on all four.

## Project management: Specboard

Work here is tracked in Specboard over the Specboard MCP. The repo's
`.mcp.json` binds it to the right project, so never ask which one, and never
write the project name or UUID into a committed file, commit message or PR
body. Run `/whats-next` (the `specboard:whats-next` plugin skill) to see
current work and pick up an item; close out with `specboard:complete` once the
change is verified, not before.

Specs live in git, items live on the board. The output of a planning session is
an epic with a linked spec doc under `docs/`, not code. No status files, TODO
lists or progress logs in this repo, and no ticket keys inside spec docs.
Branch names follow `<type>/SAL-123-title` when the item is obvious, a short
descriptive name otherwise. Personal preferences are in the claude-config
repo's `specboard.md`.

## Read this first

- **[docs/architecture.md](docs/architecture.md)** is normative. The four-layer
  stack, what each library owns, the dependency rule, the component model, the
  frame contract, determinism, and the inspector contract. Where it and the
  code disagree, the document is right. Where it says "proposed", it means it.
- **[docs/extraction.md](docs/extraction.md)** is the plan: what comes from
  where, in what order, what it costs, and what is still open.
- **[docs/phase-0-audit.md](docs/phase-0-audit.md)** is the layering audit of
  worldsim, done 2026-10-25: every violation with file and line, the reverse
  knot through `FontRenderer`, and the fix list.
- **[docs/app-carve-out.md](docs/app-carve-out.md)** maps worldsim's
  `libs/engine` into generic and game, directory by directory, and lists what
  `libs/app` is made of.
- **[docs/consumer-requirements.md](docs/consumer-requirements.md)** is what
  the three games need from the engine, and where their own docs conflict with
  these.
- **[docs/renderer-boundary.md](https://github.com/kcjonson/cedar/blob/main/docs/renderer-boundary.md)** is the renderer
  backend-boundary design: the GL leaks the public surface had, the target
  handles and declarations, the backend seam, and the PR sequence that lands it.
- **[docs/shader-hooks.md](https://github.com/kcjonson/cedar/blob/main/docs/shader-hooks.md)** is the base shader's hook
  contract: how a game adds vertex code, and fill hooks that colour a rect per
  pixel, to the one program at build time (`cedar_base_shader()`), the hook
  points, uniform blocks, and what fails the build.
- **[docs/masks.md](https://github.com/kcjonson/cedar/blob/main/docs/masks.md)** is CSS `mask` and `mask-composite` on a
  rect, with content layers (an SVG `<mask>` read by luminance) of shapes
  blended by `mix-blend-mode` for partial coverage: the mapping to
  css-masking-1, what isn't built, the lifetime and coordinate rules, and the
  stencil, alpha and depth builds underneath.
- **[docs/app-api.md](docs/app-api.md)** is the phase 2 design of `app`: the
  frame, input and the per-tick snapshot, scenes, settings and saves, the dev
  server, and the seven PRs that land it.
- **[docs/ui-design.md](https://github.com/kcjonson/sitka/blob/main/docs/ui-design.md)** is the phase 3 design of `ui`,
  decided rule by rule against dual-deck-builder's ui-rendering-spec: where
  salal departs from the spec and why, starting with the ordering model.
- **[docs/ui-plan.md](https://github.com/kcjonson/sitka/blob/main/docs/ui-plan.md)** is the phase 3 PR sequence: the
  renderer changes first, `ui` built in salal, then worldsim's conversion.
- **[docs/testing/README.md](docs/testing/README.md)** is the testing strategy:
  happy-path scripts run by cheap subagent fleets, local scene diffs for
  rendering code, the strict perf suite, and bounded unit tests.

For how the first consumer intends to use this engine, see `tech-stack.md` in
`../asteroids-roguelike/docs/`. Its layer diagram, PRNG choice and primitive
casing predate this repo; the consumer-requirements doc lists the conflicts.

## Sibling repos on this machine

| Path | What it is |
|---|---|
| `../cedar` | The renderer, split out of this repo. `cmake --preset local` builds salal against this checkout instead of the pinned tag |
| `../sitka` | The component library and the input types, split out of this repo. Same preset |
| `../worldsim` | C++20, OpenGL. The source of the code. Active, large. Tracked in Specboard |
| `../asteroids-roguelike` | First new consumer. Design docs complete, no code. No CLAUDE.md, no `.claude/`, no tracking set up |
| `../dual-deck-builder` | Wasteland Wheels. TypeScript today, migrating to C++. Its `docs/ui-rendering-spec/` is a backend-agnostic UI spec abstracted from worldsim and the key reference for `ui` |

All three will consume this engine via CMake FetchContent pinned to a tag.

## Status and what to work on

The build skeleton is in, with CI on Windows, macOS and Linux. **`foundation`
and `renderer` are imported** (plain copies of worldsim at `870dd755` and
`2cc7e40a`, 2026-10-26); `app` is built from worldsim's `libs/engine` slice
(phase 2, below); `ui` is built in salal to [docs/ui-design.md](https://github.com/kcjonson/sitka/blob/main/docs/ui-design.md)
(phase 3, below).
**Phase 0, the audit, is done** (2026-10-25); findings in
[docs/phase-0-audit.md](docs/phase-0-audit.md). Worldsim's `libs/ui` reached
into `libs/engine` through two small headers (`input/InputTypes.h` and
`clipboard/ClipboardManager.h`), its `renderer` reached back into `ui` through
`FontRenderer`, and its `foundation` carried the HTTP dev server with OpenGL
and httplib behind it.

**Phase 0.5, untangling worldsim, is done** (eight PRs, [worldsim#291](https://github.com/kcjonson/worldsim/pull/291) through [worldsim#298](https://github.com/kcjonson/worldsim/pull/298), merged 2026-10-25/26): the dead
includes are gone, the clipboard is a seam, `FontRenderer` is in `renderer`,
the CMake cleanup landed, the dev server left `foundation` for
`libs/engine/debug`, and `InputTypes.h` is in `foundation/input/` with `engine`
off ui's link list (decision D, settled 2026-10-26).

Phase 1 landed (2026-10-26): `foundation` and `renderer` are imported, `v0.1.0`
is tagged, and worldsim consumes this repo. The renderer boundary PRs are under
way, sequenced in [docs/renderer-boundary.md](https://github.com/kcjonson/cedar/blob/main/docs/renderer-boundary.md): PRs 1
to 4 are in (`v0.2.0` to `v0.5.0`), and after them the base shader takes hooks
assembled at build time ([docs/shader-hooks.md](https://github.com/kcjonson/cedar/blob/main/docs/shader-hooks.md)), which took
worldsim's grass deform out of the renderer and into a worldsim hook. Fill hooks,
a game's surface computed per pixel of the rects that name one, followed
(2026-10-31).
`foundation/random/Rng.h` is the engine's game PRNG, dual-deck-builder's `Rng`
ported bit for bit (decision A).

**Phase 2, carving `app` out of `libs/engine`, is done** (2026-10-28), in the
seven PRs [docs/app-api.md](docs/app-api.md) sequences. Salal PRs 1 to 6 are
`v0.10.0` to `v0.15.0`: the input types, the accumulator and `ActionMap` in
`foundation/input/`, then `app`'s clock, GLFW and headless platforms, frame,
scene stack, debug layers and context object, then the GLFW device layer with
gamepads, player slots, key names, capture, axis edges and the clipboard, then
the dev server behind its compile flags, then the settings file and saves, then
the sandbox harness, a scene picker drawn with `Primitives` over worldsim's
renderer-level scenes. Worldsim pinned `v0.15.0` ([worldsim#313](https://github.com/kcjonson/worldsim/pull/313))
and then converted its three GUI apps onto `app` ([worldsim#314](https://github.com/kcjonson/worldsim/pull/314)),
which deleted its own application, scene, input, clipboard and debug code. The
accepted behaviour differences are owned in app-api.md.

**Phase 3, `ui`, is done** (2026-10-30), in the PRs [docs/ui-plan.md](https://github.com/kcjonson/sitka/blob/main/docs/ui-plan.md)
sequences: four renderer PRs, then `ui` built in salal (core, layout, input,
focus, theme and tokens, icons, animation, overlays, and the display, control
and overlay components), then worldsim's conversion in three PRs, [worldsim#322](https://github.com/kcjonson/worldsim/pull/322)
to [worldsim#324](https://github.com/kcjonson/worldsim/pull/324). Worldsim runs entirely on salal's ui at `v0.29.0`, keyboard and
mouse only, with its `libs/ui` and the bridge deleted. The scene diff and the
happy-path scripts were deferred and are still to do; the perf suite is in, and
so is `display: Grid`, which followed.
Phase 2b, audio, is deferred along with decision B (far future; don't propose
it as next work). The extraction doc has the detail and the reasoning for the
order.

Each extraction phase is its own branch and PR **in worldsim**, converting it to
consume this repo. Not one giant branch: worldsim is active, and a long-lived
extraction branch against an active repo is the standard way this fails.

## Hard rules

**The dependency rule.** A library may depend only on layers below it, enforced
through CMake target dependencies. No cycles.

```
app                             salal
 |
sitka::ui, sitka::input         sitka
 |
cedar::renderer, cedar::core    cedar

foundation                      salal, beside the stack: it links none of the above
```

A consuming game's simulation layer may depend on neither `cedar::renderer` nor
`sitka::ui`.
That is what keeps determinism and headless testing possible in the games, and
it is the first thing that quietly breaks if nobody is watching.

**Two seams.**

- The fixed-step loop is a **tick function the platform calls**, not a loop that
  owns `main()`. A tick function is testable headlessly, and the platform, not
  the engine, owns the frame.
- The HTTP dev server sits behind a compile flag. No listening sockets in a
  shipped build. `SALAL_DEV_SERVER` is defined in Debug and RelWithDebInfo
  unless `SALAL_WITH_DEV_SERVER` is off, and in Release only with
  `SALAL_DEV_SERVER_IN_RELEASE`; elsewhere `DevServer`'s calls are inline
  no-ops and nothing links cpp-httplib, which the layering check holds to.
  Worldsim's apps turn the server on where `app::kDevServerCompiledIn` is true,
  or for `--http-port`, so a plain Release launch opens no socket and logs
  nothing.

These are cheap now and expensive once three games depend on the API.

**Do not change worldsim's behaviour as a side effect.** A layering violation
found there is a finding to record, and fixing it is a separate branch and PR in
that repo.

**Do not implement games here.** Game logic, scenes, data and art belong to the
consuming repos. If something feels game-specific, it is.

## Conventions

Worldsim's, so code moves between the repos without reformatting.
`.clang-format` and `.clang-tidy` are copied from there.

**`../worldsim/docs/technical/cpp-coding-standards.md` is the source of truth**,
and it overrides whatever the existing code happens to do.

| Thing | Style |
|---|---|
| Classes, structs, enums | `PascalCase` |
| Functions and methods | `camelCase` |
| Variables and members | `camelCase`, no prefix |
| Constants | `k` prefix |
| Files | headers and implementation side by side, `#pragma once` |

Tabs, width 4, column limit 140, braces attached, designated initializers where
a call takes several parameters.

**Names are whole readable words.** No one- or two-letter variables,
parameters or namespace aliases (`namespace P = cedar::Primitives` is out:
write `Primitives::drawRect`, or a `using` of whole-word names). Loop indices
and `x`, `y`, `z` are the exceptions. Where CSS or SVG names a thing, its name
is used even when it is a single letter (the `a` to `f` of a transform matrix),
since following CSS's names outranks this rule. Older code that breaks this is
legacy, not a pattern to copy.

> **A discrepancy worth knowing.** Worldsim's `CLAUDE.md` said
> "Classes/Functions: PascalCase" with `LoadTexture` as the example, while its
> coding-standards doc says functions are `camelCase` with `loadTexture()` and
> is declared the source of truth. Fixed in
> [worldsim#289](https://github.com/kcjonson/worldsim/pull/289), but an older
> checkout will still have the wrong line. **Functions are `camelCase`.**

Memory: prefer stack allocation, smart pointers over raw, memory arenas for
temporaries, resource handles for assets. Structured logging with categories,
`LOG_DEBUG` through `LOG_ERROR`.

**Terminology:** worldsim says "scene", not "screen". `SplashScene`. The
consuming games' design docs say "screen" because that is clearer for a player;
in code it is a `Scene`.

**Scripts and tooling:** New scripts and tooling are Node (ESM, `.mjs`, no
dependencies unless there is a `package.json` for them). No Python.

## Clean code, no legacy

Worldsim's rule, and it applies here. When you replace something, delete what it
replaced in the same commit. No `useNewSystem` flags, no fallback paths, no
functions kept "for reference", no version suffixes, no TODO comments about
removing legacy code. One way to do each thing.

## Verifying changes

There is no game in this repo, so the verification loop is the **sandbox app**
plus the HTTP dev server. The sandbox (`apps/sandbox`) runs worldsim's
renderer-level test scenes (`sdf_minimal`, `polygon`, `arc`, `polyline`,
`blend` and `input_test`), `fill_hook` (the renderer tests' fill hook, which the
sandbox's base shader is assembled with), `border` (rect borders on some sides, and dashed), `mask` (CSS masks: the player visibility cover with soft edges, every case of its value test), ui's (`ui_order`, `ui_text`, `ui_theme`,
`ui_layout`, `ui_grid`, `ui_clip`, `ui_scroll`, `ui_input`, `ui_focus`, `ui_icons`, `ui_motion`, `ui_display`,
`ui_controls`, `ui_overlays`, `ui_overlay_components` and `ui_drag`) and the perf suite's (`perf_quads`, `perf_text`,
`perf_world`, `perf_ui` and `perf_mask`) on the GLFW platform, under a scene picker built from ui's ListRows (F1, or the tab in the bottom-right corner; `/api/state?what=picker`
has its state and the tab's and rows' bounds). It serves the dev server on
127.0.0.1:8090 in Debug and RelWithDebInfo (`--http-port <port>` for another).
Run `build/apps/sandbox/Debug/sandbox.exe --scene=<name> --background` in the
background, which starts in that scene with the picker closed, its window behind
every other window and unfocused, and stop it with
`curl "http://127.0.0.1:8090/api/control?action=exit"`, which answers once the
app is torn down and the port is free.

Every launch an agent makes passes `--background`, whatever it is for (a
happy-path pass, a screenshot, a subagent's check): without it the window lands
on top of Kevin's work and takes the keyboard. Two launches go without it, and
only these: one made for Kevin to test something by hand, and one he asked for.
When in doubt it is a background launch. `scripts/perf.mjs` is the scripted
exception and launches in the foreground itself, since a covered window isn't
presented the same way and its timings wouldn't compare.

`/api/ui/screenshot`, `/api/ui/tree` for element bounds, `/api/ui/lint` for
layout invariant violations (expect `"count":0` before screenshotting
anything), `/api/input` for synthetic input (an injected pointer event puts the
pointer at x,y and in the window: the position holds until the real cursor's
next move, button or scroll, and `pointerInWindow` until its next enter or
leave; `keydown,ctrl` holds Ctrl for the events after it, across requests,
until `keyup,ctrl`, and so do `shift`, `alt` and `super`), `/api/control` for scene
switching, pause, `step&ticks=<n>` and shutdown. Those five are the contract
every app exposes; an app with no ui answers tree and lint empty. The rest are
health, metrics, `/api/state?what=` (`scene` is every app's), the game's
`/api/dev/<verb>` routes, two SSE streams and an index page; games register
routes, control actions and state providers ([docs/app-api.md](docs/app-api.md),
"Dev server"). Don't check coordinates by eye.

This is a native app rendering every frame, not a web page. Shut it down as soon
as you are done with it.

Every app with an `applicationName` writes its log to
`<temp>/<applicationName>/logs/`, one file per run, and its crash reports, a
minidump on Windows and the run's log beside each, to `crashes/`, pruned at each
start ([docs/app-api.md](docs/app-api.md), "Logs and crash reports"). The
sandbox's are under `%TEMP%\sandbox\`.

The reports are for agents; nobody reads them by hand. When told an app crashed,
read the newest `crashes/<run>.txt` and the log beside it before asking what
happened: the report names the crash and gives the file and line of each frame.
The `.dmp` is for when the report isn't enough, and reading it takes a
command-line debugger (`cdb`, from Debugging Tools for Windows).

## Build

Worldsim's arrangement: CMake 3.25+ with vcpkg (`VCPKG_ROOT` set), Ninja on
macOS and Linux, Ninja Multi-Config with MSVC on Windows, ccache in front of
both. `CMakePresets.json` is worldsim's, unchanged.

```
cmake --preset windows        # or: cmake --preset default -DCMAKE_BUILD_TYPE=Debug
cmake --build --preset windows
ctest --test-dir build -C Debug
```

Those fetch cedar and sitka at the tags the root `CMakeLists.txt` pins. To build
against checkouts beside this one, `../cedar` and `../sitka`, use the `local`
preset (`cmake --preset local -DCMAKE_BUILD_TYPE=Debug`, `cmake --build --preset
local`), which sets `FETCHCONTENT_SOURCE_DIR_CEDAR` and
`FETCHCONTENT_SOURCE_DIR_SITKA`. Their tests are built and run in their own
repos, not here.

Configure and build from a shell with the MSVC environment: `cl` on PATH plus
`INCLUDE` and `LIB`. Worldsim's `scripts/setup-msvc-env.ps1` persists those to
the User environment, so any new shell has them. A Visual Studio developer shell
(or `vcvars64.bat`) works too, but it repoints `VCPKG_ROOT` at the VS-bundled
vcpkg (no binary cache, every port built from source). A top-level configure
refuses that toolchain, before project() installs anything. Set `VCPKG_ROOT`
back to your own checkout, then configure with `--fresh` or delete `build/`: the
first configure binds the toolchain, and fixing `VCPKG_ROOT` later won't rebind it.

The `windows` preset picks MSVC by setting `CC` and `CXX` to `cl` in its
environment, which CMake reads only on a build dir's first configure, so later
`cmake --preset windows` runs keep the cache. A `build/` first configured with
the wrong compiler or vcpkg, or one an older preset broke (it deleted the cache
and `find_package` has failed since), needs one `cmake --fresh --preset windows`,
or delete `build/`.

`foundation` and `renderer` are worldsim's code, imported as plain copies.
`app` is worldsim's `libs/engine` slice rebuilt to [docs/app-api.md](docs/app-api.md),
in namespace `app`. `ui` is built in salal to [docs/ui-design.md](https://github.com/kcjonson/sitka/blob/main/docs/ui-design.md),
ported from worldsim's `libs/ui` where its code still applies, in namespace
`ui` with its headers under `ui/` (`#include <sitka/Component.h>`). `app` links it and
gives every scene a context (`Scene::ui()`). The casing of the imported
renderer's namespaces (it has both `Renderer` and `renderer`) is an open
worldsim follow-up. Blame and history for imported code live in worldsim;
`git remote add worldsim ../worldsim && git fetch worldsim` makes
`git blame worldsim/main -- libs/<lib>/<file>` work from here.

The renderer's base shader is assembled and compiled into each consumer at build
time by `cedar_base_shader()` ([docs/shader-hooks.md](https://github.com/kcjonson/cedar/blob/main/docs/shader-hooks.md)),
with the consumer's vertex and fill hooks, so no shader files sit beside an executable; it ships
no fonts: a game hands `FontRenderer::Initialize` its atlases, each a PNG and
the JSON msdf-atlas-gen wrote with it (glyphs by code point, either `yOrigin`,
kerning applied), under a `FontFamily` id the game defines, and names its default
family; a bad set comes back as `false` with the reason logged, never a process
exit, and a glyph whose quad reads into another's in the atlas is a warning at
load. `scripts/convert-font-atlas.mjs` converts an atlas JSON in salal's old
layout (worldsim's `tools/generate_sdf_atlas`). Text is UTF-8, measured, laid out
and wrapped by code point: one the atlas lacks draws as U+FFFD, or `?` without
it, and so does each ill-formed sequence. Glyph quads carry their atlas and its
range, so `drawGlyphs` takes no family, and wrapped text carries the family and
scale it was wrapped in. `drawGlyphShadow` draws the same quads as a shadow or
halo, grown by a spread and softened by a blur in the text mode, as far as the
atlas's distance field reaches: half its `distanceRange` past the outline, so a
game that wants a wide halo generates its atlas with a wide range.

A theme is Design Tokens (2025.10, with the Resolver module) loaded at run time
into `sitka::Theme` ([docs/ui-design.md](https://github.com/kcjonson/sitka/blob/main/docs/ui-design.md), "Theme"). ui's own
tokens are `libs/ui/tokens/ui.tokens.json`, three tiers, always the bottom
layer. `sitka_tokens(<target> <dir>)` (`cmake/SitkaTokens.cmake`) runs
`sitka_tokens_tool`, a host tool built in-tree on nlohmann-json, which checks
the folder over ui's tokens in every mode, embeds it, and generates typed
`<ns>::styles` and `<ns>::tokens` handles, so a misspelt style doesn't compile.
A game registers its families with the theme by the names its tokens use, a
role's faces under one name with their weights, and a style's `fontWeight`
picks the face.

Consumers inherit `-ffp-contract=off` from `salal::foundation` on GCC and Clang;
cedar and sitka compile their own sources with it and don't pass it on.
The deterministic math and hash noise are header-inline polynomials; Clang fuses
`a*b+c` into an FMA on arm64 and the golden bit patterns, computed on x64,
moved by one ULP the first time the tests ran on macOS. Do not drop the flag.

Each lib's `*.test.cpp` files become `salal_<lib>_tests` through
`salal_add_tests` in `cmake/SalalTesting.cmake`.
Targets are `salal_<lib>` behind `salal::<lib>` aliases, so a FetchContent
consumer's own `ui` or `engine` can't collide, and `SALAL_BUILD_UI` (which
decides whether sitka builds `sitka::ui` or the input types alone),
`SALAL_BUILD_APP`, `SALAL_BUILD_SANDBOX` and `SALAL_BUILD_TESTS` (on standalone,
off as a subproject) switch off what it doesn't link. `SALAL_WITH_DEV_SERVER`
(on) and `SALAL_DEV_SERVER_IN_RELEASE` (off) hold for a subproject too, so a
game sets them in its own configure; a configuration of the game's own (a
"Profile") gets no server. CI
(`.github/workflows/ci.yml`) builds and tests on Windows, macOS and Linux and
checks clang-format 21.

Dependencies: `opengl`, `glfw3`, `glew`, `glm`, `nlohmann-json`, `stb`,
`nanosvg`, `cpp-httplib` (app's dev server; a game configured with
`SALAL_WITH_DEV_SERVER` off needn't have it), `gtest`, `benchmark`, and
`glslang` with its `tools` feature as a host dependency, whose
`glslangValidator` checks the base shader at build time (a FetchContent
consumer adds it to its own manifest), and `msdfgen` without its default
features, also a host dependency, which `sitka_icons(<target> <dir>)`
(`cmake/SitkaIcons.cmake`) builds its icon tool on: every SVG in the folder
checked against ui-design.md's icon rules, one MSDF atlas, its JSON and a name
table embedded in the target (a game that builds no icons needn't have it).
A game's vector art embeds the same way, with no dependency of its own:
`cedar_art(<target> <dir>)` (`cmake/CedarArt.cmake`) runs `cedar_art_tool`,
built with the renderer, which checks every SVG in the folder against what
`cedar::loadSVG` reads through nanosvg (no filters, masks, clip paths, text,
images, patterns, markers, `<use>` or `<style>`, failing the build naming the
file, line and element) and embeds it, so `<ns>::art(name)` hands loadSVG's
byte-span overload a file's bytes and nothing is staged beside the exe. A game
that loads SVG from disk instead resolves the path itself
(`cedar::findResource`) and can check what it reads with the same
`cedar::svg::checkArt` by linking `cedar::svg_build`; `SVGLoader` takes no
asset root.
The art check and ui's icon check share one scanner of SVG markup
(`renderer/vector/SvgMarkup.h`). `cedar::appendShapeMesh` tessellates a
loaded shape, optionally under a CSS `transform: matrix()`
(`cedar::AffineTransform2D`) with SVG's `vector-effect:
non-scaling-stroke` and a CSS `filter: brightness()` (`ShapeMeshArgs`), which is
how a game maps flat art onto a skewed face with its lines kept at their width.
`Primitives::drawInstanced` takes an optional `IndexRange` to draw part of an
uploaded mesh.
`salal_windows_manifest(<target>)` (`cmake/SalalWindows.cmake`) declares a
game's executable per-monitor DPI aware (V2) on Windows, which the ui's scale
from the window's resolution rests on ([docs/app-api.md](docs/app-api.md), "UI
scale"); it does nothing elsewhere.
Worldsim's `pugixml`, `lua` and `sol2` serve its `assets` target and stay behind.
An audio library is proposed and not decided
(worldsim has none; `miniaudio` is the recommendation).

## Testing

[docs/testing/README.md](docs/testing/README.md) is the strategy. In short:
look for actual regressions, since every game's art is prototype and nothing
is protected pixel for pixel.

- Before committing, run the relevant happy-path scripts
  (`docs/testing/happy-path/`) as a manual regression pass with the cheapest
  subagent fleet that can, using judgement, not exact comparison. A feature
  adds its lines.
- Drawing or rendering changes also diff the sandbox scenes against `main`,
  locally, never in CI, with no baselines committed.
- Batching, shader, ui walk or app frame changes run the perf suite against
  `main` (`node scripts/perf.mjs compare`). Performance is strict.
- Unit tests (gtest) on real math, bounded: check for duplicates first. GL
  tests assert computed values, never stored images.

No tests on feel.

## Open decisions

Don't guess at these; ask. The record, each with its question, evidence and
what it came to, is [docs/open-decisions.md](docs/open-decisions.md). One is
still open: audio, which is deferred and sits on the board with the work it
gates. Dual-deck-builder's UI spec is the reference, taken rule by rule in
[docs/ui-design.md](https://github.com/kcjonson/sitka/blob/main/docs/ui-design.md), not adopted wholesale.

Resolved since the first version of this file: work is tracked in Specboard
(see above). Input types in `foundation/input/`, poller in `app`, settled
2026-10-26 (decision D). The engine's game PRNG is dual-deck-builder's `Rng`,
in `foundation/random/Rng.h`, with Pcg32 and SplitMix64 kept for worldgen, and
the ECS core stays in worldsim, both settled 2026-10-26 (decisions A and E).
Vector/SVG conventions (H) and multi-device focus (I) are settled, and the
dual-deck-builder golden corpus (J) is dropped.
The "engine-extraction.md" item is dropped; that file never existed in
worldsim, and the plan is [docs/extraction.md](docs/extraction.md).
