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
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import stars.core;
#include <algorithm>

static void WriteRtPassword(APPSESSION &app, std::int32_t lSalt) {
    std::uint8_t rgb[cbWirePassword];

    NATIVEBYTEWRITER(std::as_writable_bytes(std::span(rgb))).FWriteI32Le(lSalt);
    RecordIO().pfnWriteRt(app, rtChgPassword, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(cbWirePassword)));
}

void WriteOrders(APPSESSION &app, FLEET *lpfl) {
    std::int16_t cord;
    ORDER  *lpord;
    std::byte rgbOrder[cbWireOrder];

    if (lpfl->cord != 0) {
        cord = lpfl->cord;
        lpord = lpfl->lpplord->rgord();
        for (; cord != 0; cord--) {
            if (lpord->grTask == grTaskNone) {
                FEncodeOrderHeader(*lpord, rgbOrder);
                RecordIO().pfnWriteRt(app, rtOrderB, std::as_bytes(std::span{rgbOrder}).first(static_cast<std::size_t>(cbWireOrderHeader)));
            } else {
                FEncodeOrder(*lpord, rgbOrder);
                RecordIO().pfnWriteRt(app, rtOrderA, std::as_bytes(std::span{rgbOrder}).first(static_cast<std::size_t>(cbWireOrder)));
            }
            lpord++;
        }
    }
    return;
}

// Every saved name has a 31-byte UTF-8 budget. The marker and raw NUL
// are part of the wire image, and the compression budget stays exactly 31.
static bool FAppendWireName(APPSESSION &app, std::span<std::byte> &rgbOut, std::string_view szName) {
    std::size_t cch, cb;
    std::int16_t cOut = 31;
    std::byte rgb[33];

    cch = szName.size();
    if (cch > 31 || !FUtf8Valid(szName)) return false;
    const auto cbPacked1 = cch != 0 ? FCompressUserString(app, szName, std::span{rgb}.subspan(1, static_cast<std::size_t>(cOut))) : std::nullopt;
    if (cbPacked1) cOut = static_cast<std::int16_t>(*cbPacked1);
    if (cch != 0 && cbPacked1) {
        rgb[0] = static_cast<std::byte>(cOut);
        cb = static_cast<std::size_t>(cOut) + 1;
    } else {
        NATIVEBYTEWRITER writer(rgb);
        writer.FWriteU8(0);
        writer.FWriteBytes(std::as_bytes(std::span{szName.data(), cch}));
        writer.FWriteU8(0);
        cb = writer.CbWritten();
    }
    if (!NATIVEBYTEWRITER(rgbOut).FWriteBytes(std::span(rgb).first(cb))) return false;
    rgbOut = rgbOut.subspan(cb);
    return true;
}

static bool FAppendWireName(APPSESSION &app, std::span<std::byte> &rgbOut, std::span<const char> szName) {
    const auto pchEnd = std::find(szName.begin(), szName.end(), 0);
    if (pchEnd == szName.end()) return false;
    return FAppendWireName(app, rgbOut, std::string_view(szName.data(), static_cast<std::size_t>(pchEnd - szName.begin())));
}

// Runtime fields may now represent values wider than their wire domain. Reject
// them before a writer publishes bytes or continues with an unencoded buffer.
static bool FCheckSaveFields(APPSESSION &app, bool fValid) {
    if (fValid) return true;
    FileError(app, idsGameFileAppearsCorruptUnableLoadFile);
    if (FStarsRecoveryActive()) StarsThrowError(starsErrorFile, app.state.idsFileError);
    return false;
}

void WriteRtPlr(APPSESSION &app, PLAYER *pplr) {
    std::uint8_t rgb[264];
    std::int16_t i;
    auto pbStore = std::as_writable_bytes(std::span(rgb));
    std::span<std::byte> pb;

    if (pplr->fDead) {
        pplr->det = detAll;
    }
    if (!FCheckSaveFields(app, FEncodePlayer(*pplr, pbStore.first(cbWirePlayer)))) return;
    if (pplr->det == detAll) {
        for (i = 15; i >= 0 && pplr->rgmdRelation[i] == 0; i--) {
        }
        i++;
        pb = pbStore.subspan(cbWirePlayerPrefix);
        NATIVEBYTEWRITER relations(pb);
        relations.FWriteU8(static_cast<std::uint8_t>(i));
        relations.FWriteBytes(std::as_bytes(std::span(pplr->rgmdRelation).first(i)));
        pb = pb.subspan(static_cast<std::size_t>(i) + 1);
    } else {
        pb = pbStore.subspan(cbWirePlayerPartial);
    }
    if (!FAppendWireName(app, pb, std::span{pplr->szName}) || !FAppendWireName(app, pb, std::span{pplr->szNames})) {
        FileError(app, idsGameFileAppearsCorruptUnableLoadFile);
        if (FStarsRecoveryActive()) StarsThrowError(starsErrorFile, app.state.idsFileError);
        return;
    }
    RecordIO().pfnWriteRt(app, rtPlr, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(pbStore.size() - pb.size())));
}

std::optional<std::size_t> CbEncodeRtShDef(APPSESSION &app, const SHDEF *lpshdef, std::span<std::byte> rgbOut) {
    std::uint8_t rgb[147];
    std::size_t ibName, cb;
    std::span<const char> szHulName;

    if (!FEncodeShDefFixed(*lpshdef, std::as_writable_bytes(std::span(rgb)), ibName)) return std::nullopt;
    if (lpshdef->det == detAll) {
        szHulName = std::span{lpshdef->hul.szClass};
    } else {
        szHulName = std::span{PartQueryIO().pfnHull(lpshdef->hul.ihuldef)->hul.szClass};
    }
    auto pb = std::as_writable_bytes(std::span(rgb)).subspan(ibName);
    if (!FAppendWireName(app, pb, szHulName)) return std::nullopt;
    cb = sizeof(rgb) - pb.size();
    if (!NATIVEBYTEWRITER(rgbOut).FWriteBytes(std::as_bytes(std::span(rgb)).first(cb))) return std::nullopt;
    return cb;
}

void WriteRtShDef(APPSESSION &app, SHDEF *lpshdef) {
    std::byte rgb[147];
    const auto cb = CbEncodeRtShDef(app, lpshdef, rgb);
    if (!cb) {
        FileError(app, idsGameFileAppearsCorruptUnableLoadFile);
        if (FStarsRecoveryActive()) StarsThrowError(starsErrorFile, app.state.idsFileError);
        return;
    }
    RecordIO().pfnWriteRt(app, rtShDef, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(*cb)));
}

// This phase intentionally runs before opening the output: visibility can draw
// randomness, and generated turns update patrol/tracking orders and messages.
// Retrying it is not equivalent to retrying serialization of prepared state.
void PrepareDataFile(APPSESSION &app, std::int16_t iPlayer) {
    FLEET   *lpflT;
    std::int16_t fNoAutoTrack;
    BTLPLAN *lpbtlplan;
    std::int16_t j;
    std::int16_t i;
    ORDER   *lpord;
    THING   *lpth;
    FLEET   *lpfl;
    std::int16_t iord;
    SCAN     scan;
    MdTarget mdTarget;
    FLEET   *lpflTarget;
    POINT16  pt;
    std::int32_t dy;
    std::int16_t iflT;
    FLEET   *lpflBest;
    std::int16_t fFoundIdeal;
    std::int32_t dx;
    std::int32_t lBest;
    std::int32_t l;

    SetVisiblePlanFleet(app, iPlayer);
    if (app.state.gd.fGeneratingTurn && iPlayer != iplrNone) {
        for (i = 0; i < app.state.cFleet; i++) {
            lpfl = app.state.rglpfl[i];
            if (!app.state.rglpfl[i])
                break;
            if (!lpfl->fDead && lpfl->iplr() == iPlayer) {
                for (j = 0; j < 16 && lpfl->rgcsh[j] == 0; j++) {
                }
                if (j == 16) {
                    lpfl->fDead = 1;
                } else {
                    lpord = lpfl->lpplord->rgord();
                    if (lpord->grobj == grobjFleet && lpord->grTask != grTaskXfer) {
                        if (FFindNearestObject(app, lpord->pt, static_cast<GrobjClass>(grobjPlanet | mdExact), &scan)) {
                            lpord->grobj = grobjPlanet;
                            lpord->id = scan.idpl;
                        } else {
                            lpord->grobj = grobjOther;
                            lpord->id = 0;
                        }
                    }
                    if (lpord->grTask == grTaskNone && lpfl->cord > 1 && lpord[1].grTask == grTaskPatrol) {
                        lpord->grTask = grTaskPatrol;
                        lpord->tptl().iWarp = lpord[1].tptl().iWarp;
                        lpord->tptl().iDist = lpord[1].tptl().iDist;
                    }
                    if (lpord->grTask == grTaskPatrol && (lpfl->cord <= 1 || lpord[1].grobj != grobjFleet)) {
                        lpflBest = nullptr;
                        lBest = 100000000;
                        fFoundIdeal = 0;
                        if (lpfl->idPlanet == idPlanetDeepSpace && lpfl->cord >= 2 && lpfl->fRepOrders) {
                            pt = lpord[1].pt;
                        } else {
                            pt = lpfl->pt;
                        }
                        lpbtlplan = app.state.rglpbtlplan[lpfl->iPlayer] + lpfl->iplan;
                        mdTarget = static_cast<MdTarget>(lpbtlplan->mdTarget1);
                        for (iflT = 0; iflT < app.state.cFleet; iflT++) {
                            lpflTarget = app.state.rglpfl[iflT];
                            if (!app.state.rglpfl[iflT])
                                break;
                            if (lpflTarget->fInclude && lpflTarget->iPlayer != iPlayer) {
                                dx = static_cast<std::int16_t>((lpflTarget->pt.x - pt.x));
                                dy = static_cast<std::int16_t>((lpflTarget->pt.y - pt.y));
                                l = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                if (((!fFoundIdeal && !lpflTarget->fMark) || (l < lBest && (!fFoundIdeal || !lpflTarget->fMark))) &&
                                    (FMatchTarget(app, lpflTarget, mdTarget, 0) && FAttackPlayer(app, lpfl, lpflTarget->iPlayer))) {
                                    lpflBest = lpflTarget;
                                    lBest = l;
                                    if (!lpflTarget->fMark) {
                                        fFoundIdeal = 1;
                                    }
                                }
                            }
                        }
                        if (fFoundIdeal && !app.state.gd.fTutorial) {
                            lpflBest->fMark = 1;
                        }
                        j = 50 * lpord->tptl().iDist + 50;
                        if (j == 550) {
                            j = 10000;
                        }
                        if (lpflBest && lBest != 0 && lBest <= static_cast<std::int32_t>(static_cast<std::uint32_t>((j * j)))) {
                            if (lpfl->lpplord->iordMax <= lpfl->cord + 1) {
                                lpfl->lpplord = LpplReAlloc(app, lpfl->lpplord, lpfl->cord + 2);
                                lpord = lpfl->lpplord->rgord();
                            }
                            if (lpfl->cord > 1) {
                                std::memmove(lpord + 2, lpord + 1, (lpfl->cord - 1) * sizeof(ORDER));
                            }
                            if (lpfl->cord == 1) {
                                lpord[1] = {};
                                lpord[1].fValidTask = 1;
                                lpord[1].grTask = grTaskPatrol;
                                lpord[1].tptl() = lpord->tptl();
                                if (lpord[1].tptl().iWarp == 0) {
                                    lpord[1].iWarp = IFindIdealWarp(app, lpfl, 0);
                                } else {
                                    lpord[1].iWarp = lpord[1].tsell().iPlrX;
                                }
                                if (lpfl->fRepOrders) {
                                    lpord[2] = *lpord;
                                    lpord[2].iWarp = IFindIdealWarp(app, lpfl, 0);
                                    lpfl->cord++;
                                    lpfl->lpplord->iordMac++;
                                }
                            } else if (lpord[1].tsell().iPlrX == 0) {
                                lpord[1].iWarp = IFindIdealWarp(app, lpfl, 0);
                            } else {
                                lpord[1].iWarp = lpord[1].tsell().iPlrX;
                            }
                            lpord[1].pt = lpflBest->pt;
                            lpord[1].id = lpflBest->id;
                            lpord[1].grobj = grobjFleet;
                            lpfl->cord++;
                            lpfl->lpplord->iordMac++;
                            TurnIO().pfnMessage(app, iPlayer, idmPatrollingHasTargetedIntercept, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, lpflBest->id, 0, 0, 0, 0, 0);
                        }
                    }
                    if (lpord->grTask != grTaskXfer && lpfl->cord > 1) {
                        for (iord = 1; iord < lpfl->cord; iord++) {
                            if (lpord[iord].grobj == grobjThing) {
                                lpth = LpthFromId(app, lpord[iord].id);
                                if (!lpth || (lpth->ith() == ithMysteryTrader && !lpth->tht().fInclude()) ||
                                    (lpth->ith() == ithMinefield && !(1 << iPlayer & lpth->thm().grbitPlrNow())) ||
                                    (lpth->ith() == ithWormhole && !lpth->thw().fInclude())) {
                                    if (lpth && lpth->ith() == ithWormhole) {
                                        TurnIO().pfnMessage2(app, lpfl->iPlayer, idmWormholeHeadingHasVanishedOrdersHaveChanged, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, 0);
                                    } else if (lpth && lpth->ith() == ithMysteryTrader) {
                                        TurnIO().pfnMessage2(app, lpfl->iPlayer, idmMysteryTraderHeadingHasVanishedOrdersHave, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, 0);
                                    } else if (lpth && lpth->ith() == ithMinefield) {
                                        TurnIO().pfnMessage2(app, lpfl->iPlayer, idmMineFieldHeadingHasVanishedOrdersHave, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, 0);
                                    }
                                    lpord[iord].grobj = grobjOther;
                                    lpord[iord].id = iord;
                                }
                            } else if (lpord[iord].grobj == grobjFleet) {
                                fNoAutoTrack = lpord[iord].fNoAutoTrack;
                                if (fNoAutoTrack) {
                                    lpord[iord].fNoAutoTrack = 0;
                                }
                                lpflT = LpflFromId(app, lpord[iord].id);
                                if (!lpflT || lpflT->fDead) {
                                    TurnIO().pfnMessage(app, iPlayer, idmSWaypointAppearsHaveDestroyedHasDisappeared, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, lpord[iord].id, 0, 0, 0,
                                                0, 0);
                                FixupCoords:
                                    lpord[iord].grobj = grobjOther;
                                    lpord[iord].id = iord;
                                    if (FFindNearestObject(app, lpord[iord].pt, static_cast<GrobjClass>(grobjPlanet | mdExact), &scan)) {
                                        lpord[iord].grobj = grobjPlanet;
                                        lpord[iord].id = scan.idpl;
                                    }
                                } else {
                                    if (lpflT->fInclude)
                                        continue;
                                    if (lpflT->idPlanet != idPlanetDeepSpace && !fNoAutoTrack) {
                                        TurnIO().pfnMessage(app, iPlayer, idmFleetTrackingAppearsHaveDuckedBehindOrders, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, lpflT->idPlanet, 0, 0,
                                                    0, 0, 0);
                                        goto FixupCoords;
                                    } else {
                                        TurnIO().pfnMessage(app, iPlayer, idmFleetTrackingAppearsHaveOutrunRangeScanners, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, 0, 0, 0, 0, 0, 0);
                                        goto FixupCoords;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    MarkPlayersThatSentMsgs(app, iPlayer);
    MarkPlanetsPlayerLost(app, iPlayer);
}

// These copies apply save-specific disclosure rules. Detail levels still
// control field omission in the codecs; these are not unrestricted snapshots.
static PLAYER PlrForDataFile(APPSESSION &app, std::int16_t i, std::int16_t iPlayer) {
    PLAYER plrT = app.state.rgplr[i];

    /* A Claim Adjuster's file carries other players' habitat, which only a
       full-detail record holds. Keep tech, research, traits, production and
       relations out of that full-detail copy; the host sentinel has no race. */
    if (iPlayer != iplrNone && i != iPlayer && !plrT.fDead && RaceQueryIO().pfnStat(&app.state.rgplr[iPlayer], rsMajorAdv) == raTerra) {
        std::memset(&plrT.idPlanetHome, 0, reinterpret_cast<std::uint8_t *>(&plrT.szName) - reinterpret_cast<std::uint8_t *>(&plrT.idPlanetHome));
        std::copy_n(app.state.rgplr[i].rgEnvVar, sizeof(plrT.rgEnvVar), plrT.rgEnvVar);
        std::copy_n(app.state.rgplr[i].rgEnvVarMin, sizeof(plrT.rgEnvVarMin), plrT.rgEnvVarMin);
        std::copy_n(app.state.rgplr[i].rgEnvVarMax, sizeof(plrT.rgEnvVarMax), plrT.rgEnvVarMax);
        plrT.det = detAll;
    }
    return plrT;
}

static PLANET PlForDataFile(const PLANET &plSource) {
    PLANET pl = plSource;

    // An obscured planet uses the partial record without its starbase. Never
    // temporarily hide the live starbase across a fallible record write.
    if (pl.det == detObscure) {
        pl.fStarbase = 0;
        pl.det = detSome;
    }
    return pl;
}

static bool FIncludeThingInDataFile(const THING &th, std::int16_t iPlayer) {
    return iPlayer == iplrNone || (iPlayer == th.iplr() && th.ith() != ithMineralPacket && th.ith() != ithMysteryTrader && th.ith() != ithWormhole) ||
        (th.ith() == ithMinefield && (1 << iPlayer & th.thm().grbitPlrNow())) || (th.ith() == ithMineralPacket && th.thp().fInclude()) ||
        (th.ith() == ithMysteryTrader && th.tht().fInclude()) || (th.ith() == ithWormhole && th.thw().fInclude());
}

static THING ThForDataFile(const THING &thSource, std::int16_t iPlayer) {
    THING th = thSource;

    if (iPlayer != iplrNone) {
        // A player may see only their own discovery/travel bits and never the
        // Mystery Trader's cargo. Host saves retain the complete record.
        switch (th.ith()) {
        case ithMinefield:
            th.thm().SetGrbitPlr(th.thm().grbitPlr() & (1 << iPlayer));
            th.thm().SetGrbitPlrNow(th.thm().grbitPlrNow() & (1 << iPlayer));
            break;
        case ithWormhole:
            th.thw().SetGrbitPlr(th.thw().grbitPlr() & (1 << iPlayer));
            th.thw().SetGrbitPlrTrav(th.thw().grbitPlrTrav() & (1 << iPlayer));
            break;
        case ithMysteryTrader:
            th.tht().SetGrbitPlr(th.tht().grbitPlr() & (1 << iPlayer));
            th.tht().SetGrbitTrader(grbitTraderNone);
            break;
        }
    }
    return th;
}

static bool FWriteDataFileRecords(APPSESSION &app, std::int16_t iPlayer) {
    PLAYER   plrT;
    std::int16_t iMax;
    BTLPLAN *lpbtlplan;
    std::int16_t j;
    std::int16_t i;
    THING   *lpth;
    FLEET   *lpflT;
    SHDEF   *lpshdef;
    THING   *lpthMac;
    THING    th;
    PLANET  *lpplT;
    PLANET   pl;
    std::byte rgbProd[1024];

    for (i = 0; i < app.state.game.cPlayer; i++) {
        if (app.state.rgplr[i].fInclude || app.state.rgplr[i].fDead) {
            plrT = PlrForDataFile(app, i, iPlayer);
            WriteRtPlr(app, &plrT);
        }
    }
    if (iPlayer == iplrNone && app.state.lSaltCur != 0) {
        WriteRtPassword(app, app.state.lSaltCur);
    }
    WritePlayerMessages(app, iPlayer);
    i = 0;
    lpplT = app.state.lpPlanets;
    while (i < app.state.cPlanet) {
        if (lpplT->fInclude) {
            pl = PlForDataFile(*lpplT);
            WritePlanet(app, &pl, pl.det == detAll ? rtPlanet : rtPlanetB, 0);
            if (pl.det == detAll && pl.lpplprod) {
                if (!FEncodeProdQueue(std::span(pl.lpplprod->rgprod(), pl.lpplprod->iprodMac), rgbProd)) return false;
                RecordIO().pfnWriteRt(app, rtProdQ, std::as_bytes(std::span{rgbProd}).first(static_cast<std::size_t>(pl.lpplprod->iprodMac * cbWireProd)));
            }
        }
        i++;
        lpplT++;
    }
    for (i = 0; i < app.state.game.cPlayer; i++) {
        if (app.state.rgplr[i].fInclude) {
            lpshdef = app.state.rglpshdef[i];
            for (j = 0; j < 16; j++) {
                if (!lpshdef[j].fFree && lpshdef[j].fInclude) {
                    WriteRtShDef(app, lpshdef + j);
                }
            }
        }
    }
    for (i = 0; i < app.state.cFleet; i++) {
        lpflT = app.state.rglpfl[i];
        if (!app.state.rglpfl[i])
            break;
        if (lpflT->fInclude) {
            WriteFleet(app, lpflT);
        }
    }
    for (i = 0; i < app.state.game.cPlayer; i++) {
        if (app.state.rgplr[i].fInclude) {
            lpshdef = app.state.rglpshdefSB[i];
            for (j = 0; j < 10; j++) {
                if (!lpshdef[j].fFree && lpshdef[j].fInclude) {
                    WriteRtShDef(app, lpshdef + j);
                }
            }
        }
    }
    if (iPlayer != iplrNone && app.state.vlprgScoreX) {
        for (i = 0; i < app.state.game.cPlayer; i++) {
            if (app.state.gd.fGameOverMan || i == iPlayer || app.state.rgplr[i].fDead || (app.state.game.fVisScores && app.state.game.turn >= 20)) {
                WriteRtScore(app, app.state.vlprgScoreX + i);
            }
        }
    }
    i = 0;
    lpth = app.state.lpThings;
    lpthMac = app.state.lpThings + app.state.cThing;
    for (; lpth < lpthMac; lpth++) {
        if (FIncludeThingInDataFile(*lpth, iPlayer)) {
            i++;
        }
    }
    if (i > 0) {
        std::uint8_t rgbThingCount[2];
        NATIVEBYTEWRITER(std::as_writable_bytes(std::span(rgbThingCount))).FWriteI16Le(i);
        RecordIO().pfnWriteRt(app, rtThing, std::as_bytes(std::span{rgbThingCount}).first(static_cast<std::size_t>(2)));
        lpth = app.state.lpThings;
        lpthMac = app.state.lpThings + app.state.cThing;
        for (; lpth < lpthMac; lpth++) {
            if (FIncludeThingInDataFile(*lpth, iPlayer)) {
                th = ThForDataFile(*lpth, iPlayer);
                WriteRtThing(app, &th);
            }
        }
    }
    if (iPlayer == iplrNone) {
        i = 0;
        iMax = app.state.game.cPlayer;
    } else {
        i = iPlayer;
        iMax = iPlayer + 1;
    }
    for (; i < iMax; i++) {
        lpbtlplan = app.state.rglpbtlplan[i];
        j = 0;
        while (j < app.state.rgcbtlplan[i]) {
            WriteBattlePlan(app, lpbtlplan, 0);
            j++;
            lpbtlplan++;
        }
    }
    WriteRtEof(app, app.state.game.turn);
    return true;
}

SAVEDOCUMENT CaptureDataSave(APPSESSION &app, std::int16_t iPlayer) {
    StarsRecoveryScope recovery;
    if (iPlayer != iplrNone && (iPlayer < 0 || iPlayer >= app.state.game.cPlayer))
        StarsThrowError(starsErrorFile, idsErrorWritingFile);
    try {
        PrepareDataFile(app, iPlayer);
        auto document = CaptureSaveDocument(app, [&] {
            WriteBOF(app, iPlayer, iPlayer == iplrNone ? dtHost : dtTurn, 0);
            WriteBattles(app, iPlayer);
            if (!FWriteDataFileRecords(app, iPlayer)) StarsThrowError(starsErrorFile, idsErrorWritingFile);
        });
        SetVisiblePlanFleet(app, iplrNone);
        return document;
    } catch (...) {
        SetVisiblePlanFleet(app, iplrNone);
        throw;
    }
}

std::int16_t FWriteDataFile(APPSESSION &app, std::string_view pszFileBase, std::int16_t iPlayer, std::int16_t fAppend) {
    std::int16_t fRet;

    fRet = 1;
    PrepareDataFile(app, iPlayer);
    if (iPlayer == iplrNone) {
        CchSprintf(app.state.szWork, "%s.hst", pszFileBase);
    } else {
        CchSprintf(app.state.szWork, "%s.m%d", pszFileBase, iPlayer + 1);
    }
    StarsRecoveryScope scopeRecovery;
    try {
        if (fAppend) {
            // A hosted game may arrive without player turns. Opening a missing
            // turn for append would abort the enclosing generation transaction.
            if (IGetNativeFileInfo(app.state.szWork, NATIVELINKMODE::inspect)) {
                if (!FAppendFile(app, iPlayer)) goto LFail;
                goto LAppend;
            } else if (errno != ENOENT) {
                goto LFail;
            }
        }
        if (!RecordIO().pfnFCreateFile(app, iPlayer == iplrNone ? dtHost : dtTurn, iPlayer, std::nullopt))
            goto LFail;
LAppend:
        WriteBattles(app, iPlayer);
        if (!FWriteDataFileRecords(app, iPlayer)) goto LFail;
        RecordIO().pfnStreamClose(app);
    } catch (const StarsError &) {
        goto LFail;
    }
    goto FreeUp;
LFail:
    AbortJsonSaveStream(app);
    StreamClose(app);
    app.state.idPlayer = iPlayer;
    if (fAppend) {
        AlertIO().pfnAlertSz(app, TextIO().pfnFormat(app, idsUnableUpdateTurnFile, {}).data(), win32::MB_ICONHAND);
    } else if (iPlayer != iplrNone) {
        AlertIO().pfnAlertSz(app, TextIO().pfnFormat(app, idsUnableCreateNewTurnFile, {}).data(), win32::MB_ICONHAND);
    } else {
        app.state.idPlayer = iplrNone;
        AlertIO().pfnAlertSz(app, TextIO().pfnFormat(app, idsUnableCreateHostFile, {}).data(), win32::MB_ICONHAND);
    }
    app.state.idPlayer = iplrNone;
    fRet = 0;
    goto FreeUp;

FreeUp:
    SetVisiblePlanFleet(app, iplrNone);
    return fRet;
}

std::int16_t FAppendFile(APPSESSION &app, std::int16_t iPlayer) {
    if (!FMarkFile(app, static_cast<DtFileType>(8195), iPlayer, mdMarkMulti, 1)) {
        return 0;
    }
    WriteBOF(app, iPlayer, 3, 1);
    return 1;
}

// Battle participants disclose designs and surviving fleets before their
// replay is emitted. Keep this per battle: a failed write must not reveal
// later battles as a side effect of preparing the whole replay stream.
static void PrepareBattleForSave(APPSESSION &app, std::int16_t iPlayer, std::uint8_t *lpbtldata) {
    PLANET *lppl;
    std::int16_t i;
    FLEET *lpfl;
    std::int16_t iplr;

    for (i = 0; i < app.state.game.cPlayer; i++) {
        if (i != iPlayer && !app.state.rgplr[i].fInclude && (1 << i & BdvFromLp(app, lpbtldata).grfPlr())) {
            app.state.rgplr[i].fInclude = 1;
            app.state.rgplr[i].det = detSome;
        }
    }
    for (i = 0; i < BdvFromLp(app, lpbtldata).ctok(); i++) {
        if (BdvFromLp(app, lpbtldata).rgtok(i).iplr() != iPlayer) {
            if (BdvFromLp(app, lpbtldata).rgtok(i).grobj() == grobjPlanet) {
                iplr = BdvFromLp(app, lpbtldata).rgtok(i).iplr();
                lppl = LpplFromId(app, BdvFromLp(app, lpbtldata).rgtok(i).id());
                if (!app.state.rglpshdefSB[iplr][BdvFromLp(app, lpbtldata).rgtok(i).ishdef() - 16].fInclude) {
                    app.state.rglpshdefSB[iplr][BdvFromLp(app, lpbtldata).rgtok(i).ishdef() - 16].fInclude = 1;
                    app.state.rgplr[iplr].cshdefSB++;
                }
                app.state.rglpshdefSB[iplr][BdvFromLp(app, lpbtldata).rgtok(i).ishdef() - 16].det = detAll;
            } else {
                lpfl = LpflFromId(app, BdvFromLp(app, lpbtldata).rgtok(i).id());
                if (lpfl->iPlayer != iPlayer && !app.state.rgplr[lpfl->iPlayer].fInclude) {
                    app.state.rgplr[lpfl->iPlayer].fInclude = 1;
                    app.state.rgplr[lpfl->iPlayer].det = detSome;
                }
                if (!app.state.rglpshdef[lpfl->iPlayer][BdvFromLp(app, lpbtldata).rgtok(i).ishdef()].fInclude) {
                    app.state.rglpshdef[lpfl->iPlayer][BdvFromLp(app, lpbtldata).rgtok(i).ishdef()].fInclude = 1;
                    app.state.rgplr[lpfl->iPlayer].cShDef = app.state.rgplr[lpfl->iPlayer].cShDef + 1;
                }
                app.state.rglpshdef[lpfl->iPlayer][BdvFromLp(app, lpbtldata).rgtok(i).ishdef()].det = detAll;
                if (!lpfl->fDead) {
                    if (!lpfl->fInclude) {
                        app.state.rgplr[lpfl->iPlayer].cFleet = app.state.rgplr[lpfl->iPlayer].cFleet + 1;
                        lpfl->fInclude = 1;
                        lpfl->det = detNone;
                    }
                    if (lpfl->det < detSome) {
                        lpfl->det = detSome;
                    }
                }
            }
        }
    }
    if (BdvFromLp(app, lpbtldata).idPlanet() != idPlanetNone) {
        lppl = LpplFromId(app, BdvFromLp(app, lpbtldata).idPlanet());
        MarkPlanet(app, lppl, iPlayer, detMinimal);
    }
}

// Only binary framing lives here; disclosure has already been applied.
static void WriteBattleRecords(APPSESSION &app, std::uint8_t *lpbtldata) {
    std::int16_t ctok;
    std::int16_t cbRec;
    std::int16_t cbT;
    std::uint8_t *lpbtlrec;
    std::uint8_t *lpbBattle = lpbtldata;
    std::int16_t cb;

    cbT = 0;
    if (BdvFromLp(app, lpbtldata).cbData() < 0x400) {
        RecordIO().pfnWriteRt(app, rtBtlData, std::span<const std::byte>{BbwFromLp(app, lpbBattle).Rgb()}.first(static_cast<std::size_t>(BdvFromLp(app, lpbtldata).cbData())));
        lpbBattle += BdvFromLp(app, lpbtldata).cbData();
    } else {
        cb = BdvFromLp(app, lpbtldata).ctok() * 29 + 14;
        lpbtlrec = static_cast<std::uint8_t *>((lpbBattle + cb));
        if (cb < 1024) {
            RecordIO().pfnWriteRt(app, rtBtlData, std::span<const std::byte>{BbwFromLp(app, lpbBattle).Rgb()}.first(static_cast<std::size_t>(cb)));
            lpbBattle += cb;
        } else {
            ctok = 34;
            ctok = ctok >= BdvFromLp(app, lpbtldata).ctok() ? BdvFromLp(app, lpbtldata).ctok() : ctok;
            if (ctok > BdvFromLp(app, lpbtldata).ctok()) {
                ctok = BdvFromLp(app, lpbtldata).ctok();
            }
            RecordIO().pfnWriteRt(app, rtBtlData, std::span<const std::byte>{BbwFromLp(app, lpbBattle).Rgb()}.first(static_cast<std::size_t>(ctok * 29 + 14)));
            lpbBattle += 14 + 29 * ctok;
            ctok = BdvFromLp(app, lpbtldata).ctok() - ctok;
            while (ctok > 0) {
                if (static_cast<std::uint16_t>(ctok) > 35) {
                    RecordIO().pfnWriteRt(app, rtContinue, std::span<const std::byte>{BbwFromLp(app, lpbBattle).Rgb()}.first(static_cast<std::size_t>(1015)));
                    lpbBattle += 1015;
                    ctok -= 35;
                } else {
                    RecordIO().pfnWriteRt(app, rtContinue, std::span<const std::byte>{BbwFromLp(app, lpbBattle).Rgb()}.first(static_cast<std::size_t>(ctok * 29)));
                    lpbBattle += 29 * ctok;
                    ctok = 0;
                }
            }
        }
        cb = BdvFromLp(app, lpbtldata).cbData() - 14 - BdvFromLp(app, lpbtldata).ctok() * 29;
        if (cb < 1024) {
            RecordIO().pfnWriteRt(app, rtContinue, std::span<const std::byte>{BbwFromLp(app, lpbtlrec).Rgb()}.first(static_cast<std::size_t>(cb)));
            lpbBattle += cb;
        } else {
            while (cb != 0) {
                cbRec = BevFromLp(app, lpbtlrec).ctok() * 8 + 6;
                if (cbRec >= 1024) {
                    cb -= cbRec;
                    for (; cbRec >= 1024; cbRec -= 1023) {
                        RecordIO().pfnWriteRt(app, rtContinue, std::span<const std::byte>{BbwFromLp(app, lpbtlrec).Rgb()}.first(static_cast<std::size_t>(1023)));
                        lpbtlrec = static_cast<std::uint8_t *>((static_cast<std::uint8_t *>(lpbtlrec) + 0x3ff));
                    }
                    if (cbRec != 0) {
                        RecordIO().pfnWriteRt(app, rtContinue, std::span<const std::byte>{BbwFromLp(app, lpbtlrec).Rgb()}.first(static_cast<std::size_t>(cbRec)));
                        lpbtlrec = static_cast<std::uint8_t *>((static_cast<std::uint8_t *>(lpbtlrec) + cbRec));
                    }
                } else {
                    cbT = 0;
                    do {
                        cbT += cbRec;
                        lpbtlrec = static_cast<std::uint8_t *>((static_cast<std::uint8_t *>(lpbtlrec) + cbRec));
                        cb -= cbRec;
                        if (cb != 0) {
                            cbRec = BevFromLp(app, lpbtlrec).ctok() * 8 + 6;
                        }
                    } while (cb != 0 && cbT + cbRec < 1024);
                    RecordIO().pfnWriteRt(app, rtContinue, std::span<const std::byte>{BbwFromLp(app, lpbBattle).Rgb()}.first(static_cast<std::size_t>(cbT)));
                }
                lpbBattle = static_cast<std::uint8_t *>(lpbtlrec);
            }
        }
    }
}

void WriteBattles(APPSESSION &app, std::int16_t iPlayer) {
    std::uint16_t fPlayerCur;
    std::uint8_t *lpbBattle;
    HB *lphb;
    std::uint8_t *lpbtldata;

    if (iPlayer != iplrNone && app.state.lpbBattleLog != app.state.lpbBattleCur) {
        lphb = app.state.rglphb[11];
        lpbBattle = reinterpret_cast<std::uint8_t *>(lphb) + (sizeof(HB) + 2);
        fPlayerCur = 1 << iPlayer;
        while (lphb) {
            for (lpbtldata = static_cast<std::uint8_t *>(lpbBattle); lphb->ibTop <= sizeof(HB) || BdvFromLp(app, lpbtldata).id() == 0xffff; lpbtldata = static_cast<std::uint8_t *>(lpbBattle)) {
                lphb = lphb->lphbNext;
                if (!lphb) {
                    return;
                }
                lpbBattle = reinterpret_cast<std::uint8_t *>(lphb) + (sizeof(HB) + 2);
            }
            if (BdvFromLp(app, lpbtldata).grfPlr() & fPlayerCur) {
                PrepareBattleForSave(app, iPlayer, lpbtldata);
                WriteBattleRecords(app, lpbtldata);
            }
            lpbBattle += BdvFromLp(app, lpbtldata).cbData();
        }
    }
    return;
}

void WritePlanet(APPSESSION &app, PLANET *lppl, RecordType rt, std::int16_t fHistory) {
    std::uint8_t  bMask;
    std::uint8_t  rgb[80];
    std::uint8_t *pbBase;
    std::int16_t  i;
    std::uint8_t *pb;

    if (!FCheckSaveFields(app, lppl->FValidFields())) return;
    std::fill_n(rgb, 80, 0);
    PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetId(lppl->id);
    PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetIPlayer(lppl->iPlayer);
    PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetDet(lppl->det);
    if (rt == rtPlanetB && lppl->det > detSome) {
        PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetDet(!fHistory ? 4 : 3);
    }
    PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetFInclude(lppl->fInclude);
    PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetFStarbase(lppl->fStarbase);
    PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetFHomeworld(lppl->fHomeworld);
    PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetFFirstYear(lppl->fFirstYear);
    PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetFRouting(lppl->idRoute != 0);
    pbBase = rgb + cbWirePlanet;
    pb = pbBase;
    if (PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).det() <= detMinimal)
        goto LFinishBRecord;

    pb = pbBase + 1;
    bMask = 3;
    i = 0;
    while (i < 3) {
        if (lppl->rgpctMinLevel[i] > 0) {
            *pbBase |= bMask & 0x55;
            *pb++ = lppl->rgpctMinLevel[i];
        }
        i++;
        bMask *= 4;
    }
    i = 0;
    while (i < 3) {
        *pb = lppl->rgMinConc[i];
        i++;
        pb++;
    }
    for (i = 0; i < 3; i++) {
        *pb++ = lppl->rgEnvVar[i];
        if (lppl->rgEnvVar[i] != lppl->rgEnvVarOrig[i]) {
            PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetFIncEVO(1);
        }
    }
    if (PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).fIncEVO() != 0) {
        for (i = 0; i < 3; i++) {
            *pb++ = lppl->rgEnvVarOrig[i];
        }
    }
    if (lppl->iPlayer != iplrNone) {
        NATIVEBYTEWRITER(std::as_writable_bytes(std::span(pb, 2))).FWriteU16Le(lppl->uGuesses());
        pb += 2;
    }
    if (PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).det() <= detSome)
        goto LFinishBRecord;

    pbBase = pb;
    pb++;
    bMask = 3;
    i = 0;
    while (i < 4) {
        if ((i != 3 || lppl->det >= detAll) && lppl->rgwtMin[i] > 0) {
            if (lppl->rgwtMin[i] <= 255) {
                *pbBase |= bMask & 0x55;
                *pb++ = lppl->rgwtMin[i];
            } else if (lppl->rgwtMin[i] > 65535) {
                *pbBase |= bMask;
                NATIVEBYTEWRITER(std::as_writable_bytes(std::span(pb, 4))).FWriteI32Le(lppl->rgwtMin[i]);
                pb += 4;
            } else {
                *pbBase |= bMask & 0xaa;
                NATIVEBYTEWRITER(std::as_writable_bytes(std::span(pb, 2))).FWriteU16Le(LOWORD(lppl->rgwtMin[i]));
                pb += 2;
            }
        }
        i++;
        bMask *= 4;
    }
    if (*pbBase == 0) {
        pb = pbBase;
    } else {
        PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetFIncSurfMin(1);
    }
    if (rt == rtPlanetB) {
    LFinishBRecord:
        if (lppl->fStarbase) {
            *pb = lppl->isb;
            pb++;
        }
        if (fHistory) {
            NATIVEBYTEWRITER(std::as_writable_bytes(std::span(pb, 2))).FWriteI16Le(lppl->turn);
            pb += 2;
        }
        RecordIO().pfnWriteRt(app, rtPlanetB, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(pb - rgb)));
    } else {
        PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetFIsArtifact(lppl->fArtifact);
        if ((lppl->iPlayer != iplrNone && (lppl->iDeltaPop != 0 || lppl->fNoResearch)) ||
            (lppl->cMines != 0 || lppl->cFactories != 0 || lppl->cDefenses != 0 || lppl->iScanner != 31)) {
            PpvFromPrefix(std::as_writable_bytes(std::span(rgb))).SetFIncImp(1);
            const auto rgbImp = lppl->rgbImp();
            std::memmove(pb, rgbImp.data(), 8);
            pb += 8;
        }
        if (lppl->iPlayer != iplrNone) {
            if (lppl->fStarbase) {
                NATIVEBYTEWRITER(std::as_writable_bytes(std::span(pb, 4))).FWriteI32Le(lppl->lStarbase());
                pb += 4;
            }
            if (lppl->idRoute != 0) {
                NATIVEBYTEWRITER(std::as_writable_bytes(std::span(pb, 2))).FWriteU16Le(lppl->wRouting());
                pb += 2;
            }
        }
        RecordIO().pfnWriteRt(app, rtPlanet, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(pb - rgb)));
    }
}

void WriteFleet(APPSESSION &app, FLEET *lpfl) {
    std::uint8_t rgb[134];
    std::int16_t i;
    std::int32_t wt = 0;
    bool fPartial = lpfl->det < detAll;
    std::size_t cb;

    if (fPartial) {
        for (i = 0; i < 16; i++) {
            if (lpfl->rgcsh[i] > 0) {
                wt += static_cast<std::uint32_t>((lpfl->rgcsh[i] * static_cast<std::uint32_t>(app.state.rglpshdef[lpfl->iPlayer][i].hul.wtEmpty)));
            }
        }
        for (i = 0; i <= 3; i++) {
            wt += lpfl->rgwtMin[i];
        }
    }
    if (!FEncodeRtFleet(*lpfl, wt, std::as_writable_bytes(std::span(rgb)), cb)) {
        FileError(app, idsGameFileAppearsCorruptUnableLoadFile);
        return;
    }
    RecordIO().pfnWriteRt(app, fPartial ? rtFleetB : rtFleetA, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(cb)));
    if (!fPartial) {
        WriteOrders(app, lpfl);
        if (lpfl->lpszName) WriteRtString(app, lpfl->lpszName);
    }
}

void WriteRtString(APPSESSION &app, std::string_view szName) {
    std::byte rgb[33];
    std::span<std::byte> pb = rgb;

    if (!szName.empty()) {
        if (!FAppendWireName(app, pb, szName)) {
            FileError(app, idsGameFileAppearsCorruptUnableLoadFile);
            if (FStarsRecoveryActive()) StarsThrowError(starsErrorFile, app.state.idsFileError);
            return;
        }
        RecordIO().pfnWriteRt(app, rtString, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(sizeof(rgb) - pb.size())));
    }
}

void MarkFleet(APPSESSION &app, FLEET *lpfl, DetType det) {
    std::int16_t i;
    SHDEF  *lpshdef;

    if (!lpfl->fInclude) {
        lpshdef = app.state.rglpshdef[lpfl->iPlayer];
        lpfl->fInclude = 1;
        lpfl->det = detNone;
        lpfl->SetFdirValid(1);
        app.state.rgplr[lpfl->iPlayer].cFleet = app.state.rgplr[lpfl->iPlayer].cFleet + 1;
        for (i = 0; i < 16; i++) {
            if (lpfl->rgcsh[i] != 0) {
                lpshdef[i].fInclude = 1;
            }
        }
    }
    if (lpfl->det < det) {
        lpfl->det = det;
    }
    return;
}

void WriteBattlePlan(APPSESSION &app, BTLPLAN *lpbtlplan, std::int16_t fLog) {
    // A raw name adds a length marker before its fixed 32-byte field.
    std::uint8_t  rgb[cbWireBattlePlan + 32 + 1];
    std::span<std::byte> pb;

    if (!FCheckSaveFields(app, FEncodeBattlePlanPrefix(*lpbtlplan, std::as_writable_bytes(std::span(rgb)).first(cbWireBattlePlan)))) return;
    if (lpbtlplan->fDelete) {
        pb = std::as_writable_bytes(std::span(rgb)).subspan(2);
    } else {
        pb = std::as_writable_bytes(std::span(rgb)).subspan(4);
        if (!FAppendWireName(app, pb, std::span{lpbtlplan->szName})) {
            FileError(app, idsGameFileAppearsCorruptUnableLoadFile);
            if (FStarsRecoveryActive()) StarsThrowError(starsErrorFile, app.state.idsFileError);
            return;
        }
    }
    if (fLog) {
        WriteMemRt(app, rtBtlPlan, std::as_bytes(std::span{rgb}).first(sizeof(rgb) - pb.size()));
    } else {
        RecordIO().pfnWriteRt(app, rtBtlPlan, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(sizeof(rgb) - pb.size())));
    }
    return;
}

void MarkPlanet(APPSESSION &app, PLANET *lppl, std::int16_t iPlr, DetType det) {
    SHDEF *lpshdef;

    if (!lppl->fInclude) {
        lppl->fInclude = 1;
        lppl->det = detNone;
        app.state.rgplr[iPlr].cPlanet++;
    }
    if (lppl->det < det) {
        lppl->det = det;
    }
    if (lppl->iPlayer != iplrNone && !app.state.rgplr[lppl->iPlayer].fInclude) {
        app.state.rgplr[lppl->iPlayer].fInclude = 1;
        app.state.rgplr[lppl->iPlayer].det = detSome;
    }
    if (det != detObscure && lppl->iPlayer != iplrNone && lppl->fStarbase) {
        lpshdef = app.state.rglpshdefSB[lppl->iPlayer] + lppl->isb;
        if (!lpshdef->fInclude) {
            lpshdef->fInclude = 1;
            lpshdef->det = detNone;
            app.state.rgplr[lppl->iPlayer].cshdefSB = app.state.rgplr[lppl->iPlayer].cshdefSB + 1;
        }
        if (lpshdef->det < detSome) {
            lpshdef->det = detSome;
        }
    }
    return;
}

void SetSzWorkFromDt(APPSESSION &app, DtFileType dt, std::int16_t iPlayer) {
    char   *pchSlash;
    std::int16_t c;
    char   *pchDot;

    pchDot = std::strrchr(app.state.szBase, 46);
    if (pchDot) {
        pchSlash = std::strrchr(app.state.szBase, chDirSep);
        if (!pchSlash || pchSlash < pchDot) {
            *pchDot = 0;
        }
    }
    c = CchSprintf(app.state.szWork, "%s.", app.state.szBase);
    switch (dt) {
    case dtXY:
    default:
        FAppendUtf8(std::span{app.state.szWork}, "xy");
        break;
    case dtHost:
        FAppendUtf8(std::span{app.state.szWork}, "hst");
        break;
    case dtLog:
    case dtTurn:
    case dtHist:
        CchSprintf(std::span{app.state.szWork}.subspan(static_cast<std::size_t>(c)), "%c%d", dt == dtLog ? 120 : dt == dtHist ? 104 : 109, iPlayer + 1);
    }
    return;
}

std::int16_t FCreateFile(APPSESSION &app, DtFileType dt, std::int16_t iPlayer, std::optional<std::string_view> szForceName) {
    std::string_view szFile;

    if (szForceName) {
        szFile = *szForceName;
    } else {
        SetSzWorkFromDt(app, dt, iPlayer);
        szFile = app.state.szWork;
    }
    StarsRecoveryScope scopeRecovery;
    try {
        StarsFileGuard closeStream(app.state.hf);
        if (app.state.saveFormat != SAVEFORMAT::binary) OpenJsonSaveStream(app, szFile);
        else RecordIO().pfnStreamOpen(app, szFile, mdCreate);
        WriteBOF(app, iPlayer, dt, 0);
        closeStream.Release();
        return 1;
    } catch (const StarsError &) {
        AbortJsonSaveStream(app);
        return 0;
    }
}

static void WriteRtBof(APPSESSION &app, const RTBOF &rtbof) {
    std::byte rgb[cbWireBof];

    FEncodeBof(rtbof, rgb);
    RecordIO().pfnWriteRt(app, rtBOF, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(cbWireBof)));
}

void WriteBOF(APPSESSION &app, std::int16_t iPlayer, std::int16_t dt, std::int16_t fMulti) {
    RTBOF rtbof;

    rtbof = {};
    std::ranges::copy_n("J3J3", sizeof(rtbof.rgid), rtbof.rgid);
    rtbof.lidGame = app.state.game.lid;
    rtbof.wGen = app.state.game.wGen;
    rtbof.verInc = 0;
    // 2.85 identifies UTF-8 text; older files have ambiguous byte encodings.
    rtbof.verMinor = 85;
    rtbof.verMajor = 2;
    rtbof.turn = app.state.game.turn;
    rtbof.fCrippled = 0;
    rtbof.iPlayer = iPlayer;
    rtbof.lSaltTime = static_cast<std::int16_t>((LOWORD(DwTickCount()) + RandomIO().pfnRandom(app, 2000)));
    rtbof.dt = dt;
    rtbof.fDone = app.state.gd.fSubmit;
    rtbof.fInUse = app.state.gd.fHostMode;
    rtbof.fGameOverMan = dt == 2 && app.state.gd.fGameOverMan != 0;
    WriteRtBof(app, rtbof);
    return;
}

std::int16_t FMarkFile(APPSESSION &app, DtFileType dt, std::int16_t iPlayer, MdMark mdMark, std::int16_t f) {
    StringId ids;
    RTBOF    rtbof;
    std::int16_t  fChange;
    std::int16_t  fSuccess;
    std::int16_t  fSilentSav;
    std::int32_t  lSeedSav2;
    std::int32_t  lSeedSav1;

    fSilentSav = app.state.fFileErrSilent;
    fSuccess = 0;
    ids = idsUniverseDefinitionFileSeemsMissingCorrupt;
    SetSzWorkFromDt(app, static_cast<DtFileType>(dt & 0xff), iPlayer);
    StarsRecoveryScope scopeRecovery;
    try {
        app.state.fFileErrSilent = 1;
        RecordIO().pfnStreamOpen(app, app.state.szWork, mdReadWrite);
        app.state.fFileErrSilent = fSilentSav;
        ids = idsGameFileAppearsCorruptUnableLoadFile;
        RecordIO().pfnReadRt(app);
        if (app.state.hdrCur.rt != rtBOF) {
            FileError(app, idsFileDoesBelongVersionStars);
            goto LBadFile;
        }
        if (BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).verMajor() < 2 || (BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).verMajor() == 2 && BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).verMinor() < 85)) {
            FileError(app, idsSorryFileCreatedOlderVersionStarsIncompatible);
            goto LBadFile;
        }
        if (BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).verMajor() > 2 || (BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).verMajor() == 2 && BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).verMinor() > 85)) {
            FileError(app, idsFileCreatedNewerVersionStarsMustUpgrade);
            goto LBadFile;
        }
        FDecodeBof(std::as_bytes(std::span(app.state.rgbCur)), rtbof);
        if (app.state.game.lid == 0)
            goto LBadFile;
        if (rtbof.lidGame != app.state.game.lid) {
            FileError(app, idsFileGame);
            goto LBadFile;
        }
        fChange = 0;
        switch (mdMark) {
        case mdMarkInUse:
            if (rtbof.fInUse != f) {
                rtbof.fInUse = f;
                fChange = 1;
            }
            break;
        case mdMarkDone:
            if (rtbof.fDone != f) {
                rtbof.fDone = f;
                fChange = 1;
            }
            break;
        case mdMarkMulti:
            if (rtbof.fMulti != f) {
                rtbof.fMulti = f;
                fChange = 1;
            }
            break;
        case mdMarkAi:
            do {
                {
                    const FILESEEDSRESULT seeds = GetFileSeeds(app);
                    lSeedSav1 = seeds.lSeed1;
                    lSeedSav2 = seeds.lSeed2;
                }
                RecordIO().pfnReadRt(app);
            } while (app.state.hdrCur.rt != rtPlr || PlvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).iPlayer() != iPlayer);
            if (PlvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).fAi() != f) {
                if (PlvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).fAi() != 0) {
                    if (PlvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).idAi() != idAiMaid)
                        goto LBadFile;
                    PlvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).SetFAi(0);
                } else {
                    PlvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).SetFAi(1);
                    PlvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).SetIdAi(idAiMaid);
                }
                PlvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).SetLSalt(~PlvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).lSalt());
                LSeekSaveStream(app, static_cast<std::int16_t>(-(app.state.hdrCur.cb + 2)), NATIVESEEKORIGIN::current);
                SetFileSeeds(app, lSeedSav1, lSeedSav2);
                RecordIO().pfnWriteRt(app, rtPlr, std::as_bytes(std::span{app.state.rgbCur}).first(static_cast<std::size_t>(app.state.hdrCur.cb)));
                fChange = dt == dtTurn;
                rtbof.fDone = 0;
            }
            break;
        }
        if (fChange) {
            LSeekSaveStream(app, 0, NATIVESEEKORIGIN::begin);
            WriteRtBof(app, rtbof);
        }
        fSuccess = 1;
LBadFile:
        if ((dt & 0x2000) && fSuccess) {
            LSeekSaveStream(app, 0, NATIVESEEKORIGIN::end);
        } else {
            RecordIO().pfnStreamClose(app);
        }
        return fSuccess;
    } catch (const StarsError &) {
        AbortJsonSaveStream(app);
        app.state.fFileErrSilent = fSilentSav;
        if (ids != idsUniverseDefinitionFileSeemsMissingCorrupt) {
            FileError(app, ids);
        }
        RecordIO().pfnStreamClose(app);
        return 0;
    }
}

void WriteRtThing(APPSESSION &app, const THING *pth) {
    std::byte rgb[cbWireThing];
    FEncodeThing(*pth, rgb);
    RecordIO().pfnWriteRt(app, rtThing, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(cbWireThing)));
}

void WriteRtScore(APPSESSION &app, const SCOREX *psx) {
    std::byte rgb[cbWireScoreX];

    if (!FCheckSaveFields(app, FEncodeScoreX(*psx, rgb))) return;
    RecordIO().pfnWriteRt(app, rtScore, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(cbWireScoreX)));
}

void WriteRtEof(APPSESSION &app, std::uint16_t w) {
    std::byte rgb[2];

    NATIVEBYTEWRITER(rgb).FWriteU16Le(w);
    RecordIO().pfnWriteRt(app, rtEOF, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(2)));
}

void WriteRt(APPSESSION &app, RecordType rt, std::span<const std::byte> rg) {
    if (rg.size() > std::size(app.state.rgbCur)) {
        AlertIO().pfnAlertSz(app, TextIO().pfnFormat(app, idsErrorWritingFile, {}).data(), win32::MB_ICONHAND);
        StarsThrowError(starsErrorFile, idsErrorWritingFile);
    }
    WriteBinarySaveRecord(app, CaptureSaveRecord(app, rt, rg));
}

void WriteBinarySaveRecord(APPSESSION &app, const SAVERECORD &record) {
    if (FDocumentStream(app)) { WriteDocumentRecord(app, record); return; }
    const auto encoded = EncodeBinarySaveRecord(app, record);
    if (!encoded) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    if (const auto *extended = std::get_if<SAVEEXTENDED>(&record.body); extended && !extended->rgcbParts.empty()) {
        std::size_t ib = 0;
        for (auto cb : extended->rgcbParts) {
            if (cb > 1023 || ib + cb > encoded->size()) StarsThrowError(starsErrorFile, idsErrorWritingFile);
            const auto rt = ib == 0 ? record.rt : record.rt == rtBtlData ? rtContinue : record.rt;
            WriteBinarySaveRecord(app, {rt, SAVELEGACY285{{encoded->begin() + ib, encoded->begin() + ib + cb}}});
            ib += cb;
        }
        if (ib != encoded->size()) StarsThrowError(starsErrorFile, idsErrorWritingFile);
        return;
    }
    const auto rg = std::span<const std::byte>(*encoded);
    const auto rt = record.rt;
    HDR hdr;
    std::int16_t cb;
    std::byte rgbHdr[cbWireHdr];

    if (rg.size() > std::size(app.state.rgbCur)) {
        AlertIO().pfnAlertSz(app, TextIO().pfnFormat(app, idsErrorWritingFile, {}).data(), win32::MB_ICONHAND);
        StarsThrowError(starsErrorFile, idsErrorWritingFile);
    }
    cb = static_cast<std::int16_t>(rg.size());
    if (cb != 0)
        std::memmove(app.state.rgbCur, rg.data(), rg.size());
    if (rt == rtBOF) {
        SetFileXorStream(app, BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).lidGame(), BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).lSaltTime(), BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).turn(), BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).iPlayer(),
                         BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).fCrippled());
    } else if (rt != rtEOF) {
        XorFileBuf(app, std::as_writable_bytes(std::span{app.state.rgbCur}).first(static_cast<std::size_t>(cb)));
    }
    hdr.cb = cb;
    hdr.rt = rt;
    FEncodeHdr(hdr, rgbHdr);
    RgToStream(app, std::as_bytes(std::span{rgbHdr}).first(static_cast<std::size_t>(cbWireHdr)));
    RgToStream(app, std::as_bytes(std::span{app.state.rgbCur}).first(static_cast<std::size_t>(cb)));
    return;
}

void RgToStream(APPSESSION &app, std::span<const std::byte> rg) {
    if (FDocumentStream(app)) { WriteDocumentStars(app, rg); return; }
    if (!rg.empty() && CbWriteFile(app.state.hf, rg) != rg.size()) {
        AlertIO().pfnAlertSz(app, TextIO().pfnFormat(app, idsErrorWritingFile, {}).data(), win32::MB_ICONHAND);
        StarsThrowError(starsErrorFile, idsErrorWritingFile);
    }
    return;
}

void SetVisiblePlanFleet(APPSESSION &app, std::int16_t iPlr) {
    SetVisPFInit(app, iPlr);
    if (iPlr == iplrNone) {
        app.state.rgplr[0].cPlanet = app.state.game.cPlanMax;
    } else {
        if (iPlr != iplrNone) {
            UpdateProgressGauge(app, progressStep1);
        }
        SetVisPFFleets(app, iPlr);
        if (iPlr != iplrNone) {
            UpdateProgressGauge(app, progressStep1);
        }
        SetVisPFPlanets(app, iPlr);
        if (iPlr != iplrNone) {
            UpdateProgressGauge(app, progressStep1);
        }
        SetVisPFThings(app, iPlr);
        SetVisPFFinish(app, iPlr);
    }
    return;
}

void SetVisPFInit(APPSESSION &app, std::int16_t iPlr) {
    SCANNERRANGERESULT scannerRange;
    PLANET       *lpplMac;
    std::uint16_t      detNew;
    PLANET       *lppl;
    std::int16_t       j;
    FLEET        *lpfl;
    THING        *lpth;
    std::int16_t       ifl;
    std::int16_t       i;
    THING        *lpthMac;
    RaceAttribute raMajor;
    std::uint16_t      grbitPlr;
    std::int16_t       iSteal;

    // Host visibility has no player race; every packet is included below.
    raMajor = static_cast<RaceAttribute>(iPlr == iplrNone ? raNone : RaceQueryIO().pfnStat(&app.state.rgplr[iPlr], rsMajorAdv));
    grbitPlr = iPlr == iplrNone ? 0 : 1 << iPlr;
    for (i = 0; i < app.state.game.cPlayer; i++) {
        app.state.rgplr[i].cPlanet = 0;
    }
    for (i = 0; i < app.state.game.cPlayer; i++) {
        if (iPlr == iplrNone || iPlr == i || app.state.rgplr[i].fDead) {
            app.state.rgplr[i].fInclude = 1;
            app.state.rgplr[i].det = detAll;
        } else {
            app.state.rgplr[i].fInclude = 0;
        }
        app.state.rgplr[i].cFleet = 0;
        app.state.rgplr[i].cShDef = 0;
        app.state.rgplr[i].cshdefSB = 0;
        for (j = 0; j < 16; j++) {
            if ((iPlr == iplrNone || iPlr == i) && !app.state.rglpshdef[i][j].fFree) {
                app.state.rglpshdef[i][j].fInclude = 1;
                app.state.rglpshdef[i][j].det = detAll;
                app.state.rglpshdef[i][j].cExist = 0;
                app.state.rgplr[i].cShDef++;
            } else {
                app.state.rglpshdef[i][j].fInclude = 0;
            }
        }
        for (j = 0; j < 10; j++) {
            if ((iPlr == iplrNone || iPlr == i) && !app.state.rglpshdefSB[i][j].fFree) {
                app.state.rglpshdefSB[i][j].fInclude = 1;
                app.state.rglpshdefSB[i][j].det = detAll;
                app.state.rglpshdefSB[i][j].cExist = 0;
                app.state.rgplr[i].cshdefSB++;
            } else {
                app.state.rglpshdefSB[i][j].fInclude = 0;
            }
        }
    }
    lppl = app.state.lpPlanets;
    lpplMac = app.state.lpPlanets + app.state.cPlanet;
    for (; lppl < lpplMac; lppl++) {
        if (iPlr == iplrNone || iPlr == lppl->iPlayer) {
            lppl->fInclude = 1;
            lppl->det = detAll;
            if (iPlr != iplrNone) {
                app.state.rgplr[iPlr].cPlanet++;
            }
            if (lppl->fStarbase) {
                app.state.rglpshdefSB[lppl->iPlayer][lppl->isb].cExist = app.state.rglpshdefSB[lppl->iPlayer][lppl->isb].cExist + 1;
            }
        } else {
            lppl->fInclude = 0;
        }
    }
    for (ifl = 0; ifl < app.state.cFleet; ifl++) {
        lpfl = app.state.rglpfl[ifl];
        if (!app.state.rglpfl[ifl])
            break;
        lpfl->SetFdirValid(0);
        lpfl->fMark = 0;
        if ((iPlr == iplrNone || iPlr == lpfl->iPlayer) && !lpfl->fDead) {
            lpfl->fInclude = 1;
            lpfl->det = detAll;
            app.state.rgplr[lpfl->iPlayer].cFleet = app.state.rgplr[lpfl->iPlayer].cFleet + 1;
            for (j = 0; j < 16; j++) {
                if (lpfl->rgcsh[j] != 0) {
                    app.state.rglpshdef[lpfl->iPlayer][j].cExist = app.state.rglpshdef[lpfl->iPlayer][j].cExist + lpfl->rgcsh[j];
                }
            }
            if (iPlr != iplrNone && lpfl->idPlanet != idPlanetDeepSpace) {
                lppl = app.state.lpPlanets + lpfl->idPlanet;
                scannerRange = GetCachedFleetScannerRange(app, lpfl);
                iSteal = scannerRange.iSteal;
                detNew = scannerRange.dRange < 0 ? 1 : 3;
                if (iSteal >= 2) {
                    detNew = 4;
                }
                if (lpfl->fHereAllTurn && lppl->iPlayer == iplrNone && lpfl->lpplord->rgord()[0].grTask == grTaskMine && ColonyIO().pfnFleetMining(app, lpfl) > 0) {
                    detNew = 4;
                }
                MarkPlanet(app, lppl, iPlr, static_cast<DetType>(detNew));
            }
        } else {
            lpfl->fInclude = 0;
        }
    }
    lpth = app.state.lpThings;
    lpthMac = app.state.lpThings + app.state.cThing;
    for (; lpth < lpthMac; lpth++) {
        switch (lpth->ith()) {
        case ithMineralPacket:
            if (iPlr == iplrNone || raMajor == raMassAccel) {
                lpth->thp().SetFInclude(1);
                if (app.state.rgplr[lpth->iplr()].fInclude)
                    break;
                app.state.rgplr[lpth->iplr()].fInclude = 1;
                app.state.rgplr[lpth->iplr()].det = detSome;
                break;
            }
            lpth->thp().SetFInclude(0);
            break;
        case ithWormhole:
            lpth->thw().SetFInclude(iPlr == iplrNone);
            break;
        case ithMysteryTrader:
            lpth->tht().SetFInclude(1);
            break;
        case ithMinefield:
            if ((lpth->thm().grbitPlrNow() & grbitPlr) && !app.state.rgplr[lpth->iplr()].fInclude) {
                app.state.rgplr[lpth->iplr()].fInclude = 1;
                app.state.rgplr[lpth->iplr()].det = detSome;
            }
        }
    }
    return;
}

void SetVisPFFleets(APPSESSION &app, std::int16_t iPlr) {
    SCANNERRANGERESULT scannerRange;
    PLANET  *lpplMac;
    POINT16  pt;
    std::int16_t  pctCloak;
    std::int16_t  dy;
    FLEET   *lpfl2;
    std::int32_t  d2;
    PLANET  *lppl;
    std::int16_t  j;
    FLEET   *lpfl;
    THING   *lpth;
    std::int32_t  lRadius2;
    std::int16_t  ifl;
    THING   *lpthMac;
    std::int16_t  iRadius;
    std::int16_t  dx;
    std::uint16_t grbitPlr;
    std::int32_t  lRadPlanet2;
    std::int16_t  iRadPlanet;
    std::int16_t  iSteal;
    std::int16_t  pctDetect;
    std::int32_t  l;
    std::int32_t  lVis2;

    grbitPlr = iPlr == iplrNone ? 0 : 1 << iPlr;
    for (ifl = 0; ifl < app.state.cFleet; ifl++) {
        lpfl = app.state.rglpfl[ifl];
        if (!app.state.rglpfl[ifl])
            break;
        if (!lpfl->fDead) {
            if (lpfl->iPlayer != iPlr) {
                if (!lpfl->fInclude && lpfl->idPlanet != idPlanetDeepSpace && app.state.lpPlanets[lpfl->idPlanet].iPlayer == iPlr) {
                    MarkFleet(app, lpfl, detSome);
                }
            } else {
                if (lpfl->fBombed && lpfl->idPlanet != idPlanetDeepSpace) {
                    MarkPlanet(app, app.state.lpPlanets + lpfl->idPlanet, iPlr, detSome);
                }
                scannerRange = GetCachedFleetScannerRange(app, lpfl);
                iRadius = scannerRange.dRange;
                iRadPlanet = scannerRange.dPlanRange;
                pctDetect = scannerRange.pctDetect;
                iSteal = scannerRange.iSteal;
                iRadius = 0 <= iRadius ? iRadius : 0;
                lRadius2 = static_cast<std::uint32_t>((iRadius * iRadius));
                lRadPlanet2 = static_cast<std::uint32_t>((iRadPlanet * iRadPlanet));
                pt = lpfl->pt;
                for (j = 0; j < app.state.cFleet; j++) {
                    lpfl2 = app.state.rglpfl[j];
                    if (!app.state.rglpfl[j])
                        break;
                    if (!lpfl2->fDead) {
                        if ((iSteal & 1) && pt.x == lpfl2->pt.x && pt.y == lpfl2->pt.y && (!lpfl2->fInclude || lpfl2->det < detMore)) {
                            MarkFleet(app, lpfl2, detMore);
                        }
                        if (!lpfl2->fInclude) {
                            dx = std::abs(pt.x - lpfl2->pt.x);
                            if (dx <= iRadius) {
                                dy = std::abs(pt.y - lpfl2->pt.y);
                                if (dy <= iRadius) {
                                    l = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                    if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) <= lRadius2 && (lpfl2->idPlanet == idPlanetDeepSpace || l <= lRadPlanet2)) {
                                        pctCloak = PctCloakFromLpfl(app, lpfl2);
                                        if (pctDetect != 100) {
                                            pctCloak = static_cast<std::int16_t>((pctCloak * pctDetect)) / 100;
                                        }
                                        if (pctCloak == 0) {
                                            MarkFleet(app, lpfl2, detSome);
                                        } else if (l <= static_cast<std::int32_t>((lRadius2 * static_cast<std::int16_t>((100 - pctCloak)))) / 100 * static_cast<std::int16_t>((100 - pctCloak)) / 100 &&
                                                   (lpfl2->idPlanet == idPlanetDeepSpace ||
                                                    l <= static_cast<std::int32_t>((lRadPlanet2 * static_cast<std::int16_t>((100 - pctCloak)))) / 100 * static_cast<std::int16_t>((100 - pctCloak)) / 100)) {
                                            MarkFleet(app, lpfl2, detSome);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                lpth = app.state.lpThings;
                lpthMac = app.state.lpThings + app.state.cThing;
                for (; lpth < lpthMac; lpth++) {
                    if (iPlr != iplrNone) {
                        switch (lpth->ith()) {
                        case ithMinefield:
                        case ithMineralPacket:
                        case ithMysteryTrader:
                        case ithWormhole:
                            if ((lpth->ith() != ithMinefield || !(lpth->thm().grbitPlrNow() & grbitPlr)) && (lpth->ith() != ithMysteryTrader || !lpth->tht().fInclude()) &&
                                (lpth->ith() != ithMineralPacket || !lpth->thp().fInclude()) && (lpth->ith() != ithWormhole || !lpth->thw().fInclude())) {
                                dx = std::abs(pt.x - lpth->pt().x());
                                dy = std::abs(pt.y - lpth->pt().y());
                                l = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                if (l <= lRadius2 || lpth->ith() == ithMinefield) {
                                    if (lpth->ith() == ithMineralPacket) {
                                        lpth->thp().SetFInclude(1);
                                    LThIncPlr:
                                        if (!app.state.rgplr[lpth->iplr()].fInclude) {
                                            app.state.rgplr[lpth->iplr()].fInclude = 1;
                                            app.state.rgplr[lpth->iplr()].det = detSome;
                                        }
                                    } else if (lpth->ith() == ithMysteryTrader) {
                                        lpth->tht().SetFInclude(1);

                                    } else if (lpth->ith() == ithWormhole) {
                                        if (!(lpth->thw().grbitPlr() & grbitPlr) && l > static_cast<std::int32_t>((lRadius2 >> 4)) && l > lRadPlanet2)
                                            continue;
                                        lpth->thw().SetGrbitPlr(lpth->thw().grbitPlr() | grbitPlr);
                                        lpth->thw().SetFInclude(1);

                                    } else {
                                        if (((lpth->thm().grbitPlr() & grbitPlr) && l <= lRadius2) || l <= lRadPlanet2 || l <= static_cast<std::int32_t>((lRadius2 >> 4)) ||
                                            l <= lpth->thm().cMines()) {
                                            lpth->thm().SetGrbitPlr(lpth->thm().grbitPlr() | grbitPlr);
                                            lpth->thm().SetGrbitPlrNow(lpth->thm().grbitPlrNow() | grbitPlr);
                                            goto LThIncPlr;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                if ((iSteal & 2) && lpfl->idPlanet != idPlanetDeepSpace) {
                    MarkPlanet(app, app.state.lpPlanets + lpfl->idPlanet, iPlr, detMore);
                }
                if (iRadPlanet > 0) {
                    iRadius = iRadPlanet;
                    lRadius2 = static_cast<std::uint32_t>((iRadius * iRadius));
                    pt = lpfl->pt;
                    lppl = app.state.lpPlanets;
                    lpplMac = app.state.lpPlanets + app.state.cPlanet;
                    for (; lppl < lpplMac; lppl++) {
                        if (!lppl->fInclude || lppl->det < detSome) {
                            dx = std::abs(app.state.rgptPlan[lppl->id].x - pt.x);
                            if (dx <= iRadius) {
                                dy = std::abs(app.state.rgptPlan[lppl->id].y - pt.y);
                                if (dy <= iRadius) {
                                    d2 = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                    if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) <= lRadius2) {
                                        if (!lppl->fStarbase || lppl->iPlayer == iplrNone)
                                            goto LMark101;

                                        lVis2 = app.state.rglpshdefSB[lppl->iPlayer][lppl->isb].lVisible();
                                        if (lVis2 < 10000 && d2 > static_cast<std::int32_t>((static_cast<std::int64_t>(lRadius2) * lVis2 / 10000))) {
                                            MarkPlanet(app, lppl, iPlr, detObscure);
                                            continue;
                                        }

                                    LMark101:
                                        MarkPlanet(app, lppl, iPlr, detSome);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return;
}

void SetVisPFPlanets(APPSESSION &app, std::int16_t iPlr) {
    std::int32_t  lRadPlanet2;
    std::int16_t  iRadPlanet;
    PLANET  *lpplMac;
    POINT16  pt;
    std::int16_t  pctCloak;
    PLANET  *lppl2;
    std::int16_t  dy;
    FLEET   *lpfl2;
    std::int32_t  d2;
    PLANET  *lppl;
    std::int16_t  j;
    THING   *lpth;
    std::int32_t  lRadius2;
    std::int16_t  i;
    THING   *lpthMac;
    std::int16_t  iRadius;
    std::int16_t  fStargateView;
    std::int16_t  dx;
    std::int32_t  l;
    PLANET  *lpplMac2;
    std::uint16_t grbitPlr;
    std::int16_t  rgStargateRange[16];
    std::int32_t  lVis2;

    grbitPlr = iPlr == iplrNone ? 0 : 1 << iPlr;
    fStargateView = 0;
    if (RaceQueryIO().pfnStat(&app.state.rgplr[iPlr], rsMajorAdv) == raStargate) {
        for (i = 0; i < 10; i++) {
            rgStargateRange[i] = 0;
            if (!app.state.rglpshdefSB[iPlr][i].fFree) {
                rgStargateRange[i] = StargateRangeFromLppl(app, nullptr, iPlr, i);
                if (rgStargateRange[i] > 0) {
                    fStargateView = 1;
                }
            }
        }
    }
    if (iPlr != iplrNone) {
        UpdateProgressGauge(app, progressStep1);
    }
    lppl = app.state.lpPlanets;
    lpplMac = app.state.lpPlanets + app.state.cPlanet;
    for (; lppl < lpplMac; lppl++) {
        if (lppl->iPlayer == iPlr) {
            const auto scannerRange = GetPlanetScannerRange(app, lppl);
            iRadius = scannerRange.dRange;
            iRadPlanet = scannerRange.dDeep;
            lRadius2 = static_cast<std::uint32_t>((iRadius * iRadius));
            lRadPlanet2 = static_cast<std::uint32_t>((iRadPlanet * iRadPlanet));
            pt = app.state.rgptPlan[lppl->id];
            for (j = 0; j < app.state.cFleet; j++) {
                lpfl2 = app.state.rglpfl[j];
                if (!app.state.rglpfl[j])
                    break;
                if (!lpfl2->fInclude && !lpfl2->fDead) {
                    dx = std::abs(pt.x - lpfl2->pt.x);
                    if (dx <= iRadius) {
                        dy = std::abs(pt.y - lpfl2->pt.y);
                        if (dy <= iRadius) {
                            l = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                            if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) <= lRadius2 && (lpfl2->idPlanet == idPlanetDeepSpace || l <= lRadPlanet2)) {
                                pctCloak = PctCloakFromLpfl(app, lpfl2);
                                if (pctCloak == 0) {
                                    MarkFleet(app, lpfl2, detSome);
                                } else if (l <= static_cast<std::int32_t>((lRadius2 * static_cast<std::int16_t>((100 - pctCloak)))) / 100 * static_cast<std::int16_t>((100 - pctCloak)) / 100 &&
                                           (lpfl2->idPlanet == idPlanetDeepSpace ||
                                            l <= static_cast<std::int32_t>((lRadPlanet2 * static_cast<std::int16_t>((100 - pctCloak)))) / 100 * static_cast<std::int16_t>((100 - pctCloak)) / 100)) {
                                    MarkFleet(app, lpfl2, detSome);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    if (iPlr != iplrNone) {
        UpdateProgressGauge(app, progressStep1);
    }
    lppl = app.state.lpPlanets;
    lpplMac = app.state.lpPlanets + app.state.cPlanet;
    for (; lppl < lpplMac; lppl++) {
        if (lppl->iPlayer == iPlr) {
            const auto scannerRange = GetPlanetScannerRange(app, lppl);
            iRadius = scannerRange.dRange;
            iRadPlanet = scannerRange.dDeep;
            lRadius2 = static_cast<std::uint32_t>((iRadius * iRadius));
            lRadPlanet2 = static_cast<std::uint32_t>((iRadPlanet * iRadPlanet));
            pt = app.state.rgptPlan[lppl->id];
            lpth = app.state.lpThings;
            lpthMac = app.state.lpThings + app.state.cThing;
            for (; lpth < lpthMac; lpth++) {
                if (iPlr != iplrNone) {
                    switch (lpth->ith()) {
                    case ithMinefield:
                    case ithMineralPacket:
                    case ithMysteryTrader:
                    case ithWormhole:
                        if ((lpth->ith() != ithMinefield || !(lpth->thm().grbitPlrNow() & grbitPlr)) && (lpth->ith() != ithMysteryTrader || !lpth->tht().fInclude()) &&
                            (lpth->ith() != ithMineralPacket || !lpth->thp().fInclude()) && (lpth->ith() != ithWormhole || !lpth->thw().fInclude())) {
                            dx = std::abs(pt.x - lpth->pt().x());
                            if (dx <= iRadius) {
                                dy = std::abs(pt.y - lpth->pt().y());
                                if (dy <= iRadius) {
                                    l = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                    if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) <= lRadius2) {
                                        if (lpth->ith() == ithMineralPacket) {
                                            lpth->thp().SetFInclude(1);
                                        LThIncPlr2:
                                            if (!app.state.rgplr[lpth->iplr()].fInclude) {
                                                app.state.rgplr[lpth->iplr()].fInclude = 1;
                                                app.state.rgplr[lpth->iplr()].det = detSome;
                                            }
                                        } else if (lpth->ith() == ithMysteryTrader) {
                                            lpth->tht().SetFInclude(1);

                                        } else if (lpth->ith() == ithWormhole) {
                                            if (!(lpth->thw().grbitPlr() & grbitPlr) && l > static_cast<std::int32_t>((lRadius2 >> 4)) && l > lRadPlanet2)
                                                continue;
                                            lpth->thw().SetGrbitPlr(lpth->thw().grbitPlr() | grbitPlr);
                                            lpth->thw().SetFInclude(1);

                                        } else {
                                            if ((lpth->thm().grbitPlr() & grbitPlr) || l <= lRadPlanet2 || l <= static_cast<std::int32_t>((lRadius2 >> 4))) {
                                                lpth->thm().SetGrbitPlr(lpth->thm().grbitPlr() | grbitPlr);
                                                lpth->thm().SetGrbitPlrNow(lpth->thm().grbitPlrNow() | grbitPlr);
                                                goto LThIncPlr2;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    if (iPlr != iplrNone) {
        UpdateProgressGauge(app, progressStep1);
    }
    lppl = app.state.lpPlanets;
    lpplMac = app.state.lpPlanets + app.state.cPlanet;
    for (; lppl < lpplMac; lppl++) {
        if (lppl->iPlayer == iPlr) {
            const auto scannerRange = GetPlanetScannerRange(app, lppl);
            iRadius = scannerRange.dRange;
            iRadPlanet = scannerRange.dDeep;
            lRadius2 = static_cast<std::uint32_t>((iRadius * iRadius));
            lRadPlanet2 = static_cast<std::uint32_t>((iRadPlanet * iRadPlanet));
            pt = app.state.rgptPlan[lppl->id];
            if (fStargateView && lppl->fStarbase && rgStargateRange[lppl->isb] > 0) {
                iRadius = rgStargateRange[lppl->isb];
                lRadius2 = static_cast<std::uint32_t>((iRadius * iRadius));
                lppl2 = app.state.lpPlanets;
                lpplMac2 = app.state.lpPlanets + app.state.cPlanet;
                for (; lppl2 < lpplMac2; lppl2++) {
                    if ((!lppl2->fInclude || lppl2->det < detSome) && lppl2->fStarbase && StargateRangeFromLppl(app, lppl2, 0, 0) != 0) {
                        if (iRadius >= 10000)
                            goto LMarkStargate;

                        dx = std::abs(app.state.rgptPlan[lppl2->id].x - pt.x);
                        if (dx > iRadius)
                            continue;
                        dy = std::abs(app.state.rgptPlan[lppl2->id].y - pt.y);
                        if (dy > iRadius)
                            continue;
                        d2 = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                        if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) > lRadius2)
                            continue;
                        lVis2 = app.state.rglpshdefSB[lppl2->iPlayer][lppl2->isb].lVisible();
                        if (lVis2 < 10000 && d2 > static_cast<std::int32_t>((static_cast<std::int64_t>(lRadius2) * lVis2 / 10000)))
                            continue;

                    LMarkStargate:
                        MarkPlanet(app, lppl2, iPlr, detSome);
                    }
                }
            }
        }
    }
    if (iPlr != iplrNone) {
        UpdateProgressGauge(app, progressStep1);
    }
    lppl = app.state.lpPlanets;
    lpplMac = app.state.lpPlanets + app.state.cPlanet;
    for (; lppl < lpplMac; lppl++) {
        if (lppl->iPlayer == iPlr) {
            const auto scannerRange = GetPlanetScannerRange(app, lppl);
            iRadius = scannerRange.dRange;
            iRadPlanet = scannerRange.dDeep;
            lRadius2 = static_cast<std::uint32_t>((iRadius * iRadius));
            lRadPlanet2 = static_cast<std::uint32_t>((iRadPlanet * iRadPlanet));
            pt = app.state.rgptPlan[lppl->id];
            if (iRadPlanet > 0) {
                iRadius = iRadPlanet;
                lRadius2 = lRadPlanet2;
                lppl2 = app.state.lpPlanets;
                lpplMac2 = app.state.lpPlanets + app.state.cPlanet;
                for (; lppl2 < lpplMac2; lppl2++) {
                    if (!lppl2->fInclude || lppl2->det < detSome) {
                        dx = std::abs(app.state.rgptPlan[lppl2->id].x - pt.x);
                        if (dx <= iRadius) {
                            dy = std::abs(app.state.rgptPlan[lppl2->id].y - pt.y);
                            if (dy <= iRadius) {
                                d2 = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) <= lRadius2) {
                                    if (!lppl2->fStarbase || lppl2->iPlayer == iplrNone)
                                        goto LMark102;

                                    lVis2 = app.state.rglpshdefSB[lppl2->iPlayer][lppl2->isb].lVisible();
                                    if (lVis2 < 10000 && d2 > static_cast<std::int32_t>((static_cast<std::int64_t>(lRadius2) * lVis2 / 10000))) {
                                        MarkPlanet(app, lppl2, iPlr, detObscure);
                                        continue;
                                    }

                                LMark102:
                                    MarkPlanet(app, lppl2, iPlr, detSome);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return;
}

void SetVisPFThings(APPSESSION &app, std::int16_t iPlr) {
    POINT16  pt;
    std::int16_t  pctCloak;
    std::int16_t  dy;
    FLEET   *lpfl2;
    std::int32_t  d2;
    std::int16_t  j;
    THING   *lpth;
    std::int32_t  lRadius2;
    THING   *lpthMac;
    std::int16_t  iRadius;
    std::int16_t  dx;
    std::uint16_t grbitPlr;
    PLANET  *lppl2;
    THING   *lpthMac2;
    THING   *lpth2;
    std::int32_t  l;
    PLANET  *lpplMac2;
    std::int32_t  lVis2;

    grbitPlr = iPlr == iplrNone ? 0 : 1 << iPlr;
    if (RaceQueryIO().pfnStat(&app.state.rgplr[iPlr], rsMajorAdv) == raMassAccel) {
        lpth = app.state.lpThings;
        lpthMac = app.state.lpThings + app.state.cThing;
        for (; lpth < lpthMac; lpth++) {
            if (lpth->ith() == ithMineralPacket && lpth->iplr() == iPlr && lpth->thp().iWarp() != 0) {
                lpth->thp().SetFInclude(1);
                iRadius = lpth->thp().iWarp() + 4;
                iRadius *= iRadius;
                lRadius2 = static_cast<std::uint32_t>((iRadius * iRadius));
                pt = lpth->pt();
                for (j = 0; j < app.state.cFleet; j++) {
                    lpfl2 = app.state.rglpfl[j];
                    if (!app.state.rglpfl[j])
                        break;
                    if (!lpfl2->fInclude && !lpfl2->fDead) {
                        dx = std::abs(pt.x - lpfl2->pt.x);
                        if (dx <= iRadius) {
                            dy = std::abs(pt.y - lpfl2->pt.y);
                            if (dy <= iRadius) {
                                l = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) <= lRadius2) {
                                    pctCloak = PctCloakFromLpfl(app, lpfl2);
                                    if (pctCloak == 0) {
                                        MarkFleet(app, lpfl2, detSome);
                                    } else if (l <= static_cast<std::int32_t>((lRadius2 * static_cast<std::int16_t>((100 - pctCloak)))) / 100 * static_cast<std::int16_t>((100 - pctCloak)) / 100) {
                                        MarkFleet(app, lpfl2, detSome);
                                    }
                                }
                            }
                        }
                    }
                }
                lpth2 = app.state.lpThings;
                lpthMac2 = app.state.lpThings + app.state.cThing;
                for (; lpth2 < lpthMac2; lpth2++) {
                    if (iPlr != iplrNone) {
                        switch (lpth2->ith()) {
                        case ithMinefield:
                        case ithMineralPacket:
                        case ithMysteryTrader:
                        case ithWormhole:
                            if ((lpth2->ith() != ithMinefield || !(lpth2->thm().grbitPlrNow() & grbitPlr)) &&
                                (lpth2->ith() != ithMysteryTrader || !lpth2->tht().fInclude()) && (lpth2->ith() != ithMineralPacket || !lpth2->thp().fInclude()) &&
                                (lpth2->ith() != ithWormhole || !lpth2->thw().fInclude())) {
                                dx = std::abs(pt.x - lpth2->pt().x());
                                if (dx <= iRadius) {
                                    dy = std::abs(pt.y - lpth2->pt().y());
                                    if (dy <= iRadius) {
                                        l = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                        if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) <= lRadius2) {
                                            if (lpth2->ith() == ithMineralPacket) {
                                                lpth2->thp().SetFInclude(1);
                                            LThIncPlr3:
                                                if (!app.state.rgplr[lpth2->iplr()].fInclude) {
                                                    app.state.rgplr[lpth2->iplr()].fInclude = 1;
                                                    app.state.rgplr[lpth2->iplr()].det = detSome;
                                                }
                                            } else if (lpth2->ith() == ithMysteryTrader) {
                                                lpth2->tht().SetFInclude(1);

                                            } else if (lpth2->ith() == ithWormhole) {
                                                if (!(lpth2->thw().grbitPlr() & grbitPlr) && l > lRadius2)
                                                    continue;
                                                lpth2->thw().SetGrbitPlr(lpth2->thw().grbitPlr() | grbitPlr);
                                                lpth2->thw().SetFInclude(1);

                                            } else {
                                                lpth2->thm().SetGrbitPlr(lpth2->thm().grbitPlr() | grbitPlr);
                                                lpth2->thm().SetGrbitPlrNow(lpth2->thm().grbitPlrNow() | grbitPlr);
                                                goto LThIncPlr3;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                lppl2 = app.state.lpPlanets;
                lpplMac2 = app.state.lpPlanets + app.state.cPlanet;
                for (; lppl2 < lpplMac2; lppl2++) {
                    if (!lppl2->fInclude || lppl2->det < detSome) {
                        dx = std::abs(app.state.rgptPlan[lppl2->id].x - pt.x);
                        if (dx <= iRadius) {
                            dy = std::abs(app.state.rgptPlan[lppl2->id].y - pt.y);
                            if (dy <= iRadius) {
                                d2 = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) <= lRadius2) {
                                    if (!lppl2->fStarbase || lppl2->iPlayer == iplrNone)
                                        goto LMark103;

                                    lVis2 = app.state.rglpshdefSB[lppl2->iPlayer][lppl2->isb].lVisible();
                                    if (lVis2 < 10000 && d2 > static_cast<std::int32_t>((static_cast<std::int64_t>(lRadius2) * lVis2 / 10000))) {
                                        MarkPlanet(app, lppl2, iPlr, detObscure);
                                        continue;
                                    }

                                LMark103:
                                    MarkPlanet(app, lppl2, iPlr, detSome);
                                }
                            }
                        }
                    }
                }
            }
        }
    } else if (RaceQueryIO().pfnStat(&app.state.rgplr[iPlr], rsMajorAdv) == raMines) {
        lpth = app.state.lpThings;
        lpthMac = app.state.lpThings + app.state.cThing;
        for (; lpth < lpthMac; lpth++) {
            if (lpth->ith() == ithMinefield && lpth->iplr() == iPlr) {
                lRadius2 = lpth->thm().cMines();
                pt = lpth->pt();
                for (j = 0; j < app.state.cFleet; j++) {
                    lpfl2 = app.state.rglpfl[j];
                    if (!app.state.rglpfl[j])
                        break;
                    if (!lpfl2->fInclude && !lpfl2->fDead && lpfl2->idPlanet == idPlanetDeepSpace) {
                        dx = std::abs(pt.x - lpfl2->pt.x);
                        if (dx <= lRadius2) {
                            dy = std::abs(pt.y - lpfl2->pt.y);
                            if (dy <= lRadius2) {
                                l = static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy));
                                if (static_cast<std::uint32_t>((dx * dx)) + static_cast<std::uint32_t>((dy * dy)) <= lRadius2) {
                                    pctCloak = PctCloakFromLpfl(app, lpfl2);
                                    if (pctCloak == 0 || RandomIO().pfnRandom(app, 100) >= pctCloak) {
                                        MarkFleet(app, lpfl2, detSome);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return;
}

void SetVisPFFinish(APPSESSION &app, std::int16_t iPlr) {
    std::int16_t detMajor;
    std::int16_t j;
    std::int16_t i;

    detMajor = RaceQueryIO().pfnStat(&app.state.rgplr[iPlr], rsMajorAdv) == raAttack ? 7 : 3;
    for (i = 0; i < app.state.game.cPlayer; i++) {
        if (i != iPlr) {
            app.state.rgplr[i].cShDef = 0;
            for (j = 0; j < 16; j++) {
                if (1 << iPlr & app.state.rglpshdef[i][j].grbitPlr) {
                    app.state.rglpshdef[i][j].fInclude = 1;
                    app.state.rglpshdef[i][j].det = detAll;
                    goto LFinShdef;
                } else {
                    if (!app.state.rglpshdef[i][j].fInclude)
                        continue;
                    app.state.rglpshdef[i][j].det = detMajor;
                }
            LFinShdef:
                app.state.rgplr[i].det = detSome;
                app.state.rgplr[i].fInclude = 1;
                app.state.rgplr[i].cShDef++;
            }
            app.state.rgplr[i].cshdefSB = 0;
            for (j = 0; j < 10; j++) {
                if (1 << iPlr & app.state.rglpshdefSB[i][j].grbitPlr) {
                    app.state.rglpshdefSB[i][j].fInclude = 1;
                    app.state.rglpshdefSB[i][j].det = detAll;
                    goto LFinShdefSB;
                } else {
                    if (!app.state.rglpshdefSB[i][j].fInclude)
                        continue;
                    app.state.rglpshdefSB[i][j].det = detMajor;
                }
            LFinShdefSB:
                app.state.rgplr[i].fInclude = 1;
                app.state.rgplr[i].det = detSome;
                app.state.rgplr[i].cshdefSB++;
            }
        }
    }
    return;
}
