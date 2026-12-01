#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <optional>
#include <variant>
#include <map>
import stars.battlelab;
#ifndef STARS_UI_SDL
std::int16_t IdAlertBox(std::string_view sz, std::int16_t) {
    std::fprintf(stderr, "Unexpected host alert: %.*s\n", static_cast<int>(sz.size()), sz.data());
    return 1;
}
#endif

static void Check(bool f, const char *psz) {
    if (!f) { std::fprintf(stderr, "%s\n", psz); std::exit(1); }
}

static std::string FleetJson(const LABEXPERIMENT &experiment) {
    LABLIBRARY library; library.rgSetup = {experiment};
    std::string error;
    auto json = JsonFromLabLibrary(library, error); Check(json.has_value(), error.c_str()); return *json;
}
static void TestGeneration() {
    auto base = DefaultLabExperiment();
    const auto original = FleetJson(base);
    LABGENOPTIONS options;
    auto first = GenerateLabFleet(base, 0, options);
    Check(first.szError.empty() && !first.rgDesign.empty(), first.szError.c_str());
    Check(FleetJson(base) == original, "generation mutated its input");
    auto generated = base; generated.rgSide[0].rgDesign = first.rgDesign;
    auto repeated = base; repeated.rgSide[0].rgDesign = GenerateLabFleet(base, 0, options).rgDesign;
    Check(FleetJson(generated) == FleetJson(repeated), "generation seed not repeatable");
    options.dwSeed++;
    repeated.rgSide[0].rgDesign = GenerateLabFleet(base, 0, options).rgDesign;
    Check(FleetJson(generated) != FleetJson(repeated), "variation did not change the fleet");
    Check(RunLabExperiment(generated).szError.empty(), "generated fleet cannot fight");
    for (int tech : {0, 10, 26}) for (std::int16_t race = 0; race < 6; race++) for (int style = 0; style < 5; style++) {
        auto experiment = base;
        experiment.rgSide[0].rgTech.fill(static_cast<std::int8_t>(tech));
        experiment.rgSide[0].iRace = race;
        options = {}; options.cShips = 10; options.mdStyle = static_cast<LABFLEETSTYLE>(style); options.fEconomy = (race & 1) != 0;
        const auto fleet = GenerateLabFleet(experiment, 0, options);
        if (!fleet.szError.empty()) {
            Check(tech == 0 && fleet.rgDesign.empty(), fleet.szError.c_str()); continue;
        }
        experiment.rgSide[0].rgDesign = fleet.rgDesign;
        const auto checked = ValidateLabExperiment(experiment);
        if (!checked.szError.empty()) std::fprintf(stderr, "Generation tech=%d race=%d style=%d: %s\n", tech, race, style, checked.szError.c_str());
        Check(checked.szError.empty(), "generated illegal design");
        Check(checked.rgResources[0] == fleet.cResources && fleet.cShips > 0 && fleet.cShips <= options.cShips, "generated totals differ from production costs");
        // Fight the generated fleet against a separately generated opponent.
        // Each design's survivor count is bounded by the ships actually deployed.
        LABGENOPTIONS opposing = options;
        opposing.mdStyle = static_cast<LABFLEETSTYLE>((style + 2) % 5);
        opposing.dwSeed += 97;
        experiment.rgSide[1].rgTech.fill(static_cast<std::int8_t>(tech));
        const auto opponent = GenerateLabFleet(experiment, 1, opposing);
        if (opponent.szError.empty()) {
            experiment.rgSide[1].rgDesign = opponent.rgDesign;
            const auto battle = RunLabExperiment(experiment);
            Check(battle.szError.empty() && !battle.rgbReplay.empty(), "generated opponents did not produce a battle");
            for (int side = 0; side < 2; ++side) {
                const auto &designs = experiment.rgSide[side].rgDesign;
                for (std::size_t i = 0; i < designs.size(); ++i) {
                    const int left = battle.rgcSurvived[side][i];
                    Check(left >= 0 && left <= designs[i].cShips, "battle created ships or returned a negative survivor count");
                }
            }
            const auto replay = RunLabExperiment(experiment);
            Check(replay.rgbReplay == battle.rgbReplay && replay.rgcSurvived == battle.rgcSurvived,
                  "repeating the generated matchup changed its replay or survivors");
        }
        for (const auto &design : fleet.rgDesign) {
            Check(std::ranges::any_of(design.rghs, [](HS hs) { return hs.cItem != 0 && (hs.grhst & hstWeapon); }), "generated unarmed ship");
            if (style == 1) Check(std::ranges::none_of(design.rghs, [](HS hs) { return hs.cItem != 0 && hs.grhst == hstTorp; }), "beam style includes missiles");
            if (style == 2) Check(std::ranges::any_of(design.rghs, [](HS hs) { return hs.cItem != 0 && hs.grhst == hstTorp; }), "missile style lacks missiles");
        }
    }
    options = {}; options.cShips = 100;
    for (const auto mix : {LABHULLMIX::light, LABHULLMIX::heavy}) {
        options.mdHulls = mix;
        auto fleet = GenerateLabFleet(base, 0, options); Check(fleet.szError.empty(), fleet.szError.c_str());
        for (const auto &d : fleet.rgDesign) Check((LphuldefFromId(d.ihul)->hul.wtEmpty <= 60) == (mix == LABHULLMIX::light), "hull mix ignored");
    }
    options = {}; options.cShips = 100; options.fEconomy = true;
    auto budgeted = base; budgeted.rgSide[0].cResourcesMax = 500;
    auto fleet = GenerateLabFleet(budgeted, 0, options);
    Check(fleet.szError.empty() && fleet.cResources <= 500 && fleet.cShips < 100 && !fleet.szNote.empty(), "budget not enforced/explained");
    budgeted.rgSide[0].cResourcesMax = 1;
    Check(!GenerateLabFleet(budgeted, 0, options).szError.empty(), "impossible budget accepted");
    options.mdStyle = LABFLEETSTYLE::missiles; options.fEconomy = false;
    auto missiles = base; missiles.rgSide[0].rgTech.fill(26);
    fleet = GenerateLabFleet(missiles, 0, options);
    Check(fleet.szError.empty(), fleet.szError.c_str());
    missiles.rgSide[0].rgDesign = fleet.rgDesign;
    Check(CheckLabBattleCapacity(missiles).empty(), "generator overflowed replay recorder");
    options = {}; options.cShips = 100;
    auto crowded = base;
    crowded.rgSide[1].rgDesign[0].cShips = 1000;
    crowded.rgSide[1].rgDesign.resize(4, crowded.rgSide[1].rgDesign[0]);
    Check(!GenerateLabFleet(crowded, 0, options).szError.empty(), "generator ignored opponents' ship counts");
    crowded.rgSide[1].rgDesign[0].cShips = 999;
    fleet = GenerateLabFleet(crowded, 0, options);
    Check(fleet.szError.empty() && fleet.cShips == 1, "generator missed last available ship capacity");
    Check(!GenerateLabFleet(base, -1, options).szError.empty(), "invalid generation player accepted");
    options.mdStyle = static_cast<LABFLEETSTYLE>(255);
    Check(!GenerateLabFleet(base, 0, options).szError.empty(), "invalid generation style accepted");
    options = {}; options.cShips = 0;
    Check(!GenerateLabFleet(base, 0, options).szError.empty(), "empty generation target accepted");
    auto draft = base; draft.rgSide.resize(1); draft.rgSide[0].rgDesign.clear();
    Check(GenerateLabFleet(draft, 0, {}).szError.empty(), "cannot generate while setting up first player");
    Check(FleetJson(base) == original, "generation modified source settings");
}

static LABPROGRAM Program(std::string_view text) {
    std::string error; auto program = LabProgramFromText(text, error);
    Check(program.has_value(), error.c_str()); return *program;
}
static void TestProgramsAndBatches() {
    auto experiment = DefaultLabExperiment();
    const auto source = FleetJson(experiment);
    const auto baseline = RunLabExperiment(experiment);
    const auto program = Program("# Withdrawal and fallback\nwhen ships-percent <= 50 then disengage target armed fallback any\nwhen round >= 6 then maximize-damage target unarmed fallback any\nwhen always then maximize-ratio target armed fallback any\n");
    Check(Program(TextFromLabProgram(program)) == program, "program text round trip changed semantics");
    Check(IMatchLabRule(program, 1, 100, 100) == 2 && IMatchLabRule(program, 6, 100, 100) == 1 &&
        IMatchLabRule(program, 6, 50, 100) == 0 && IMatchLabRule(program, 5, 51, 0) == 2, "rule order or boundary is wrong");
    const auto shields = Program("when shields-percent <= 25 then minimize-damage target any fallback any\n");
    Check(IMatchLabRule(shields, 1, 100, 25) == 0 && IMatchLabRule(shields, 1, 100, 26) == -1, "shield threshold wrong");
    std::string error;
    for (const auto *bad : {"when round >= 0 then disengage target any fallback any", "when round >= 17 then disengage target any fallback any",
        "when ships-percent <= 101 then disengage target any fallback any", "when always then explode target any fallback any",
        "when always then disengage target enemy-secret fallback any", "when round == 1 then disengage target any fallback any",
        "when always then disengage target any fallback any trailing", "when always then disengage target any fallback any\nwhen always then disengage target any fallback any"})
        Check(!LabProgramFromText(bad, error) && !error.empty(), "malformed program accepted");
    Check(!LabProgramFromText(std::string(8193, ' '), error), "unbounded program accepted");
    LABPROGRAM excessive; excessive.rgRule.assign(33, shields.rgRule[0]); Check(!CheckLabProgram(excessive).empty(), "unbounded rules accepted");
    auto invalid = shields; invalid.rgRule[0].condition.mdSignal = static_cast<LABSIGNAL>(255); Check(!CheckLabProgram(invalid).empty(), "invalid signal accepted");
    experiment.rgSide[0].program = Program("when always then maximize-ratio target armed fallback any\n");
    auto result = RunLabExperiment(experiment);
    Check(result.szError.empty() && result.rgbReplay == baseline.rgbReplay && !result.rgDecision.empty(), "ordinary orders program changes combat");
    Check(result.rgDecision.front().iRound == 1 && result.rgDecision.front().pctShips == 100 && result.rgDecision.front().iRule == 0, "wrong round-start observation");
    experiment.rgSide[0].program = Program("when round >= 2 then disengage target armed fallback any\n");
    result = RunLabExperiment(experiment);
    Check(result.szError.empty() && result.rgbReplay != baseline.rgbReplay, "program did not affect battle");
    Check(result.rgbReplay == RunLabExperiment(experiment).rgbReplay && result.rgDecision == RunLabExperiment(experiment).rgDecision, "program or trace not deterministic");
    Check(result.rgDecision.front().iRule == -1 && std::ranges::any_of(result.rgDecision, [](const auto &d) { return d.iRound == 2 && d.iRule == 0; }), "round transition not observed");
    experiment.rgSide[0].rgDesign[0].program = LABPROGRAM{};
    result = RunLabExperiment(experiment);
    Check(result.rgbReplay == baseline.rgbReplay && result.rgDecision.empty(), "empty design override did not disable inherited rules");
    experiment.rgSide[0].rgDesign[0].program = shields;
    result = RunLabExperiment(experiment);
    Check(!result.rgDecision.empty() && result.rgDecision[0].fDesignOverride, "design override not evaluated");
    experiment.rgSide[0].rgDesign[0].program.reset();
    experiment.rgSide[0].program = Program("when round <= 1 then disengage target armed fallback any\nwhen always then maximize-damage target any fallback any\n");
    result = RunLabExperiment(experiment);
    Check(std::ranges::any_of(result.rgDecision, [](const auto &d) { return d.iRound > 1 && d.fRetreating && d.orders.mdTactic == mdTacticDisengage; }), "withdrawal can be cancelled");
    experiment = DefaultLabExperiment(); experiment.rgSide[0].program = program; experiment.rgSide[0].rgDesign[0].program = LABPROGRAM{};
    experiment.rgSide[1].rgDesign[0].program = shields; experiment.cTrials = 3; experiment.dwSeedStep = 7;
    LABLIBRARY library; library.rgSetup = {experiment}; library.rgDesign = experiment.rgSide[1].rgDesign;
    const auto json = JsonFromLabLibrary(library, error); Check(json.has_value(), error.c_str());
    const auto decoded = LabLibraryFromJson(*json, error); Check(decoded.has_value(), error.c_str());
    auto version2 = *SaveValueFromJson(*json);
    version2["version"] = SAVEVALUE(std::int64_t(2));
    std::get<SAVEVALUE::OBJECT>(version2.value).erase("programs"); std::get<SAVEVALUE::OBJECT>(version2.value).erase("comparisons");
    auto old = LabLibraryFromJson(*JsonFromSaveValue(version2), error);
    Check(old && old->rgSetup[0].rgSide[0].program == program && old->rgProgram.empty() && old->rgComparison.empty(), "version-two migration lost programs");
    Check(JsonFromLabLibrary(*decoded, error) == json && decoded->rgSetup[0].rgSide[0].rgDesign[0].program.has_value() &&
        decoded->rgSetup[0].rgSide[0].rgDesign[0].program->rgRule.empty(), "program inheritance lost in storage");
    auto legacy = *SaveValueFromJson(*json);
    legacy["version"] = SAVEVALUE(std::int64_t(1));
    std::get<SAVEVALUE::OBJECT>(legacy.value).erase("programs"); std::get<SAVEVALUE::OBJECT>(legacy.value).erase("comparisons");
    for (auto &d : std::get<SAVEVALUE::ARRAY>(legacy["designs"].value)) std::get<SAVEVALUE::OBJECT>(d.value).erase("program");
    for (auto &e : std::get<SAVEVALUE::ARRAY>(legacy["battles"].value)) {
        auto &obj = std::get<SAVEVALUE::OBJECT>(e.value); obj.erase("trials"); obj.erase("seed_step");
        for (auto &side : std::get<SAVEVALUE::ARRAY>(e["players"].value)) {
            std::get<SAVEVALUE::OBJECT>(side.value).erase("program");
            for (auto &d : std::get<SAVEVALUE::ARRAY>(side["designs"].value)) std::get<SAVEVALUE::OBJECT>(d.value).erase("program");
        }
    }
    const auto migrated = LabLibraryFromJson(*JsonFromSaveValue(legacy), error);
    Check(migrated.has_value() && migrated->rgSetup[0].cTrials == 1 && migrated->rgSetup[0].rgSide[0].program.rgRule.empty() && !migrated->rgDesign[0].program, "version-one library migration failed");
    auto malformed = *SaveValueFromJson(*json);
    std::get<SAVEVALUE::ARRAY>(malformed["designs"].value)[0]["program"] = "bad program";
    Check(!LabLibraryFromJson(*JsonFromSaveValue(malformed), error), "bad persisted program accepted");
    LABBATCH batch{experiment, {}, {}}, repeat{experiment, {}, {}};
    const auto snapshot = FleetJson(batch.experiment);
    for (int i = 0; i < 3; i++) {
        const auto run = RunNextLabTrial(batch); Check(run.szError.empty(), run.szError.c_str());
        const auto again = RunNextLabTrial(repeat); Check(again.rgbReplay == run.rgbReplay, "batch replay not repeatable");
        auto single = experiment; single.dwSeed += i * experiment.dwSeedStep; single.cTrials = 1;
        Check(run.rgbReplay == RunLabExperiment(single).rgbReplay && batch.rgTrial.back().dwSeed == single.dwSeed, "trial does not match its stated seed");
        for (int player = 0; player < 2; player++) {
            Check(batch.rgTrial.back().rgShips[player] == run.rgcSurvived[player][0], "batch survivor summary wrong");
            Check(batch.rgTrial.back().rgResourcesLost[player] == (10 - run.rgcSurvived[player][0]) * run.rgshdef[player][0].hul.resCost, "resource loss summary wrong");
        }
    }
    Check(batch.rgTrial == repeat.rgTrial && FleetJson(batch.experiment) == snapshot, "batch mutated its snapshot");
    Check(!RunNextLabTrial(batch).szError.empty() && batch.rgTrial.size() == 3, "completed batch accepted extra trial");
    Check(SummarizeLabBatch(batch).find("3 / 3") != std::string::npos, "missing completed count");
    batch = LABBATCH{experiment, {}, {}}; batch.experiment.dwSeed = 2147483647;
    Check(!RunNextLabTrial(batch).szError.empty() && batch.rgTrial.empty(), "seed schedule overflow accepted");
    batch = LABBATCH{experiment, {}, {}}; batch.experiment.cTrials = 1; batch.experiment.dwSeedStep = 2147483648u;
    Check(!RunNextLabTrial(batch).szError.empty() && !JsonFromLabLibrary(LABLIBRARY{{}, {batch.experiment}}, error), "unreadable seed step accepted");
    batch = LABBATCH{experiment, {}, {}}; batch.experiment.cTrials = 0;
    Check(!RunNextLabTrial(batch).szError.empty(), "invalid batch count accepted");
    Check(FleetJson(DefaultLabExperiment()) == source && RunLabExperiment(DefaultLabExperiment()).rgbReplay == baseline.rgbReplay, "experiment leaked state into later battle");
}

static void TestCompoundStatePrograms() {
    std::string error;
    const auto condition = [&](const char *text) { auto c = LabConditionFromText(text, error); Check(c.has_value(), error.c_str()); return *c; };
    LabObservation o{1, 100, 100, -1, 3, 0};
    auto c = condition("round >= 2 and ships-percent <= 50 or not enemy-range <= 3");
    Check(FLabCondition(c, o), "AND/OR/NOT precedence or absent enemy semantics wrong");
    o.enemyRange = 3;
    Check(!FLabCondition(c, o), "range boundary or NOT is wrong");
    o.iRound = 2; o.pctShips = 50;
    Check(FLabCondition(c, o), "compound boundary is wrong");
    Check(!FLabCondition(condition("round >= 2 and (ships-percent <= 49 or shields-percent <= 99)"), o), "parentheses ignored");
    Check(FLabCondition(condition("enemy-in-range >= 1 and weapon-reach >= 3"), o), "weapon reach observation wrong");
    o.weaponReach = 0;
    Check(!FLabCondition(condition("enemy-in-range >= 1"), o), "unarmed ship has enemy in reach");
    Check(LabConditionFromText(TextFromLabCondition(c), error) == c, "condition round trip changed meaning");
    c = condition("not not not not not not not always");
    Check(LabConditionFromText(TextFromLabCondition(c), error) == c, "maximum-depth canonical condition is unreadable");
    for (const auto *bad : {"not not not not not not not not always", "always and", "(always", "enemy-range <= 16", "enemy-in-range >= 2", "state-rounds >= 16"})
        Check(!LabConditionFromText(bad, error), "invalid compound condition accepted");
    const auto program = Program("state approach\nstate engage\nstate withdraw\nin approach when enemy-in-range >= 1 then maximize-damage target armed fallback any goto engage\nin engage when state-rounds >= 2 and not shields-percent >= 100 then disengage target any fallback any goto withdraw\nin withdraw when always then disengage target any fallback any\n");
    Check(Program(TextFromLabProgram(program)) == program, "state program round trip failed");
    LabProgramState state, other;
    o = {1, 100, 100, 3, 3, 0};
    Check(StepLabProgram(program, o, state) == 0 && state.szState == "engage" && o.stateRounds == 0, "initial state or transition wrong");
    o.iRound = 2; o.pctShields = 50;
    Check(StepLabProgram(program, o, state) == -1 && state.szState == "engage" && o.stateRounds == 1, "timer advanced early or no-match changed state");
    o.iRound = 3;
    Check(StepLabProgram(program, o, state) == 1 && state.szState == "withdraw" && o.stateRounds == 2, "guarded transition or timer wrong");
    o.iRound = 4;
    Check(StepLabProgram(program, o, state) == 2 && o.stateRounds == 1, "transition chained or timer not reset");
    o.iRound = 1; o.enemyRange = -1;
    Check(StepLabProgram(program, o, other) == -1 && other.szState == "approach", "groups share mutable state");
    auto self = Program("state hold\nin hold when always then maximize-damage target any fallback any goto hold");
    state = {}; o.iRound = 3;
    Check(StepLabProgram(self, o, state) == 0 && state.iEnteredRound == 3, "self-transition did not reset timer");
    o.iRound = 4; StepLabProgram(self, o, state); Check(o.stateRounds == 1, "self-transition timer wrong");
    const auto competing = Program("state a\nstate b\nstate c\nin a when round >= 1 then maximize-damage target any fallback any goto b\nin a when ships-percent <= 100 then disengage target any fallback any goto c\nin b when always then disengage target any fallback any goto c");
    state = {}; o.iRound = 1;
    Check(StepLabProgram(competing, o, state) == 0 && state.szState == "b", "competing transitions lost priority or chained in one round");
    o.iRound = 100;
    Check(StepLabProgram(competing, o, state) == 2 && o.stateRounds == 15, "state timer is not bounded");
    for (const auto *bad : {"state hold\nstate hold", "state Bad", "when always then disengage target any fallback any goto missing", "state hold\nin missing when always then disengage target any fallback any", "state hold\nin hold when always then disengage target any fallback any\nin hold when round >= 2 then disengage target any fallback any"})
        Check(!LabProgramFromText(bad, error), "invalid state declaration or rule accepted");
    auto experiment = DefaultLabExperiment(); experiment.rgSide[0].program = program; experiment.rgSide[1].program = program;
    const auto first = RunLabExperiment(experiment), again = RunLabExperiment(experiment);
    Check(first.szError.empty() && first.rgbReplay == again.rgbReplay && first.rgDecision == again.rgDecision, "state persists between trials");
    Check(!first.rgDecision.empty() && first.rgDecision.front().szState == "approach" && first.rgDecision.front().stateRounds == 0, "initial state absent from trace");
    for (const auto &d : first.rgDecision) {
        Check(d.enemyRange >= -1 && d.enemyRange <= 9 && d.weaponReach >= 0 && d.weaponReach <= 15, "combat observations outside bounds");
        if (d.iRound == 1) Check(d.szState == "approach" && d.stateRounds == 0, "combat groups shared initial state");
    }
    experiment.rgSide[0].program.rgRule.clear();
    Check(first.experiment.rgSide[0].program == program, "result explanation aliases later edits");
    LABLIBRARY library; library.rgProgram.push_back({"State machine", program}); library.rgSetup.push_back(first.experiment);
    auto json = JsonFromLabLibrary(library, error); Check(json.has_value(), error.c_str());
    auto read = LabLibraryFromJson(*json, error);
    Check(read && read->rgProgram[0].program == program && read->rgSetup[0].rgSide[0].program == program, "state or compound conditions lost in storage");
}

static void TestComparisons() {
    LabComparison c; c.szEngine = LabEngineIdentity(); c.experiment = DefaultLabExperiment(); c.experiment.cTrials = 2;
    c.rgProgram = {NamedLabProgram{"A", Program("when always then maximize-ratio target armed fallback any")}, NamedLabProgram{"B", Program("when always then maximize-ratio target armed fallback any")}};
    Check(RunNextLabComparison(c) && c.rgTrial[0].size() == 1 && c.rgTrial[1].empty(), "comparison did not retain incomplete A");
    Check(SummarizeLabComparison(c).find("0 / 2 complete pairs; 1 incomplete") != std::string::npos, "partial pair counted in statistics");
    LABLIBRARY library; library.rgProgram.assign(c.rgProgram.begin(), c.rgProgram.end()); library.rgComparison.push_back(c);
    std::string error; auto json = JsonFromLabLibrary(library, error); Check(json.has_value(), error.c_str());
    auto loaded = LabLibraryFromJson(*json, error); Check(loaded.has_value(), error.c_str());
    c = loaded->rgComparison[0];
    for (int i = 0; i < 3; i++) Check(RunNextLabComparison(c), c.szError.c_str());
    Check(c.rgTrial[0] == c.rgTrial[1], "A/A comparison differs");
    const auto original = FleetJson(c.experiment);
    auto e = LabComparisonExperiment(c, 1, c.rgTrial[1][1].dwSeed);
    const auto run = RunLabExperiment(e);
    Check(run.szError.empty() && c.rgTrial[1][1].rgShips[0] == run.rgcSurvived[0][0], "paired result differs from individual replay");
    c.iDesign = 0; e = LabComparisonExperiment(c, 1, c.experiment.dwSeed);
    Check(e.rgSide[0].rgDesign[0].program == c.rgProgram[1].program && FleetJson(c.experiment) == original, "assignment mutated input snapshot");
    library.rgComparison[0] = c; json = JsonFromLabLibrary(library, error); loaded = LabLibraryFromJson(*json, error);
    Check(loaded && JsonFromLabLibrary(*loaded, error) == json, "comparison report round trip failed");
    loaded->rgProgram[0].program.rgRule.clear(); Check(!loaded->rgComparison[0].rgProgram[0].program.rgRule.empty(), "library entry changed saved comparison");
    auto statistics = c;
    statistics.rgTrial[0][0].rgShips[0] = 9; statistics.rgTrial[0][1].rgShips[0] = 7;
    statistics.rgTrial[1][0].rgShips[0] = 6; statistics.rgTrial[1][1].rgShips[0] = 9;
    statistics.rgTrial[0][0].rgResourcesLost[0] = 100; statistics.rgTrial[0][1].rgResourcesLost[0] = 200;
    statistics.rgTrial[1][0].rgResourcesLost[0] = 200; statistics.rgTrial[1][1].rgResourcesLost[0] = 100;
    const auto summary = SummarizeLabComparison(statistics);
    Check(summary.find("survivor difference -3..2, mean -0.50; loss difference -100..100, mean 0.00") != std::string::npos, "paired sign, spread or mean is wrong");
    c.experiment.cTrials = 3; c.szEngine = "older-engine"; const auto trials = c.rgTrial;
    Check(!RunNextLabComparison(c) && c.rgTrial == trials && c.szError.find("Engine build differs") != std::string::npos, "mismatched engine ran saved comparison");
    c.szEngine = LabEngineIdentity(); c.rgTrial[0][0].dwSeed++;
    Check(!CheckLabComparison(c).empty(), "corrupt report seed accepted");
    library.rgProgram.push_back(library.rgProgram[0]); Check(!JsonFromLabLibrary(library, error), "duplicate named programs accepted");
}

static std::vector<std::uint8_t> TestBattles(const LABEXPERIMENT &experiment) {
    auto result = RunLabExperiment(experiment);
    Check(result.szError.empty(), result.szError.c_str());
    Check(result.rgbReplay.size() > 14 + 2 * 29 + 2, "battle has no events");
    Check(result.rgbReplay == RunLabExperiment(experiment).rgbReplay, "same seed is not repeatable");
    Check(experiment.rgSide[0].rgDesign[0].cShips == 10, "simulation mutated input");
    Check(result.rgcSurvived[0][0] + result.rgcSurvived[1][0] < 20, "armed fleets caused no losses");
    auto rgbOriginal = result.rgbReplay;
    auto alternate = experiment;
    alternate.rgSide[0].rgDesign[0].ibmp = (alternate.rgSide[0].rgDesign[0].ibmp & ~3) | 3;
    result = RunLabExperiment(alternate);
    Check(result.szError.empty() && result.rgshdef[0][0].hul.ibmp == alternate.rgSide[0].rgDesign[0].ibmp, "designer image lost in simulation");
    Check(result.rgcSurvived[0][0] == RunLabExperiment(experiment).rgcSurvived[0][0], "image changed combat results");
    alternate.rgSide[0].rgDesign[0].ibmp = 32000;
    Check(!RunLabExperiment(alternate).szError.empty(), "invalid hull image accepted");
    auto mixed = experiment;
    for (auto &side : mixed.rgSide) {
        side.rgDesign.push_back(side.rgDesign.front());
        side.rgDesign[1].szName = "Second design";
        side.rgDesign[1].cShips = 7;
    }
    result = RunLabExperiment(mixed);
    Check(result.szError.empty() && result.rgbReplay.size() > 14 + 4 * 29, "multiple designs failed");
    Check(result.rgbReplay == RunLabExperiment(mixed).rgbReplay, "multiple designs not repeatable");
    mixed = experiment;
    for (auto &side : mixed.rgSide)
        for (auto &hs : side.rgDesign[0].rghs)
            if (hs.grhst == hstBeam) hs = {hstTorp, itorpAlphaTorpedo, hs.cItem};
    result = RunLabExperiment(mixed);
    Check(result.szError.empty() && !result.rgbReplay.empty(), "torpedo simulation failed");
    for (auto &side : mixed.rgSide) side.rgDesign[0].cShips = 1000;
    Check(ValidateLabExperiment(mixed).szError.find("replay limit") != std::string::npos, "unsafe torpedo recorder size accepted");
    for (std::int16_t i = 0; i < 6; i++) {
        mixed = experiment;
        mixed.rgSide[0].iRace = i;
        result = RunLabExperiment(mixed);
        Check(result.szError.empty(), "race preset simulation failed");
    }
    return rgbOriginal;
}

static void TestValidationAndWithdrawal(const LABEXPERIMENT &experiment, const std::vector<std::uint8_t> &rgbOriginal) {
    auto invalid = experiment;
    invalid.rgSide[0].cResourcesMax = 1;
    Check(!RunLabExperiment(invalid).szError.empty(), "budget accepted");
    invalid = experiment;
    invalid.rgSide[0].rgTech.fill(0);
    Check(!RunLabExperiment(invalid).szError.empty(), "unavailable hull accepted");
    invalid = experiment;
    invalid.rgSide[0].rgDesign[0].rghs[0].cItem = 0;
    Check(!RunLabExperiment(invalid).szError.empty(), "missing engines accepted");
    invalid = experiment;
    invalid.rgSide[0].rgDesign[0].rghs[15] = {hstBeam, 0, 1};
    Check(!RunLabExperiment(invalid).szError.empty(), "nonexistent slot accepted");
    invalid = experiment;
    invalid.rgSide[0].rgDesign[0].rghs[0] = {hstBeam, ibeamLaser, 1};
    Check(!RunLabExperiment(invalid).szError.empty(), "wrong slot type accepted");
    invalid = experiment;
    invalid.rgSide[0].rgDesign[0].rghs[0].cItem = 255;
    Check(!RunLabExperiment(invalid).szError.empty(), "slot over capacity accepted");
    invalid = experiment;
    invalid.rgSide[0].rgDesign[0].szName = std::string(32, 'x');
    Check(!RunLabExperiment(invalid).szError.empty(), "oversize name accepted");
    invalid.rgSide[0].rgDesign[0].szName = std::string(30, 'x') + "é";
    Check(!RunLabExperiment(invalid).szError.empty(), "name limit counted characters instead of bytes");
    invalid.rgSide[0].rgDesign[0].szName = std::string(29, 'x') + "é";
    Check(RunLabExperiment(invalid).szError.empty(), "valid boundary UTF-8 name rejected");
    invalid = experiment;
    invalid.rgSide[0].rgDesign[0].cShips = 0;
    Check(!RunLabExperiment(invalid).szError.empty(), "zero fleet accepted");
    invalid = experiment;
    invalid.rgSide[0].iRace = 6;
    Check(!RunLabExperiment(invalid).szError.empty(), "invalid preset accepted");
    Check(RgLabHulls(invalid.rgSide[0]).empty(), "invalid preset enumerated");
    Check(RgLabParts(experiment.rgSide[0], -1, 0).empty(), "invalid hull enumerated");
    invalid = experiment;
    invalid.rgSide[0].mdTactic = static_cast<BattleTactic>(6);
    Check(!RunLabExperiment(invalid).szError.empty(), "invalid tactic accepted");
    invalid = experiment;
    invalid.rgSide[1].mdTarget2 = static_cast<MdTarget>(8);
    Check(!RunLabExperiment(invalid).szError.empty(), "invalid target accepted");
    invalid = experiment;
    for (auto &side : invalid.rgSide) side.rgDesign.resize(16, side.rgDesign.front());
    Check(ValidateLabExperiment(invalid).szError.find("replay limit") != std::string::npos, "unsafe recorder size accepted");
    invalid = experiment;
    for (auto &side : invalid.rgSide) {
        side.rgDesign[0].cShips = 1000;
        side.rgDesign.resize(3, side.rgDesign.front());
    }
    Check(ValidateLabExperiment(invalid).szError.find("4000") != std::string::npos, "total ship limit accepted");
    for (auto &side : invalid.rgSide) side.rgDesign.pop_back();
    Check(ValidateLabExperiment(invalid).szError.empty(), "total ship boundary rejected");
    invalid = experiment;
    invalid.rgSide[0].mdTactic = mdTacticDisengage;
    invalid.rgSide[1].mdTactic = mdTacticDisengage;
    const auto result = RunLabExperiment(invalid);
    Check(result.szError.empty() && !result.rgbReplay.empty(), "withdrawal failed");
    Check(result.rgcSurvived[0][0] == 10 && result.rgcSurvived[1][0] == 10, "withdrawn ships counted as casualties");
    Check(RunLabExperiment(experiment).rgbReplay == rgbOriginal, "another experiment polluted RNG");
}

static void TestMultiplayer(const LABEXPERIMENT &experiment) {
    // Each player owns their designs and results; team membership only changes
    // the attack mask. A third unarmed opponent lets allies remain in combat
    // without disguising friendly fire behind an early disengagement.
    auto multi = experiment;
    multi.rgSide.push_back(multi.rgSide[0]);
    multi.rgSide[2].szName = "Player 3";
    auto result = RunLabExperiment(multi);
    Check(result.szError.empty() && result.cPlayers == 3, "three-player battle failed");
    Check(result.rgbReplay == RunLabExperiment(multi).rgbReplay, "three-player result is not repeatable");
    multi.rgSide[0].iTeam = multi.rgSide[1].iTeam = 1;
    for (auto &hs : multi.rgSide[2].rgDesign[0].rghs) if (hs.grhst & hstWeapon) hs = {};
    result = RunLabExperiment(multi);
    Check(result.szError.empty(), result.szError.c_str());
    Check(result.rgcSurvived[0][0] == 10 && result.rgcSurvived[1][0] == 10, "allied players fired on one another");
    Check(result.rgcSurvived[2][0] < 10, "allied players did not attack their opponent");
    multi.rgSide[2].iTeam = 1;
    Check(!RunLabExperiment(multi).szError.empty(), "battle with no hostile players accepted");
    multi.rgSide.assign(16, experiment.rgSide[0]);
    for (auto &side : multi.rgSide) {
        side.mdTactic = mdTacticDisengage;
        for (auto &hs : side.rgDesign[0].rghs) if (hs.grhst & hstWeapon) hs = {};
    }
    result = RunLabExperiment(multi);
    Check(result.szError.empty() && result.cPlayers == 16, "sixteen-player battle failed");
    for (int i = 0; i < 16; i++) Check(result.rgcSurvived[i][0] == 10, "player results were lost");
    multi.rgSide.push_back(multi.rgSide[0]);
    Check(!RunLabExperiment(multi).szError.empty(), "seventeen players accepted");
    multi.rgSide.clear();
    Check(!RunLabExperiment(multi).szError.empty(), "empty player list accepted");
}

static void TestLibrary(const LABEXPERIMENT &experiment) {
    LABLIBRARY library;
    library.rgDesign = experiment.rgSide[0].rgDesign;
    library.rgDesign[0].szName = "Étoile \\\"test\\\"";
    library.rgSetup = {experiment};
    library.rgSetup[0].szName = "Three players";
    library.rgSetup[0].rgSide.push_back(experiment.rgSide[0]);
    library.rgSetup[0].rgSide[2].szName = "Troisième";
    library.rgSetup[0].rgSide[2].iTeam = 16;
    library.rgSetup[0].dwSeed = 2147483647; library.rgSetup[0].cTrials = 1;
    library.rgSetup[0].rgSide[2].cResourcesMax = 100000000;
    auto draft = experiment;
    draft.szName = "Unfinished"; draft.rgSide.resize(1); draft.rgSide[0].rgDesign = {NewLabDesign(ihuldefScout)};
    library.rgSetup.push_back(draft);
    draft.szName = "Empty fleet"; draft.rgSide[0].rgDesign.clear(); library.rgSetup.push_back(draft);
    std::string error;
    const auto json = JsonFromLabLibrary(library, error);
    Check(json.has_value(), error.c_str());
    auto loaded = LabLibraryFromJson(*json, error);
    Check(loaded.has_value(), error.c_str());
    Check(JsonFromLabLibrary(*loaded, error) == json, "library round trip changed fields");
    Check(!RunLabExperiment(loaded->rgSetup[1]).szError.empty(), "saved draft unexpectedly became runnable");
    loaded->rgSetup[0].rgSide[0].rgDesign[0].cShips = 1;
    Check(library.rgSetup[0].rgSide[0].rgDesign[0].cShips == 10 && loaded->rgDesign[0].cShips == 10, "library copies share mutable state");
    auto reject = [&](const std::string &text) { Check(!LabLibraryFromJson(text, error) && !error.empty(), "malformed library accepted"); };
    reject("{}"); reject(*json + "garbage"); reject("{\"format\":1,\"format\":2}");
    auto root = *SaveValueFromJson(*json);
    root["version"] = SAVEVALUE(std::int64_t(4)); reject(*JsonFromSaveValue(root));
    root = *SaveValueFromJson(*json); root["extra"] = SAVEVALUE(true); reject(*JsonFromSaveValue(root));
    auto badLibrary = library;
    badLibrary.rgDesign.push_back(badLibrary.rgDesign[0]);
    Check(!JsonFromLabLibrary(badLibrary, error), "duplicate library names accepted");
    badLibrary = library; badLibrary.rgSetup[0].rgSide[0].iTeam = -1;
    Check(!JsonFromLabLibrary(badLibrary, error), "negative team accepted");
    badLibrary = library; badLibrary.rgSetup[0].dwSeed = 2147483648u;
    Check(!JsonFromLabLibrary(badLibrary, error), "unreadable seed serialized");
    badLibrary = library; badLibrary.rgDesign[0].rghs[0] = {hstEngine, 255, 1};
    Check(!JsonFromLabLibrary(badLibrary, error), "unknown part serialized");
    badLibrary = library; badLibrary.rgDesign[0].szName = "bad\nname";
    Check(!JsonFromLabLibrary(badLibrary, error), "control characters accepted in name");
    const auto temp = SzFilesystemTempDir(); Check(temp.has_value(), "cannot create library test folder");
    const auto path = *temp + "/library.json";
    Check(FSaveLabLibrary(path, library, error), error.c_str());
    loaded = ReadLabLibrary(path, error); Check(loaded.has_value(), error.c_str());
    Check(JsonFromLabLibrary(*loaded, error) == json, "file round trip changed library");
    Check(!FSaveLabLibrary(path, badLibrary, error), "invalid library replaced valid file");
    loaded = ReadLabLibrary(path, error);
    Check(loaded && JsonFromLabLibrary(*loaded, error) == json, "failed save damaged previous library");
    Check(!FSaveLabLibrary(*temp + "/missing/library.json", library, error), "save to missing directory succeeded");
    Check(!FSaveLabLibrary(*temp, library, error), "save replaced directory");
    Check(IRemoveNativePath(path, false) == 0 && IRemoveNativePath(*temp, true) == 0, "library test cleanup failed");
}

int main() {
    // Keep independent LABRESULT temporaries out of each other's stack frames.
    TestGeneration();
    TestProgramsAndBatches();
    TestCompoundStatePrograms();
    TestComparisons();
    const auto experiment = DefaultLabExperiment();
    const auto rgbOriginal = TestBattles(experiment);
    TestValidationAndWithdrawal(experiment, rgbOriginal);
    TestMultiplayer(experiment);
    TestLibrary(experiment);
    std::puts("Battle workbench multiplayer and library contracts passed");
}
