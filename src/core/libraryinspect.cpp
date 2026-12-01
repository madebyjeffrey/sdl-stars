#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import stars.core;
import stars.file_inspection;

std::optional<HDR> FReadLibraryHdr(NATIVEFILE *pf) {
    std::byte rgb[cbWireHdr];
    HDR hdr;

    if (CReadNative(std::span{&rgb, 1}, pf) != 1 || !FDecodeHdr(rgb, hdr)) return std::nullopt;
    return hdr;
}

std::optional<RTBOF> FReadLibraryBof(NATIVEFILE *pf) {
    std::byte rgb[cbWireBof];
    RTBOF bof;

    if (CReadNative(std::span{&rgb, 1}, pf) != 1 || !FDecodeBof(rgb, bof)) return std::nullopt;
    return bof;
}

static std::optional<RTBOF> FReadImportBof(NATIVEFILE *pf, DtFileType dt, int iplr) {
    const auto hdr = FReadLibraryHdr(pf);
    if (!hdr || hdr->rt != rtBOF || hdr->cb != cbWireBof) return std::nullopt;
    const auto rtbof = FReadLibraryBof(pf);
    if (!rtbof || std::memcmp(rtbof->rgid, "J3J3", 4) ||
        rtbof->verMajor != 2 || rtbof->verMinor != 85 || rtbof->dt != dt ||
        rtbof->iPlayer != iplr || rtbof->lidGame == 0) return std::nullopt;
    return rtbof;
}

/* Inspect record framing and BOF metadata without calling FOpenFile, which
 * binds validation to the active game globals. */
LIBRARYFILEINSPECTRESULT FInspectImportFile(std::string_view pszFile, DtFileType dt, int iplr,
                                            LIBRARYFILEINSPECTREQUEST request) {
    NATIVEFILEOWNER file(PfOpenNativeFile(pszFile, NATIVEFILEMODE::read), ICloseNativeFile);
    return file ? FInspectImportStream(file.get(), dt, iplr, request) : LIBRARYFILEINSPECTRESULT{};
}

LIBRARYFILEINSPECTRESULT FInspectImportStream(NATIVEFILE *pf, DtFileType dt, int iplr, LIBRARYFILEINSPECTREQUEST request) {
    std::optional<HDR> hdr;
    std::optional<RTBOF> rtbof;
    LIBRARYFILEINSPECTRESULT result;
    std::int64_t cbFile;
    std::optional<std::int64_t> ib;
    RTBOF rtbofLatest;
    bool fMultiTurn;
    enum class TURNSECTION { battle, roster, payload };
    TURNSECTION section = TURNSECTION::battle;
    bool fHasBattle = false;
    std::byte rgbTurn[2];

    if (!pf) return result;
    if (LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::end) < 0 || !(ib = LNativePosition(pf)) || *ib < 22 || LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) < 0) goto LDone;
    cbFile = *ib;
    if (!(rtbof = FReadImportBof(pf, dt, iplr))) goto LDone;
    rtbofLatest = *rtbof;
    fMultiTurn = dt == dtTurn && rtbof->fMulti;
    if (dt == dtXY) {
        std::uint32_t cPlanets;
        if (cbFile < 88 || (cbFile - 88) % 4 != 0 || (cPlanets = static_cast<std::uint32_t>(((cbFile - 88) / 4))) > 999 ||
            LSeekNativeFile(pf, 18, NATIVESEEKORIGIN::begin) < 0 || !(hdr = FReadLibraryHdr(pf)) || hdr->rt != rtGame || hdr->cb != 64 ||
            LSeekNativeFile(pf, -4, NATIVESEEKORIGIN::end) < 0 || !(hdr = FReadLibraryHdr(pf)) || hdr->rt != rtEOF || hdr->cb != 2) goto LDone;
        result.fComplete = true;
        result.info.lidGame = rtbof->lidGame;
        if (request.fTurn) result.info.turn = rtbof->turn;
        if (request.fGeneration) result.info.wGen = static_cast<std::uint16_t>(rtbof->wGen);
        result.info.fMulti = rtbof->fMulti;
        goto LDone;
    }
    while ((hdr = FReadLibraryHdr(pf))) {
        ib = LNativePosition(pf);
        if (!ib || *ib < 0 || *ib > cbFile || hdr->cb > cbFile - *ib) break;
        if (hdr->rt == rtBOF && dt == dtTurn) break;
        // A turn starts with a player roster or with battle data followed by the roster.
        if (fMultiTurn) {
            if (hdr->rt == rtBtlData) {
                if (section != TURNSECTION::battle || hdr->cb < cbWireBattleData) break;
                fHasBattle = true;
            } else if (hdr->rt == rtContinue) {
                if (section != TURNSECTION::battle || !fHasBattle) break;
            } else if (hdr->rt == rtPlr) {
                // Even empty names need a marker and a terminator each.
                if (section == TURNSECTION::payload || hdr->cb < cbWirePlayerPartial + 4) break;
                section = TURNSECTION::roster;
            } else {
                if (section == TURNSECTION::battle) break;
                section = TURNSECTION::payload;
            }
        }
        if (hdr->rt == rtEOF) {
            // Orders and history may have an empty EOF. Turn trailers carry the year.
            if (hdr->cb != 2 && !(hdr->cb == 0 && (dt == dtLog || dt == dtHist))) break;
            if (fMultiTurn) {
                if (CReadNative(std::span{&rgbTurn, 1}, pf) != 1 || WFromStreamBytes(rgbTurn) != rtbofLatest.turn) break;
                // A missed deadline leaves the old segment intact and appends a new BOF.
                if (*ib + hdr->cb < cbFile) {
                    const auto rtbofNext = FReadImportBof(pf, dt, iplr);
                    if (!rtbofNext || rtbofNext->lidGame != rtbof->lidGame || rtbofNext->turn <= rtbofLatest.turn) break;
                    rtbofLatest = *rtbofNext;
                    section = TURNSECTION::battle;
                    fHasBattle = false;
                    continue;
                }
            }
            if (*ib + hdr->cb != cbFile) break;
            result.fComplete = true;
            break;
        }
        if (LSeekNativeFile(pf, hdr->cb, NATIVESEEKORIGIN::current) < 0) break;
    }
    if (result.fComplete) {
        result.info.lidGame = rtbof->lidGame;
        if (request.fTurn) result.info.turn = rtbofLatest.turn;
        if (request.fGeneration) result.info.wGen = static_cast<std::uint16_t>(rtbofLatest.wGen);
        result.info.fMulti = rtbof->fMulti;
        if (rtbof->fMulti && request.fTurn && !fMultiTurn) {
            std::uint16_t turnFinal;
            if (cbFile < 4 || LSeekNativeFile(pf, -2, NATIVESEEKORIGIN::end) < 0 || CReadNative(std::span{&turnFinal, 1}, pf) != 1) result.fComplete = false;
            else result.info.turn = turnFinal;
        }
    }
LDone:
    return result;
}
