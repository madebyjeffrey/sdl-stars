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

std::uint16_t rggrbitBrParts[17] = {6655, 8, 16, 64, 2048, 1, 4096, 256, 128, 512, 32768, 2, 4, 16384, 1024, 8192, 32};
std::int32_t  rglTechCost[27] = {0,     50,    80,    130,   210,   340,   550,   890,   1440,  2330,  3770,  6100,  9870, 13850,
                            18040, 22440, 27050, 31870, 36900, 42140, 47590, 53250, 59120, 65200, 71490, 77990, 84700};

std::int32_t GetTechLevelCost(APPSESSION &app, TechFieldType iTech, std::int16_t iLevel, std::int16_t iplr) {
    std::int32_t lCost;
    std::int16_t i;
    std::int16_t cTech;

    cTech = 0;
    for (i = 0; i < 6; i++) {
        cTech += app.state.rgplr[iplr].rgTech[i];
    }
    lCost = static_cast<std::int16_t>((10 * cTech)) + rglTechCost[iLevel];
    i = RaceQueryIO().pfnStat(&app.state.rgplr[iplr], static_cast<RaceStat>(iTech + 8)) - 1;
    if (i != 0) {
        if (i < 0) {
            lCost += lCost - static_cast<std::int32_t>((lCost >> 2));
        } else {
            lCost = static_cast<std::int32_t>((lCost / 2));
        }
    }
    if (app.state.game.fSlowTech) {
        lCost = static_cast<std::int32_t>((lCost * 2));
    }
    return lCost;
}

std::int32_t ProjectedResearchSpending(APPSESSION &app, std::int32_t pct) {
    std::int32_t lRes;
    PLANET *lppl;
    std::int16_t cRes;
    std::int32_t lSpend;
    PLANET *lpplMac;
    char    pctSav;

    lSpend = 0;
    pctSav = app.state.rgplr[app.state.idPlayer].pctResearch;
    app.state.rgplr[app.state.idPlayer].pctResearch = pct;
    lppl = app.state.lpPlanets;
    lpplMac = app.state.lpPlanets + app.state.cPlanet;
    for (; lppl < lpplMac; lppl++) {
        if (lppl->iPlayer == app.state.idPlayer) {
            lRes = ResearchIO().pfnResources(app, lppl, app.state.idPlayer);
            if (!lppl->lpplprod || lppl->lpplprod->iprodMac == 0) {
                lSpend += lRes;
            } else {
                cRes = ResearchIO().pfnEstimate(app, lppl, nullptr, static_cast<ProdItemType>(iprodEstimateResearchResources)).iFirst;
                lSpend += cRes;
            }
        }
    }
    app.state.rgplr[app.state.idPlayer].pctResearch = pctSav;
    return lSpend;
}

std::int32_t CostOfDevelopingItem(APPSESSION &app, std::span<const std::int8_t, 6> rgTech) {
    std::int32_t lSpent;
    std::int8_t *pTech;
    std::int8_t rgTechSav[6];
    std::int32_t lCost;
    std::int16_t fUnreachable;
    std::int16_t i;
    std::int32_t lCur;

    fUnreachable = 0;
    lCost = 0;
    pTech = app.state.rgplr[app.state.idPlayer].rgTech;
    for (i = 0; i < 6 && rgTech[i] <= 26; i++) {
    }
    if (i < 6) {
        return -1;
    }
    for (i = 0; i < 6; i++) {
        rgTechSav[i] = pTech[i];
        if (rgTech[i] > pTech[i]) {
            lSpent = app.state.rgplr[app.state.idPlayer].rgResSpent[i];
            if (app.state.game.fSlowTech) {
                lSpent = static_cast<std::int32_t>((lSpent * 2));
            }
            lCur = -lSpent;
            while (rgTech[i] > pTech[i]) {
                lCur += ResearchIO().pfnTechCost(app, static_cast<TechFieldType>(i), pTech[i] + 1, app.state.idPlayer);
                pTech[i]++;
            }
            lCost += StarsMax(0, lCur);
        }
    }
    for (i = 0; i < 6; i++) {
        pTech[i] = rgTechSav[i];
    }
    return lCost;
}

std::int16_t FShouldPartBeHidden(APPSESSION &app, PART *ppart) {
    std::int16_t     iItem;
    GrbitTrader grbitTrader;

    if (app.state.idPlayer == iplrNone) {
        return 0;
    }
    grbitTrader = grbitTraderNone;
    iItem = ppart->hs.iItem;
    switch (ppart->hs.grhst) {
    default:
        break;
    case hstBeam:
        if (iItem != ibeamMultiContainedMunition)
            break;
        grbitTrader = grbitTraderBeam;
        break;
    case hstTorp:
        if (iItem != itorpAntiMatterTorpedo)
            break;
        grbitTrader = grbitTraderTorp;
        break;
    case hstArmor:
        if (iItem != iarmorMegaPolyShell)
            break;
        grbitTrader = grbitTraderArmor;
        break;
    case hstShield:
        if (iItem != ishieldLangstonShell)
            break;
        grbitTrader = grbitTraderShield;
        break;
    case hstBomb:
        if (iItem != ibombHushABoom)
            break;
        grbitTrader = grbitTraderBomb;
        break;
    case hstMining:
        if (iItem != iminingAlienMiner)
            break;
        grbitTrader = grbitTraderMiner;
        break;
    case hstEngine:
        if (iItem != iengineEnigmaPulsar)
            break;
        grbitTrader = grbitTraderEngine;
        break;
    case hstHull:
        if (iItem != ihuldefMiniMorph)
            break;
        grbitTrader = grbitTraderHull;
        break;
    case hstSpecialE:
        if (iItem != ispecialEMultiFunctionPod)
            break;
        grbitTrader = grbitTraderSpecial;
        break;
    case hstSpecialM:
        if (iItem == ispecialMMultiCargoPod) {
            grbitTrader = grbitTraderCargo;
            break;
        }
        if (iItem != ispecialMJumpGate)
            break;
        grbitTrader = grbitTraderJumpgate;
        break;
    case hstPlanetary:
        if (iItem == iplanetaryGenesisDevice) {
            grbitTrader = grbitTraderGenesis;
        }
    }
    if (grbitTrader != grbitTraderNone && !(app.state.rgplr[app.state.idPlayer].grbitTrader & grbitTrader)) {
        return 1;
    }
    return 0;
}
