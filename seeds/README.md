# Historical discovery seeds

`entrypoints.toml` is the original empty scaffold seed set. It is not the
authority for the qualified runtime's 68,550 AOT sites and is not a sufficient
regeneration input. The runtime used retained private loader/base/capture and
AOT-profile inputs outside this repository. Its exact generated source is
provided in the matching private corresponding-source package.

No game instructions, generated AOT, firmware or captured guest memory belongs
in this thin repository. New discovery seeds require actual authority and
provenance; do not infer function entries from interior PCs or dispatch misses.
