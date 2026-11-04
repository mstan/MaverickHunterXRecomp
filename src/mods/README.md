# MHX presentation and loading

Source60's owner bug queue is qualified at its recorded scope. Current raw
instruction guards and reached GE fixtures cover native boss activation planes,
complete left/right dialogue portrait quads and proportional glyphs, full-width
WARNING tint, and the scoped Chill-start camera/sky-gradient correction. The
physical player/camera bounds, authored encounter factory and success latch are
preserved. Static briefing scene9 has no active player and uses the selected
aspect; live dialogue uses its consumed gameplay projection.

The title loading producer can build `native` or `reference`. Native match copies
emit at most18 bytes, preserving overlapping ring order, all original guest cycles
and original instruction fallback for debugging, deadlines or incompatible data.
Reference retains the original instructions. A shared engine digest accelerates
full-file identity reads through system SHA256 where available, preserving the
portable implementation and exact validation. Neither path changes guest CPU
frequency, I/O completion, callbacks or native saves.

Ten current compiled contracts, actual native/reference asset RAM, raw GE inputs,
positive/reverted controls and the private runtime evidence are recorded in the
engine owner bug burndown. The following research notes retain their historical
scope; they do not supersede those current dispositions.

The input is the owned ULUS10068 USA v1.01 ISO pinned by the game checkpoint.
Facts derive from retained `route-native-02` module 0 loaded at `0x08804000`,
its actual instruction profile, and the qualified Source56 AOT producer output.
No Xbox/PSX/SNES game addresses or original payloads are included here.

| Actual site | Original operation and purpose |
|---|---|
| `0x088060FC` / `0x3C043FE1`, `0x08806104` / `0x3484E1E2` | Construct float `480/272` in `a0`. |
| `0x08806108` / `0x4484C000` | Move this aspect into `f24`; the title hook changes only this divisor. |
| `0x0880617C` / `0x4618A383`, `0x088061E4` / `0xE7AE0050` | Divide focal Y by aspect and store the horizontal projection coefficient. The vertical coefficient is stored independently at `0x08806194`. |
| `0x0880631C` / `0x44056800` | The original call-delay `mfc1` publishes integer width to the four-plane builder `0x08928658`. Widen only this by-value argument, preserving height/focal length and the stored camera bounds. Guard actual delay target, return address and live original call word. |
| `0x0881FB40` / `0xA6240008`, `0x0881FB58` / `0xA6240018` | Admit the original HUD-only signed X stores, retaining their complete original AOT blocks and guest bytes. The shared decoder helper applies render-epoch framing to their depth-9 pairs, using the same original first X to anchor both vertices. |

The projection site has 2,917 retained executions through 110 seconds and none
through the retained menu prefix up to 50 seconds. That is bounded reachability,
not a complete phase classifier. Root's scene-aspect mark applies only after the
guarded projection consumes the coherent per-frame mod snapshot.

The native camera right/left bounds at `0x08806374` / `0x08806378` stay unchanged.
They also feed the player's X clamp in `0x08842060`; widening those shared words
would change simulation bounds rather than only reveal/render predicates.

The separate plane builder converts the supplied integer width to float and
normalizes `(+focal,0,-width/2)` and `(-focal,0,-width/2)`; its vertical pair uses
height 272. Camera setup supplies width 480 or 320, with original `trunc.w.s` at
`0x08806304` and `mfc1` above. Only those two widths are admitted, not guessed
cutscene values. Common actor test `0x088041E8` transforms actor XYZ through the
resulting four-plane context matrix and adds the caller's radius. Reached
callers `0x088653DC` and `0x0893F4F4` set actor state byte `+0x24` to 3 on an
outside result; this establishes an actual retirement consumer.

The reached placement iterator `0x088153B8` uses the same planes, not the player's
X clamp. Its retained profile has 5,834 entries, 166,269 record visits and nine
successful factory calls. Each 20-byte record is rescanned: `0x08815474/78`
skips its `+0x11 & 1` success latch. `0x088154D8` transforms placement XYZ through
the current context `+0xC0` planes; `0x08815560` rejects an outside result.
For the ordinary exposure path, `0x08815590` tests the previous view at scene
`+0xE0` (camera `+0xA0`), and `0x08815618` skips records already inside that view.
The original camera code `0x08806280..0x088062F8` copies the old context planes
there before calculating the new ones. Resizing while stationary can therefore
expose records through this existing current/previous transition and rescan.

The actual typed factory call is `0x0881563C`. Its null-return branch
`0x08815648` advances to the next record without publishing a latch. Only after
success does `0x0881569C` link actor `+0x20` to the placement and
`0x088156A4..0x088156AC` set the record's success bit. Cleanup `0x088042FC`
clears that bit at `0x08804328`. These pools, factory results, ownership, flags
and previous-view history remain original guest data/code, covered by the
existing RAM serializer; there is no new host placement state or forced spawn.
This is static/reached-source evidence for a coherent shared activation and
retention path, not an observed wide/resize/collision/state pass. Full geometry,
other draw/lifecycle families and the required M5/M6 runtime outcomes remain
unqualified until root's actual consumer checks.

The first actual 32:9 candidate exposed a black region behind the bridge. Its
one-frame `PPSSPPGE` v6 capture identified a finite authored backdrop: twenty
quads, two rows of ten columns, VTYPE `0x1DA`, 24-byte vertices, identity world
matrix, X range -1100.54541015625 through 5845.45458984375, and Z near -2000.
The native foreground-bound clamp did not explain that far-layer deficiency.
A subsequent memory write-watch did not trip; the manually paused PC was not
an identified writer and is not used as a hook.

The title producer now adds one guarded call after the actual position decoder
in `GPU/Common/DrawEngineCommon.cpp`. Only those original quads' exact column,
row, normal and UV contract can match. It translates X only in the draw engine's
freshly decoded owned buffer. It reads the actual world/view/projection and
intersects finite clip-space constraints for the whole original strip. It chooses
the smallest translation needed to cover the view; when coverage is already
adequate it keeps original parallax. Insufficient art, an incompatible model or
an unexpected decoded layout rejects before any partial update. No guest mesh,
UV, color, normal, Y/Z, foreground camera or player-bound bytes are changed.

The supported selected D3D11 backend calls this common decoder on both its
hardware and software flush paths (`DrawEngineD3D11.cpp`); it has no persistent
vertex-cache bypass. No temporary vertex pointer is retained. This candidate
does not claim another backend's enabled-wide behavior. The ordinary disabled
path is unchanged. `tests/mhx_background_contract.cpp` takes an external owned
96-byte quad and checks coverage, translation, other-byte preservation, native
identity and transactional rejection; it labels the decoded-layout double.
Actual repaired fixed/Fit images and later M5/M6 outcomes remain required.

The first decoded-buffer candidate was ineffective in the actual consumer.
`GPUCommonHW::Execute_Prim` normally calls `ExtendNonIndexedPrim`, enlarging a
deferred decode range across contiguous original draws; GE recording disables
that fast loop. Four-vertex dump packets therefore did not establish the normal
decoder batch size. The helper now scans the actual bounded merged range for
complete matching original quads, validates all of them before any publication,
and preserves unrelated vertices/prefixes/tails. The existing control also
accepts a second external quad and checks a mixed 11-vertex batch plus a late
decoded-position mismatch that must leave the entire batch unchanged. This
correction still needs actual repaired fixed/Fit consumer evidence.

The fixed 32:9 correction subsequently passed its bounded actual highway image.
Live Fit then exposed a separate display-list boundary: the failing decoder
batch had requested aspect 3.555556 but actual GE projection ratio 1.764697
(`qa-mhx-fit-epoch-01`). The backdrop now consumes the validated GE projection
ratio for that render epoch, within native..32:9. Only endpoint float24
quantization uses the existing relative 1/16384 tolerance. A pending native
projection preserves decoded bytes even after widening; a pending wide
projection still repairs coverage after narrowing. The optional consumed-aspect
output is written only after the complete recognized batch validates, and the
producer publishes it through the existing `SetSceneAspect` API. No generic
epoch state, camera edit or extra flush is introduced. The two-quad control
includes both request/projection mismatches, unsupported projection ranges,
and late-position rejection without aspect publication. Actual live Fit
transition acceptance remains a separate runtime check.

### Pause overlay framing

The actual fully opened pause frame is `qa-mhx-wide-ssaa-01/pause-frame.ppdmp`
(SHA256 `58e1da3b2fb5db7d54c0e1619b6fb405f5577f7ceb9283dbe67c141d31006d75`).
It disproves an orthographic-matrix correction: the panel, icons and glyphs
all submit THROUGH VTYPE `0x80011E` with 16-byte UV16/color8888/S16 source
vertices. The world perspective matrix remains installed and is bypassed.
Its 115 UI sprites split into 21 HUD sprites at source depth -9, 55 pause
panel/icon sprites at -10, and 39 glyph sprites at -2. Source X/Y are plain
signed pixel coordinates; the donor's `Step_PosS16Through` converts depth as
unsigned, so these three decoded depths are 65527/65526/65534.

The original scene dispatcher at `0x08820ED0` uses scene `0x08A27840` byte
`+0x10`. Normal state3 tests Start at `0x0882117C`, enters4, then5 dispatches
the actual pause controller `0x08A32870` through `0x08829D84`. States6/7 return
to normal play. The controller byte0 selects its four original callbacks.
Its draw function `0x0882A5C4` submits compiled asset20 through `0x0895CF00`;
that routine selects and links an existing GE list, rather than generating
glyph vertices. Separate rectangles use `0x0882EDDC`, whose X stores are
`0x0882EE7C/0x0882EE94`. Thus patching those stores alone would miss the
compiled panel/text paths.

`FrameUI` instead shares the existing post-decoder title seam. Its pause branch admits only
pause states4..7/controller1..3, the exact through layout, original live pause
instruction words and complete matching -10/-2 sprite pairs. It validates
all decoded XYZ before changing any X. The correction centers native-sized
UI in the wider output using the actual validated GE render-epoch aspect;
UV/color/Y/Z, source bytes, other draws, world projection and
simulation/pause flags remain unchanged. Native render aspect and disabled
selection are exact identity. The existing bounded merged-decoder contract
is retained. Paused instructions absent from the static AOT remain on the
accepted residual path; their live original words are checked without
inventing static coverage.

`tests/mhx_pause_contract.cpp` exercises panel+glyph display-space sizes,
HUD/native/off identity, pending Fit epochs, five independently changed
original words and transactional late mismatch rejection. Its decoded-layout
double is explicit; this is not a GPU decoder or actual pause acceptance
claim. The matched native image already shares right-tab clipping; that is
not classified as an introduced defect. Actual corrected pause/open/close
images remain required.

The actual08 pause test subsequently passed centered panel/text and resume,
but narrowing while paused exposed HUD stretch: its AOT store transform had
used the newly requested native frame aspect while GE retained the wide
projection. Both HUD store substitutions have therefore been removed. The
exact original W16 effects, Data/Before guards and guest vertex bytes remain.
The decoder's one transactional `FrameUI` pass now also handles depth65527
HUD pairs in the actual stage domain (state0..12 and a live aligned RAM player
object from `0x08A27A00`). Its live guards check the original allocator JAL,
both X stores and fixed depth-9 instruction. Each HUD pair uses edge0 or480
chosen from its original first X; pause pairs retain center240. Both use the
same actual validated GE projection aspect regardless of requested Fit size.
No new aspect state, cache key or guest mutation is introduced. The combined
control covers left/right and center-crossing HUD pairs, both pending aspect
directions, mixed HUD/pause atomic rejection and native/off/source identity.
Actual paused native-size/wide-size transitions remain the runtime decision.

`tools/mhx_widescreen.py` is the title-owned producer called by root's supported
engine generation path. It adds these post-effect operations before the normal
PC/cycle advance, preserving live original-word, debug and timing guards. It
returns only bytes and rejects unexpected/missing/duplicate instruction bodies.
The shared core supplies configuration, target admission, frame aspect and
presentation. Disabled or minimized frames leave original effects untouched.

The HUD builder emits VTYPE `0x80011E` (through mode, signed 16-bit positions);
the adopted decoder converts X/Y directly to float with no fixed-point/bias
conversion. The retained player path draws 22 sprites per HUD frame. Static
right-bar code supplies X values 458/462/466, but was not reached in that highway
profile. Both vertices use `anchor + (x-anchor)/(aspect/nativeAspect)`, preserving
their native edge distance/proportions after the wide output resolve. This is
not a generic 2D/GUI transform. Centered text, pause/utility UI and other draw
families are not claimed qualified by the HUD hook.

`mhx_image_admission.h` exposes `AdmitImage(Path,bool,std::string&)` for root's
pre-core native integration. Enabled widescreen requires the exact external ISO
size/digest above using the adopted SHA256 streaming API; disabled does no image
I/O. UI target text alone does not admit title-specific hooks.

`tests/mhx_widescreen_contract.cpp` exercises this actual header's calculation,
disabled identity and rejection behavior; it does not claim guest/runtime
coverage. No game runtime, compiler, owner session or retained cache was changed
to prepare these sources.
