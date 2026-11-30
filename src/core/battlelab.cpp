#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>
import stars.battlelab;

static void InitLabPlayer(APPSESSION &app, const LABSIDE &side, std::int16_t iplr) {
    app.state.rgplr[iplr] = vrgplrDef[side.iRace];
    app.state.rgplr[iplr].iPlayer = iplr;
    app.state.rgplr[iplr].cFleet = 1;
    CchCopyUtf8(std::span{app.state.rgplr[iplr].szName}, side.szName);
    std::copy(side.rgTech.begin(), side.rgTech.end(), app.state.rgplr[iplr].rgTech);
    app.state.idPlayer = iplr;
}

static bool FLabSideValid(const LABSIDE &side) {
    return side.iRace >= 0 && side.iRace < 6 && side.cResourcesMax >= 0 &&
        std::ranges::all_of(side.rgTech, [](auto tech) { return tech >= 0 && tech <= 26; });
}

static bool FLabPartFits(HS hs, std::int16_t ihul) {
    if (hs.grhst == hstEngine && hs.iItem == iengineSettlersDelight)
        return ihul == ihuldefMiniColonyShip;
    if (hs.grhst == hstSpecialM && hs.iItem == ispecialMOrbitalConstructionModule)
        return ihul == ihuldefColonyShip;
    if (hs.grhst == hstSpecialE && hs.iItem == ispecialETransportCloaking)
        return LphuldefFromId(ihul)->imdAttack == hullAttackNone;
    return true;
}

LABDESIGN NewLabDesign(std::int16_t ihul) {
    LABDESIGN design;
    if (ihul < 0 || ihul >= ihuldefOrbitalFort) return design;
    design.ihul = ihul;
    design.szName = LphuldefFromId(ihul)->hul.szClass;
    design.ibmp = LphuldefFromId(ihul)->hul.ibmp;
    return design;
}

std::vector<LABPART> RgLabHulls(const LABSIDE &side) {
    std::vector<LABPART> rg;
    PART part{};
    if (!FLabSideValid(side)) return rg;
    auto app = std::make_unique<APPSESSION>();
    InitLabPlayer(*app, side, 0);
    for (std::int16_t i = 0; i < ihuldefOrbitalFort; i++) {
        if (FLookupPartX(*app, &part, hstHull, i) == mdPartAvailAvailable)
            rg.push_back({part.hs, std::string(part.pcom().szName())});
    }
    return rg;
}

std::vector<LABPART> RgLabParts(const LABSIDE &side, std::int16_t ihul, std::int16_t ihs) {
    std::vector<LABPART> rg;
    PART part{};
    if (!FLabSideValid(side) || ihul < 0 || ihul >= ihuldefOrbitalFort) return rg;
    const auto &hul = LphuldefFromId(ihul)->hul;
    if (ihs < 0 || ihs >= hul.chs) return rg;
    auto app = std::make_unique<APPSESSION>();
    InitLabPlayer(*app, side, 0);
    for (std::uint16_t bit = 1; bit != 0; bit = static_cast<std::uint16_t>(bit << 1)) {
        if (!(hul.rghs[ihs].grhst & bit)) continue;
        for (std::uint16_t i = 0; i < 256; i++) {
            if (FLookupPartX(*app, &part, bit, i) == mdPartAvailAvailable && FLabPartFits(part.hs, ihul))
                rg.push_back({part.hs, std::string(part.pcom().szName())});
        }
    }
    return rg;
}

LABEXPERIMENT DefaultLabExperiment() {
    LABEXPERIMENT experiment;
    experiment.rgSide[0].szName = "Fleet A";
    experiment.rgSide[1].szName = "Fleet B";
    for (auto &side : experiment.rgSide) {
        auto design = NewLabDesign(ihuldefDestroyer);
        const auto &hul = LphuldefFromId(design.ihul)->hul;
        for (std::int16_t i = 0; i < hul.chs; i++) {
            auto parts = RgLabParts(side, design.ihul, i);
            std::erase_if(parts, [](const auto &part) {
                return !(part.hs.grhst & (hstEngine | hstWeapon | hstArmor | hstShield));
            });
            if (!parts.empty()) {
                design.rghs[i] = parts.front().hs;
                for (const auto &part : parts) {
                    if ((part.hs.grhst == hstBeam && part.hs.iItem == ibeamColloidalPhaser) ||
                        (part.hs.grhst == hstEngine && part.hs.iItem == iengineDaddyLongLegs7))
                        design.rghs[i] = part.hs;
                }
                design.rghs[i].cItem = hul.rghs[i].cItem;
            }
        }
        side.rgDesign.push_back(design);
    }
    return experiment;
}

LABRESULT ValidateLabExperiment(const LABEXPERIMENT &experiment) {
    LABRESULT result;
    result.experiment = experiment;
    PART part{};
    result.szError = CheckLabSetup(experiment);
    if (!result.szError.empty()) return result;
    if (experiment.rgSide.size() < 2) { result.szError = "Add at least two players to run a battle."; return result; }
    if (experiment.rgSide[0].iTeam != 0 && std::ranges::all_of(experiment.rgSide, [&](const auto &side) {
        return side.iTeam == experiment.rgSide[0].iTeam;
    })) { result.szError = "All players are allied. Choose at least two opposing teams."; return result; }
    result.cPlayers = static_cast<std::int16_t>(experiment.rgSide.size());
    auto app = std::make_unique<APPSESSION>();
    for (std::int16_t iplr = 0; iplr < result.cPlayers; iplr++) {
        const auto &side = experiment.rgSide[iplr];
        const auto fail = [&](std::string sz) {
            result.szError = "Side " + std::to_string(iplr + 1) + ": " + sz;
            return result;
        };
        if (!FLabSideValid(side)) return fail("invalid race, technology (0–26), or budget.");
        if (side.rgDesign.empty() || side.rgDesign.size() > 16) return fail("use 1–16 designs.");
        if (side.mdTactic > mdTacticMaxDamage || side.mdTarget1 > mdTargetFreighters || side.mdTarget2 > mdTargetFreighters)
            return fail("invalid battle orders.");
        InitLabPlayer(*app, side, iplr);
        result.rgplr[iplr] = app->state.rgplr[iplr];
        for (std::size_t ish = 0; ish < side.rgDesign.size(); ish++) {
            const auto &design = side.rgDesign[ish];
            if (design.ihul < 0 || design.ihul >= ihuldefOrbitalFort || design.cShips < 1 || design.cShips > 1000)
                return fail("invalid hull or ship count (1–1000 per design).");
            if (design.szName.empty() || design.szName.size() > 31 || design.szName.find('\0') != std::string::npos || !FUtf8Valid(design.szName))
                return fail("design names must be valid UTF-8, 1–31 bytes.");
            if (FLookupPartX(*app, &part, hstHull, design.ihul) != mdPartAvailAvailable)
                return fail(design.szName + ": hull unavailable at these restrictions.");
            auto &shdef = result.rgshdef[iplr][ish];
            const auto &hul = LphuldefFromId(design.ihul)->hul;
            if (design.ibmp < -1 || (design.ibmp >= 0 && (design.ibmp & ~3) != (hul.ibmp & ~3)))
                return fail(design.szName + ": invalid hull image.");
            shdef.hul = hul;
            if (design.ibmp >= 0) shdef.hul.ibmp = design.ibmp;
            shdef.hul.ihuldef = static_cast<HulDef>(design.ihul);
            shdef.det = detAll;
            shdef.ishdef = static_cast<std::uint16_t>(ish);
            CchCopyUtf8(std::span{shdef.hul.szClass}, design.szName);
            for (std::int16_t i = 0; i < 16; i++) {
                const auto hs = design.rghs[i];
                shdef.hul.rghs[i] = hs;
                if (i < hul.chs && hul.rghs[i].grhst == hstEngine && hs.cItem != hul.rghs[i].cItem)
                    return fail(design.szName + ": fill every engine slot.");
                if (hs.cItem == 0) continue;
                if (i >= hul.chs || hs.cItem > hul.rghs[i].cItem || !(hs.grhst & hul.rghs[i].grhst) || !FLabPartFits(hs, design.ihul))
                    return fail(design.szName + ": component does not fit its slot.");
                part.hs = hs;
                if (FLookupPart(*app, &part) != mdPartAvailAvailable)
                    return fail(design.szName + ": component unavailable at these restrictions.");
            }
            UpdateShdefCost(*app, &shdef);
            result.rgResources[iplr] += static_cast<std::int32_t>(shdef.hul.resCost) * design.cShips;
        }
        if (side.cResourcesMax != 0 && result.rgResources[iplr] > side.cResourcesMax)
            return fail("fleet exceeds the resource budget (" + std::to_string(result.rgResources[iplr]) + ").");
    }
    result.szError = CheckLabBattleCapacity(experiment);
    return result;
}

std::string CheckLabBattleCapacity(const LABEXPERIMENT &experiment) {
    std::int32_t cTokens = 0, cWeaponSlots = 0, cBeamSlots = 0, cShips = 0;
    std::int64_t cTorpShots = 0, cbReplay;
    const auto szError = CheckLabSetup(experiment);
    if (!szError.empty()) return szError;
    for (const auto &side : experiment.rgSide) for (const auto &design : side.rgDesign) {
        cTokens++;
        cShips += design.cShips;
        for (const auto hs : design.rghs) {
            if (hs.cItem == 0) continue;
            if (hs.grhst & hstWeapon) cWeaponSlots++;
            if (hs.grhst == hstBeam) cBeamSlots++;
            if (hs.grhst == hstTorp) cTorpShots += static_cast<std::int64_t>(hs.cItem) * design.cShips;
        }
    }
    if (cShips > 4000) return "Use at most 4000 ships across all players.";
    // The original recorder has a fixed 0xffc8-byte buffer. Beams visit each
    // target at most once per slot. Torpedoes can revisit a surviving target
    // and record both collateral shield damage and direct damage per salvo;
    // each such salvo consumes at least one projectile.
    cbReplay = 14 + cTokens * 29 + 16 * (3 * cTokens * 6 + cWeaponSlots * 6 +
        8 * cBeamSlots * cTokens + 16 * cTorpShots) + 2;
    if (cbReplay > 60000)
        return "This battle could exceed the replay limit. Reduce designs, weapon slots or torpedo/missile ships.";
    return {};
}

namespace {
struct LABCONTROLLERCONTEXT { const LABEXPERIMENT &experiment; LABRESULT &result; std::array<LabProgramState, 256> rgState{}; };
bool FDecideLab(void *lpContext, const BATTLEOBSERVATION &observation, BATTLEORDERS &orders) {
    auto &context = *static_cast<LABCONTROLLERCONTEXT *>(lpContext);
    const auto &side = context.experiment.rgSide[observation.iplr];
    const auto &design = side.rgDesign[observation.ishdef];
    const auto &program = design.program ? *design.program : side.program;
    if (program.rgRule.empty()) return false;
    const auto pctShips = static_cast<std::int16_t>(100 * observation.cShips / design.cShips);
    const auto pctShields = static_cast<std::int16_t>(observation.dpShieldInitial == 0 ? 0 :
        std::clamp<std::int64_t>(100LL * observation.dpShield / observation.dpShieldInitial, 0, 100));
    auto &state = context.rgState[observation.iplr * 16 + observation.ishdef];
    const auto before = state.szState.empty() && !program.rgState.empty() ? program.rgState.front() : state.szState;
    LabObservation values{observation.iRound, pctShips, pctShields, observation.enemyRange, observation.weaponReach};
    const auto iRule = StepLabProgram(program, values, state);
    if (iRule >= 0) orders = program.rgRule[iRule].orders;
    if (observation.fRetreating) orders.mdTactic = mdTacticDisengage;
    context.result.rgDecision.push_back({observation.iRound, observation.iplr, observation.ishdef, iRule,
        pctShips, pctShields, design.program.has_value(), observation.fRetreating, orders,
        observation.enemyRange, observation.weaponReach, values.stateRounds, before, state.szState});
    return iRule >= 0;
}
}

LABRESULT RunLabExperiment(const LABEXPERIMENT &experiment) {
    LABRESULT result = ValidateLabExperiment(experiment);
    std::array<FLEET, 16> rgfl{};
    std::array<FLEET *, 16> rglpfl{};
    std::array<BTLPLAN, 16> rgplan{};
    std::array<TOK, 256> rgtok{};
    std::array<std::uint16_t, 256> rgCargo{};
    std::array<std::uint16_t, 16> rgAttack{};
    if (!result.szError.empty()) return result;
    auto app = std::make_unique<APPSESSION>();
    LABCONTROLLERCONTEXT controllerContext{experiment, result};
    const BATTLECONTROLLER controller{&controllerContext, FDecideLab};
    COMPATCALLBACKCONTEXTSCOPE context(app.get());
    StarsRecoveryScope recovery;
    try {
        InitGameStuff(*app);
        Randomize(*app, experiment.dwSeed);
        Randomize2(*app, experiment.dwSeed);
        app->state.game.cPlayer = result.cPlayers;
        app->state.cFleet = result.cPlayers;
        app->state.rglpfl = rglpfl.data();
        app->state.vrgtok = rgtok.data();
        app->state.vlpwtCargo = rgCargo.data();
        for (std::int16_t i = 0; i < result.cPlayers; i++) {
            InitLabPlayer(*app, experiment.rgSide[i], i);
            app->state.rglpshdef[i] = result.rgshdef[i].data();
            rgplan[i].mdTactic = experiment.rgSide[i].mdTactic;
            rgplan[i].mdTarget1 = experiment.rgSide[i].mdTarget1;
            rgplan[i].mdTarget2 = experiment.rgSide[i].mdTarget2;
            rgplan[i].iplrAttack = iplrAttackEveryone;
            app->state.rglpbtlplan[i] = &rgplan[i];
            rgfl[i].SetIplr(i);
            rgfl[i].SetIfl(1);
            rgfl[i].iPlayer = i;
            rgfl[i].idPlanet = idPlanetDeepSpace;
            rgfl[i].pt = {100, 100};
            rgfl[i].fInclude = 1;
            rgfl[i].det = detAll;
            rglpfl[i] = &rgfl[i];
            rgfl[i].lpflNext = &rgfl[(i + 1) % result.cPlayers];
            for (std::size_t j = 0; j < experiment.rgSide[i].rgDesign.size(); j++)
                rgfl[i].rgcsh[j] = experiment.rgSide[i].rgDesign[j].cShips;
            for (std::int16_t j = 0; j < result.cPlayers; j++)
                if (i != j && (experiment.rgSide[i].iTeam == 0 || experiment.rgSide[i].iTeam != experiment.rgSide[j].iTeam))
                    rgAttack[i] |= static_cast<std::uint16_t>(1u << j);
        }
        app->state.idPlayer = iplrNone;
        if (FDoCoolBattle(*app, &rgfl[0], result.cPlayers, rgAttack, static_cast<std::uint16_t>((1u << result.cPlayers) - 1), 0, &controller) != 1) {
            result.szError = "The battle engine could not record this battle.";
            return result;
        }
        result.rgbReplay.assign(app->state.lpbBattleLog, app->state.lpbBattleCur);
        result.rgbReplay.push_back(0xff);
        result.rgbReplay.push_back(0xff);
        for (const auto &tok : std::span(rgtok).first(app->state.vctok))
            result.rgcSurvived[tok.iplr][tok.ishdef] = tok.csh;
    } catch (const StarsError &) {
        result.szError = "Battle simulation failed; the fleet setup was preserved.";
        result.rgbReplay.clear();
    }
    return result;
}
