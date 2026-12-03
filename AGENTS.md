# AGENTS.md

KShip: a personal hard fork of Ship of Harkinian (OoT PC port, C/C++20, CMake + Ninja). It adds quality-of-life features and extra functionality and is not meant to be merged back into the original project.

## Language
- Prompts are usually German. Code, identifiers, comments, docs and commit messages are English only.

## Git
- Remote names are inverted: `origin` = `HarbourMasters/Shipwright` (the original project), `upstream` = `Klebestreifen/Klebis-Shipwright` (this fork).
- Work on `modded` (tracks `upstream/modded`). `develop` mirrors the original project and is read-only: never commit to it.
- `modded` regularly merges `origin/develop`. See what is fork-specific with `git diff origin/develop...HEAD --stat`.
- Never push; the user pushes manually.
- Commits are allowed and must end with a `Co-authored-by: <agent or model name> <email>` trailer identifying the agent.
- `libultraship/` and `torch/` are submodules (`git submodule update --init`). Do not edit them.
  - `libultraship` (LUS) is the engine layer: libultra reimplementation, Fast3D renderer, resource loading, audio, input, CVars and the ImGui framework `soh/soh/SohGui` builds on.
  - `torch` converts ROM data into the resources LUS loads from the `.o2r` archives.

## Build (in the devcontainer)
- Build in the devcontainer, not on the host. Check for a running one first:
  ```sh
  docker ps --filter label=devcontainer.local_folder --format '{{.ID}} {{.Label "devcontainer.local_folder"}}' | grep 'Shipwright$'
  ```
  If none is running, ask the user to start it instead of building on the host.
- Run commands as `vscode` in the mounted repo; the default `root` leaves root-owned files in the repo:
  ```sh
  docker exec -u vscode -w /workspaces/Shipwright <id> cmake --build build-cmake-debug
  ```
- `docs/BUILDING.md` and `.vscode/tasks.json` use `build-cmake`; this fork uses `build-cmake-debug` and `build-cmake-release` instead.
- Both are symlinks into the container's `/tmp`, so they dangle on the host and after the container is recreated. Recreate and reconfigure from the repo root: `fish scripts/linux/klebi/cmake-config.fish`
- Debug binary: `build-cmake-debug/soh/soh.elf`. Release: `cmake --build build-cmake-release --config Release`.
- Sources are globbed with `CONFIGURE_DEPENDS`; new files need no CMakeLists edits.
- `soh/properties.h` and `soh/src/boot/build.c` are generated at configure time; edit the `.in` files.
- `GenerateSohOtr` (part of the default build) packs `soh/assets/custom` into `soh.o2r`. It also overwrites `soh/assets/custom/shaders` from libultraship, so never edit shaders there.
- `ExtractAssets` builds `oot.o2r`/`oot-mq.o2r` from the ROMs in `roms/`. `ExtractAssetHeaders` fails on purpose: the headers under `soh/assets` are checked in and cannot be regenerated.
- Version and name live in the root `CMakeLists.txt` (`project(KShip VERSION x.y.z)`, `PROJECT_BUILD_NAME`); the patch number picks the NATO code word.

## Verification
There is no test suite. Verify with a build plus the three checks CI runs:
- Format with clang-format 14 only; other versions produce diffs that fail CI.
  - Devcontainer: `./run-clang-format.sh`, or `clang-format-14 -i <file>` for one file.
  - Host (has only a newer `clang-format`): `CLANG_FORMAT="uvx clang-format@14" ./run-clang-format.sh`.
- `./scripts/check-whitespace.sh` (`--fix` strips trailing whitespace; tabs are fixed by hand). It only sees tracked files, so `git add` new files first.
- `./scripts/lint-json.sh` (`--fix` reformats) for JSON in `soh/assets/custom`: 4-space indent, no comments. Run it on the host: the devcontainer's jq 1.6 rewrites floats like `5.0` to `5`, so it reports false failures there and `--fix` would damage the files.
- Ignore `soh/format.sh`; it is a stale decomp leftover.

Behaviour is only verified by playing. After a change, offer the user a manual test plan: the feature itself, edge cases, vanilla behaviour with the CVar off, other features on the same hook, randomizer and Boss Rush, saves.

## Code layout
- `soh/src`, `soh/include`: the OoT decompilation (C). Keep it as close to zeldaret/oot as possible. The preferred change is adding `GameInteractor_Should(VB_...)` calls. Other edits (new menu states, struct fields, call sites for new hooks) are allowed only when a VB or hook in port code cannot do the job, must be as small as possible, and need the user's agreement first. Put the logic in `soh/soh` and keep only the dispatch in the C file, as the speedrun and Archipelago file select menus do. The existing `CVarGet*`, `IS_RANDO` and `IS_BOSS_RUSH` checks there are legacy, not a pattern to copy. Headers here are not clang-formatted.
- `soh/soh`: port code (C++). New code goes here.
- `soh/assets`: checked-in generated headers, `custom/` (goes into `soh.o2r`), `yml/` (torch extraction config). Never format it.

## Adding or changing an enhancement
- One file per feature in `soh/soh/Enhancements/<Category>/<Name>.cpp`; see `QoL/Autosave.cpp`.
- Hook behaviour with `COND_HOOK` / `COND_VB_SHOULD` gated on a CVar, instead of patching `soh/src`. Hooks: `game-interactor/GameInteractor_HookTable.h`; VB ids: `game-interactor/vanilla-behavior/GIVanillaBehavior.h`.
- End the file with `static RegisterShipInitFunc initFunc(RegisterFn, { cvarName });` so it re-runs when the CVar changes.
- `COND_HOOK`, `COND_ID_HOOK` and `COND_VB_SHOULD` unregister their previous hook on every re-run; `REGISTER_VB_SHOULD` does not, so do not use it in a re-runnable function.
- Prefer a VB over a hook that runs every frame.
- Hooks run in no guaranteed order. Behaviour that could conflict on the same VB belongs in one handler, as in `randomizer/hook_handlers.cpp`.
- Adding a VB: one per vanilla behaviour, named after what the game does at that point, never after the override (`VB_SKIP_X`, `VB_ALLOW_Y`). Insert it alphabetically in `GIVanillaBehavior.h` with the usual `result`/`args` comment.
- Name CVars through the macros in `soh/soh/cvar_prefixes.h` (`CVAR_ENHANCEMENT("Name")`).
- Menu entries are `AddWidget(...)` calls in `soh/soh/SohGui/SohMenu*.cpp`.
- If a change alters the randomizer save layout (enum-indexed arrays), add a step to `kSteps` in `soh/soh/SaveMigration.cpp`; see `SaveMigration.h`.

## Conventions
Full list in `docs/CODE_GUIDELINES.md`. The ones most often missed:
- C++ only, UpperCamelCase file names, `.h` headers with `#pragma once`.
- Always brace `if`/`for`/`while`/`case`; no `new`/`delete`, `goto` or `const_cast`.
- `SPDLOG_*` macros, not `LUSLOG`.
- No bare `assert`: log, `assert(false)`, then return early.

## Local data
- `roms/`, `local/`, `_packages/` and `*.o2r` are untracked personal data (ROMs, real saves, built appimages). Never commit them.
- `local/install-save.fish` overwrites the real saves in `~/.local/share/soh/`. Do not run it.
