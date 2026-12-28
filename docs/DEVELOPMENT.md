# Development

Built with [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG), [CMake](https://cmake.org) and [vcpkg](https://vcpkg.io). Releasing is in [RELEASING.md](RELEASING.md).

## Prerequisites

- [Git](https://git-scm.com/) and [CMake](https://cmake.org/download/) 3.21+.
- The `vcpkg` and `CommonLibSSE-NG` submodules: clone with `--recurse-submodules`, or run `git submodule update --init --recursive`.
- Windows: [Visual Studio 2022 or newer](https://visualstudio.microsoft.com/) (or the standalone Build Tools) with **Desktop development with C++**, which provides MSVC, CMake and Ninja.
- Linux (cross-compilation, as CI does): LLVM/Clang (`clang-cl`, `lld-link`, `llvm-lib`, `llvm-rc`, `llvm-mt`), [Ninja](https://ninja-build.org/) and [xwin](https://github.com/Jake-Shadle/xwin) with the Windows SDK and MSVC CRT fetched once by `xwin splat --output ~/.xwin`. The first configure creates TitleCase symlinks inside `~/.xwin` (lld-link is case-sensitive); the originals are untouched.

## Build

Windows, from a **Developer Command Prompt for VS** (or after `vcvars64.bat`), so `cl.exe` and the Windows SDK are on `PATH`:

```bash
cmake --preset release-windows
cmake --build --preset release-windows
```

The DLL lands in `build/msvc/livery.dll`. In VS Code, `.vscode/tasks.json` runs the same commands inside the VS developer environment; the default build task (`Ctrl+Shift+B`) builds and deploys.

Linux: `./scripts/build.sh`, or the `release-linux` preset; the DLL lands in `build/release-linux/livery.dll`.

Every build writes `BuildInfo.h` (`cmake/BuildInfo.cmake`) with the version, `git describe --tags --always --dirty` and the branch, and Livery.log's first line names them: `Livery 1.1.1 loaded (v1.1.0-11-gfc6b19c-dirty on feat/build-info)`. Check it before reading an in-game result: another worktree's build, or one with local edits (`-dirty`), shows there. The next line names the game's runtime (`Skyrim runtime 1.6.1170.0`), for a report from another game version.

## Deploy

The `deploy` target copies `livery.dll`, its PDB and the `Data/SKSE/Plugins/Livery` folder (skin fonts and textures) into `<deploy dir>/SKSE/Plugins/`. No INI or palette is deployed; the plugin creates them on first start.

The deploy directory is, in order: `-DDEPLOY_DIR_OVERRIDE=<path>` given at configure time; `$SKYRIM_MODS_FOLDER/livery`; `$SKYRIM_FOLDER/Data`; else `build/<preset>/deploy/`. Copy `.env.example` to `.env` to set the environment variables.

```bash
# Windows: pin the destination once, then build the deploy target
cmake --preset release-windows -DDEPLOY_DIR_OVERRIDE="C:/path/to/MO2/mods/Livery"
cmake --build --preset release-windows --target deploy

# Linux (deploy.sh sources .env)
./scripts/deploy.sh
```

## Parallel worktrees

Each agent works in a worktree of its own (CLAUDE.md §3 Parallel work). The submodules come from the shared tree's copies, with no download:

```bash
git worktree add ../Livery-<topic> -b <type>/<topic> main
cd ../Livery-<topic>
git submodule update --init --reference C:/Dev/Skyrim/Livery/lib/commonlibsse-ng lib/commonlibsse-ng
(cd lib/commonlibsse-ng && git -c protocol.file.allow=always -c submodule.extern/openvr.url=C:/Dev/Skyrim/Livery/lib/commonlibsse-ng/extern/openvr submodule update --init extern/openvr)
git -c protocol.file.allow=always submodule update --init --reference C:/Dev/Skyrim/sarrai-common lib/sarrai-common
git -c protocol.file.allow=always -c submodule.lib/vcpkg.url=C:/Dev/Skyrim/Livery/lib/vcpkg submodule update --init lib/vcpkg
```

A fresh configure and build takes about 3 minutes. Without `DEPLOY_DIR_OVERRIDE` (the worktree has no `.env`), the deploy target copies to the worktree's own `build/msvc/deploy/`. Remove the worktree and its branch once merged (`git worktree remove ../Livery-<topic>`, `git branch -d <type>/<topic>`).

## Tests

Unit tests in `test/` use [Catch2](https://github.com/catchorg/Catch2) and build without CommonLibSSE, so only pure-logic code (no `RE::` / `SKSE::` APIs) can be tested. `test-windows` takes Catch2 from vcpkg; `test-linux` uses the system Catch2 3 package.

```bash
cmake --preset test-windows
cmake --build --preset test-windows
ctest --preset test-windows
```

## In-game testing

`[Debug] AllowConsole=1` in `Livery.ini` lets the console open over the window. The plugin never writes this key; add it by hand. The console's key opens the console while no text field in the window takes typing, and every input goes to the console until it closes. Never save from the console while the window is open: the window normally takes every input so that no save is made then, and such a save keeps the live preview's copies and the NPC's movement block.

`[Debug] DumpBiped=1` makes the preview log, before and right after each change it makes and as it ends, which armor and addon each biped slot of the character holds (now and as last attached) and every skinned shape under their third-person 3D with its armor node and body-part partitions (`(off)` for a hidden one). The "before" lines show what the last actor update left, the first of them what the character wore as the window opened. Use it when armor that came off stays visible. The plugin never writes this key; add it by hand.

`[Debug] VariationTest=Skyrim.esm, Cloaks of Skyrim.esp` (plugin file names, comma-separated, ASCII case ignored) tunes the Dress page's Variations (docs/wardrobe-storage.md §8.6) on real plugins. At data load the plugin writes every armor those plugins define to `LiveryArmorList.tsv` beside `Livery.log` (UTF-8, tab-separated, rewritten at each start: Plugin, FormID, Name, BaseName, Slots, Type, Playable, Enchantment, Template, ArmorAddons, ArmorClass) and logs per plugin how many it defines and how many count as held, or that it is not loaded. Each window but Save only then lists their playable, named armor on a body slot as items nobody carries, which Variations counts as held by an outfit, and the log tells why it lists each row. A name that matches no plugin keeps that log with the real outfits alone. Ticking such a row gives a copy as any outfit's item would, so use a test save. The plugin never writes this key; add it by hand.

`[Situations] DressInterval=0.25` sets the seconds between two redresses while a situation change has several people to dress (one per poll). Values outside 0.05 to 1 are brought into that range, and a missing or unreadable value keeps 0.25. The plugin never writes this key either; add it by hand. A lower value dresses a crowd faster at the cost of more redresses per second.

The Wardrobe's storage of real items (docs/wardrobe-storage.md) is always on; `[Player] Equipment` (§6.1) sets the player's part in it. Test it on a save of its own: a save with stored items that a Livery without this feature saves again loses the container's record with the loans and designations, so use Release everyone first before going back.

If a co-save is lost, the stored items are still in the container, and Livery takes it again as its window opens (`Storage: adopted container FF...... holding N item(s)`). With several such containers it uses none and the log names each (`is one of N no co-save record names`); `Livery.log` also names the container at each load (`Storage: container FF...... holds N item(s)`) and at its creation. In the console, `prid FF......`, then `enable` and `moveto player` bring it to the player, where it opens like any wardrobe.

## Translations

Every player-facing text is an entry of `LIVERY_STRINGS` in `src/Strings.h` (an id and its English, whole sentences with `{0}`, `{1}`... for the values); the code reads it through `Strings::Get` / `Format` and the window's `RunLine`. `Data/Interface/Translations/Livery_<LANGUAGE>.txt` translates it (docs/design.md §10). When a text is added or changed:

1. Add or change its line in `Livery_JAPANESE.txt`, at the same place in the table's order. The file is UTF-16 LE with a byte order mark; edit a UTF-8 copy and convert it back, or open it in an editor that keeps the encoding.
2. Rewrite `Livery_ENGLISH.txt`, the translators' template: `liveryTests "[.write-template]"` (the test binary, after `cmake --build --preset test-windows`).

`ctest` fails while `Livery_ENGLISH.txt` differs from the table or `Livery_JAPANESE.txt` lacks a text. The Japanese glossary: デフォルト for default, katakana loanwords over paraphrases, full-width （）, short labels.

## Git hooks

`lefthook.yml` defines a commit-msg check (Conventional Commits: `feat`, `fix`, `chore`, `refactor`) and pre-commit formatting and lint checks. To enable them, install [Lefthook](https://github.com/evilmartians/lefthook) and run `lefthook install`; the checks need `clang-format`, `clang-tidy`, `cmake-format`, `shellcheck`, `dprint` and `vale`.

## Updating CommonLibSSE-NG

The script pins the submodule to a release tag (`v*`) on the `ng` branch and stages it; without an argument it picks the latest tag.

```bash
./scripts/update.sh          # latest release tag
./scripts/update.sh v10.1.0  # a specific tag
git commit -m "chore(deps): update CommonLibSSE-NG to v10.1.0"
```

## Nexus Mods page

`docs/nexus/description.bbcode` is the Nexus Mods page as pasted into its editor, maintained by hand. When a change makes it stale, edit it and paste the whole file into the Nexus Mods page editor; keep its Requirements, Installation and Compatibility in step with the `<!-- nexus:start/end -->` block in `README.md`.

## CI

| Workflow       | Trigger                                                                                               | What it does                                                                                                                              |
| -------------- | ----------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------- |
| `ci.yml`       | PRs to `main` touching `src/`, `test/`, `cmake/`, `vcpkg.json`, `CMakeLists.txt`, `CMakePresets.json` | `clang-format` (ubuntu) → `test-linux` and `build-linux` (ubuntu) and `test-windows` + `build-windows` + `clang-tidy` (windows, parallel) |
| `release.yml`  | Push of a `v*` tag                                                                                    | Builds, packages via `scripts/package.sh`, publishes a GitHub Release with zip + PDB                                                      |
| `lint.yml`     | PRs touching `scripts/`, `README.md`, or `docs/`                                                      | Runs shellcheck on shell scripts, plus dprint formatting and Vale prose checks on Markdown                                                |
| `pr-title.yml` | PR opened/edited/reopened/synchronize                                                                 | Checks PR title follows Conventional Commits (`feat`, `fix`, `chore`, `refactor`)                                                         |

`setup.yml` is left over from the repository template; it only runs in a repo newly created from a template.
