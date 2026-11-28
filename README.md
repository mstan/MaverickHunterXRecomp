# MaverickHunterXRecomp

Private **0.2.1** integration for **Mega Man Maverick Hunter X, USA v1.01 /
ULUS10068**, using [PSPLLR](https://github.com/mstan/pspllr). The Windows player
uses D3D11; the native Linux player uses SDL3/OpenGL. Native HLE and68,550 AOT
sites retain the accepted explicit interpreter residual; JIT/IR remain disabled.
This is the qualified title integration, not arbitrary-ISO emulation.

Version0.2.1 fixes Launch Octopus's sky cutoff near water by preserving the
shared edges of its original adjacent sky panels. The reported Sound-menu and
armored-victory wobble are deferred at the owner's request until another report;
bounded reproduction checks have not established their cause. The engine's
[feedback record](https://github.com/mstan/pspllr/blob/feature/psp-ui-mods-widescreen-20261103/docs/handoffs/PSPLLR-VIDEO-FEEDBACK-20261105.md)
retains evidence and limits. PSPLLR toolkit and PSP Menu remain at0.2.0.

The shared PSP-themed recomp-ui menu opens directly with bundled Python.
Fresh profiles enable widescreen with **Fit to screen** and quality1x. Fixed16:9,
21:9 and32:9, internal resolution and real supersampling remain optional.
Explicit saved Off/aspect/quality/controller/audio choices survive updates.
Title hooks are documented in [src/mods/README.md](src/mods/README.md).

## Play

Download the matching platform asset from the private
[v0.2.1 release](https://github.com/mstan/MaverickHunterXRecomp/releases/tag/v0.2.1).
Windows: extract the entire ZIP and open **MaverickHunterX.exe**. Linux: make the
AppImage executable and open it. Supply your own USA v1.01 UMD ISO; it is not
included. Its size is470,515,712 bytes and SHA256 is
`da9d4b1a4af58a8e7b4fab325dcc95c44df7e2124f9b1edbf4284491bc69db27`.

Windows player data lives under `UserData` beside the menu. Linux uses
`${XDG_DATA_HOME:-$HOME/.local/share}/pspllr/mhx-ulus10068-v1.01/UserData`.
`PSPLLR_PROFILE` selects another profile. Native Memory Stick saves, settings
and recordings are separate from the application. Preserve them when updating.
Normal launches are windowed with normal audio. Automated QA is hidden/muted.

## Corresponding source and rebuilds

The current development engine is also pinned as the `engine` Git submodule;
`psprecomp.pin` records the same commit. Initialize it recursively for shared
dependencies. Its shared persistence adapter preserves the original PSP state
and replay formats while using the common atomic publisher. Published release
binary and corresponding-source identities below remain separate checkpoints.

The player includes its matching platform source ZIP under `Sources`; the same
source asset is attached to the private release. Extract it outside this thin
repository. `game.toml` locks each platform's executable, frozen source, AOT,
source identity and supported build script. `psprecomp.pin` records the engine
checkpoint separately from runtime build origin. Generated AOT, original images,
private profiles and executables are not committed to Git.

```text
python tools/build.py --source <Windows-Source-folder> --platform windows --verify-only
python tools/build.py --source <Windows-Source-folder> --output <fresh-Windows-build-folder> --platform windows
python tools/build.py --source <Linux-Source-folder> --platform linux --verify-only
python tools/build.py --source <Linux-Source-folder> --output <fresh-Linux-build-folder> --platform linux
```

The current builder verifies the admitted source kit, copies it to the requested
private output and composes the pinned shared-service adapter before compiling.
The original source kit and original ISO remain unchanged.

Windows `Source/Build.cmd` requires Visual Studio2022 Community C++ tools,
MSVC14.41.34120 and SDK10.0.22621.0, with bounded MP2/m1. Linux `Source/Build.sh`
records its CMake/Ninja/compiler/SDK requirements. Shared menu source and exact
recomp-ui/SDL sources and notices accompany the kit. Rebuilt evidence executables
remain separate from qualified delivery binaries; bit identity is not claimed.
Clean-clone regeneration from only an ISO still needs retained private loader,
discovery and AOT-profile inputs. The complete supplied-source build is supported.
Build-selected reference variants are separate compiled counterparts.

## Validated scope

The qualified Windows runtime includes the widened pause menu/veil, camera-edge
coverage in Spark, Launch and Sting, Boomer tower background coverage, Storm
cloud extension, raised dialogue glyph placement, Launch entry/gate fixes,
Escape fade alignment and the reproduced Sigma2 Storm Eagle retry fix. Finite
weapon-get, stage-select and boss-reveal artwork stays proportional/pillarboxed.
The owner withdrew the Sigma1 missing-platform report after finding the route.
The matching reference retains original-instruction loading/digest behavior as a build-selected
reference. CPU coverage/residual is unchanged.

The engine's [release record](https://github.com/mstan/pspllr/blob/feature/psp-ui-mods-widescreen-20261103/docs/RELEASE-0.2.0.md)
and [owner burndown](https://github.com/mstan/pspllr/blob/feature/psp-ui-mods-widescreen-20261103/docs/handoffs/PSPLLR-OWNER-BUG-BURNDOWN-20261103.md)
retain acceptance evidence and its limits. Linux needs its own runtime and
packaging checks; Windows evidence is not Linux qualification. The older unlocated
04/81 model-binding crash remains a historical report. Whole-game completion,
universal performance, sustained A/V and full firmware/LLE closure are not claimed.
Native progression saves remain separate from disposable build-specific states.

Diagnostic recording defaults on (REC) and can be disabled explicitly. Keep the
complete recording directory for replay, including segment baselines. Normal
play, resizing and game pause are supported; debugger stepping/runUntil are outside
the replay contract. Keep captures private. Broader media/SAS/ME/reference work
remains tracked in the engine plan.

## Repository boundary

Only reviewed metadata, hooks, tools/tests and the hash-pinned cover belong here.
The audit checks tracked, staged and unignored worktree bytes:

```text
python tools/audit_repo.py
python -m unittest discover -s tests -p "test_*.py"
```

## Shared launcher metadata

`game.toml` owns the versioned PSP launcher descriptor. Use the pinned engine
launcher bridge with `--target mhx-ulus10068-v1.01 --descriptor game.toml`; the
engine normalizes image admission, title mods, cover provenance and the native
save namespace from that manifest. Qualified runtime/source identities remain
separate from this launcher metadata.
