# MaverickHunterXRecomp

Mega Man Maverick Hunter X, USA v1.01 / ULUS10068, using
[PSPLLR](https://github.com/mstan/pspllr). This repository holds title data,
image admission and title hooks. The engine owns the launcher, build and packaging.

The native AOT/HLE path is the default. Instructions without native coverage
run on the linked interpreter, are counted and reported, and play continues.
JIT/IR remain disabled. This supports the declared title revision; it does not
make arbitrary PSP images playable.

## Build

Install Python 3.11+, Git, authenticated GitHub CLI, and MSYS2 with MinGW x64
GCC, CMake, Ninja, ccache and SDL2, plus MSYS bash/make and cmp. Use an HTTPS
recursive clone so the shared dependencies are available:

```powershell
git clone --recurse-submodules https://github.com/mstan/MaverickHunterXRecomp.git
cd MaverickHunterXRecomp
./engine/build.ps1 -Title ./game.toml -Image D:/MyGames/MaverickHunterX.iso -Output ./build/app
```

This is the engine's quick MinGW profile, with no Release, LTO or PGO step.
`PSPLLR_BUILD_CACHE` or `-Cache` selects the common engine/source/object cache;
all titles use that cache. On Windows with G: available it defaults to
`G:/Caches/pspllr`. See the engine's build documentation for named reference and
stop-on-miss QA selections.

The engine generates the guest code from the original ISO, using the address
and extent guide in `recompile-coverage.json`. It extracts, decrypts, relocates
and binds the three required modules in the build tree. The title's producer
composes instruction hooks there; hook bodies compile from `src/mods`.
No release source archive or captured memory is a build input. The host runtime
comes from pinned upstream source plus the engine's committed patches.
Generated code stays outside Git and the original ISO stays read-only.
Use the engine's optional `-SourceArchive` argument to produce corresponding
source as a release output.

The engine's `-Profile release` setting builds an optimized player. After the
engine and title pins are merged, add `-Package path/to/player.zip` to make the
Windows release archive; quick trees are refused. Linux uses
`python3 engine/tools/pspref/native_build.py --title game.toml --image path/to/original.iso --profile release --output build/app --package path/to/player.tar.gz`.
Its player package includes Python and the required runtime libraries.

## Play

Open `build/app/MaverickHunterX.exe` and select your original USA v1.01 UMD ISO.
It is 470,515,712 bytes with SHA256
`da9d4b1a4af58a8e7b4fab325dcc95c44df7e2124f9b1edbf4284491bc69db27`.
Original game/firmware images are external inputs and are never shipped.
The admitted image path is reused from the shared per-user PSP image library
when a new profile needs it. No separate firmware image is required for MHX.

The shared recomp-ui menu includes Mods. Fresh profiles enable Widescreen with
Fit to screen; 16:9, 21:9 and 32:9 are available. Turning Widescreen off restores
the native 480:272 picture. Diagnostic recording is available as a mod and
defaults off. Explicit saved mod, audio, input and aspect choices are preserved.
Title hooks are documented in [src/mods/README.md](src/mods/README.md).

Normal launches use a window and normal audio. Native Memory Stick saves,
settings and optional recordings live in `UserData`, or the directory selected
by `PSPLLR_PROFILE`; preserve them when updating. Disposable save states are
specific to their build.

## Optional mod-plan examples

The Mods page includes two camera examples, both off by default: a guarded
RAM camera offset and a loaded-image camera initializer patch. Enable one at
a time. Their expected bytes are generated from the original ISO by the
engine's tracked build command; no extracted game bytes are stored here.
The RAM example also enables a trusted frame observer; the image example
provides an authored memory-backed text overlay at `disc0:/PSPLLR-MOD.txt`.
Restart Play after changing a plan. See the pinned engine's
[mod-plan format](engine/docs/MOD-PLANS.md).

The RAM example uses an extreme camera value and can change which scenes and
code paths are reached. Its instruction counts describe that changed route;
they are not a performance comparison with an unmodified run.
