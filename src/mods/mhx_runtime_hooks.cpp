// SPDX-License-Identifier: GPL-3.0-only
// Title-owned bodies behind the engine's admission/vertex/report hook points.
#include <cstdint>
#include "Core/PspllrTitleHooks.h"
#include "Common/Data/Format/JSONWriter.h"
#include "GPU/Common/VertexDecoderCommon.h"
#include <stdexcept>
#include <string>
#include "Core/MemMap.h"
#include "Core/PspllrMods.h"
#include "Core/MIPS/MhxWidescreen.h"
#include "Core/MIPS/MhxImageAdmission.h"
#include "Core/MIPS/MhxLoading.h"
#include "GPU/GPUState.h"
namespace PspllrTitleHooks {
bool AdmitImage(const std::string &image, std::string &reason) {
    return MhxWidescreen::AdmitImage(Path(image), PspllrMods::Get().widescreen, reason);
}
void Decoded(const VertexDecoder *dec, const u8 *startPos, int count, u8 *decodedPos, int stride) {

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
                if (mhxEscapePause && !MhxWidescreen::EscapeOriginalCode({Memory::ReadUnchecked_U32(0x08820db8u),Memory::ReadUnchecked_U32(0x08820dbcu),Memory::ReadUnchecked_U32(0x0882b7c8u),Memory::ReadUnchecked_U32(0x0882b7ccu)}))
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
                        mhxHudBatch && MhxWidescreen::HudOriginalCode({Memory::ReadUnchecked_U32(0x0881fb14u), Memory::ReadUnchecked_U32(0x0881fb40u), Memory::ReadUnchecked_U32(0x0881fb44u), Memory::ReadUnchecked_U32(0x0881fb58u)}),
                        mhxPauseDomain && MhxWidescreen::PauseOriginalCode({Memory::ReadUnchecked_U32(0x088211a0u), Memory::ReadUnchecked_U32(0x08821230u), Memory::ReadUnchecked_U32(0x0882a5c8u), Memory::ReadUnchecked_U32(0x0882ee7cu), Memory::ReadUnchecked_U32(0x0882ee94u)}),
                        dec->VertexType(), dec->VertexSize(), startPos, count, decodedPos, stride,
                        dec->GetDecVtxFmt().posoff, gstate.projMatrix, &mhxUIConsumedAspect, &mhxMaterial))
                    throw std::runtime_error("Incompatible MHX HUD/pause UI geometry/code");
                if (mhxUIConsumedAspect > 0)
                    PspllrMods::SetSceneAspect(mhxUIConsumedAspect, mhxDialogueHandled && mhxStaticBriefing);
            }
}
void Report(json::JsonWriter &j) {
    j.writeString("mhxLoadingBackend",MhxLoading::Native?"native":"reference");
    j.writeString("mhxImageHashBackend",PspllrDigest::lastBackend.load());
    j.writeFloat("mhxLoadingJobs",(double)MhxLoading::jobs);
    j.writeFloat("mhxLoadingBytes",(double)MhxLoading::bytes);
    j.writeFloat("mhxLoadingInstructions",(double)MhxLoading::instructions);
}
}
