// SPDX-License-Identifier: GPL-3.0-only
// Title-owned admission for hooks researched against MHX USA v1.01 only.
#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include "Common/Crypto/sha256.h"
#include "Common/File/FileUtil.h"
#include "Common/File/Path.h"
#include "MhxLoading.h"
#include "Core/PspllrDigest.h"

namespace MhxWidescreen {
constexpr std::uint64_t ImageBytes = 470515712ull;
constexpr std::array<std::uint8_t, 32> ImageDigest = {
    0xda,0x9d,0x4b,0x1a,0x4a,0xf5,0x8a,0x8e,
    0x7b,0x4f,0xab,0x32,0x5d,0xcc,0x95,0xc4,
    0x4d,0xf7,0xe2,0x12,0x4f,0x9b,0x1e,0xdb,
    0xf4,0x28,0x44,0x91,0xbc,0x69,0xdb,0x27,
};

// Invoke after the core has loaded the selected mods, before its first report
// or adopted lifecycle starts. The disabled game keeps its existing admission.
// This reads only the external image; it never copies or modifies the input.
inline bool AdmitImage(const Path &image, bool widescreen, std::string &reason) {
    if (!widescreen) return true;
    std::unique_ptr<FILE, decltype(&std::fclose)> file(File::OpenCFile(image, "rb"), &std::fclose);
    if (!file || File::GetFileSize(file.get()) != ImageBytes) {
        reason = "MHX widescreen requires the exact ULUS10068 USA v1.01 image";
        return false;
    }
    PspllrDigest::Stream context(PspllrDigest::Native);
    std::array<std::uint8_t, 65536> buffer;
    std::uint64_t total = 0;
    while (total < ImageBytes) {
        const std::uint64_t remaining = ImageBytes - total;
        const std::size_t wanted = remaining < buffer.size() ?
            static_cast<std::size_t>(remaining) : buffer.size();
        const std::size_t count = std::fread(buffer.data(), 1, wanted, file.get());
        if (count != wanted) {
            reason = "Cannot read complete MHX widescreen image";
            return false;
        }
        if (!context.update(buffer.data(), static_cast<std::uint32_t>(count))) {
            reason = "Cannot hash complete MHX widescreen image";
            return false;
        }
        total += count;
    }
    if (std::fgetc(file.get()) != EOF || std::ferror(file.get())) {
        reason = "MHX widescreen image changed or could not be read";
        return false;
    }
    std::array<std::uint8_t, 32> digest;
    if (!context.finish(digest)) {
        reason = "Cannot finish MHX widescreen image SHA256";
        return false;
    }
    if (digest != ImageDigest) {
        reason = "MHX widescreen image SHA256 does not match ULUS10068 USA v1.01";
        return false;
    }
    return true;
}
}  // namespace MhxWidescreen
