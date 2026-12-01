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

std::int16_t FStargateJump(APPSESSION &app, FLEET *lpfl, std::int16_t isbsSrc, std::int16_t isbsDst, std::int16_t dDist) {
    std::int16_t   dpPerShdefNew;
    std::int16_t   dpShdef;
    POINT16   pt;
    std::int16_t   id;
    FLEET     flSrc;
    std::int16_t   cshT;
    std::uint8_t   pctKill;
    std::int16_t   i;
    std::int32_t   cshOrig;
    MessageId idm;
    std::int32_t   cshKill;
    std::int16_t   pct;
    std::int16_t   rgpct[16];
    std::int16_t   cshdef;
    std::int16_t   ishdef;
    std::int32_t   dp;
    std::int16_t   dpPerShdefOld;
    std::int16_t   cshDamagedOld;
    FLEET     flDead;
    STARGATEDAMAGERESULT damageResult;

    cshdef = 0;
    cshKill = 0;
    cshOrig = 0;
    std::ranges::fill(rgpct, 0);
    flSrc = *lpfl;
    if (flSrc.lpplord->rgord()[1].grobj == grobjPlanet) {
        id = flSrc.lpplord->rgord()[1].id;
    } else {
        pt = flSrc.lpplord->rgord()[1].pt;
        for (id = 0; id < app.state.game.cPlanMax && (pt.x != app.state.rgptPlan[id].x || pt.y != app.state.rgptPlan[id].y); id++) {
        }
    }
    for (ishdef = 0; ishdef < 16; ishdef++) {
        if (flSrc.rgcsh[ishdef] != 0) {
            cshdef++;
            cshOrig += flSrc.rgcsh[ishdef];
            damageResult = MdCalcStargateDamage(app, isbsSrc, isbsDst, dDist, app.state.rglpshdef[flSrc.iPlayer][ishdef].hul.wtEmpty);
            switch (damageResult.status) {
            case -1:
                TurnIO().pfnMessage(app, flSrc.iPlayer, idmAttemptedUseStargateReachCouldBecauseDestination, static_cast<MsgGoto>(flSrc.id | 0x8000), flSrc.id, flSrc.idPlanet, id, 0, 0, 0, 0);
                return 0;
            case -2:
                TurnIO().pfnMessage(app, flSrc.iPlayer, idmAttemptedUseStargateReachCouldBecauseShips, static_cast<MsgGoto>(flSrc.id | 0x8000), flSrc.id, flSrc.idPlanet, id, ishdef, 0, 0, 0);
                return 0;
            case 0:
                cshdef--;
                break;
            case 1:
                flSrc.fNoHeal = 1;
            }
            if (damageResult.pctDmg) {
                rgpct[ishdef] = *damageResult.pctDmg;
            }
        }
    }
    if (cshdef == 0) {
    LKilledEmAll:
        lpfl->fDead = 1;
        TurnIO().pfnMessage(app, flSrc.iPlayer, idmHeedlessDangerAttemptedUseStargateReachFleet, static_cast<MsgGoto>(flSrc.id | 0x8000), flSrc.id, flSrc.idPlanet, id, 0, 0, 0, 0);
        return 0;
    }
    flDead = {};
    for (ishdef = 0; ishdef < 16; ishdef++) {
        if (flSrc.rgcsh[ishdef] != 0 && rgpct[ishdef] != 0) {
            if (rgpct[ishdef] == 100) {
                cshKill += flSrc.rgcsh[ishdef];
                flSrc.rgcsh[ishdef] = 0;
                flSrc.rgdv[ishdef].dp = 0;
                cshdef--;
            } else {
                cshT = flSrc.rgcsh[ishdef];
                if (RaceQueryIO().pfnStat(&app.state.rgplr[lpfl->iPlayer], rsMajorAdv) == raStargate) {
                    pctKill = 0;
                } else {
                    pctKill = rgpct[ishdef] / 3;
                }
                dpShdef = app.state.rglpshdef[lpfl->iPlayer][ishdef].hul.dp;
                if (flSrc.rgdv[ishdef].dp != 0) {
                    cshDamagedOld = LOWORD(static_cast<std::int32_t>((cshT * static_cast<std::int16_t>(flSrc.rgdv[ishdef].pctSh()))) / 100);
                    if (cshDamagedOld == 0) {
                        cshDamagedOld = 1;
                    }
                } else {
                    cshDamagedOld = 0;
                }
                if (pctKill > 0) {
                    for (i = 0; i < flSrc.rgcsh[ishdef]; i++) {
                        if (RandomIO().pfnRandom(app, 100) < pctKill) {
                            cshT--;
                            if (cshDamagedOld != 0 && static_cast<std::uint16_t>(RandomIO().pfnRandom(app, 500)) < flSrc.rgdv[ishdef].pctDp()) {
                                cshDamagedOld--;
                            }
                        }
                    }
                    cshKill += static_cast<std::int16_t>((flSrc.rgcsh[ishdef] - cshT));
                }
                if (cshT != 0) {
                    if (flSrc.rgdv[ishdef].dp != 0) {
                        dpPerShdefOld = LOWORD(static_cast<std::int32_t>((dpShdef * static_cast<std::int16_t>(flSrc.rgdv[ishdef].pctDp()))) / 500);
                        if (dpPerShdefOld == 0) {
                            dpPerShdefOld = 1;
                        }
                    } else {
                        dpPerShdefOld = 0;
                    }
                    dpPerShdefNew = LOWORD(static_cast<std::int32_t>((dpShdef * rgpct[ishdef])) / 100);
                    if (dpPerShdefNew == 0) {
                        dpPerShdefNew = 1;
                    }
                    if (cshDamagedOld != 0 && dpPerShdefNew + dpPerShdefOld >= dpShdef) {
                        cshKill += cshDamagedOld;
                        cshT -= cshDamagedOld;
                    }
                    if (cshT != 0) {
                        dp = static_cast<std::uint32_t>((dpPerShdefNew * cshT)) + static_cast<std::uint32_t>((dpPerShdefOld * cshDamagedOld));
                        pct = LOWORD(static_cast<std::int32_t>((static_cast<std::int32_t>((dp / cshT)) * 500 / dpShdef)));
                        if (pct == 0) {
                            pct = 1;
                        }
                        flSrc.rgdv[ishdef].SetPctDp(pct);
                        flSrc.rgdv[ishdef].SetPctSh(100);
                    }
                }
                flSrc.rgcsh[ishdef] = cshT;
                if (cshT == 0) {
                    flSrc.rgdv[ishdef].dp = 0;
                    cshdef--;
                }
            }
            flDead.rgcsh[ishdef] = lpfl->rgcsh[ishdef] - flSrc.rgcsh[ishdef];
        }
    }
    if (cshdef == 0)
        goto LKilledEmAll;
    if (cshKill != 0) {
        if (cshKill & 0xffff0000) {
            TurnIO().pfnMessage(app, lpfl->iPlayer, idmUsedStargateReachLosingUnbelievableShipsJump, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, lpfl->idPlanet, id, LOWORD(cshKill),
                        HIWORD(cshKill), 0, 0);
        } else {
            if (cshKill < static_cast<std::int32_t>((cshOrig >> 2))) {
                idm = idmUsedStargateReachLosingShipsTreacherousVoid;
            } else if (cshKill > static_cast<std::int32_t>((cshOrig >> 1))) {
                idm = idmUsedStargateReachUnfortunatelyLosingShipsGreat;
            } else {
                idm = idmUsedStargateReachLosingShipsUnforgivingVoid;
            }
            TurnIO().pfnMessage(app, lpfl->iPlayer, idm, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, lpfl->idPlanet, id, LOWORD(cshKill), 0, 0, 0);
        }
        flDead.iPlayer = flSrc.iPlayer;
        flDead.fDead = 1;
        flDead.det = detAll;
        FleetTransferCargoBalance(app, &flSrc, &flDead);
    }
    *lpfl = flSrc;
    return 1;
}

STARGATEDAMAGERESULT MdCalcStargateDamage(APPSESSION &app, std::int16_t isbsSrc, std::int16_t isbsDst, std::int16_t dDist, std::int16_t wt) {
    std::int32_t dBaseDistance;
    PART    partDst;
    PART    partSrc;
    std::int32_t pctSurviveT;
    std::int32_t pctSurvive;

    pctSurvive = 10000;
    partDst.hs.grhst = hstSpecialSB;
    partSrc.hs.grhst = hstSpecialSB;
    partSrc.hs.iItem = isbsSrc;
    partDst.hs.iItem = isbsDst;
    PartQueryIO().pfnLookup(app, &partSrc);
    PartQueryIO().pfnLookup(app, &partDst);
    dBaseDistance = partSrc.pspecialsb()->grAbility2;
    if (dBaseDistance == -1) {
        dBaseDistance = 8000;
    }
    if (static_cast<std::int32_t>(dDist) > static_cast<std::int32_t>(static_cast<std::uint32_t>((dBaseDistance * 5)))) {
        return {-1, std::nullopt};
    }
    if ((partSrc.pspecialsb()->grAbility > 0 && static_cast<std::int32_t>(wt) > static_cast<std::int32_t>(static_cast<std::uint32_t>((partSrc.pspecialsb()->grAbility * 5)))) ||
        (partDst.pspecialsb()->grAbility > 0 && static_cast<std::int32_t>(wt) > static_cast<std::int32_t>(static_cast<std::uint32_t>((partDst.pspecialsb()->grAbility * 5))))) {
        return {-2, std::nullopt};
    }
    if (dDist > dBaseDistance) {
        pctSurvive = static_cast<std::int32_t>((static_cast<std::int32_t>(((static_cast<std::uint32_t>((dBaseDistance * 5)) - dDist) * 2500)) / dBaseDistance));
        if (pctSurvive <= 0)
            goto TotalDeath;
    }
    if (wt > partSrc.pspecialsb()->grAbility && partSrc.pspecialsb()->grAbility > 0) {
        pctSurviveT = static_cast<std::int32_t>((static_cast<std::int32_t>(((static_cast<std::uint32_t>((partSrc.pspecialsb()->grAbility * 5)) - wt) * 2500)) / partSrc.pspecialsb()->grAbility));
        if (pctSurviveT <= 0)
            goto TotalDeath;
        pctSurvive = static_cast<std::int32_t>((pctSurvive * pctSurviveT)) / 10000;
    }
    if (wt > partDst.pspecialsb()->grAbility && partDst.pspecialsb()->grAbility > 0) {
        pctSurviveT = static_cast<std::int32_t>((static_cast<std::int32_t>(((static_cast<std::uint32_t>((partDst.pspecialsb()->grAbility * 5)) - wt) * 2500)) / partDst.pspecialsb()->grAbility));
        if (pctSurviveT <= 0)
            goto TotalDeath;
        pctSurvive = static_cast<std::int32_t>((pctSurvive * pctSurviveT)) / 10000;
    }
    return {1, LOWORD(static_cast<std::int32_t>(((10000 - pctSurvive) / 100)))};
TotalDeath:
    return {0, 100};
}

void KillUsedWaypoints(APPSESSION &app) {
    std::int16_t j;
    std::int16_t i;
    FLEET  *lpfl;
    std::int16_t fRep;
    PLANET *lppl;

    if (app.state.cFleet > 0) {
        for (i = 0; i < app.state.cFleet; i++) {
            lpfl = app.state.rglpfl[i];
            if (!app.state.rglpfl[i])
                break;
            if (lpfl->cord > 1) {
                if (lpfl->fMark) {
                    DeleteWpFar(lpfl, 1, 0);
                    TurnIO().pfnMessage(app, lpfl->iPlayer, idmHasExecutedOrdersFollowFleetAwaitsFurther, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, 0, 0, 0, 0, 0, 0);
                } else {
                    for (j = 1; j < lpfl->cord; j++) {
                        if (lpfl->lpplord->rgord()[j].grobj == grobjFleet) {
                            lpfl->lpflNext = LpflFromId(app, lpfl->lpplord->rgord()[j].id);
                            if (lpfl->lpflNext) {
                                if (!lpfl->lpplord->rgord()[j].fNoAutoTrack) {
                                    lpfl->lpplord->rgord()[j].pt = lpfl->lpflNext->pt;
                                }
                                lpfl->lpflNext = nullptr;
                            } else {
                                lpfl->lpplord->rgord()[j].grobj = grobjOther;
                                lpfl->lpplord->rgord()[j].id = 0;
                            }
                        }
                    }
                    if (lpfl->pt.x == lpfl->lpplord->rgord()[1].pt.x && lpfl->pt.y == lpfl->lpplord->rgord()[1].pt.y) {
                        lpfl->lpplord->rgord()[0] = lpfl->lpplord->rgord()[1];
                        if (lpfl->lpplord->rgord()[0].grobj != grobjFleet)
                            goto NoOrdFixupYet;
                        if (lpfl->lpplord->rgord()[0].grTask == grTaskXfer)
                            goto NoOrdFixupYet;
                        if (lpfl->lpplord->rgord()[0].grTask == grTaskMerge)
                            goto NoOrdFixupYet;
                        if (lpfl->idPlanet == idPlanetDeepSpace) {
                            lpfl->lpplord->rgord()[0].grobj = grobjOther;
                            lpfl->lpplord->rgord()[0].id = 0;
                            goto NoOrdFixupYet;
                        }
                        lpfl->lpplord->rgord()[0].grobj = grobjPlanet;
                        lpfl->lpplord->rgord()[0].id = lpfl->idPlanet;
                    NoOrdFixupYet:
                        if (lpfl->lpplord->rgord()[1].grTask != grTaskPatrol || lpfl->lpplord->rgord()[1].grobj != grobjFleet) {
                            fRep = lpfl->fRepOrders;
                        } else {
                            fRep = 0;
                        }
                        DeleteWpFar(lpfl, 1, fRep);
                        if (lpfl->cord == 1) {
                            switch (lpfl->lpplord->rgord()[0].grTask) {
                            case grTaskXfer:
                            case grTaskColonize:
                            case grTaskMine:
                            case grTaskScrap:
                            case grTaskLayMines:
                            case grTaskPatrol:
                                break;
                            case grTaskAutoRoute:
                                if (lpfl->idPlanet != idPlanetDeepSpace) {
                                    lppl = LpplFromId(app, lpfl->idPlanet);
                                    if (lppl->iPlayer == lpfl->iPlayer && lppl->idRoute != 0)
                                        break;
                                }
                                /* fallthrough */
                            default:
                                TurnIO().pfnMessage(app, lpfl->iPlayer, idmHasCompletedAssignedOrders, static_cast<MsgGoto>(lpfl->id | 0x8000), lpfl->id, 0, 0, 0, 0, 0, 0);
                            }
                        }
                    }
                }
            }
        }
    }
    return;
}

void NoAutoTrackFleet(APPSESSION &app, FLEET *lpflTarget) {
    std::int16_t iplr;
    std::int16_t idTarget;
    std::int16_t i;
    ORDER  *lpord;
    std::int16_t ifl;
    FLEET  *lpfl;

    iplr = lpflTarget->iPlayer;
    idTarget = lpflTarget->id;
    for (ifl = 0; ifl < app.state.cFleet; ifl++) {
        lpfl = app.state.rglpfl[ifl];
        if (!app.state.rglpfl[ifl])
            break;
        if (lpfl->iPlayer != iplr && lpfl->cord > 1) {
            lpord = &lpfl->lpplord->rgord()[1];
            i = 1;
            while (i < lpfl->cord) {
                if (lpord->grobj == grobjFleet && lpord->id == idTarget) {
                    lpord->fNoAutoTrack = 1;
                    lpord->pt = lpflTarget->pt;
                }
                i++;
                lpord++;
            }
        }
    }
    return;
}

void AutoRouteFleet(APPSESSION &app, FLEET *lpfl, PLANET *lppl) {
    std::int32_t dTravel;
    std::int16_t iWarp;
    STARGATEDAMAGERESULT damageResult;
    std::int16_t wt;
    std::int32_t cTurns;
    std::int16_t i;
    ORDER  *lpord;
    PLANET *lpplRoute;
    std::int16_t isbsDst;
    std::int16_t wtBig;
    std::int16_t ishdef;
    std::int16_t ishdefBig;
    std::int16_t isbsSrc;

    lpfl->cord = 2;
    lpfl->lpplord->iordMac = 2;
    lpord = &lpfl->lpplord->rgord()[1];
    lpord->grTask = grTaskAutoRoute;
    lpord->grobj = grobjPlanet;
    lpord->id = lppl->idRoute - 1;
    lpplRoute = LpplFromId(app, lppl->idRoute - 1);
    lpord->pt = app.state.rgptPlan[lppl->idRoute - 1];
    lpord->fValidTask = 1;
    iWarp = IFindIdealWarp(app, lpfl, 0);
    dTravel = static_cast<std::int32_t>((static_cast<double>(DGetDistance(lpfl->pt.x, lpfl->pt.y, lpord->pt.x, lpord->pt.y)) + 0.999));
    if (lppl->iPlayer == lpplRoute->iPlayer && lppl->fStarbase && lpplRoute->fStarbase) {
        isbsDst = IStargateFromLppl(app, lpplRoute);
        isbsSrc = IStargateFromLppl(app, lppl);
        for (i = 0; i < 4 && lpfl->rgwtMin[i] == 0; i++) {
        }
        if (i == 4 && isbsDst != -1 && isbsSrc != -1) {
            wt = 0;
            wtBig = 0;
            ishdefBig = ishdefNone;
            for (ishdef = 0; ishdef < 16; ishdef++) {
                if (lpfl->rgcsh[ishdef] != 0) {
                    wt = app.state.rglpshdef[lpfl->iPlayer][ishdef].hul.wtEmpty;
                    if (wt > wtBig) {
                        wtBig = wt;
                        ishdefBig = ishdef;
                    }
                }
            }
            damageResult = MdCalcStargateDamage(app, isbsSrc, isbsDst, LOWORD(dTravel), wtBig);
            if (damageResult.status == 1 && damageResult.pctDmg == 0) {
                iWarp = 11;
            }
        }
        if (iWarp < 9 && PartQueryIO().pfnHull(app.state.rglpshdefSB[lpfl->iPlayer][lpplRoute->isb].hul.ihuldef)->hul.wtCargoMax != 0) {
            for (iWarp = 9; iWarp > 0 && EstFuelUse(app, lpfl, 0, iWarp, -1, 1) < dTravel; iWarp--) {
            }
            lpord->iWarp = iWarp;
        }
    }
    if (iWarp < 11 && iWarp != 0) {
        cTurns = static_cast<std::int32_t>((static_cast<std::int32_t>((dTravel / iWarp)) / iWarp));
        while (iWarp > 2) {
            iWarp--;
            if (static_cast<std::int32_t>((static_cast<std::int32_t>((dTravel / iWarp)) / iWarp)) > cTurns) {
                iWarp++;
                break;
            }
        }
        for (; iWarp != 0 && EstFuelUse(app, lpfl, 0, iWarp, dTravel, 0) > lpfl->rgwtMin[4]; iWarp--) {
        }
    }
    lpord->iWarp = iWarp;
    return;
}

std::int16_t FColonizer(APPSESSION &app, FLEET *lpfl) {
    std::int16_t i;
    std::int32_t l;

    for (i = 0; i < 16; i++) {
        if (lpfl->rgcsh[i] != 0) {
            l = 1 << app.state.rglpshdef[lpfl->iPlayer][i].hul.ihuldef;
            if (l & 0xc000) {
                return 1;
            }
        }
    }
    return 0;
}

std::int16_t FScout(APPSESSION &app, FLEET *lpfl) {
    std::int16_t i;
    std::int32_t l;

    for (i = 0; i < 16; i++) {
        if (lpfl->rgcsh[i] != 0) {
            l = 1 << app.state.rglpshdef[lpfl->iPlayer][i].hul.ihuldef;
            if (l & 0x70) {
                return 1;
            }
        }
    }
    return 0;
}

void AutoFleetOrder(APPSESSION &app, FLEET *lpfl, PLANET *lppl) {
    std::int32_t cMine;
    std::int16_t ifl;
    ORDER  *lpord;
    FLEET  *lpflT;
    std::int16_t fFoundFleet;

    fFoundFleet = 0;
    lpord = lpfl->lpplord->rgord();
    if ((lppl->iPlayer == iplrNone || (RaceQueryIO().pfnStat(&app.state.rgplr[lpfl->iPlayer], rsMajorAdv) == raMacintosh && lppl->iPlayer == lpfl->iPlayer)) &&
        ColonyIO().pfnFleetMining(app, lpfl) != 0) {
        if (lppl->iPlayer == iplrNone) {
            for (ifl = 0; ifl < app.state.cFleet; ifl++) {
                lpflT = app.state.rglpfl[ifl];
                if (!app.state.rglpfl[ifl])
                    break;
                if (lpflT->iPlayer >= lpfl->iPlayer && !lpflT->fDead && lpfl != lpflT) {
                    if (lpflT->iPlayer > lpfl->iPlayer)
                        break;
                    if (lpflT->pt.x == lpfl->pt.x && lpflT->pt.y == lpfl->pt.y) {
                        cMine = ColonyIO().pfnFleetMining(app, lpflT);
                        if (cMine > 0 && cMine < 4000) {
                            fFoundFleet = 1;
                            break;
                        }
                    }
                }
            }
        }
        if (fFoundFleet) {
            lpord->grTask = grTaskMerge;
            lpord->grobj = grobjFleet;
            lpord->id = lpflT->id;
        } else {
            lpord->grTask = grTaskMine;
        }
    }
    lpfl->iplan = 0;
    return;
}

std::int32_t CMineFromLpfl(APPSESSION &app, FLEET *lpfl) {
    std::int32_t cMine;
    std::int16_t j;
    std::int16_t i;
    HUL    *lphuldef;
    PART    part;
    std::int32_t cMineTot;
    std::int16_t chs;
    HS     *lphs;

    cMineTot = 0;
    for (i = 0; i < 16; i++) {
        if (lpfl->rgcsh[i] > 0) {
            lphuldef = &app.state.rglpshdef[lpfl->iPlayer][i].hul;
            chs = lphuldef->chs;
            cMine = 0;
            j = 0;
            lphs = lphuldef->rghs;
            while (j < chs) {
                if (lphs->grhst == hstMining && lphs->iItem >= iminingRoboMidgetMiner && lphs->iItem <= iminingAlienMiner) {
                    part.hs = *lphs;
                    PartQueryIO().pfnLookup(app, &part);
                    cMine += static_cast<std::uint32_t>((lphs->cItem * part.pmining()->grAbility));
                }
                j++;
                lphs++;
            }
            cMineTot += static_cast<std::uint32_t>((cMine * lpfl->rgcsh[i]));
        }
    }
    if (cMineTot < 4000) {
        return cMineTot;
    }
    return 4000;
}

std::int32_t PctTerraFromLpfl(APPSESSION &app, FLEET *lpfl) {
    std::int16_t j;
    std::int32_t pctTot;
    std::int16_t i;
    std::int32_t pct;
    HUL    *lphuldef;
    std::int16_t chs;
    HS     *lphs;

    pctTot = 0;
    for (i = 0; i < 16; i++) {
        if (lpfl->rgcsh[i] > 0) {
            lphuldef = &app.state.rglpshdef[lpfl->iPlayer][i].hul;
            chs = lphuldef->chs;
            pct = 0;
            j = 0;
            lphs = lphuldef->rghs;
            while (j < chs) {
                if (lphs->grhst == hstMining && lphs->iItem == iminingOrbitalAdjuster) {
                    pct += lphs->cItem;
                }
                j++;
                lphs++;
            }
            pctTot += static_cast<std::uint32_t>((pct * lpfl->rgcsh[i]));
        }
    }
    return pctTot;
}

std::int32_t CLayMinesFromLpfl(APPSESSION &app, FLEET *lpfl, MineFieldType iType, std::int16_t ishdef) {
    std::uint16_t iMin;
    std::uint16_t iMax;
    std::int32_t  cMine;
    std::int16_t  j;
    std::int16_t  i;
    HUL     *lphul;
    PART     part;
    std::int32_t  cMineTot;
    std::int16_t  chs;
    HS      *lphs;

    cMineTot = 0;
    switch (iType) {
    case mineAll:
    default:
        iMin = 0;
        iMax = 9;
        break;
    case mineStandard:
        iMin = 0;
        iMax = 3;
        break;
    case mineHeavy:
        iMin = 4;
        iMax = 6;
        break;
    case mineSpeedBump:
        iMin = 7;
        iMax = 9;
    }
    for (i = 0; i < 16; i++) {
        if (lpfl->rgcsh[i] > 0 && (ishdef == ishdefAll || i == ishdef)) {
            lphul = &app.state.rglpshdef[lpfl->iPlayer][i].hul;
            chs = lphul->chs;
            cMine = 0;
            j = 0;
            lphs = lphul->rghs;
            while (j < chs) {
                if (lphs->grhst == hstMines && lphs->iItem >= iMin && lphs->iItem <= iMax) {
                    part.hs = *lphs;
                    PartQueryIO().pfnLookup(app, &part);
                    cMine += static_cast<std::uint32_t>((lphs->cItem * part.pmines()->grAbility));
                } else if (static_cast<std::int16_t>(iType) <= mineStandard && lphs->grhst == hstBeam && lphs->iItem == ibeamMultiContainedMunition) {
                    cMine += static_cast<std::int32_t>((lphs->cItem * 4));
                }
                j++;
                lphs++;
            }
            if (lphul->ihuldef == ihuldefMiniMineLayer || lphul->ihuldef == ihuldefSuperMineLayer) {
                cMine = static_cast<std::int32_t>((cMine * 2));
            }
            cMineTot += static_cast<std::uint32_t>((cMine * lpfl->rgcsh[i]));
        }
    }
    if (cMineTot > 10000000 || cMineTot < 0) {
        return 100000000;
    }
    return static_cast<std::uint32_t>((cMineTot * 10));
}

std::int32_t CMineSweepFromLpfl(APPSESSION &app, FLEET *lpfl) {
    std::int64_t lPowTot;
    std::int16_t i;
    HUL    *lphul;
    std::int32_t lPow;

    lPowTot = 0;
    for (i = 0; i < 16; i++) {
        if (lpfl->rgcsh[i] > 0) {
            lphul = &app.state.rglpshdef[lpfl->iPlayer][i].hul;
            lPow = CMineSweepFromLphul(app, lphul);
            lPowTot += static_cast<std::int64_t>(lPow) * lpfl->rgcsh[i];
        }
    }
    if (lPowTot <= 0) {
        return 0;
    }
    return static_cast<std::int32_t>((std::min<std::int64_t>)(lPowTot, std::numeric_limits<std::int32_t>::max()));
}

std::int32_t CMineSweepFromLphul(APPSESSION &app, HUL *lphul) {
    std::int16_t chs;
    HS     *lphs;
    std::int32_t lRange;
    std::int16_t j;
    std::int16_t fStarbase;
    std::int32_t lPow;
    PART    part;

    fStarbase = static_cast<std::int16_t>(lphul->ihuldef) >= ihuldefOrbitalFort;
    chs = lphul->chs;
    lPow = 0;
    for (j = 0, lphs = lphul->rghs; j < chs; j++, lphs++) {
        if (lphs->grhst == hstBeam) {
            part.hs = *lphs;
            PartQueryIO().pfnLookup(app, &part);
            if (part.pbeam()->grfAbilities & beamGatling) {
                lRange = 4;
            } else {
                if (part.pbeam()->grfAbilities & beamSapper)
                    continue;
                lRange = part.pbeam()->dRangeMax;
            }
            if (fStarbase) {
                lRange++;
            }
            lPow += static_cast<std::uint32_t>((static_cast<std::uint32_t>((static_cast<std::uint32_t>((lRange * lRange)) * lphs->cItem)) * part.pbeam()->dp));
        }
    }
    if (lPow <= 0) {
        return 0;
    }
    return lPow;
}

std::int16_t PctCloakFromLpfl(APPSESSION &app, FLEET *lpfl) {
    std::int16_t j;
    double  dcPts;
    double  dwtFleet;
    std::int16_t i;
    std::int32_t cPtsCur;
    std::int16_t fUseFloat;
    HUL    *lphul;
    std::int32_t wtFleet;
    std::int16_t cScore;
    std::int32_t cPts;
    std::int32_t wtFleetCur;
    std::int16_t chs;
    HS     *lphs;

    wtFleet = 0;
    cPts = 0;
    dwtFleet = 0.0;
    dcPts = 0.0;
    fUseFloat = 0;
    for (i = 0; i < 16; i++) {
        if (lpfl->rgcsh[i] > 0) {
            lphul = &app.state.rglpshdef[lpfl->iPlayer][i].hul;
            chs = lphul->chs;
            wtFleetCur = static_cast<std::uint32_t>((lpfl->rgcsh[i] * static_cast<std::uint32_t>(lphul->wtEmpty)));
            cPtsCur = 0;
            if (RaceQueryIO().pfnStat(&app.state.rgplr[lpfl->iPlayer], rsMajorAdv) == raStealth) {
                cPtsCur += 300;
            }
            j = 0;
            lphs = lphul->rghs;
            while (j < chs) {
                cPtsCur += CPtsCloakFromLphs(app, lphs);
                j++;
                lphs++;
            }
            if (cPtsCur > 0) {
                if (!fUseFloat && (cPtsCur > 4000 || wtFleetCur > 500000 || cPts > 100000000 || wtFleet > 50000000)) {
                    dcPts = static_cast<double>(cPts);
                    dwtFleet = static_cast<double>(wtFleet);
                    fUseFloat = 1;
                }
                if (fUseFloat) {
                    dcPts = static_cast<double>((dcPts + static_cast<double>(cPtsCur) * wtFleetCur));
                } else {
                    cPts += static_cast<std::uint32_t>((cPtsCur * wtFleetCur));
                }
            }
            if (fUseFloat) {
                dwtFleet = static_cast<double>((static_cast<double>(dwtFleet) + wtFleetCur));
            } else {
                wtFleet += wtFleetCur;
            }
        }
    }
    if (!fUseFloat && cPts == 0) {
        return 0;
    }
    if (RaceQueryIO().pfnStat(&app.state.rgplr[lpfl->iPlayer], rsMajorAdv) != raStealth) {
        if (fUseFloat) {
            for (i = 0; i <= 3; i++) {
                dwtFleet = static_cast<double>((static_cast<double>(dwtFleet) + lpfl->rgwtMin[i]));
            }
        } else {
            for (i = 0; i <= 3; i++) {
                wtFleet += lpfl->rgwtMin[i];
            }
        }
    }
    if (fUseFloat) {
        cPts = static_cast<std::int32_t>((static_cast<double>(dcPts) / dwtFleet));
    } else {
        cPts = static_cast<std::int32_t>((cPts / wtFleet));
    }
    if (cPts < 0) {
        return 0;
    }
    cScore = LOWORD(cPts);
    if (cScore <= 100) {
        return cScore >> 1;
    }
    cScore -= 100;
    if (cScore <= 200) {
        return (cScore >> 3) + 0x32;
    }
    cScore -= 200;
    if (cScore <= 312) {
        return cScore / 24 + 75;
    }
    cScore -= 312;
    if (cScore <= 512) {
        return (cScore >> 6) + 0x58;
    }
    if (cScore < 1000) {
        return (cScore >= 768) + 96;
    }
    return 98;
}

std::int16_t CPtsCloakFromLphs(APPSESSION &app, HS *lphs) {
    std::int16_t cPts;
    PART    part;

    cPts = 0;
    if (lphs->cItem <= 0) {
        return 0;
    }
    switch (lphs->grhst) {
    default:
        break;
    case hstSpecialE:
        if (lphs->iItem < ispecialETransportCloaking || lphs->iItem > ispecialEMultiFunctionPod)
            break;
        part.hs = *lphs;
        PartQueryIO().pfnLookup(app, &part);
        cPts = part.pspecial()->grAbility;
        break;
    case hstSpecialM:
        if (lphs->iItem != ispecialMMultiCargoPod)
            break;
        cPts = 20;
        break;
    case hstScanner:
        if (lphs->iItem != iscannerChameleonScanner)
            break;
        cPts = 40;
        break;
    case hstArmor:
        if (lphs->iItem == iarmorDepletedNeutronium) {
            cPts = 50;
            break;
        }
        if (lphs->iItem != iarmorMegaPolyShell)
            break;
        cPts = 40;
        break;
    case hstShield:
        if (lphs->iItem == ishieldShadowShield) {
            cPts = 70;
            break;
        }
        if (lphs->iItem != ishieldLangstonShell)
            break;
        cPts = 20;
        break;
    case hstBeam:
        if (lphs->iItem != ibeamMultiContainedMunition)
            break;
        cPts = 20;
        break;
    case hstEngine:
        if (lphs->iItem != iengineEnigmaPulsar)
            break;
        cPts = 20;
        break;
    case hstMining:
        if (lphs->iItem == iminingAlienMiner) {
            cPts = 60;
        } else if (lphs->iItem == iminingOrbitalAdjuster) {
            cPts = 50;
        }
    }
    if (lphs->cItem > 1) {
        cPts *= lphs->cItem;
    }
    return cPts;
}

void MarkTechsSeen(APPSESSION &app, HUL *lphul, std::int16_t iplr) {
    std::int16_t iplrSav;
    std::int16_t iTech;
    std::int16_t ihs;
    PART    part;

    iplrSav = app.state.idPlayer;
    app.state.idPlayer = iplr;
    part.hs.grhst = hstHull;
    part.hs.iItem = lphul->ihuldef;
    PartQueryIO().pfnLookup(app, &part);
    for (iTech = 0; iTech < 6; iTech++) {
        app.state.rgTechBattle[iTech] = static_cast<std::int16_t>(app.state.rgTechBattle[iTech]) <= part.phul()->rgTech[iTech] ? part.phul()->rgTech[iTech] : app.state.rgTechBattle[iTech];
    }
    for (ihs = 0; ihs < lphul->chs; ihs++) {
        if (lphul->rghs[ihs].cItem != 0) {
            part.hs = lphul->rghs[ihs];
            PartQueryIO().pfnLookup(app, &part);
            for (iTech = 0; iTech < 6; iTech++) {
                app.state.rgTechBattle[iTech] = static_cast<std::int16_t>(app.state.rgTechBattle[iTech]) <= part.pcom().rgTech()[iTech] ? part.pcom().rgTech()[iTech] : app.state.rgTechBattle[iTech];
            }
            iTech = -1;
            switch (part.hs.grhst) {
            default:
                break;
            case hstSpecialM:
                if (part.hs.iItem == ispecialMMultiCargoPod) {
                    iTech = 0;
                    break;
                }
                if (part.hs.iItem != ispecialMJumpGate)
                    break;
                iTech = 11;
                break;
            case hstSpecialE:
                if (part.hs.iItem != ispecialEMultiFunctionPod)
                    break;
                iTech = 1;
                break;
            case hstShield:
                if (part.hs.iItem != ishieldLangstonShell)
                    break;
                iTech = 2;
                break;
            case hstArmor:
                if (part.hs.iItem != iarmorMegaPolyShell)
                    break;
                iTech = 3;
                break;
            case hstMining:
                if (part.hs.iItem != iminingAlienMiner)
                    break;
                iTech = 4;
                break;
            case hstBomb:
                if (part.hs.iItem != ibombHushABoom)
                    break;
                iTech = 5;
                break;
            case hstBeam:
                if (part.hs.iItem != ibeamMultiContainedMunition)
                    break;
                iTech = 7;
                break;
            case hstTorp:
                if (part.hs.iItem != itorpAntiMatterTorpedo)
                    break;
                iTech = 6;
                break;
            case hstEngine:
                if (part.hs.iItem == iengineEnigmaPulsar) {
                    iTech = 9;
                }
            }
            if (iTech != -1 && app.state.rgTechTrader[iTech] < 25) {
                app.state.rgTechTrader[iTech] += part.hs.cItem;
                if (app.state.rgTechTrader[iTech] > 25) {
                    app.state.rgTechTrader[iTech] = 25;
                }
            }
        }
    }
    app.state.idPlayer = iplrSav;
    return;
}
