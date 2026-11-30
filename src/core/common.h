#ifndef STARS_DECOMPILED_COMMON_H
#define STARS_DECOMPILED_COMMON_H

class APPSESSION;

#ifndef STARS_MODULE_INTERFACE
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#endif

#ifndef STARS_MODULE_INTERFACE
#include <cctype>
#include <cmath>
#include <cstring>
#include <ctime>
#endif
#include "errors.h"

// Raw Win16 storage is byte-addressed and may be unaligned, so scalar
// accesses through it copy bytes instead of dereferencing a cast pointer.
inline std::uint16_t RawLoad16(std::span<const std::byte> rgb) {
    std::uint16_t v;
    std::memcpy(&v, rgb.data(), sizeof v);
    return v;
}
inline std::uint32_t RawLoad32(std::span<const std::byte> rgb) {
    std::uint32_t v;
    std::memcpy(&v, rgb.data(), sizeof v);
    return v;
}
inline void RawStore16(std::span<std::byte> rgb, std::uint16_t v) { std::memcpy(rgb.data(), &v, sizeof v); }
inline void RawStore32(std::span<std::byte> rgb, std::uint32_t v) { std::memcpy(rgb.data(), &v, sizeof v); }

#include "enums.h"
#include "native.h"

// Comparator for qsort and bsearch, which call it through the native int
// return type.
using QSORTCOMPARE = int (*)(const void *, const void *);

#include "structs.h"
#include "streamcodec.h"
#include "streamviews.h"

#include "ai.h"
#include "ai2.h"
#include "ai3.h"
#include "ai4.h"
#include "aiutil.h"
#include "battle.h"
#include "build.h"
#include "create.h"
#include "file.h"
#include "globals.h"
#include "log.h"
#include "logcodec.h"
#include "logviews.h"
#include "memory.h"
#include "mine.h"
#include "msg.h"
#include "messagecodec.h"
#include "messageviews.h"
#include "parts.h"
#include "planet.h"
#include "produce.h"
#include "race.h"
#include "recordcodec.h"
#include "battlecodec.h"
#include "battleviews.h"
#include "aiviews.h"
#ifndef STARS_MODULE_INTERFACE
#include <new>
#endif
#include "report.h"
#include "research.h"
#include "save.h"
#include "savedocument.h"
#include "saveformat.h"
#include "ship.h"
#include "ship2.h"
#include "strings.h"
#include "thing.h"
#include "turn.h"
#include "turn2.h"
#include "turn3.h"
#include "ui.h"
#include "util.h"
#include "utilgen.h"

#include "file_guard.h"

#endif
