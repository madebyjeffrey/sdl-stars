#include <array>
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
#include <bit>

void InitProduction(APPSESSION &app, std::optional<std::span<PROD, 64>> rgprodInput) {
    std::int16_t  iWarp;
    std::int16_t  iSrc;
    std::uint16_t u;
    std::int16_t  i;
    std::int16_t  ipl;
    std::size_t   cprod;
    PART     part;
    PROD    *lpprod;
    std::span<PROD, 64> rgprod = rgprodInput ? *rgprodInput : std::span<PROD, 64>{app.state.pProdGlob, 64};

    app.state.gd.fNoResearchSav = app.state.sel.pl.fNoResearch;
    if (app.state.sel.pl.lpplprod) {
        i = app.state.sel.pl.lpplprod->iprodMac;
    } else {
        i = 2;
    }
    app.state.lpplProdGlob = LpplAlloc<PLPROD>(app, sizeof(PROD), i, htOrd);
    if (app.state.sel.pl.lpplprod) {
        HeapIO().pfnCopy(std::as_writable_bytes(std::span{app.state.lpplProdGlob->rgprod(), static_cast<std::size_t>(i)}), std::as_bytes(std::span{app.state.sel.pl.lpplprod->rgprod(), static_cast<std::size_t>(i)}));
    } else {
        i = 0;
    }
    app.state.lpplProdGlob->iprodMac = i;
    app.state.cProdGlob = 0;
    app.state.pProdGlob = rgprod.data();
    std::fill(rgprod.begin(), rgprod.end(), PROD{});
    if (app.state.sel.pl.fStarbase && PartQueryIO().pfnHull(app.state.rglpshdefSB[app.state.idPlayer][app.state.sel.pl.isb].hul.ihuldef)->hul.wtCargoMax != 0) {
        for (i = 0; i < 16; i++) {
            if (!app.state.rgshdef[i].fFree && !app.state.rgshdef[i].fGift) {
                if (PartQueryIO().pfnHull(app.state.rglpshdefSB[app.state.idPlayer][app.state.sel.pl.isb].hul.ihuldef)->hul.wtCargoMax >= app.state.rgshdef[i].hul.wtEmpty) {
                    rgprod[app.state.cProdGlob].cItem = 0x3ff;
                    rgprod[app.state.cProdGlob].iItem = i;
                    rgprod[app.state.cProdGlob].grobj = grobjFleet;
                    app.state.cProdGlob++;
                }
            }
        }
    }
    for (i = 0; i < 10; i++) {
        if (!app.state.rglpshdefSB[app.state.idPlayer][i].fFree && !app.state.rglpshdefSB[app.state.idPlayer][i].fGift && (app.state.sel.pl.isb != i || !app.state.sel.pl.fStarbase)) {
            rgprod[app.state.cProdGlob].cItem = 1;
            rgprod[app.state.cProdGlob].iItem = LOWORD(static_cast<std::int16_t>((i + 16)));
            rgprod[app.state.cProdGlob].grobj = grobjFleet;
            app.state.cProdGlob++;
        }
    }
    part.hs.grhst = hstPlanetary;
    part.hs.iItem = iplanetaryGenesisDevice;
    if (PartQueryIO().pfnLookup(app, &part) == mdPartAvailAvailable) {
        rgprod[app.state.cProdGlob].cItem = 1;
        rgprod[app.state.cProdGlob].iItem = iobjGenesis;
        rgprod[app.state.cProdGlob].grobj = grobjPlanet;
        app.state.cProdGlob++;
    }
    iWarp = ColonyIO().pfnWarp(app, &app.state.sel.pl).iWarp;
    if (iWarp > 0) {
        for (i = 0; i < 4; i++) {
            rgprod[app.state.cProdGlob].cItem = 0x3ff;
            rgprod[app.state.cProdGlob].iItem = LOWORD(static_cast<std::int16_t>((i + 14)));
            rgprod[app.state.cProdGlob].grobj = grobjPlanet;
            app.state.cProdGlob++;
        }
    }
    u = ColonyIO().pfnMaxFactories(app, &app.state.sel.pl, app.state.idPlayer) - app.state.sel.pl.cFactories;
    if (static_cast<std::int16_t>(u) > 0) {
        rgprod[app.state.cProdGlob].cItem = LOWORD(1020 >= u ? static_cast<std::uint32_t>(u) : 1020);
        rgprod[app.state.cProdGlob].iItem = mdIdleFactory;
        rgprod[app.state.cProdGlob].grobj = grobjPlanet;
        app.state.cProdGlob++;
    }
    u = ColonyIO().pfnMaxMines(app, &app.state.sel.pl, app.state.idPlayer) - app.state.sel.pl.cMines;
    if (static_cast<std::int16_t>(u) > 0) {
        rgprod[app.state.cProdGlob].cItem = LOWORD(1020 >= u ? static_cast<std::uint32_t>(u) : 1020);
        rgprod[app.state.cProdGlob].iItem = mdIdleMine;
        rgprod[app.state.cProdGlob].grobj = grobjPlanet;
        app.state.cProdGlob++;
    }
    u = ColonyIO().pfnMaxDefenses(app, &app.state.sel.pl, app.state.idPlayer) - app.state.sel.pl.cDefenses;
    if (static_cast<std::int16_t>(u) > 0) {
        rgprod[app.state.cProdGlob].cItem = u;
        rgprod[app.state.cProdGlob].iItem = mdIdleDefense;
        rgprod[app.state.cProdGlob].grobj = grobjPlanet;
        app.state.cProdGlob++;
    }
    rgprod[app.state.cProdGlob].cItem = 0x3ff;
    rgprod[app.state.cProdGlob].iItem = mdIdleAlchemy;
    rgprod[app.state.cProdGlob].grobj = grobjPlanet;
    app.state.cProdGlob++;
    if (app.state.sel.pl.iScanner == 31 && RaceQueryIO().pfnStat(&app.state.rgplr[app.state.idPlayer], rsMajorAdv) != raMacintosh) {
        rgprod[app.state.cProdGlob].cItem = 1;
        rgprod[app.state.cProdGlob].iItem = iobjPlanetaryScanner;
        rgprod[app.state.cProdGlob].grobj = grobjPlanet;
        app.state.cProdGlob++;
    }
    i = ColonyIO().pfnTerraformPercent(app, &app.state.sel.pl);
    if (i > 0) {
        rgprod[app.state.cProdGlob].cItem = static_cast<std::uint16_t>(i);
        rgprod[app.state.cProdGlob].iItem = mdIdleTerraform;
        rgprod[app.state.cProdGlob].grobj = grobjPlanet;
        app.state.cProdGlob++;
    }
    for (i = 0; i < 7; i++) {
        if (RaceQueryIO().pfnStat(&app.state.rgplr[app.state.idPlayer], rsMajorAdv) == raMacintosh && (i == 0 || i == 1 || i == 2))
            continue;
        if (RaceQueryIO().pfnStat(&app.state.rgplr[app.state.idPlayer], rsMajorAdv) != raTerra || (i != 4 && i != 5)) {
            rgprod[app.state.cProdGlob].cItem = 0x3ff;
            rgprod[app.state.cProdGlob].iItem = LOWORD(i);
            rgprod[app.state.cProdGlob].grobj = grobjPlanet;
            app.state.cProdGlob++;
        }
    }
    ipl = 0;
    lpprod = app.state.lpplProdGlob->rgprod();
    while (ipl < app.state.lpplProdGlob->iprodMac) {
        for (iSrc = 0; iSrc < app.state.cProdGlob && (static_cast<std::uint32_t>(app.state.pProdGlob[iSrc].grobj) != lpprod->grobj || static_cast<std::uint32_t>(app.state.pProdGlob[iSrc].iItem) != lpprod->iItem); iSrc++) {
        }
        if (iSrc >= app.state.cProdGlob) {
            if (ipl + 1 < app.state.lpplProdGlob->iprodMac) {
                cprod = static_cast<std::size_t>(app.state.lpplProdGlob->iprodMac - (ipl + 1));
                HeapIO().pfnCopy(std::as_writable_bytes(std::span{lpprod, cprod}), std::as_bytes(std::span{lpprod + 1, cprod}));
                ipl--;
            }
            app.state.lpplProdGlob->iprodMac--;
        } else {
            if (app.state.pProdGlob[iSrc].cItem < lpprod->cItem) {
                lpprod->cItem = app.state.pProdGlob[iSrc].cItem;
            }
            if (app.state.pProdGlob[iSrc].cItem != 0x3ff) {
                if (app.state.pProdGlob[iSrc].cItem < lpprod->cItem) {
                    app.state.pProdGlob[iSrc].cItem = 0;
                } else {
                    app.state.pProdGlob[iSrc].cItem -= lpprod->cItem;
                }
            }
        }
        ipl++;
        lpprod++;
    }
    if (app.state.gd.fTutorial && app.state.idPlayer == 0) {
        PresentationIO().pfnTutor(app);
    }
    return;
}

void FinishProduction(APPSESSION &app, std::int16_t fWrite) {
    if (fWrite) {
        FreePl(app, app.state.sel.pl.lpplprod);
        if (app.state.lpplProdGlob && app.state.lpplProdGlob->iprodMac == 0) {
            FreePl(app, app.state.lpplProdGlob);
            app.state.lpplProdGlob = nullptr;
        }
        app.state.sel.pl.lpplprod = app.state.lpplProdGlob;
        app.state.lpplProdGlob = nullptr;
        PlanetQueryIO().pfnLookup(app, idWriteBack, &app.state.sel.pl);
        PlanetQueryIO().pfnLookup(app, app.state.sel.pl.id, &app.state.sel.pl);
        if (!app.state.fAi) {
            ProductionIO().pfnRefresh(app);
            PresentationIO().pfnRedraw(app, tileProductionOrOrbit);
        }
    } else {
        app.state.sel.pl.fNoResearch = app.state.gd.fNoResearchSav;
        FreePl(app, app.state.lpplProdGlob);
    }
    app.state.lpplProdGlob = nullptr;
    if (app.state.gd.fTutorial && app.state.idPlayer == 0) {
        app.state.tutor.fProgress = 1;
        PresentationIO().pfnTutor(app);
    }
    return;
}

// Preserve the session work text while callers retain an independent label.
static std::array<char, 360> SzProductionLabel(std::string_view sz) {
    std::array<char, 360> szResult{};
    CchCopyUtf8Prefix(std::span{szResult}, sz);
    return szResult;
}

std::array<char, 360> PszNameProdItem(APPSESSION &app, PROD *lpprod) {
    std::uint32_t iItem;
    std::int16_t  iDelta;

    iItem = lpprod->iItem;
    if (lpprod->grobj == grobjFleet) {
        if (iItem >= 16) {
            iItem -= 16;
            if (app.state.rglpshdefSB[app.state.idPlayer][iItem].fFree) {
            LBogus:
                app.state.szWork[0] = 0;
                return SzProductionLabel(app.state.szWork);
            }
            CchCopyUtf8Prefix(std::span{app.state.szWork}, app.state.rglpshdefSB[app.state.idPlayer][iItem].hul.szClass);
            if (!app.state.sel.pl.fStarbase) {
                return SzProductionLabel(app.state.szWork);
            }
            iDelta = app.state.rglpshdefSB[app.state.idPlayer][app.state.sel.pl.isb].hul.ihuldef - app.state.rglpshdefSB[app.state.idPlayer][iItem].hul.ihuldef;
            if (iDelta > 0) {
                CchAppendUtf8Prefix(std::span{app.state.szWork}, " (downgrade)");
                return SzProductionLabel(app.state.szWork);
            }
            if (iDelta >= 0) {
                return SzProductionLabel(app.state.szWork);
            }
            CchAppendUtf8Prefix(std::span{app.state.szWork}, " (upgrade)");
            return SzProductionLabel(app.state.szWork);
        } else {
            if (app.state.rgshdef[iItem].fFree)
                goto LBogus;
            CchCopyUtf8Prefix(std::span{app.state.szWork}, app.state.rgshdef[iItem].hul.szClass);
            return SzProductionLabel(app.state.szWork);
        }
    }
    if (iItem >= iobjPlanetaryScannerFirst && iItem <= iobjPlanetaryScannerLast) {
        CchCopyUtf8Prefix(std::span{app.state.szWork}, LpplanetaryFromId(LOWORD(iItem) - iobjPlanetaryScannerFirst)->szName);
    } else if (iItem == iobjPlanetaryScanner) {
        TextIO().pfnCchGetString(app, idsPlanetaryScanner, std::span{app.state.szWork});
    } else {
        TextIO().pfnCchGetString(app, static_cast<StringId>(idsMines + LOWORD(iItem)), std::span{app.state.szWork});
    }
    return SzProductionLabel(app.state.szWork);
}

static std::int32_t LProductionCostFromBits(std::uint32_t uCost) noexcept {
    return std::bit_cast<std::int32_t>(uCost);
}

void GetProductionCosts(APPSESSION &app, PLANET *lppl, PROD *lpprod, std::span<std::int32_t, 4> rgCost, std::int16_t iplr, std::int16_t fOnlyOne) {
    std::uint16_t      rgCostsCur[4];
    std::uint32_t      iItem;
    std::uint16_t      rgCosts[4];
    std::int16_t       i;
    std::int16_t       j;
    SHDEF        *lpshdef;
    RaceAttribute raMajor;
    std::uint32_t      cItem;
    std::int16_t       fStarbase;
    PART          part;
    std::int16_t       cost;
    std::int16_t       chs;
    HUL          *lphulNew;
    HUL          *lphulCur;
    std::int16_t       costUpg;
    std::int16_t       costHalf;
    HUL          *lphulT;
    std::int16_t       rgCostsPartCur[4];
    std::int16_t       rgCostsPartNew[4];

    raMajor = static_cast<RaceAttribute>(RaceQueryIO().pfnStat(&app.state.rgplr[lppl->iPlayer], rsMajorAdv));
    fStarbase = 0;
    iItem = lpprod->iItem;
    cItem = lpprod->cItem;
    if (lpprod->grobj == grobjFleet) {
        if (iItem >= 16 + 10) {
            std::ranges::fill(rgCost, 0);
            return;
        }
        if (iItem >= 16) {
            lpshdef = app.state.rglpshdefSB[iplr];
            iItem -= 16;
            fStarbase = 1;
        } else {
            lpshdef = app.state.rglpshdef[iplr];
        }
        // Leave cancellation and its notice to FBuildObject, at no new cost.
        if (lpshdef[iItem].fFree ||
            (app.state.gd.fGeneratingTurn &&
             ((!fStarbase && !lppl->fStarbase) || !ProductionIO().pfnBuildable(app, &lpshdef[iItem], iplr)))) {
            std::ranges::fill(rgCost, 0);
            return;
        }
        GetTrueHullCost(iplr, &lpshdef[iItem].hul, rgCosts);
        if (fStarbase && lppl->fStarbase) {
            lphulCur = &app.state.rglpshdefSB[iplr][lppl->isb].hul;
            lphulNew = &lpshdef[iItem].hul;
            GetTrueHullCost(iplr, lphulCur, rgCostsCur);
            if (lphulCur->ihuldef != lphulNew->ihuldef) {
                for (i = 0; i < 4; i++) {
                    costHalf = static_cast<std::uint32_t>(rgCosts[i]) / 2;
                    costUpg = rgCosts[i] - static_cast<std::int16_t>(rgCostsCur[i]) / 2;
                    if (costHalf > costUpg) {
                        rgCosts[i] = costHalf;
                    } else {
                        rgCosts[i] = costUpg;
                    }
                }
            } else {
                lphulT = &PartQueryIO().pfnHull(lphulCur->ihuldef)->hul;
                part.hs.grhst = hstNone;
                part.SetPhul(lphulT);
                PartQueryIO().pfnTrueCost(app, iplr, &part, std::span<std::uint16_t, 4>{reinterpret_cast<std::uint16_t *>(rgCostsPartCur), 4});
                for (i = 0; i < 4; i++) {
                    rgCosts[i] -= rgCostsPartCur[i];
                }
                chs = lphulCur->chs;
                for (i = 0; i < chs; i++) {
                    if (lphulCur->rghs[i].cItem != 0 && lphulNew->rghs[i].cItem != 0) {
                        part.hs = lphulCur->rghs[i];
                        PartQueryIO().pfnLookup(app, &part);
                        PartQueryIO().pfnTrueCost(app, iplr, &part, std::span<std::uint16_t, 4>{reinterpret_cast<std::uint16_t *>(rgCostsPartCur), 4});
                        part.hs = lphulNew->rghs[i];
                        PartQueryIO().pfnLookup(app, &part);
                        PartQueryIO().pfnTrueCost(app, iplr, &part, std::span<std::uint16_t, 4>{reinterpret_cast<std::uint16_t *>(rgCostsPartNew), 4});
                        if (lphulCur->rghs[i].grhst != lphulNew->rghs[i].grhst) {
                            for (j = 0; j < 4; j++) {
                                rgCostsPartCur[j] *= lphulCur->rghs[i].cItem;
                                rgCostsPartNew[j] *= lphulNew->rghs[i].cItem;
                                cost = static_cast<std::int16_t>((3 * rgCostsPartNew[j])) / 10 <= rgCostsPartNew[j] - static_cast<std::int16_t>((7 * rgCostsPartCur[j])) / 10
                                           ? rgCostsPartNew[j] - static_cast<std::int16_t>((7 * rgCostsPartCur[j])) / 10
                                           : static_cast<std::int16_t>((3 * rgCostsPartNew[j])) / 10;
                                rgCosts[j] -= rgCosts[j] >= static_cast<std::uint16_t>((rgCostsPartNew[j] - cost)) ? rgCostsPartNew[j] - cost : rgCosts[j];
                            }
                        } else if (lphulCur->rghs[i].iItem != lphulNew->rghs[i].iItem) {
                            for (j = 0; j < 4; j++) {
                                rgCostsPartCur[j] *= lphulCur->rghs[i].cItem;
                                rgCostsPartNew[j] *= lphulNew->rghs[i].cItem;
                                cost = static_cast<std::int16_t>((rgCostsPartNew[j] * 2)) / 10 <= rgCostsPartNew[j] - static_cast<std::int16_t>((rgCostsPartCur[j] * 8)) / 10
                                           ? rgCostsPartNew[j] - static_cast<std::int16_t>((rgCostsPartCur[j] * 8)) / 10
                                           : static_cast<std::int16_t>((rgCostsPartNew[j] * 2)) / 10;
                                rgCosts[j] -= rgCosts[j] >= static_cast<std::uint16_t>((rgCostsPartNew[j] - cost)) ? rgCostsPartNew[j] - cost : rgCosts[j];
                            }
                        } else {
                            for (j = 0; j < 4; j++) {
                                rgCostsPartCur[j] *= lphulCur->rghs[i].cItem;
                                rgCostsPartNew[j] *= lphulNew->rghs[i].cItem;
                                cost = 0 <= rgCostsPartNew[j] - rgCostsPartCur[j] ? rgCostsPartNew[j] - rgCostsPartCur[j] : 0;
                                rgCosts[j] -= rgCosts[j] >= static_cast<std::uint16_t>((rgCostsPartNew[j] - cost)) ? rgCostsPartNew[j] - cost : rgCosts[j];
                            }
                        }
                    }
                }
            }
        }
        if (fStarbase && (RaceQueryIO().pfnGrbit(&app.state.rgplr[iplr], ibitRaceISB) != 0 || RaceQueryIO().pfnStat(&app.state.rgplr[iplr], rsMajorAdv) == raMacintosh)) {
            for (i = 0; i < 4; i++) {
                rgCosts[i] -= static_cast<std::uint32_t>(rgCosts[i]) / 5;
            }
        }
        if (fStarbase) {
            for (i = 0; i < 4; i++) {
                rgCost[i] = static_cast<std::uint32_t>((static_cast<std::uint32_t>((rgCosts[i] + 1)) / 2));
            }
        } else {
            for (i = 0; i < 4; i++) {
                rgCost[i] = static_cast<std::uint32_t>(rgCosts[i]);
            }
        }
    } else if (lpprod->grobj == grobjPlanet || !app.state.gd.fGeneratingTurn) {
        switch (iItem) {
        case iobjFactory:
        case mdIdleFactory:
            cost = RaceQueryIO().pfnGrbit(&app.state.rgplr[iplr], ibitRaceCheapFact);
            if (app.state.gd.fTutorial) {
                for (i = 0; i < 3; i++) {
                    rgCost[i] = static_cast<std::int16_t>((2 - cost));
                }
            } else {
                rgCost[1] = 0;
                rgCost[0] = 0;
                rgCost[2] = static_cast<std::int16_t>((4 - cost));
            }
            rgCost[3] = RaceQueryIO().pfnStat(&app.state.rgplr[iplr], rsFactBuild);
            break;
        case iobjMine:
        case mdIdleMine:
            for (i = 0; i < 3; i++) {
                rgCost[i] = 0;
            }
            rgCost[3] = RaceQueryIO().pfnStat(&app.state.rgplr[iplr], rsMineBuild);
            break;
        case iobjDefense:
        case mdIdleDefense:
            part.hs.grhst = hstPlanetary;
            part.hs.iItem = iplanetarySDI;
            PartQueryIO().pfnLookup(app, &part);
            for (i = 0; i < 3; i++) {
                rgCost[i] = part.pplanetary()->rgwtOreCost[i];
            }
            rgCost[3] = static_cast<std::uint32_t>(part.pplanetary()->resCost);
            if (RaceQueryIO().pfnStat(&app.state.rgplr[iplr], rsMajorAdv) != raDefend)
                break;
            for (i = 0; i < 4; i++) {
                rgCost[i] = static_cast<std::uint32_t>((static_cast<std::uint32_t>((rgCost[i] * 3)) / 5));
            }
            break;
        case iobjAlchemy:
        case mdIdleAlchemy:
            for (i = 0; i < 3; i++) {
                rgCost[i] = 0;
            }
            rgCost[3] = static_cast<std::uint32_t>((RaceQueryIO().pfnGrbit(&app.state.rgplr[iplr], ibitRaceMineralAlchemy) == 0 ? 100 : 25));
            break;
        case iobjGenesis:
            part.hs.grhst = hstPlanetary;
            part.hs.iItem = iplanetaryGenesisDevice;
            PartQueryIO().pfnLookup(app, &part);
            PartQueryIO().pfnTrueCost(app, iplr, &part, std::span<std::uint16_t, 4>{rgCosts});
            for (i = 0; i < 4; i++) {
                rgCost[i] = static_cast<std::uint32_t>(rgCosts[i]);
            }
            break;
        case iobjPacketIron:
        case iobjPacketBor:
        case iobjPacketGerm:
            j = raMajor == raMassAccel ? 70 : raMajor == raStargate ? 120 : 110;
            for (i = 0; i < 3; i++) {
                rgCost[i] = iItem - 14 == static_cast<std::uint32_t>(i) ? j : 0;
            }
            rgCost[i] = static_cast<std::uint32_t>((raMajor == raMassAccel ? 5 : 10));
            break;
        case iobjPacket:
        case iobjPacketMixed:
            j = raMajor == raMassAccel ? 25 : raMajor == raStargate ? 48 : 44;
            for (i = 0; i < 3; i++) {
                rgCost[i] = j;
            }
            rgCost[i] = static_cast<std::uint32_t>((raMajor == raMassAccel ? 5 : 10));
            break;
        case iobjMinTerraform:
        case iobjMaxTerraform:
        case mdIdleTerraform:
            rgCost[2] = 0;
            rgCost[1] = 0;
            rgCost[0] = 0;
            if (RaceQueryIO().pfnGrbit(&app.state.rgplr[iplr], ibitRaceTT) != 0) {
                rgCost[3] = 70;
            } else {
                rgCost[3] = 100;
            }
            if (raMajor != raTerra)
                break;
            rgCost[3] = static_cast<std::uint32_t>((rgCost[3] / 2));
            break;
        case iobjPlanetaryScanner:
            iItem = iobjPlanetaryScannerFirst;
            /* fallthrough */
        case iobjPlanetaryScannerFirst:
        case iobjPlanetaryScannerViewer90:
        case iobjPlanetaryScannerScoper150:
        case iobjPlanetaryScannerScoper220:
        case iobjPlanetaryScannerScoper280:
        case iobjPlanetaryScannerSnooper320X:
        case iobjPlanetaryScannerSnooper400X:
        case iobjPlanetaryScannerSnooper500X:
        case iobjPlanetaryScannerSnooper620X:
            part.hs.grhst = hstPlanetary;
            part.hs.iItem = LOWORD(iItem) - 18;
            PartQueryIO().pfnLookup(app, &part);
            PartQueryIO().pfnTrueCost(app, iplr, &part, std::span<std::uint16_t, 4>{rgCosts});
            for (i = 0; i < 4; i++) {
                rgCost[i] = static_cast<std::uint32_t>(rgCosts[i]);
            }
            break;
        default:
            std::ranges::fill(rgCost, 0);
            return;
        }
    } else {
        // Preserve legacy pseudo-object quotes outside turn generation.
        std::ranges::fill(rgCost, 0);
        return;
    }
    if (!fOnlyOne) {
        for (i = 0; i < 4; i++) {
            rgCost[i] = LProductionCostFromBits(static_cast<std::uint32_t>(rgCost[i] * cItem));
        }
    }
    return;
}

PRODUCTIONESTIMATE EstimateItemProdSched(APPSESSION &app, PLANET *lppl, PLPROD *lpplprod, ProdItemType iItem) {
    PRODUCTIONESTIMATE estimate;
    std::int32_t    cResearch;
    PLANET     pl;
    std::int32_t    rglQuan[3];
    std::int16_t    cBuilt;
    PROD       prodPartial;
    mdProdStat mdStatus;
    std::int16_t    mdStatusRaw;
    std::int16_t    i;
    std::int16_t    j;
    std::int16_t    iPass;
    std::int16_t    fAlchemy;
    std::int16_t    iMac;
    std::int32_t    rgRes[4];
    PROD      *lpprod;

    if (!lpplprod) {
        lpplprod = lppl->lpplprod;
    }
    pl = *lppl;
    pl.lpplprod = LpplAlloc<PLPROD>(app, sizeof(PROD), lpplprod->iprodMax, htOrd);
    HeapIO().pfnCopy(std::as_writable_bytes(std::span{pl.lpplprod->rgprod(), static_cast<std::size_t>(lpplprod->iprodMac)}), std::as_bytes(std::span{lpplprod->rgprod(), static_cast<std::size_t>(lpplprod->iprodMac)}));
    pl.lpplprod->iprodMac = lpplprod->iprodMac;
    iMac = lpplprod->iprodMac;
    prodPartial.cItem = 0;
    estimate.iLast = 0;
    estimate.iFirst = 0;
    for (iPass = 1; iPass < 100; iPass++) {
        ColonyIO().pfnEstimateMining(app, &pl, std::span{rglQuan}.first<3>(), -1, 1);
        for (j = 0; j < 3; j++) {
            rgRes[j] = pl.rgwtMin[j];
        }
        rgRes[3] = ResearchIO().pfnResources(app, &pl, lppl->iPlayer);
        if (!pl.fNoResearch) {
            cResearch = static_cast<std::int32_t>((rgRes[3] * static_cast<std::int16_t>(app.state.rgplr[lppl->iPlayer].pctResearch))) / 100;
            rgRes[3] -= cResearch;
        } else {
            cResearch = 0;
        }
        fAlchemy = 0;
        for (i = -1; i < iMac; i++) {
            if (i == -1) {
                lpprod = &prodPartial;
            } else {
                lpprod = &pl.lpplprod->rgprod()[i];
            }
            if (lpprod->cItem != 0) {
                if (lpprod->iItem == iobjAlchemy && lpprod->grobj == grobjPlanet) {
                    if (i < iMac - 1) {
                        if (i == iItem) {
                            estimate.iLast = -1;
                            estimate.iFirst = -1;
                            goto LCleanUp;
                        }
                        fAlchemy = 1;
                        continue;
                    }
                    lpprod->cItem = 1020;
                }
                cBuilt = ProductionIO().pfnBuild(app, &pl, lpprod, i == -1 ? nullptr : &prodPartial, std::span<std::int32_t, 4>{rgRes}, fAlchemy, &mdStatusRaw, 0, nullptr);
                mdStatus = static_cast<mdProdStat>(mdStatusRaw);
                if (iItem == i) {
                    if (cBuilt > 0 && estimate.iFirst == 0) {
                        estimate.iFirst = iPass;
                    }
                    if (mdStatus == mdProdStatSkippedAuto) {
                        if (estimate.iFirst != 0) {
                            estimate.iLast = iPass - 1;
                        }
                        goto LCleanUp;
                    }
                    if (mdStatus == mdProdStatComplete || mdStatus == mdProdStatCompleteAuto) {
                        estimate.iLast = iPass;
                        goto LCleanUp;
                    }
                }
                fAlchemy = 0;
                if (lpprod->grobj == grobjPlanet) {
                    switch (lpprod->iItem) {
                    case iobjMine:
                    case mdIdleMine:
                        pl.cMines = static_cast<std::uint16_t>((std::clamp<int>)(pl.cMines + cBuilt, 0, PLANET::cInstallationsMax));
                        break;
                    case iobjFactory:
                    case mdIdleFactory:
                        pl.cFactories = static_cast<std::uint16_t>((std::clamp<int>)(pl.cFactories + cBuilt, 0, PLANET::cInstallationsMax));
                    }
                }
                if (static_cast<std::int16_t>(mdStatus) >= mdProdStatSome)
                    break;
            }
        }
        if (static_cast<std::int16_t>(iItem) < iobjMine) {
            estimate.iFirst = LOWORD(rgRes[3]);
            if (iItem == static_cast<ProdItemType>(iprodEstimateResearchResources)) {
                estimate.iFirst += LOWORD(cResearch);
            }
            goto LCleanUp;
        }
        for (j = 0; j < 3; j++) {
            pl.rgwtMin[j] = rgRes[j];
        }
        PlanetQueryIO().pfnGrowth(app, &pl, 1);
    }
    if (estimate.iFirst == 0) {
        estimate.iFirst = 100;
    }
    estimate.iLast = 100;
LCleanUp:
    if (pl.lpplprod) {
        FreePl(app, pl.lpplprod);
    }
    return estimate;
}
