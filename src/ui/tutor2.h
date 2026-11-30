#ifndef STARS_DECOMPILED_TUTOR2_H
#define STARS_DECOMPILED_TUTOR2_H

#include "win.h"
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#include <optional>
#include <span>
#endif
#include "windows.h"

extern std::uint8_t acTUT[];
extern char    aTUTCmpr[];
extern std::int16_t aiTUTChunkOffset[];
extern char    rgTUTLookupTable[];

std::optional<std::size_t> CchTutorString(APPSESSION &app, std::span<char> pchOut, TutorId idt);

#endif
