#ifndef STARS_DECOMPILED_PLANET_H
#define STARS_DECOMPILED_PLANET_H

#include "common.h"
#ifndef STARS_MODULE_INTERFACE
#include <array>
#include <span>
#include <optional>
#endif

struct TERRAFORMRESULT {
    bool fCan;
    std::array<std::int16_t, 3> rgEnvMin;
    std::array<std::int16_t, 3> rgEnvMax;
    std::array<std::optional<std::int16_t>, 3> rgEnvCost;
};

struct WARPRESULT {
    std::int16_t iWarp;
    std::int16_t fTwo;
};
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#include <string_view>
#endif

std::int16_t FGetBestDefensePart(APPSESSION &app, PART *ppart);
struct PRODUCTIONETARESULT {
    std::array<char, 360> sz;
    std::int16_t etaFirst, etaLast;
    std::int16_t cch;

    std::string_view view() const noexcept { return {sz.data(), static_cast<std::size_t>(cch)}; }
};
PRODUCTIONETARESULT PszProductionETA(APPSESSION &app, PLANET *lppl, PLPROD *lpplprod, ProdItemType iItem);
struct PLANETTEXTRESULT {
    std::array<char, 360> sz{};
    std::size_t cch = 0;

    char *data() noexcept { return sz.data(); }
    const char *data() const noexcept { return sz.data(); }
    std::string_view view() const noexcept { return {sz.data(), cch}; }
};
void    ChangeMainObjSel(APPSESSION &app, GrobjClass grobjNew, std::int16_t iObjSel);
void    SelectAdjPlanet(APPSESSION &app, std::int16_t dInc, std::int16_t idPlanet);
std::int16_t IdFindAdjStarbase(APPSESSION &app, std::int16_t idPlanet, std::int16_t fNext);
std::int16_t IBestTerraform(APPSESSION &app, PLANET *lppl, std::int16_t fHelp);
PLANETTEXTRESULT PszCalcEnvVar(APPSESSION &app, EnvType iEnv, std::int16_t iVar);
PLANETTEXTRESULT PszCalcGravity(APPSESSION &app, std::int16_t iGravity);
std::int16_t PctPlanetCapacity(APPSESSION &app, PLANET *lppl);
std::int16_t PctPlanetOptValue(APPSESSION &app, PLANET *lppl, std::int16_t iPlr);
std::int16_t PctPlanetDesirability(APPSESSION &app, PLANET *lppl, std::int16_t iPlr);
std::int32_t CalcPlanetMaxPop(APPSESSION &app, std::int16_t idpl, std::int16_t iplr);
std::int16_t CMaxMines(APPSESSION &app, PLANET *lppl, std::int16_t iplr);
std::int16_t CMaxOperableMines(APPSESSION &app, PLANET *lppl, std::int16_t iplr, std::int16_t fNextYear);
std::int16_t CMinesOperating(APPSESSION &app, PLANET *lppl);
std::int16_t CFactoriesOperating(APPSESSION &app, PLANET *lppl);
std::int16_t CMaxFactories(APPSESSION &app, PLANET *lppl, std::int16_t iplr);
std::int16_t CMaxOperableFactories(APPSESSION &app, PLANET *lppl, std::int16_t iplr, std::int16_t fNextYear);
std::int16_t CMaxDefenses(APPSESSION &app, PLANET *lppl, std::int16_t iplr);
std::int16_t CMaxOperableDefenses(APPSESSION &app, PLANET *lppl, std::int16_t iplr, std::int16_t fNextYear);
std::int16_t CResourcesAtPlanet(APPSESSION &app, PLANET *lppl, std::int16_t iplr);
WARPRESULT IWarpMAFromLppl(APPSESSION &app, PLANET *lppl);
std::int16_t StargateRangeFromLppl(APPSESSION &app, PLANET *lppl, std::int16_t iplr, std::int16_t ish);
std::int16_t FProdIsTerra(PROD *lpprod);
std::int16_t IpctCanTerraformLppl(APPSESSION &app, PLANET *lppl);
std::optional<TERRAFORMRESULT> FCanTerraformLppl(APPSESSION &app, PLANET *lppl, std::int16_t fHelp);
void    UninhabitPlanet(APPSESSION &app, PLANET *lppl);
std::int16_t PctCloakFromHuldef(APPSESSION &app, HUL *lphul, std::int16_t iplr);

std::int16_t FProdItemLine(APPSESSION &app, PLANET *lppl, PLPROD *lpplprod, std::int16_t iprod, std::int16_t fShowNever, std::span<char> szLine);
std::array<char, 360> PszProdQueueTop(APPSESSION &app, PLANET *lppl, PLPROD *lpplprod);


#endif
