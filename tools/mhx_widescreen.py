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
HEADERS = {HEADER: 'mhx_widescreen.h', ADMISSION_HEADER: 'mhx_image_admission.h',
           'Core/MIPS/MhxLoading.h': 'mhx_loading.h',
           'Core/PspllrConsumerHooks.h': 'mhx_runtime_hooks.h'}

# Shared read-only entry predicate for the look-at and BOTH activation views.
# No wall/guest timer or synthetic readiness flag replaces original player mode.
_ENTRY_GATE = '''([]() {
    const u32 stage=Memory::ReadUnchecked_U32(0x08a2784cu);
    const u8 scene=Memory::ReadUnchecked_U8(0x08a27850u);
    if((stage!=4u && stage!=2u) || scene>3) return false;
    const u32 player=Memory::ReadUnchecked_U32(0x08a27a00u);
    const bool present=Memory::IsRAMAddress(player) && Memory::IsValidRange(player,0xb4u);
    const bool entry=MhxWidescreen::NativeEntry(stage,scene,present,
        present?Memory::ReadUnchecked_U8(player+0x24u):0,
        present?Memory::ReadUnchecked_U8(player+0x25u):0,
        present?Memory::ReadUnchecked_U32(player+0xb0u):0);
    if(entry && !MhxWidescreen::EntryOriginalCode({
        Memory::ReadUnchecked_U32(0x08838ad4u),Memory::ReadUnchecked_U32(0x08838af8u),
        Memory::ReadUnchecked_U32(0x08838afcu),Memory::ReadUnchecked_U32(0x088404f4u)}))
        throw std::runtime_error("Incompatible MHX original entry state");
    return entry;
}())'''

# Each hook follows the unchanged original effect and precedes normal PC/cycle
# advancement. The original Before() still checks PC, live word and debugging.
HOOKS = (
    (0x088060d4, 0x02202025, 'mips->r[4] = mips->r[17] | 0u;',
     'if (MhxWidescreen::Active(PspllrMods::FrameView()) && !@ENTRY_GATE@) {\n'
     'const u32 camera = mips->r[16], eye = mips->r[6], target = mips->r[7];\n'
     'if (!mips->inDelaySlot || mips->nextPC != 0x0897d3f8u || mips->r[31] != 0x088060d8u ||\n'
     '    Memory::ReadUnchecked_U32(0x088060d0u) != 0x0e25f4feu ||\n'
     '    camera != 0x08a27880u || eye != mips->r[29]+0x20u || target != eye+12u || mips->r[8] != eye+24u ||\n'
     '    !Memory::IsValidRange(eye,36))\n'
     '    throw std::runtime_error("Incompatible MHX view arguments");\n'
     'float c[27],e[3],t[3];\n'
     'for (unsigned i=0;i<27;++i) c[i]=MhxWidescreen::Float(Memory::ReadUnchecked_U32(camera+i*4));\n'
     'for (unsigned i=0;i<3;++i) {e[i]=MhxWidescreen::Float(Memory::ReadUnchecked_U32(eye+i*4)); t[i]=MhxWidescreen::Float(Memory::ReadUnchecked_U32(target+i*4));}\n'
     'const auto viewFrame=PspllrMods::FrameView();\n'
     'const u32 stage=Memory::ReadUnchecked_U32(0x08a2784cu);\n'
     'const double nativeHalf=stage==1u ? 90.0 : 180.0*MhxWidescreen::NativeAspect/3.7320508075688772;\n'
     'const bool authoredLeft=(((stage==1u && c[16]==-10) || (stage==8u && c[16]==-90)) && c[18]==5000 ||\n'
     '    (stage==4u && c[16]==0 || stage==2u && c[16]==-180) && c[18]==2000) && c[12]==180 && c[13]==30 && c[26]==90 &&\n'
     '    c[0]<=c[16]+c[26]+nativeHalf*(viewFrame.aspect/MhxWidescreen::NativeAspect-1);\n'
     'if (authoredLeft && !MhxWidescreen::BoundaryView(viewFrame,c,e,t,nativeHalf))\n'
     '    throw std::runtime_error("Incompatible MHX boundary view");\n'
     'Memory::WriteUnchecked_U32(MhxWidescreen::Bits(e[0]),eye);\n'
     'Memory::WriteUnchecked_U32(MhxWidescreen::Bits(t[0]),target);\n'
     '}'),
    (0x08806108, 0x4484c000, 'mips->fi[24] = mips->r[4];',
     'const auto projectionFrame=PspllrMods::FrameView();\n'
     'bool nativeReveal=false;\n'
     'if (MhxWidescreen::Active(projectionFrame) && Memory::ReadUnchecked_U8(0x08a27850u)==9u) {\n'
     'if (mips->r[16] != 0x08a27880u) throw std::runtime_error("Incompatible MHX projection camera");\n'
     'float camera[27];\n'
     'for (unsigned i=0;i<27;++i) camera[i]=MhxWidescreen::Float(Memory::ReadUnchecked_U32(0x08a27880u+i*4));\n'
     'nativeReveal=MhxWidescreen::NativeRevealCamera(9u,camera);\n'
     '}\n'
     'if (!MhxWidescreen::ProjectionAspect(projectionFrame, mips->fi[24], nativeReveal)) '
     'throw std::runtime_error("Incompatible MHX projection aspect");\n'
     'if (!nativeReveal) PspllrMods::MarkWideScene();'),
    (0x0880631c, 0x44056800, 'mips->r[5] = mips->fi[13];',
     'if (MhxWidescreen::Active(PspllrMods::FrameView()) && !@ENTRY_GATE@) {\n'
     'if (!mips->inDelaySlot || mips->nextPC != 0x08928658u || mips->r[31] != 0x08806320u ||\n'
     '    mips->space->ReadUnchecked_U32(0x08806318u) != 0x0e24a196u ||\n'
     '    !MhxWidescreen::FrustumWidth(PspllrMods::FrameView(), mips->r[5]))\n'
     '    throw std::runtime_error("Incompatible MHX cull-plane width");\n'
     '}'),
)

# Reconstruct the authored boss encounter predicate in both views; the actual
# original factory, previous-view transition and success latch remain intact.
_BOSS_ACTIVATION = '''
if (MhxWidescreen::Active(PspllrMods::FrameView())) {
    const u32 placement = mips->r[16];
    if (!Memory::IsRAMAddress(placement) || !Memory::IsValidRange(placement, 20))
        throw std::runtime_error("Incompatible MHX placement pointer");
    const u8 *record = Memory::GetPointerUnchecked(placement);
    const bool nativeEntry=@ENTRY_GATE@;
    const bool nativePlacement=nativeEntry || MhxWidescreen::NativeEncounterPlacement(
        Memory::ReadUnchecked_U32(0x08a2784cu), record);
    if (nativePlacement) {
        const u32 matrix = mips->r[5], point = mips->r[29] + @POINT@;
        if (!Memory::IsRAMAddress(matrix) || !Memory::IsValidRange(matrix, 64) ||
            !Memory::IsRAMAddress(point) || !Memory::IsValidRange(point, 16) ||
            Memory::ReadUnchecked_U32(0x08928684u) != 0x46166b42u ||
            Memory::ReadUnchecked_U32(0x08926134u) != 0xe48c000cu ||
            Memory::ReadUnchecked_U32(0x08926954u) != 0xd8a00000u ||
            Memory::ReadUnchecked_U32(0x08926964u) != 0xf8800001u)
            throw std::runtime_error("Incompatible MHX boss plane construction");
        float planes[16], position[4];
        for (unsigned i=0;i<16;++i) planes[i] = MhxWidescreen::Float(Memory::ReadUnchecked_U32(matrix+i*4));
        for (unsigned i=0;i<4;++i) position[i] = MhxWidescreen::Float(Memory::ReadUnchecked_U32(point+i*4));
        if (!MhxWidescreen::BossActivation(PspllrMods::FrameView(), record,
                MhxWidescreen::Float(Memory::ReadUnchecked_U32(0x08a278b8u)),
                planes, position, mips->f[26], mips->r[4], nativePlacement))
            throw std::runtime_error("Incompatible MHX boss activation planes");
    }
}
'''
HOOKS += tuple((pc, 0x308400f0, 'mips->r[4] = mips->r[4] & 0xF0u;',
                _BOSS_ACTIVATION.replace('@POINT@', point))
               for pc, point in ((0x0881555c, '0x20u'), (0x08815614, '0x40u')))
HOOKS = tuple((pc,word,original,body.replace('@ENTRY_GATE@',_ENTRY_GATE)) for pc,word,original,body in HOOKS)

# The original renderer serializes frozen matrices into fresh GE commands even
# while scene5 skips camera/AI updates. Replace only the temporary load operands;
# all source matrices, previous cull planes and physical camera bytes stay intact.
ESCAPE_WORDS=((0x08820db8,0x3405000b),(0x08820dbc,0xa0850010),
              (0x0882b7c8,0x0e20836e),(0x0882b7cc,0x24847840))
_ESCAPE_CODE='MhxWidescreen::EscapeOriginalCode({' + ','.join(
    f'Memory::ReadUnchecked_U32(0x{pc:08x}u)' for pc,_ in ESCAPE_WORDS) + '})'
_PAUSED_UPLOAD = '''
const auto pauseFrame=PspllrMods::FrameView();
const unsigned scene=Memory::ReadUnchecked_U8(0x08a27850u);
const unsigned controller=Memory::ReadUnchecked_U8(0x08a32870u);
const u32 matrix=mips->r[17];
if(MhxWidescreen::Active(pauseFrame) && MhxWidescreen::PausePresentation(scene,controller) &&
        (matrix==0x089ef690u || matrix==0x089f0c90u)) {
    if(Memory::ReadUnchecked_U32(0x0897db34u)!=0x8e250030u ||
            Memory::ReadUnchecked_U32(0x0897db38u)!=0x00052a02u ||
            Memory::ReadUnchecked_U32(0x0897db7cu)!=0x8e250080u ||
            Memory::ReadUnchecked_U32(0x0897db84u)!=0x00052a02u ||
            (scene==11 && !@ESCAPE_CODE@) || !MhxWidescreen::PauseOriginalCode({
                Memory::ReadUnchecked_U32(0x088211a0u),Memory::ReadUnchecked_U32(0x08821230u),
                Memory::ReadUnchecked_U32(0x0882a5c8u),Memory::ReadUnchecked_U32(0x0882ee7cu),
                Memory::ReadUnchecked_U32(0x0882ee94u)}))
        throw std::runtime_error("Incompatible MHX paused matrix upload code");
    float camera[27],view[16],projection[16];
    for(unsigned i=0;i<27;++i) camera[i]=MhxWidescreen::Float(Memory::ReadUnchecked_U32(0x08a27880u+i*4));
    for(unsigned i=0;i<16;++i) {
        view[i]=MhxWidescreen::Float(Memory::ReadUnchecked_U32(matrix+i*4));
        projection[i]=MhxWidescreen::Float(Memory::ReadUnchecked_U32(matrix+0x80u+i*4));
    }
    u32 x=MhxWidescreen::Bits(view[12]),p=MhxWidescreen::Bits(projection[0]);
    if(!MhxWidescreen::PausedUpload(pauseFrame,Memory::ReadUnchecked_U32(0x08a2784cu),scene,controller,
            camera,view,projection,x,p))
        throw std::runtime_error("Incompatible MHX paused matrix operands");
    mips->r[5]=@OPERAND@;
    @MARK@
}
'''.replace('@ESCAPE_CODE@',_ESCAPE_CODE)
HOOKS += tuple((pc,word,f'mips->r[5] = mips->space->ReadUnchecked_U32((mips->r[17] + {offset}u));',
                _PAUSED_UPLOAD.replace('@OPERAND@',operand).replace('@MARK@',
                    'PspllrMods::MarkWideScene();' if operand=='p' else ''))
               for pc,word,offset,operand in ((0x0897db34,0x8e250030,'0x30','x'),
                                             (0x0897db7c,0x8e250080,'0x80','p')))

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


def apply(files, root=None, loading_backend=None, *, guest_only=False):
    """Return bytes for the exact pinned AOT edits plus the title-owned header."""
    result = dict(files)
    text = result[AOT].decode('utf-8')
    if 'MhxWidescreen::' in text:
        raise ValueError('MHX widescreen producer already applied')
    for pc, word in PAUSE_WORDS + HUD_WORDS + ESCAPE_WORDS:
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
    if loading_backend not in (None, 'native', 'reference'):
        raise ValueError('Unsupported MHX loading counterpart')
    if loading_backend:
        text = text.replace('#include "Core/MIPS/MhxWidescreen.h"',
                            '#include "Core/MIPS/MhxWidescreen.h"\n#include "Core/MIPS/MhxLoading.h"', 1)
        words = (0x8e845244,0x8ec55250,0x00883021,0x30c60fff,0x00d13021,
                 0x90c60000,0x00b14821,0xa2060000,0x24a50001,0xa1260000,
                 0x25080001,0x26100001,0x00e8482a,0x1120fff4,0x30a50fff)
        for i, word in enumerate(words):
            pc=0x08929e84+i*4
            start=text.index(f' L_{pc:x}: {{')
            end=text.find('\n L_',start+1)
            if f'const u32 pc={pc}u, word={word}u;' not in text[start:end]:
                raise ValueError('Changed MHX LZSS loop')
        label=' L_8929e84: {'
        job=r'''
// Bounded native LZSS work. Any debugger, timing, memory, alias or live-code
// mismatch retains the original instructions below, including all faults.
if (MhxLoading::Native && !checks && !observing && !NativeXmbProfile::enabled &&
        !mips->inDelaySlot && !mips->IsMediaEngine() && mips->space->edramSize==0 &&
        coreState==CORE_RUNNING_CPU && !block.endAfterNext && !block.skipNext && !block.continueAfterNext &&
        mips->pc==0x08929e84u && mips->r[17]==0x08a343b0u &&
        mips->r[20]==0x089e0000u && mips->r[22]==0x089e0000u && mips->r[8]==0 &&
        mips->r[7]>=2 && mips->r[7]<=17) {
    const u32 count=mips->r[7]+1u, dest=mips->r[16];
    const int cycles=int(13u*count+2u);
    static const u32 words[] = {@WORDS@};
    static const bool unitCycles = @CYCLES@;
    bool code=true;
    for (unsigned i=0;i<15 && code;++i)
        code=mips->space->ReadUnchecked_U32(0x08929e84u+i*4)==words[i];
    const bool destination=dest>=0x08804000u && dest<=0x0a000000u-count &&
        (dest+count<=0x089e5244u || dest>=0x089e5260u) &&
        (dest+count<=0x08a343b0u || dest>=0x08a353b0u) &&
        (dest+count<=0x08804000u || dest>=0x08a35a00u);
    if (unitCycles && code && destination && mips->downcount>=cycles &&
            Memory::IsValidRange(dest,count) && Memory::IsValidRange(0x08a343b0u,4096)) {
        const u32 offset=mips->space->ReadUnchecked_U32(0x089e5244u);
        const u32 position=mips->space->ReadUnchecked_U32(0x089e5250u);
        if(offset<=4095 && position<=4095) {
            MhxLoading::CopyMatch(mips->r,offset,position,
                [&](u32 address){return mips->space->ReadUnchecked_U8(address);},
                [&](u32 address,u32 value){W8(mips,address,value);});
            mips->pc=0x08929ec0u;mips->nextPC=0x08929e8cu;
            mips->downcount-=cycles;
            block.numInstructions+=cycles;
            ++MhxLoading::jobs;MhxLoading::bytes+=count;MhxLoading::instructions+=cycles;
            result.executed=true;result.ended=true;
            return result;
        }
    }
}
'''.replace('@WORDS@',','.join(hex(w)+'u' for w in words)).replace(
            '@CYCLES@',' && '.join(f'cycleCache[{41787+i}]==1' for i in range(15)))
        text=text.replace(label,label+job,1)
        if not guest_only:
            subscriber='Core/Debugger/WebSocket/CPUCoreSubscriber.cpp'
            report=result[subscriber].decode('utf-8')
            report=('#include <atomic>\n#include "Core/MIPS/MhxLoading.h"\n'
                    'namespace PspllrDigest { extern std::atomic<const char*> lastBackend; }\n'+report)
            marker='        j.writeFloat("nativeCodeMisses",(double)NativeXmbAot::codeMisses);'
            if report.count(marker)!=1:raise ValueError('Changed loading witness boundary')
            report=report.replace(marker,marker+'''
            j.writeString("mhxLoadingBackend",MhxLoading::Native?"native":"reference");
            j.writeString("mhxImageHashBackend",PspllrDigest::lastBackend.load());
            j.writeFloat("mhxLoadingJobs",(double)MhxLoading::jobs);
            j.writeFloat("mhxLoadingBytes",(double)MhxLoading::bytes);
            j.writeFloat("mhxLoadingInstructions",(double)MhxLoading::instructions);''',1)
            result[subscriber]=report.encode('utf-8')
    result[AOT] = text.encode('utf-8')
    if guest_only:
        directory = Path(__file__).resolve().parents[1] / 'src/mods'
        for destination, filename in HEADERS.items():
            result[destination] = (directory / filename).read_bytes()
        return result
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
            const MhxWidescreen::DialogueMaterial mhxMaterial{
                gstate.isTextureMapEnabled(), gstate.texformat & 15u, gstate.texsize[0] & 0xffffffu,
                gstate.texbufwidth[0] & 0xffffu, gstate.texmode & 0xffffffu,
                gstate.clutformat & 0xffffffu, gstate.scissor1 & 0xfffffu, gstate.scissor2 & 0xfffffu};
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
            double mhxSkyAspect = 0;
            if (!MhxWidescreen::SparkBackdrop(mhxFrame, Memory::ReadUnchecked_U32(0x08a2784cu), mhxMaterial,
                    dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride, dec->GetDecVtxFmt().posoff,
                    gstate.worldMatrix, gstate.viewMatrix, gstate.projMatrix, &mhxSkyAspect))
                throw std::runtime_error("Incompatible MHX Spark background plane");
            if (mhxSkyAspect > 0) PspllrMods::SetSceneAspect(mhxSkyAspect, true);
            mhxSkyAspect = 0;
            if (!MhxWidescreen::ChillSky(mhxFrame, Memory::ReadUnchecked_U32(0x08a2784cu), mhxMaterial,
                    dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride, dec->GetDecVtxFmt().posoff,
                    gstate.worldMatrix, gstate.viewMatrix, gstate.projMatrix, &mhxSkyAspect))
                throw std::runtime_error("Incompatible MHX Chill sky gradient");
            if (mhxSkyAspect > 0) PspllrMods::SetSceneAspect(mhxSkyAspect, true);
            mhxSkyAspect = 0;
            if (!MhxWidescreen::BoomerSky(mhxFrame, Memory::ReadUnchecked_U32(0x08a2784cu), mhxMaterial,
                    dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride, dec->GetDecVtxFmt().posoff,
                    gstate.worldMatrix, gstate.viewMatrix, gstate.projMatrix, &mhxSkyAspect))
                throw std::runtime_error("Incompatible MHX Kuwanger far sheet");
            if (mhxSkyAspect > 0) PspllrMods::SetSceneAspect(mhxSkyAspect, true);
            mhxSkyAspect = 0;
            if (!MhxWidescreen::LaunchSky(mhxFrame, Memory::ReadUnchecked_U32(0x08a2784cu), mhxMaterial,
                    dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride, dec->GetDecVtxFmt().posoff,
                    gstate.worldMatrix, gstate.viewMatrix, gstate.projMatrix, &mhxSkyAspect))
                throw std::runtime_error("Incompatible MHX Launch sky layer");
            if (mhxSkyAspect > 0) PspllrMods::SetSceneAspect(mhxSkyAspect, true);
            double mhxStingAspect = 0;
            if (!MhxWidescreen::StingBackdrop(mhxFrame, Memory::ReadUnchecked_U32(0x08a2784cu), mhxMaterial,
                    gstate.texwrap & 0xffffffu, gstate.texmapmode & 0xffffffu,
                    dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride,
                    dec->GetDecVtxFmt().posoff, dec->GetDecVtxFmt().uvoff, dec->GetDecVtxFmt().uvfmt,
                    gstate.worldMatrix, gstate.viewMatrix, gstate.projMatrix, &mhxStingAspect))
                throw std::runtime_error("Incompatible MHX Sting backdrop layer");
            if (mhxStingAspect > 0) PspllrMods::SetSceneAspect(mhxStingAspect, true);
            double mhxStormSkyAspect = 0;
            if (!MhxWidescreen::StormSky(mhxFrame, Memory::ReadUnchecked_U32(0x08a2784cu), mhxMaterial,
                    gstate.texmapmode & 0xffffffu, dec->VertexType(), dec->VertexSize(), startPos, count,
                    decodedPos, stride, dec->GetDecVtxFmt().posoff, gstate.worldMatrix, gstate.viewMatrix,
                    gstate.projMatrix, &mhxStormSkyAspect))
                throw std::runtime_error("Incompatible MHX Storm sky gradient");
            if (mhxStormSkyAspect > 0) PspllrMods::SetSceneAspect(mhxStormSkyAspect, true);
            double mhxCloudAspect = 0;
            if (!MhxWidescreen::StormClouds(mhxFrame, Memory::ReadUnchecked_U32(0x08a2784cu), mhxMaterial,
                    gstate.texwrap & 0xffffffu, gstate.texmapmode & 0xffffffu,
                    dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride,
                    dec->GetDecVtxFmt().posoff, dec->GetDecVtxFmt().uvoff, dec->GetDecVtxFmt().uvfmt,
                    gstate.worldMatrix, gstate.viewMatrix, gstate.projMatrix, &mhxCloudAspect))
                throw std::runtime_error("Incompatible MHX Storm cloud plate");
            if (mhxCloudAspect > 0) PspllrMods::SetSceneAspect(mhxCloudAspect, true);
            double mhxWarningAspect = 0;
            if (!MhxWidescreen::WarningFlash(mhxFrame, mhxMaterial, dec->VertexType(),
                    dec->VertexSize(), startPos, count, decodedPos, stride, dec->GetDecVtxFmt().posoff,
                    gstate.worldMatrix, gstate.viewMatrix, gstate.projMatrix, &mhxWarningAspect))
                throw std::runtime_error("Incompatible MHX WARNING flash geometry");
            if (mhxWarningAspect > 0) PspllrMods::SetSceneAspect(mhxWarningAspect, true);
            if (MhxWidescreen::Active(mhxFrame) && (dec->VertexType() & 0x00ffffffu) == 0x80011eu) {
                double mhxUIConsumedAspect = 0;
                const unsigned mhxPauseScene = Memory::ReadUnchecked_U8(0x08a27850u);
                const unsigned mhxPauseController = Memory::ReadUnchecked_U8(0x08a32870u);
                const u32 mhxPlayer = Memory::ReadUnchecked_U32(0x08a27a00u);
                const bool mhxPauseDomain = MhxWidescreen::PausePresentation(mhxPauseScene,mhxPauseController);
                const bool mhxEscapePause = mhxPauseDomain && mhxPauseScene==11;
                if (mhxEscapePause && !@ESCAPE_CODE@)
                    throw std::runtime_error("Incompatible MHX original Escape transition");
                const bool mhxHudDomain = mhxPauseScene <= 12 && (mhxEscapePause ||
                    (Memory::IsRAMAddress(mhxPlayer) && Memory::IsValid4AlignedRange(mhxPlayer, 0x38u)));
                const bool mhxStaticBriefing = mhxPauseScene == 9 && mhxPlayer == 0;
                bool mhxDialogueHandled = false;
                if (!MhxWidescreen::DialogueUI(mhxFrame, mhxPauseDomain, mhxMaterial,
                        dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride,
                        dec->GetDecVtxFmt().posoff, gstate.projMatrix, mhxDialogueHandled, &mhxUIConsumedAspect,
                        mhxStaticBriefing))
                    throw std::runtime_error("Incompatible MHX dialogue geometry/material");
                const bool mhxHudBatch = mhxHudDomain && mhxMaterial.textured && mhxMaterial.format == 4 &&
                    mhxMaterial.size == 0x708 && mhxMaterial.bufferWidth == 256 && mhxMaterial.mode == 1 &&
                    mhxMaterial.clut == 0xff03;
                if (!mhxDialogueHandled && (mhxHudBatch || mhxPauseDomain) &&
                    !MhxWidescreen::FrameUI(mhxFrame, mhxPauseScene, mhxPauseController, mhxHudBatch,
                        mhxHudBatch && @HUD_WORDS@,
                        mhxPauseDomain && @PAUSE_WORDS@,
                        dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride,
                        dec->GetDecVtxFmt().posoff, gstate.projMatrix, &mhxUIConsumedAspect, &mhxMaterial))
                    throw std::runtime_error("Incompatible MHX HUD/pause UI geometry/code");
                if (mhxUIConsumedAspect > 0)
                    PspllrMods::SetSceneAspect(mhxUIConsumedAspect, mhxDialogueHandled && mhxStaticBriefing);
            }'''
    after = after.replace('@PAUSE_WORDS@', 'MhxWidescreen::PauseOriginalCode({' + ', '.join(
        f'Memory::ReadUnchecked_U32(0x{pc:08x}u)' for pc, _ in PAUSE_WORDS) + '})')
    after = after.replace('@ESCAPE_CODE@',_ESCAPE_CODE)
    after = after.replace('@HUD_WORDS@', 'MhxWidescreen::HudOriginalCode({' + ', '.join(
        f'Memory::ReadUnchecked_U32(0x{pc:08x}u)' for pc, _ in HUD_WORDS) + '})')
    result[name] = draw.replace(anchor, anchor + after, 1).encode('utf-8')
    directory = Path(__file__).resolve().parents[1] / 'src/mods'
    for destination, filename in HEADERS.items():
        result[destination] = (directory / filename).read_bytes()
    if loading_backend != 'native':
        name='Core/MIPS/MhxLoading.h'
        result[name]=result[name].replace(b'inline constexpr bool Native=true;',b'inline constexpr bool Native=false;')
    if loading_backend == 'reference':
        name='Core/PspllrDigest.h'
        result[name]=result[name].replace(b'inline constexpr bool Native=true;',b'inline constexpr bool Native=false;')
    return result


def apply_guest(generated):
    """Compose title instruction hooks only; host adapters use shared hook points."""
    return apply({AOT: generated}, loading_backend='native', guest_only=True)
