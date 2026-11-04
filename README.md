# MaverickHunterXRecomp

Thin game integration for **Mega Man Maverick Hunter X, USA v1.01 / ULUS10068**,
using the private [PSPLLR engine](https://github.com/mstan/pspllr). The owned
Windows runtime uses native HLE and68,550 AOT sites with the accepted explicit
interpreter residual; JIT and IR execution remain disabled.

The shared PSP-themed recomp-ui launcher has an always-resizable window. Internal
resolution, real supersampling and MHX widescreen are opt-in. Fresh profiles retain
native PSP480x272 with enhancements off. Enabling widescreen initially chooses
**Fit to screen**; fixed16:9,21:9 and32:9 are available. Explicit saved choices
survive restarts. Title-owned projection, authored world coverage, activation/
culling and HUD/pause hooks are documented in [src/mods/README.md](src/mods/README.md).

`psprecomp.pin` identifies the current engine implementation source.
`game.toml` locks the exact qualified Source60 executable,93 frozen sources, AOT,
Build.cmd and corresponding-source identity. Later metadata commits do not
silently change the qualified runtime origin. The immutable earlier stand-up
remains available at `standup-source56`.

Current Source60 fixes the owner-reported boss entry, dialogue crop/text,
WARNING tint, Chill-start margins and default-On Diagnostic recording. Named
controllers, the pinned US cover and the owner-accepted picture/pause fixes are
retained. Native loading uses a bounded, byte/cycle-preserving LZSS match copy
and shared system SHA256 with a portable fallback. Matched recording-On launches
save1.177s to the first guest-second milestone; stage-transition latency remains
neutral. Original-instruction loading is selectable at build time with
`--title-loading-backend reference`; the release selects `native`. Both builds
retain the accepted AOT/residual policy. Native26 exact replay passes1,680 sampled
checkpoints/events; ten compiled title contracts pass.

The original saved IR/SSAA/Fit/controller/native-save profile is preserved.
The current package's source rebuild, archive and private-delivery gates are
recorded in the engine's
[owner bug burndown](https://github.com/mstan/pspllr/blob/feature/psp-ui-mods-widescreen-20261103/docs/handoffs/PSPLLR-OWNER-BUG-BURNDOWN-20261103.md).
Human controller feel, sustained A/V, stage clear and native progression
save/fresh reload remain unverified; this is a bounded private release.

## Obtain and verify the private candidate

The private draft checkpoint `psp-ui-mods-source60` carries the matching complete
runtime/dependency/generated sources, PSP UI/bridge sources, matching SDK source
inputs, notices and supported build entry. Authenticated access is required.
Keep extraction outside this thin repository:

```text
gh release download psp-ui-mods-source60 --repo mstan/MaverickHunterXRecomp --pattern "Mega.Man.-.Maverick.Hunter.X.-.PSPLLR.zip" --dir "<outside-this-repository>"
python tools/build.py --source "<extracted-package>/Source" --verify-only
python tools/build.py --image "<external-owned-USA-v1.01.iso>" --verify-only
```

The admitted external ISO is470,515,712 bytes, SHA256
`da9d4b1a4af58a8e7b4fab325dcc95c44df7e2124f9b1edbf4284491bc69db27`.
Verification hashes it without copying/extracting it. Source admission checks
exact origin, executable/AOT/backend selections, all93 frozen source pins and
Build.cmd; wrong source/AOT/origin rejects. `--verify-only` launches no compiler
or game. Preserve the complete verified archive for the dependency closure.

## Build and play

The supplied native Build.cmd requires Visual Studio2022 Community C++ tools,
MSVC14.41.34120 and Windows SDK10.0.22621.0. It uses bounded /MP2 and /m:1:

```text
python tools/build.py --source "<extracted-package>/Source"
```

The native output is `Source/runtime/Windows/x64/Release/PPSSPPHeadless.exe`;
the inherited target name produces the owned GUI host. The PSP UI CMake project
and its explicit SDL2/MinGW prerequisites are described in Source/README.txt.
Both native/UI corresponding-source builds pass. Rebuilt evidence PEs are
separate from the qualified delivery binaries; bit identity is not claimed.
Clean-clone regeneration from ISO alone still requires retained private
loader/base/discovery/AOT-profile inputs. This checkpoint supports the complete
supplied-source rebuild rather than a new regeneration framework.

Open Play.cmd with your owned ISO, then use the shared launcher's Play action.
Python3.11+ is required for the thin host bridge. UserData retains your native
saves, settings, explicit mod/audio/input selections and independent launch
sessions. Normal windows and normal audio are the owner-facing defaults.
Do not replace player data when updating a build.

## Qualification and human checks

Immutable Source58 Current10 passes live Fit/native resize and pause/resume, a brief wide SSAA2
check (1936x544 render to960x270 output), current-build state restore with held
fire, and strict normal-boot5876/state779 sampled checkpoints/events. Prior
fixed-aspect, world/HUD and actual moving-placement observations remain bounded
to their recorded builds. No whole-game, whole-machine, speed or A/V-quality
claim follows. Native progression saves are separate from disposable states.

Deeper encounter/boss/right-HUD and expanded combined-quality checks are
**Unverified**, explicitly deferred to owner playtesting. Controller feel,
sustained audio/A-V, stage clear and actual progression-slot save/fresh-process
reload remain human work. Scripted death suffices for automated stage entry.
Broader media tails, SAS/ME, independent codec processing, service/model behavior
and maintained build-selected reference obligations remain open.

This selected diagnostic runtime records automatically (REC). Close normally
and retain the entire diagnostics parent folder, including each segment's
manifest/events/checkpoints/initial profile/state baseline. The bundled
Diagnostics/replay_diagnostic.py requires the exact matching executable/input.
Normal gameplay, resizing and game pause are supported; CPU debugger stepping
and runUntil are outside the replay contract. Keep captures private.

## Repository boundary

Reviewed text metadata, title hooks, tools/tests and the one hash-pinned cover
asset in [assets/README.md](assets/README.md) belong here. No game/
firmware images, generated AOT, private inputs, executables, saves or recordings
are committed. The exact allowlist audits worktree and staged bytes:

```text
python tools/audit_repo.py
python tests/test_repo_purity.py
python tests/test_checkpoint.py
```

Set MHX_TEST_SOURCE to the matching external Source folder for actual positive
and wrong-origin/AOT rejection controls. The old invalid-CSO scaffold and empty
historical seeds are not the admitted game or its runtime authority.
