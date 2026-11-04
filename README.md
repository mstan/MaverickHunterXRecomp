# MaverickHunterXRecomp

Thin game checkpoint for **Mega Man Maverick Hunter X, USA v1.01 / ULUS10068**,
using the [PSPLLR engine](https://github.com/mstan/pspllr). The private Source56
stand-up runs an owned Windows window with native HLE, 68,550 native AOT sites
and the accepted explicit interpreter residual; JIT and IR execution are disabled.
The owner accepted the MHX preview as solid. Stage-clear/progression-slot save
and fresh-process reload are still human checks, not implied by that preview.

The active enhancement branch adds opt-in adaptive widescreen, fixed 16:9/21:9/
32:9 choices and native-proportional HUD/pause framing through the shared PSP
mod catalog. Fresh profiles retain native PSP presentation. Title-owned guards,
geometry contracts and current qualification limits are in
[src/mods/README.md](src/mods/README.md). Private enhancement packages and final
review are in progress; the immutable Source56 pins and download instructions
below still describe the earlier published stand-up.

`psprecomp.pin` names the engine source checkpoint. `game.toml` separately pins
the immutable **qualified runtime origin PR41**
`fe02a9afeb1b23a80fd2c509bbaf4e35fae57819`, PE SHA256
`85506b7be58e0cfed481d8b6c3647027efc921b88e680d32f1293b37c40bd1d2`, and the
exact AOT source. Later engine/documentation commits do not silently become
claims that a different executable was qualified.

## Obtain and validate the private stand-up

The matching private checkpoint asset is `Mega.Man.-.Maverick.Hunter.X.-.PSPLLR.zip` on the `standup-source56` release in
[mstan/MaverickHunterXRecomp](https://github.com/mstan/MaverickHunterXRecomp).
It contains the qualified application, complete corresponding runtime/dependency/
generated source, notices, fonts and supported `Source/Build.cmd`. Keep extraction
outside this Git checkout. Authenticated private-release access is required;
the checkpoint publication verifies the actual download and archive SHA256.

Retrieve the private checkpoint with authenticated GitHub CLI:

```text
gh release download standup-source56 --repo mstan/MaverickHunterXRecomp --pattern "Mega.Man.-.Maverick.Hunter.X.-.PSPLLR.zip" --dir "<outside-this-repository>"
```

Your owned input is external. Supply its path; no machine-specific path is stored
here. The admitted ISO is 470,515,712 bytes, SHA256
`da9d4b1a4af58a8e7b4fab325dcc95c44df7e2124f9b1edbf4284491bc69db27`.
This exact digest identifies the inspected ULUS10068 v1.01 contents. Verification
reads/hashes the existing ISO and never copies or extracts it:

```text
python tools/build.py --image "<external-owned-USA-v1.01.iso>" --verify-only
python tools/build.py --source "<external-extracted-package>/Source" --verify-only
```

Source validation checks the immutable build/executable origin, native/window/
diagnostic selections, exact 72 frozen source pins including AOT, and the supplied
build script. `--verify-only` never launches a compiler or application. It does
not validate a newly rebuilt executable or claim every dependency file was
independently re-audited; use the exact verified private ZIP/source closure.

## Rebuild the provided source

Install Visual Studio 2022 Community C++ tools, MSVC 14.41.34120 and Windows SDK
10.0.22621.0. This delegates the exact qualified `Source/Build.cmd`; it creates
build output in that external source tree, not in this thin repository:

```text
python tools/build.py --source "<external-extracted-package>/Source"
```

The source rebuild was qualified in Source56. Its output is
`Source/runtime/Windows/x64/Release/PPSSPPHeadless.exe`; the historical target
name produces the selected Windows-subsystem owned window. Rebuilt PEs need not
be byte-identical to the qualified PE. Close a running copy before replacing it,
preserve its UserData, and create fresh exact-build diagnostic recordings.

Optional CMake exposes these same commands, not an invented engine package API:

```text
cmake -S . -B build-checkpoint -DMHX_SOURCE="<external-package>/Source"
cmake --build build-checkpoint
cmake --build build-checkpoint --target mhx-runtime
```

Default CMake builds run purity and source verification only. Add `-DMHX_IMAGE=`
to expose `verify-game-input`. No `psprecompConfig.cmake`, `psp-runtime` or
`psprecomp_add_game` package is assumed.

## Play, record and remaining limits

Use the private package's Play.cmd with your owned ISO. It creates/reuses its
private UserData without replacing existing settings or saves. The native PSP
480x272 widescreen picture and normal audio/window are retained; adaptive Fit
is not implemented by the fixed owned window.

This selected QA executable records automatically (REC in its title). Close
normally and retain the whole diagnostics folder, including every segment's
manifest, events, checkpoints, initial profile and state baseline. Use the
bundled `Diagnostics/replay_diagnostic.py` with that exact executable/ISO and a
fresh output directory. Verification is the declared sampled-RAM/event scope,
not whole-machine or codec equality. Production diagnostics remain separately
selected; this is not a claim they record by default.

Source53 fixes native ATRAC active partial-buffer save/load continuation; the
selected runtime also carries the pixel source-format cache correction. Maintained
build-selected original counterparts are separate. SAS/ME, independent codec
processing, natural movie tails, broader service/model behavior and full HLE/LLE
closure remain open. No full-game, speed or audiovisual-quality acceptance is
claimed. Native progression saves are separate from disposable build-specific
save states.

## Repository boundary

Only reviewed text metadata, tools and tests belong here. No ISO/CSO, firmware,
generated AOT, private capture/base inputs, extracted corresponding source,
executables, builds, saves or recordings are committed. The exact allowlist audit
checks worktree **and staged bytes**, including force-added ignored payloads.

```text
python tools/audit_repo.py
python tests/test_repo_purity.py
python tests/test_checkpoint.py
```

Set `MHX_TEST_SOURCE` to the real external Source folder for actual frozen-source
positive and wrong-origin/AOT rejection controls. The removed July invalid-CSO
verifier/scaffold remains in Git history and the original old repository. That
rejected zero-header CSO is not the current ISO. Empty historical seeds are not
the runtime's 68,550-site authority. Clean-clone regeneration from an ISO still
requires retained private loader/base/capture/AOT-profile inputs; this checkpoint
supports the already-qualified complete-source rebuild instead of inventing a
new regeneration framework.
