#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <string>
#include <vector>
import stars.battlelab;

namespace {
struct LABCANDIDATE {
    LABDESIGN design;
    std::int32_t cResources;
    std::uint16_t wtHull;
};
std::uint32_t DwNextLab(std::uint32_t &dw) {
    dw = dw * 1664525u + 1013904223u;
    return dw;
}
bool FSamePart(HS a, HS b) { return a.grhst == b.grhst && a.iItem == b.iItem; }

HS PickLabPart(APPSESSION &app, const std::vector<LABPART> &parts, std::uint16_t grTypes,
               const LABGENOPTIONS &options, bool fTorp, std::uint32_t &dw) {
    std::array<HS, 7> rgPreferred{};
    const std::array<AiPartPreference, 7> rgPreference = {
        aiPartEnginePreferGalaxyScoop, aiPartBattleComputer,
        aiPartSpecialThrustDeflectorFuel, aiPartSpecialJammerComputer,
        aiPartSpecialDeflectorCapacitorFuel, aiPartSpecialCapacitorJammerPodComputer,
        aiPartScannerPreferElephant};
    HS best{};
    double scoreBest = 0;
    for (std::size_t i = 0; i < rgPreference.size(); i++)
        if (const auto part = FGetAIPart(app, rgPreference[i])) rgPreferred[i] = part->hs;
    for (const auto &candidate : parts) {
        PART part{};
        double score = 0;
        if (!(candidate.hs.grhst & grTypes)) continue;
        part.hs = candidate.hs;
        if (FLookupPart(app, &part) != mdPartAvailAvailable) continue;
        switch (part.hs.grhst) {
        case hstEngine:
            score = FSamePart(part.hs, rgPreferred[0]) ? 10000 : 100 + 50 * part.hs.iItem;
            break;
        case hstBeam:
            if (!(part.pbeam()->grfAbilities & beamSapper))
                score = part.pbeam()->dp * (part.pbeam()->dRangeMax + 1.0);
            break;
        case hstTorp:
            score = part.ptorp()->dp * (part.ptorp()->dRangeMax + 1.0) * part.ptorp()->dHitChance / 100.0;
            break;
        case hstArmor:
            score = part.parmor()->dp * (options.mdStyle == LABFLEETSTYLE::durable ? 2.0 : 0.75);
            if (options.mdStyle == LABFLEETSTYLE::fast) score /= 1 + part.pcom().cMass();
            break;
        case hstShield: score = part.pshield()->dp * 1.5; break;
        case hstScanner: score = 1 + part.hs.iItem; break;
        case hstSpecialE: case hstSpecialM:
            for (int i = 1; i < 6; i++) if (FSamePart(part.hs, rgPreferred[i])) score = std::max(score, 20.0);
            if (fTorp && FSamePart(part.hs, rgPreferred[1])) score = 100;
            else if (options.mdStyle == LABFLEETSTYLE::fast && FSamePart(part.hs, rgPreferred[2])) score = 100;
            else if (options.mdStyle == LABFLEETSTYLE::durable && FSamePart(part.hs, rgPreferred[3])) score = 100;
            else if (!fTorp && FSamePart(part.hs, rgPreferred[5])) score = 80;
            break;
        default: break;
        }
        if (options.fEconomy) score /= 1.0 + part.pcom().resCost();
        // Small, deterministic variation only among similarly useful parts.
        score *= 0.9 + (DwNextLab(dw) % 21) / 100.0;
        if (score > scoreBest) { scoreBest = score; best = part.hs; }
    }
    return best;
}

std::optional<LABCANDIDATE> MakeLabCandidate(APPSESSION &app, const LABSIDE &side, std::int16_t ihul,
                                           const LABGENOPTIONS &options, bool fTorp, std::uint32_t &dw) {
    auto design = NewLabDesign(ihul);
    const auto &hul = LphuldefFromId(ihul)->hul;
    int cWeapons = 0, cTorps = 0;
    SHDEF ship{};
    for (std::int16_t i = 0; i < hul.chs; i++) {
        const auto parts = RgLabParts(side, ihul, i);
        const auto grSlot = hul.rghs[i].grhst;
        HS hs{};
        if (grSlot & hstEngine) hs = PickLabPart(app, parts, hstEngine, options, fTorp, dw);
        else {
            const bool fWeaponOnly = (grSlot & ~hstWeapon) == 0;
            if ((grSlot & hstWeapon) && (fWeaponOnly || cWeapons < 2)) {
                hs = PickLabPart(app, parts, fTorp ? hstTorp : hstBeam, options, fTorp, dw);
                if (hs.grhst == 0 && fWeaponOnly) hs = PickLabPart(app, parts, hstBeam, options, fTorp, dw);
            }
            if (hs.grhst == 0) hs = PickLabPart(app, parts, hstArmor | hstShield, options, fTorp, dw);
            if (hs.grhst == 0) hs = PickLabPart(app, parts, hstSpecialE | hstSpecialM | hstScanner, options, fTorp, dw);
        }
        if ((grSlot & hstEngine) && hs.grhst == 0) return std::nullopt;
        if (hs.grhst != 0) {
            hs.cItem = hul.rghs[i].cItem;
            design.rghs[i] = hs;
            if (hs.grhst & hstWeapon) cWeapons++;
            if (hs.grhst == hstTorp) cTorps++;
        }
    }
    if (cWeapons == 0 || (fTorp && cTorps == 0)) return std::nullopt;
    const char *prefix = fTorp ? "Missile " : options.mdStyle == LABFLEETSTYLE::durable ? "Guard " :
        options.mdStyle == LABFLEETSTYLE::fast ? "Raider " : "Beam ";
    design.szName = std::string(prefix) + hul.szClass;
    design.szName.resize(CchUtf8Prefix(design.szName, 31));
    design.ibmp = static_cast<std::int16_t>((hul.ibmp & ~3) | (DwNextLab(dw) % 4));
    design.cShips = 1;
    ship.hul = hul;
    ship.hul.ihuldef = static_cast<HulDef>(ihul);
    std::copy(design.rghs.begin(), design.rghs.end(), ship.hul.rghs);
    UpdateShdefCost(app, &ship);
    return LABCANDIDATE{std::move(design), ship.hul.resCost, hul.wtEmpty};
}
}

LABGENERATED GenerateLabFleet(const LABEXPERIMENT &experiment, std::int16_t iPlayer, const LABGENOPTIONS &options) {
    LABGENERATED result;
    std::vector<LABCANDIDATE> rgCandidate, rgChosen;
    std::uint32_t dw = options.dwSeed;
    result.szError = CheckLabSetup(experiment);
    if (!result.szError.empty()) return result;
    if (iPlayer < 0 || iPlayer >= static_cast<int>(experiment.rgSide.size()) || options.cShips < 1 || options.cShips > 1000 ||
        options.mdStyle > LABFLEETSTYLE::fast || options.mdHulls > LABHULLMIX::heavy) {
        result.szError = "Invalid fleet generation options."; return result;
    }
    const auto &side = experiment.rgSide[iPlayer];
    auto app = std::make_unique<APPSESSION>();
    app->state.idPlayer = 0; app->state.rgplr[0] = vrgplrDef[side.iRace];
    std::copy(side.rgTech.begin(), side.rgTech.end(), app->state.rgplr[0].rgTech);
    for (const auto &hull : RgLabHulls(side)) {
        const auto *definition = LphuldefFromId(hull.hs.iItem);
        const auto &hul = definition->hul;
        if (definition->imdCategory != hullCatScout && definition->imdCategory != hullCatWarship &&
            hull.hs.iItem != ihuldefNubian && hull.hs.iItem != ihuldefMiniMorph && hull.hs.iItem != ihuldefMetaMorph) continue;
        if ((options.mdHulls == LABHULLMIX::light && hul.wtEmpty > 60) ||
            (options.mdHulls == LABHULLMIX::heavy && hul.wtEmpty <= 60)) continue;
        for (int role = 0; role < (options.mdStyle == LABFLEETSTYLE::balanced ? 2 : 1); role++) {
            const bool fTorp = options.mdStyle == LABFLEETSTYLE::missiles || role == 1;
            auto candidate = MakeLabCandidate(*app, side, hull.hs.iItem, options, fTorp, dw);
            if (candidate && (side.cResourcesMax == 0 || candidate->cResources <= side.cResourcesMax)) rgCandidate.push_back(std::move(*candidate));
        }
    }
    if (rgCandidate.empty()) {
        result.szError = "No armed design fits these choices and budget. Try mixed/light hulls, beams, economy equipment, or a larger budget.";
        return result;
    }
    std::stable_sort(rgCandidate.begin(), rgCandidate.end(), [](const auto &a, const auto &b) { return a.wtHull < b.wtHull; });
    const int cGroups = std::min({3, int(rgCandidate.size()), int(options.cShips)});
    for (int i = 0; i < cGroups; i++) {
        const auto first = i * rgCandidate.size() / cGroups, last = (i + 1) * rgCandidate.size() / cGroups;
        rgChosen.push_back(rgCandidate[first + DwNextLab(dw) % (last - first)]);
    }
    auto trial = experiment;
    auto &fleet = trial.rgSide[iPlayer].rgDesign;
    fleet.clear();
    const auto budget = side.cResourcesMax == 0 ? std::numeric_limits<std::int32_t>::max() : side.cResourcesMax;
    std::string szLimit;
    // Seed each selected design, then grow counts fairly. Every accepted step
    // fits the real experiment's recorder and ship limits, including opponents.
    std::vector<std::int32_t> rgCost;
    for (const auto &candidate : rgChosen) {
        if (result.cResources + candidate.cResources > budget) { szLimit = "resource budget"; continue; }
        fleet.push_back(candidate.design);
        if (const auto error = CheckLabBattleCapacity(trial); !error.empty()) { fleet.pop_back(); szLimit = "battle/replay limits"; continue; }
        result.cResources += candidate.cResources; result.cShips++; rgCost.push_back(candidate.cResources);
    }
    while (result.cShips < options.cShips && !fleet.empty()) {
        bool fAdded = false;
        for (std::size_t i = 0; i < fleet.size() && result.cShips < options.cShips; i++) {
            if (result.cResources + rgCost[i] > budget) { szLimit = "resource budget"; continue; }
            fleet[i].cShips++;
            if (!CheckLabBattleCapacity(trial).empty()) { fleet[i].cShips--; szLimit = "battle/replay limits"; continue; }
            result.cResources += rgCost[i]; result.cShips++; fAdded = true;
        }
        if (!fAdded) break;
    }
    if (fleet.empty()) { result.szError = "No ships fit the remaining budget or battle/replay capacity."; return result; }
    result.rgDesign = std::move(fleet);
    if (result.cShips < options.cShips) result.szNote = "Reduced from " + std::to_string(options.cShips) + " ships to fit the " + szLimit + ".";
    if (options.mdStyle == LABFLEETSTYLE::balanced && std::ranges::none_of(result.rgDesign, [](const auto &d) {
        return std::ranges::any_of(d.rghs, [](HS hs) { return hs.cItem != 0 && hs.grhst == hstTorp; });
    })) {
        if (!result.szNote.empty()) result.szNote += " ";
        result.szNote += "Beam-only mix: no missile group fitted this preview.";
    }
    return result;
}
