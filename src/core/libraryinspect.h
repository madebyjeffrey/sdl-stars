#ifndef STARS_LIBRARYINSPECT_H
#define STARS_LIBRARYINSPECT_H

#include "structs.h"
#ifndef STARS_MODULE_INTERFACE
#include <optional>
#include <string_view>
#endif

struct LIBRARYFILEINFO {
    std::int32_t lidGame = 0;
    std::optional<std::uint16_t> turn;
    std::optional<std::uint16_t> wGen;
    std::int16_t fMulti = 0;
};
struct LIBRARYFILEINSPECTREQUEST {
    bool fTurn = false;
    bool fGeneration = false;
};
struct LIBRARYFILEINSPECTRESULT {
    bool fComplete = false;
    LIBRARYFILEINFO info{};
};
// Checks the 2.85 envelope and record framing without loading or changing game
// state. A complete envelope does not validate payload semantics or passwords.
// Inspect info only on success; optional fields follow the request flags.
LIBRARYFILEINSPECTRESULT FInspectImportFile(std::string_view pszFile, DtFileType dt, int iplr,
                                            LIBRARYFILEINSPECTREQUEST request);

LIBRARYFILEINSPECTRESULT FInspectImportStream(NATIVEFILE *pf, DtFileType dt, int iplr, LIBRARYFILEINSPECTREQUEST request);

// Decode the next wire record header/BOF payload at the current stream position.
// The caller owns the stream; these helpers neither close nor rewind it.
std::optional<HDR> FReadLibraryHdr(NATIVEFILE *pf);
std::optional<RTBOF> FReadLibraryBof(NATIVEFILE *pf);

#endif
