#ifndef STARS_BATTLELAB_H
#define STARS_BATTLELAB_H
#include "common.h"
#include "battle.h"
#ifndef STARS_MODULE_INTERFACE
#include <array>
#include <optional>
#include <string_view>
#include <string>
#include <vector>
#endif

enum class LABSIGNAL : std::uint8_t { always, round, shipsPercent, shieldsPercent, enemyRange, weaponReach, enemyInRange, stateRounds };
enum class LABCOMPARE : std::uint8_t { lessEqual, greaterEqual };
enum class LabLogic : std::uint8_t { atom, all, any, negate };
struct LabCondition {
    LABSIGNAL mdSignal = LABSIGNAL::always;
    LABCOMPARE mdCompare = LABCOMPARE::lessEqual;
    std::int16_t nValue = 0;
    LabLogic logic = LabLogic::atom;
    std::vector<LabCondition> children{};
    bool operator==(const LabCondition &) const = default;
};
struct LABRULE {
    LabCondition condition;
    BATTLEORDERS orders;
    std::string szState, szNextState;
    bool operator==(const LABRULE &) const = default;
};
struct LABPROGRAM {
    std::vector<LABRULE> rgRule;
    std::vector<std::string> rgState{}; // first is the initial state; empty means stateless
    bool operator==(const LABPROGRAM &) const = default;
};
struct LabObservation {
    std::int16_t iRound = 1, pctShips = 100, pctShields = 100;
    std::int16_t enemyRange = -1, weaponReach = 0, stateRounds = 0;
};
struct LabProgramState {
    std::string szState;
    std::int16_t iEnteredRound = 1;
};
std::string CheckLabProgram(const LABPROGRAM &program);
std::string TextFromLabCondition(const LabCondition &condition);
std::optional<LabCondition> LabConditionFromText(std::string_view sz, std::string &szError);
bool FLabCondition(const LabCondition &condition, const LabObservation &observation);
std::string TextFromLabProgram(const LABPROGRAM &program);
std::optional<LABPROGRAM> LabProgramFromText(std::string_view sz, std::string &szError);
std::int16_t IMatchLabRule(const LABPROGRAM &program, std::int16_t iRound, std::int16_t pctShips, std::int16_t pctShields);
std::int16_t StepLabProgram(const LABPROGRAM &program, LabObservation &observation, LabProgramState &state);

struct LABDESIGN {
    std::string szName;
    std::int16_t ihul = 0;
    std::int16_t ibmp = -1;
    std::array<HS, 16> rghs{};
    std::int16_t cShips = 10;
    std::optional<LABPROGRAM> program; // absent inherits fleet; present empty uses ordinary orders
};

struct LABSIDE {
    std::string szName = "Player";
    std::int16_t iTeam = 0; // zero means independent; equal nonzero teams are allied
    std::int16_t iRace = 0;
    std::array<std::int8_t, 6> rgTech{10, 10, 10, 10, 10, 10};
    std::int32_t cResourcesMax = 0;
    BattleTactic mdTactic = mdTacticMaxDamageRatio;
    MdTarget mdTarget1 = mdTargetArmedShips;
    MdTarget mdTarget2 = mdTargetAny;
    std::vector<LABDESIGN> rgDesign;
    LABPROGRAM program;
};

struct LABEXPERIMENT {
    std::string szName = "Untitled battle";
    std::vector<LABSIDE> rgSide{2};
    std::uint32_t dwSeed = 12345;
    std::int16_t cTrials = 10;
    std::uint32_t dwSeedStep = 1;
};

struct LABPART {
    HS hs{};
    std::string szName;
};

struct LABDECISION {
    std::int16_t iRound, iplr, ishdef, iRule, pctShips, pctShields;
    bool fDesignOverride, fRetreating;
    BATTLEORDERS orders;
    std::int16_t enemyRange = -1, weaponReach = 0, stateRounds = 0;
    std::string szState, szNextState;
    bool operator==(const LABDECISION &) const = default;
};
struct LABRESULT {
    std::string szError;
    LABEXPERIMENT experiment;
    std::int16_t cPlayers = 0;
    std::array<std::array<SHDEF, 16>, 16> rgshdef{};
    std::array<PLAYER, 16> rgplr{};
    std::array<std::array<std::int16_t, 16>, 16> rgcSurvived{};
    std::array<std::int32_t, 16> rgResources{};
    std::vector<std::uint8_t> rgbReplay;
    std::vector<LABDECISION> rgDecision;
};

struct LABTRIAL {
    std::uint32_t dwSeed = 0;
    std::array<std::int32_t, 16> rgShips{}, rgResourcesLost{};
    bool operator==(const LABTRIAL &) const = default;
};
struct LABBATCH {
    LABEXPERIMENT experiment; // immutable input snapshot, including programs and seed schedule
    std::vector<LABTRIAL> rgTrial;
    std::string szError;
};
LABRESULT RunNextLabTrial(LABBATCH &batch);
std::string SummarizeLabBatch(const LABBATCH &batch);

enum class LABFLEETSTYLE : std::uint8_t { balanced, beams, missiles, durable, fast };
enum class LABHULLMIX : std::uint8_t { mixed, light, heavy };
struct LABGENOPTIONS {
    LABFLEETSTYLE mdStyle = LABFLEETSTYLE::balanced;
    LABHULLMIX mdHulls = LABHULLMIX::mixed;
    std::int16_t cShips = 30; // Target, reduced when budget/recorder limits require it.
    bool fEconomy = false;
    std::uint32_t dwSeed = 12345;
};
struct LABGENERATED {
    std::vector<LABDESIGN> rgDesign;
    std::int32_t cResources = 0;
    std::int16_t cShips = 0;
    std::string szError, szNote;
};
// Both functions leave the experiment untouched. Capacity admits unfinished
// fleets; full combat validation also checks availability, engines and enemies.
std::string CheckLabBattleCapacity(const LABEXPERIMENT &experiment);
LABGENERATED GenerateLabFleet(const LABEXPERIMENT &experiment, std::int16_t iPlayer, const LABGENOPTIONS &options);

struct NamedLabProgram {
    std::string szName;
    LABPROGRAM program;
};
struct LabComparison {
    std::string szName = "Untitled comparison", szEngine;
    LABEXPERIMENT experiment;
    std::int16_t iPlayer = 0, iDesign = -1; // -1 replaces the fleet program; design overrides remain
    std::array<NamedLabProgram, 2> rgProgram;
    std::array<std::vector<LABTRIAL>, 2> rgTrial;
    std::string szError;
};
std::string LabEngineIdentity();
std::string CheckLabComparison(const LabComparison &comparison);
LABEXPERIMENT LabComparisonExperiment(const LabComparison &comparison, int iVariant, std::uint32_t dwSeed);
bool RunNextLabComparison(LabComparison &comparison);
std::string SummarizeLabComparison(const LabComparison &comparison);

struct LABLIBRARY {
    std::vector<LABDESIGN> rgDesign;
    std::vector<LABEXPERIMENT> rgSetup;
    std::vector<NamedLabProgram> rgProgram{};
    std::vector<LabComparison> rgComparison{};
};

std::string CheckLabSetup(const LABEXPERIMENT &experiment);
std::optional<std::string> JsonFromLabLibrary(const LABLIBRARY &library, std::string &szError);
std::optional<LABLIBRARY> LabLibraryFromJson(std::string_view sz, std::string &szError);
std::optional<LABLIBRARY> ReadLabLibrary(std::string_view szPath, std::string &szError);
bool FSaveLabLibrary(std::string_view szPath, const LABLIBRARY &library, std::string &szError);

LABEXPERIMENT DefaultLabExperiment();
LABDESIGN NewLabDesign(std::int16_t ihul);
std::vector<LABPART> RgLabHulls(const LABSIDE &side);
std::vector<LABPART> RgLabParts(const LABSIDE &side, std::int16_t ihul, std::int16_t ihs);
LABRESULT ValidateLabExperiment(const LABEXPERIMENT &experiment);
LABRESULT RunLabExperiment(const LABEXPERIMENT &experiment);
#endif
