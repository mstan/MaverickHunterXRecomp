# Mega Man Maverick Hunter X — PSPrecomp game repository

This thin repository contains only game metadata, authoritative discovery
seeds, verification tools, tests, and build integration. Game and firmware
bytes are local user inputs and are excluded from Git.

## Current input status

`Megaman Maverick Hunter X.cso` is present locally, but it is not a valid CSO:
its header is all zero and therefore lacks the required `CISO` magic. The
committed manifest marks it `status = "invalid"`. Its size and SHA-256 identify
the rejected local file; they do not authenticate it as game content. The file
has not been modified or deleted.

The verifier accepts only the exact version-1 manifest schema and validates
the CSO header, logical geometry, index-table bounds, shifted offsets, physical
size, and SHA-256. A usable replacement must be placed at the manifest path and
the status, size, and digest must then be deliberately updated.

## Fail-closed checks

Configure the game-independent test surface:

```powershell
cmake -S . -B build-manifest -DPSPRECOMP_MANIFEST_ONLY=ON
```

The default build runs both repository purity and live input verification:

```powershell
cmake --build build-manifest
```

It currently fails with `bad CSO magic`, intentionally. Unit and black-box
tests remain independently runnable:

```powershell
python tests/test_verify_input_manifest.py
python tests/test_repo_purity.py
```

For an available, structurally valid CSO, verification copies and hashes from
the same open source handle, rejects concurrent source mutation, and atomically
publishes a read-only file named by its SHA-256 plus a canonical JSON contract.
The future `psprecomp_add_game` integration receives that verified contract,
not an assertion that dependency ordering made the mutable source safe.

The purity audit requires the exact thin-repository allowlist. It examines the
worktree and Git index, including force-added files and staged content hidden
behind a different worktree version. Unknown files, symlinks, oversized or
non-UTF-8 text, binary control bytes, and recognized binary/game signatures
are rejected. Ignored local inputs and build outputs remain outside the audit.

Normal runtime configuration additionally requires the pinned core to export
`psprecompConfig.cmake`, `PSPRECOMP_CORE_COMMIT`, `psp-runtime`, and
`psprecomp_add_game`. Package identity must match `psprecomp.pin`.

When using devkitPro's Cygwin CMake, invoke it inside the devkitPro shell and
express an external build directory as a Cygwin path such as `/c/Users/...`.
Do not pass native `C:\...` to Cygwin CMake from PowerShell: CMake interprets
that argument before project code runs. The Python gates accept either native
drive colons or Cygwin's managed `U+F03A` drive-colon encoding, while rejecting
all other private-use/control paths. The purity audit also refuses Git
traversal if such an ambiguous entry appears at repository root.
