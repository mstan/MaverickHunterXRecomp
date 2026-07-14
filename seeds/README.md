# Discovery seeds

`entrypoints.toml` is the authoritative game-specific seed set consumed by
the core recompiler. It is intentionally empty at repository creation: no
entry point has yet been established by the real PSP loader, executable
metadata, a hardware trace, or another accepted authority.

Seeds are admitted only with a guest address, CPU profile, authority class,
and provenance. Observed interior addresses and unclassified dispatch misses
remain interpreter inputs; they are not promoted here as function entries.
