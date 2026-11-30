#ifndef STARS_DECOMPILED_SHIP2_H
#define STARS_DECOMPILED_SHIP2_H

#include "common.h"
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#include <optional>
#endif

struct STARGATEDAMAGERESULT {
    std::int16_t status;
    std::optional<std::int16_t> pctDmg;
};

std::int16_t FStargateJump(APPSESSION &app, FLEET *lpfl, std::int16_t isbsSrc, std::int16_t isbsDst, std::int16_t dDist);
STARGATEDAMAGERESULT MdCalcStargateDamage(APPSESSION &app, std::int16_t isbsSrc, std::int16_t isbsDst, std::int16_t dDist, std::int16_t wt);
void    KillUsedWaypoints(APPSESSION &app);
void    NoAutoTrackFleet(APPSESSION &app, FLEET *lpflTarget);
void    AutoRouteFleet(APPSESSION &app, FLEET *lpfl, PLANET *lppl);
std::int16_t FColonizer(APPSESSION &app, FLEET *lpfl);
std::int16_t FScout(APPSESSION &app, FLEET *lpfl);
void    AutoFleetOrder(APPSESSION &app, FLEET *lpfl, PLANET *lppl);
std::int32_t CMineFromLpfl(APPSESSION &app, FLEET *lpfl);
std::int32_t PctTerraFromLpfl(APPSESSION &app, FLEET *lpfl);
std::int32_t CLayMinesFromLpfl(APPSESSION &app, FLEET *lpfl, MineFieldType iType, std::int16_t ishdef);
std::int32_t CMineSweepFromLpfl(APPSESSION &app, FLEET *lpfl);
std::int32_t CMineSweepFromLphul(APPSESSION &app, HUL *lphul);
std::int16_t PctCloakFromLpfl(APPSESSION &app, FLEET *lpfl);
std::int16_t CPtsCloakFromLphs(APPSESSION &app, HS *lphs);
void    MarkTechsSeen(APPSESSION &app, HUL *lphul, std::int16_t iplr);

#endif
