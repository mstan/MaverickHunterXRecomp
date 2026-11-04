# SPDX-License-Identifier: GPL-3.0-only
"""Title-owned MHX projection, cull-plane, HUD and backdrop producer.

This is one prepared component of M5/M6, not a claim that world coverage,
actor activation/retention or 32:9 runtime qualification is complete. Root's
supported game generation path calls apply() after the engine has emitted AOT.
"""
from pathlib import Path

TARGET = 'mhx-ulus10068-v1.01'
IMAGE_SHA256 = 'da9d4b1a4af58a8e7b4fab325dcc95c44df7e2124f9b1edbf4284491bc69db27'
IMAGE_BYTES = 470515712
AOT = 'Core/MIPS/NativeXmbAot.inl'
ENTRY = 'headless/Headless.cpp'
HEADER = 'Core/MIPS/MhxWidescreen.h'
ADMISSION_HEADER = 'Core/MIPS/MhxImageAdmission.h'
HEADERS = {HEADER: 'mhx_widescreen.h', ADMISSION_HEADER: 'mhx_image_admission.h'}

# Each hook follows the unchanged original effect and precedes normal PC/cycle
# advancement. The original Before() still checks PC, live word and debugging.
HOOKS = (
    (0x08806108, 0x4484c000, 'mips->fi[24] = mips->r[4];',
     'if (!MhxWidescreen::ProjectionAspect(PspllrMods::FrameView(), mips->fi[24])) '
     'throw std::runtime_error("Incompatible MHX projection aspect");\n'
     'PspllrMods::MarkWideScene();'),
    (0x0880631c, 0x44056800, 'mips->r[5] = mips->fi[13];',
     'if (MhxWidescreen::Active(PspllrMods::FrameView())) {\n'
     'if (!mips->inDelaySlot || mips->nextPC != 0x08928658u || mips->r[31] != 0x08806320u ||\n'
     '    mips->space->ReadUnchecked_U32(0x08806318u) != 0x0e24a196u ||\n'
     '    !MhxWidescreen::FrustumWidth(PspllrMods::FrameView(), mips->r[5]))\n'
     '    throw std::runtime_error("Incompatible MHX cull-plane width");\n'
     '}'),
)

# Original HUD guest stores are admitted but remain byte-for-byte unchanged.
# Their render-epoch X framing is applied only after actual vertex decoding.
HUD_STORES = (
    (0x0881fb40, 0xa6240008, '0x8u'),
    (0x0881fb58, 0xa6240018, '0x18u'),
)
HUD_WORDS = (
    (0x0881fb14, 0x0e24964a),
    (0x0881fb40, 0xa6240008),
    (0x0881fb44, 0x340bfff7),
    (0x0881fb58, 0xa6240018),
)

# Actual original pause entry, controller dispatch, draw-active gate and rect
# stores. These are read-only live-code guards, not replacements of pause flags.
PAUSE_WORDS = (
    (0x088211a0, 0xa2050010),
    (0x08821230, 0x0e20a761),
    (0x0882a5c8, 0x90850000),
    (0x0882ee7c, 0xa6240008),
    (0x0882ee94, 0xa6240018),
)


def apply(files, root=None):
    """Return bytes for the exact pinned AOT edits plus the title-owned header."""
    result = dict(files)
    text = result[AOT].decode('utf-8')
    if 'MhxWidescreen::' in text:
        raise ValueError('MHX widescreen producer already applied')
    for pc, word in PAUSE_WORDS + HUD_WORDS:
        label = f' L_{pc:x}: {{'
        # These actual original pause instructions may execute through the
        # accepted residual path. Runtime live-word checks remain mandatory;
        # do not invent extra static sites just to add a guard.
        if text.count(label) == 0:
            continue
        if text.count(label) != 1:
            raise ValueError(f'Duplicate MHX UI instruction {pc:08x}')
        start = text.index(label)
        end = text.find('\n L_', start + len(label))
        block = text[start:end] if end >= 0 else ''
        branch = 'true' if word >> 26 in (2, 3) else 'false'
        if block.count(f'const u32 pc={pc}u, word={word}u;') != 1 or \
                f'Before(mips,pc,word,{branch},checks,result)' not in block:
            raise ValueError(f'Changed MHX original UI instruction {pc:08x}')
    anchor = '#include "Core/Config.h"'
    if text.count(anchor) != 1:
        raise ValueError('Unreviewed native AOT include boundary')
    includes = '\n#include <stdexcept>\n#include "Core/MIPS/MhxWidescreen.h"'
    if '#include "Core/PspllrMods.h"' not in text:
        includes += '\n#include "Core/PspllrMods.h"'
    text = text.replace(anchor, anchor + includes, 1)
    for pc, word, effect, after in HOOKS:
        label = f' L_{pc:x}: {{'
        if text.count(label) != 1:
            raise ValueError(f'Missing or duplicate MHX instruction {pc:08x}')
        start = text.index(label)
        end = text.find('\n L_', start + len(label))
        if end < 0:
            raise ValueError('Unreviewed final native AOT block')
        block = text[start:end]
        declaration = f'const u32 pc={pc}u, word={word}u;'
        if block.count(declaration) != 1 or block.count(effect) != 1 or \
                'Before(mips,pc,word,false,checks,result)' not in block:
            raise ValueError(f'Changed MHX original instruction {pc:08x}')
        block = block.replace(effect, effect + '\n' + after, 1)
        text = text[:start] + block + text[end:]
    for pc, word, offset in HUD_STORES:
        label = f' L_{pc:x}: {{'
        if text.count(label) != 1:
            raise ValueError(f'Missing or duplicate MHX HUD instruction {pc:08x}')
        start = text.index(label)
        end = text.find('\n L_', start + len(label))
        if end < 0:
            raise ValueError('Unreviewed final native AOT block')
        block = text[start:end]
        declaration = f'const u32 pc={pc}u, word={word}u;'
        effect = f'W16(mips,(mips->r[17] + {offset}), (uint16_t)mips->r[4]);'
        if block.count(declaration) != 1 or block.count(effect) != 1 or \
                'Before(mips,pc,word,false,checks,result)' not in block or \
                'Data(mips,dataAddress,2,2)' not in block:
            raise ValueError(f'Changed MHX original HUD instruction {pc:08x}')
    result[AOT] = text.encode('utf-8')
    entry = result[ENTRY].decode('utf-8')
    include = '#include "Core/PspllrMods.h"'
    # The owned-window generator and entry each include the core contract.
    # Accept their current one/two identical includes, add ours only once.
    if entry.count(include) not in (1, 2) or 'MhxImageAdmission.h' in entry:
        raise ValueError('Unreviewed MHX entry include boundary')
    entry = entry.replace(include, include + '\n#include "Core/MIPS/MhxImageAdmission.h"', 1)
    loaded = '''    if (!PspllrMods::Load(s.modConfig, s.bootTarget == "vsh")) {
        std::fprintf(stderr, "PSPLLR: invalid or unavailable mod/input selection\\n");
        return 2;
    }
'''
    if entry.count(loaded) != 1:
        raise ValueError('Unreviewed MHX pre-core mod admission boundary')
    admitted = '''    std::string mhxAdmissionReason;
    if (!MhxWidescreen::AdmitImage(Path(s.image), PspllrMods::Get().widescreen, mhxAdmissionReason)) {
        std::fprintf(stderr, "PSPLLR: %s\\n", mhxAdmissionReason.c_str());
        return 2;
    }
'''
    entry = entry.replace(loaded, loaded + admitted, 1)
    result[ENTRY] = entry.encode('utf-8')
    name = 'GPU/Common/DrawEngineCommon.cpp'
    if name in result:
        draw = result[name].decode('utf-8')
    else:
        if root is None:
            raise ValueError('MHX backdrop producer requires its admitted donor source')
        from xmb_build import git
        draw = git(root, 'show', 'HEAD:' + name) + '\n'
    anchor = '#include "Core/Config.h"'
    if draw.count(anchor) != 1 or 'MhxWidescreen::Background(' in draw:
        raise ValueError('Changed MHX backdrop include boundary')
    draw = draw.replace(anchor, anchor + '\n#include <stdexcept>\n#include <string>\n'
                        '#include "Core/MemMap.h"\n'
                        '#include "Core/PspllrMods.h"\n#include "Core/MIPS/MhxWidescreen.h"', 1)
    anchor = '\t\t\tdec->DecodeVerts(decodedPos, startPos, &dv.uvScale, count);'
    if draw.count(anchor) != 1:
        raise ValueError('Changed actual vertex decode boundary')
    after = '''
            const auto mhxFrame = PspllrMods::FrameView();
            double mhxConsumedAspect = 0;
            if (!MhxWidescreen::Background(mhxFrame, dec->VertexType(),
                    dec->VertexSize(), startPos, count, decodedPos, stride,
                    dec->GetDecVtxFmt().posoff, gstate.worldMatrix, gstate.viewMatrix, gstate.projMatrix,
                    &mhxConsumedAspect))
                throw std::runtime_error("MHX backdrop art/transform cannot cover selected view: requested=" +
                    std::to_string(mhxFrame.aspect) + " projection=" +
                    std::to_string(gstate.projMatrix[0] ? double(gstate.projMatrix[5])/gstate.projMatrix[0] : 0.0) +
                    " batch=" + std::to_string(count) + " view=" +
                    std::to_string(gstate.viewMatrix[9]) + "," + std::to_string(gstate.viewMatrix[10]) + "," +
                    std::to_string(gstate.viewMatrix[11]));
            if (mhxConsumedAspect > 0) PspllrMods::SetSceneAspect(mhxConsumedAspect, true);
            if (MhxWidescreen::Active(mhxFrame) && (dec->VertexType() & 0x00ffffffu) == 0x80011eu) {
                double mhxUIConsumedAspect = 0;
                const unsigned mhxPauseScene = Memory::ReadUnchecked_U8(0x08a27850u);
                const unsigned mhxPauseController = Memory::ReadUnchecked_U8(0x08a32870u);
                const u32 mhxPlayer = Memory::ReadUnchecked_U32(0x08a27a00u);
                const bool mhxHudDomain = mhxPauseScene <= 12 && Memory::IsRAMAddress(mhxPlayer) &&
                    Memory::IsValid4AlignedRange(mhxPlayer, 0x38u);
                const bool mhxPauseDomain = mhxPauseScene >= 4 && mhxPauseScene <= 7 &&
                    mhxPauseController >= 1 && mhxPauseController <= 3;
                if ((mhxHudDomain || mhxPauseDomain) &&
                    !MhxWidescreen::FrameUI(mhxFrame, mhxPauseScene, mhxPauseController, mhxHudDomain,
                        mhxHudDomain && @HUD_WORDS@,
                        mhxPauseDomain && @PAUSE_WORDS@,
                        dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride,
                        dec->GetDecVtxFmt().posoff, gstate.projMatrix, &mhxUIConsumedAspect))
                    throw std::runtime_error("Incompatible MHX HUD/pause UI geometry/code");
                if (mhxUIConsumedAspect > 0) PspllrMods::SetSceneAspect(mhxUIConsumedAspect);
            }'''
    after = after.replace('@PAUSE_WORDS@', 'MhxWidescreen::PauseOriginalCode({' + ', '.join(
        f'Memory::ReadUnchecked_U32(0x{pc:08x}u)' for pc, _ in PAUSE_WORDS) + '})')
    after = after.replace('@HUD_WORDS@', 'MhxWidescreen::HudOriginalCode({' + ', '.join(
        f'Memory::ReadUnchecked_U32(0x{pc:08x}u)' for pc, _ in HUD_WORDS) + '})')
    result[name] = draw.replace(anchor, anchor + after, 1).encode('utf-8')
    directory = Path(__file__).resolve().parents[1] / 'src/mods'
    for destination, filename in HEADERS.items():
        result[destination] = (directory / filename).read_bytes()
    return result
