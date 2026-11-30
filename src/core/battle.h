#ifndef STARS_DECOMPILED_BATTLE_H
#define STARS_DECOMPILED_BATTLE_H

#include "common.h"
#ifndef STARS_MODULE_INTERFACE
#include <array>
#include <span>
#endif
#include "battlecodec.h"
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#endif

extern std::uint8_t rgbrcStart[136];

struct INITIATIVERANGE {
    std::int16_t initMin;
    std::int16_t initMac;
};

struct MOVEMENTRANGECANDIDATE {
    std::int16_t dz;
    std::uint8_t brcOOR;
};

struct HULLINITIATIVERESULT {
    std::int16_t initBase;
    std::int16_t pctBC;
};

struct DAMAGERESULT {
    bool fDamaged;
    std::int32_t dpBeamRemaining;
};

struct TECHLEARNRESULT {
    std::int16_t iResult;
    std::optional<MsgGoto> gotoTarget;
};

struct BATTLEPARTICIPANTS {
    std::int16_t cplr;
    std::uint16_t grfPlayer;
    std::uint16_t grfSpectator;
    std::array<std::uint16_t, 16> rggrfAttack;
};

std::int16_t FDeleteBattlePlan(APPSESSION &app, std::int16_t iplan, std::int16_t fWarn);
std::int16_t FFleetHasBombs(APPSESSION &app, FLEET *lpfl);
std::int16_t FHullHasBombs(HUL *lphul);
std::int16_t FFleetHasTeeth(APPSESSION &app, FLEET *lpfl);
std::int16_t FHullHasTeeth(HUL *lphul);
std::int16_t FFuelTanker(SHDEF *lpshdef);
void    CheckTarget(APPSESSION &app, TOK *ptok, FLEET *lpfl, std::int16_t ishdef);
std::int16_t FDumpCargo(APPSESSION &app, FLEET *lpfl);
void    DropSalvage(APPSESSION &app, THING *&plpth, std::span<std::int32_t, 3> rgwtMinerals, std::int16_t iplr, POINT16 *ppt);
BATTLEPARTICIPANTS CplrBattle(APPSESSION &app, FLEET *lpfl);
std::int16_t SpdOfShip(APPSESSION &app, FLEET *lpfl, std::int16_t ishdef, TOK *ptok, std::int16_t fDumpCargo, SHDEF *lpshdef);
SHDEF  *LpshdefFromTok(APPSESSION &app, TOK *ptok);
std::int16_t FCanKillTok(APPSESSION &app, TOK *ptok1, TOK *ptok2);
void    DoBattles(APPSESSION &app, std::int16_t fPostMovement);
void    RegenShield(APPSESSION &app, TOK *ptok);
HULLINITIATIVERESULT InitFromHuldef(APPSESSION &app, HUL *lphul);
void    CheckInitiative(APPSESSION &app, TOK *ptok);
bool CheckWeapons(APPSESSION &app, TOK *ptok, std::span<std::uint8_t, 64> rgfInit);
void    RandomizeTokOrder(APPSESSION &app);
INITIATIVERANGE InitializeBoard(APPSESSION &app, FLEET *lpfl, std::int16_t ibrc, std::uint16_t grfPlayer, std::span<std::uint8_t, 64> rgfInit);
std::int16_t DzFromBrcBrc(std::uint8_t brc1, std::uint8_t brc2);
std::int32_t DpFromPtokBrcToBrc(APPSESSION &app, TOK *ptok, std::uint8_t brcSrc, std::uint8_t brcTarget, TOK *ptokTarget, std::int16_t fProximity);
MOVEMENTRANGECANDIDATE DzMoveRangeToConsider(APPSESSION &app, TOK *ptok, std::uint16_t grfAttack);
std::int16_t FDoesPrimaryTargetTypeExist(APPSESSION &app, TOK *ptok, std::uint16_t grfAttack);
std::int16_t FIsTargetOfMdTarget(TOK *ptok, MdTarget mdTarget);
std::int32_t ScoreGuessBattleDamage(APPSESSION &app, TOK *ptokSrc, std::uint8_t brc, std::int16_t fPrimary, std::uint16_t grfAttack);
std::int32_t ScoreFromGiveAndTakeAndTactic(std::int32_t dpGive, std::int32_t dpTake, BattleTactic mdTactic);
std::int16_t DxyMoveTokTo(APPSESSION &app, TOK *ptok, std::int16_t spdMove, std::uint16_t grfAttack);
std::int32_t CTorpHit(APPSESSION &app, std::int32_t cTorpBase, TOK *ptok, std::int16_t pctBase, std::int16_t pctBC);
std::int16_t FAttack(APPSESSION &app, std::int16_t itokAttacker, std::int16_t init, std::span<std::uint8_t, cbWireBattleRecord> rgbBattleRecord, std::uint16_t grfAttack);
void    KillShips(APPSESSION &app, TOK *ptok, std::int16_t cshKill, std::int16_t ishdef, FLEET *lpfl, std::int16_t fFallout);
void    CreateSalvage(APPSESSION &app, FLEET *pfl, THING *&plpth);
DAMAGERESULT FDamageTok(APPSESSION &app, TOK *ptok, std::int16_t itok, std::int32_t dpBeam, std::int32_t dpTorp, GrfWeapon grfWeapon, std::int16_t fShieldsOnly,
                        std::optional<std::int32_t> cTorpKillLimit);
std::int16_t DxyFromSpdRound(std::uint16_t spd, std::int16_t iRound);
// Optional controller for isolated battle experiments. Observations contain only
// the acting group's public identity and own round-start state; no mutable game access.
struct BATTLEOBSERVATION {
    std::int16_t iRound, iplr, ishdef, cShips;
    std::int32_t dpShield, dpShieldInitial;
    bool fRetreating;
    std::int16_t enemyRange = -1, weaponReach = 0;
};
struct BATTLEORDERS {
    BattleTactic mdTactic = mdTacticMaxDamageRatio;
    MdTarget mdTarget1 = mdTargetArmedShips, mdTarget2 = mdTargetAny;
    bool operator==(const BATTLEORDERS &) const = default;
};
struct BATTLECONTROLLER {
    void *lpContext = nullptr;
    bool (*pfnDecide)(void *, const BATTLEOBSERVATION &, BATTLEORDERS &) = nullptr;
};
std::int16_t FDoCoolBattle(APPSESSION &app, FLEET *lpfl, std::int16_t cplr, std::span<const std::uint16_t, 16> rggrfAttack, std::uint16_t grfPlayer, std::uint16_t grfSpectator, const BATTLECONTROLLER *lpController = nullptr);
TECHLEARNRESULT ITechLearnATech(APPSESSION &app, std::int16_t iplr, std::int16_t x, std::int16_t y, MessageId idm);
void SendBattleMessages(APPSESSION &app, FLEET *lpflBtl, std::int16_t cplr, std::int16_t idBtl, std::span<std::uint16_t, 256> rgPlrLosses, std::int16_t grfPlayer, std::int16_t cShipsInvolved, std::int16_t cShdefsInvolved,
                        std::uint16_t grfSpectator);
std::int16_t FAttackPlayer(APPSESSION &app, FLEET *lpfl, std::int16_t iplr);
void    DoBombing(APPSESSION &app);
std::int16_t CBattles(APPSESSION &app);

#endif
