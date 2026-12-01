#include <algorithm>
#include <array>
#include <charconv>
#include <cctype>
#include <cstdint>
#include <iomanip>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
import stars.battlelab;

namespace {
constexpr std::array<std::string_view, 6> rgTactic{"disengage", "disengage-if-challenged", "minimize-damage", "maximize-net-damage", "maximize-ratio", "maximize-damage"};
constexpr std::array<std::string_view, 8> rgTarget{"none", "any", "starbase", "armed", "bombers-freighters", "unarmed", "fuel-transports", "freighters"};
constexpr std::array<std::string_view, 8> rgSignal{"always", "round", "ships-percent", "shields-percent", "enemy-range", "weapon-reach", "enemy-in-range", "state-rounds"};
template <std::size_t N> int IWord(const std::array<std::string_view, N> &rg, std::string_view sz) {
    const auto it = std::ranges::find(rg, sz);
    return it == rg.end() ? -1 : static_cast<int>(it - rg.begin());
}
bool FStateName(std::string_view name) {
    return !name.empty() && name.size() <= 24 && name[0] >= 'a' && name[0] <= 'z' &&
        std::ranges::all_of(name, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}
std::string CheckCondition(const LabCondition &c, int depth, int &count) {
    if (depth > 8 || ++count > 64) return "Conditions allow at most 8 levels and 64 nodes per rule.";
    if (c.logic > LabLogic::negate || c.mdSignal > LABSIGNAL::stateRounds || c.mdCompare > LABCOMPARE::greaterEqual) return "Invalid condition or comparison.";
    if (c.logic == LabLogic::atom) {
        if (!c.children.empty()) return "A signal cannot have child conditions.";
        const int max = c.mdSignal == LABSIGNAL::round ? 16 : c.mdSignal == LABSIGNAL::enemyInRange ? 1 :
            c.mdSignal == LABSIGNAL::enemyRange || c.mdSignal == LABSIGNAL::weaponReach ? 15 : c.mdSignal == LABSIGNAL::stateRounds ? 15 : 100;
        if (c.nValue < (c.mdSignal == LABSIGNAL::round ? 1 : 0) || c.nValue > max) return "Condition threshold outside its signal's range.";
        if (c.mdSignal == LABSIGNAL::always && (c.nValue != 0 || c.mdCompare != LABCOMPARE::lessEqual)) return "Always has no threshold.";
    } else {
        if (c.children.size() != (c.logic == LabLogic::negate ? 1u : 2u) || c.mdSignal != LABSIGNAL::always || c.nValue != 0 || c.mdCompare != LABCOMPARE::lessEqual)
            return "Invalid Boolean expression shape.";
        for (const auto &child : c.children) if (auto error = CheckCondition(child, depth + 1, count); !error.empty()) return error;
    }
    return {};
}
std::string ConditionText(const LabCondition &c) {
    if (c.logic == LabLogic::negate) return "not (" + ConditionText(c.children[0]) + ")";
    if (c.logic != LabLogic::atom) return "(" + ConditionText(c.children[0]) + (c.logic == LabLogic::all ? " and " : " or ") + ConditionText(c.children[1]) + ")";
    auto text = std::string(rgSignal[static_cast<int>(c.mdSignal)]);
    if (c.mdSignal != LABSIGNAL::always) text += std::string(c.mdCompare == LABCOMPARE::lessEqual ? " <= " : " >= ") + std::to_string(c.nValue);
    return text;
}
std::string ProgramText(const LABPROGRAM &p) {
    std::string text;
    for (const auto &state : p.rgState) text += "state " + state + "\n";
    for (const auto &r : p.rgRule) {
        if (!r.szState.empty()) text += "in " + r.szState + " ";
        text += "when " + ConditionText(r.condition) + " then " + std::string(rgTactic[r.orders.mdTactic]) + " target " +
            std::string(rgTarget[r.orders.mdTarget1]) + " fallback " + std::string(rgTarget[r.orders.mdTarget2]);
        if (!r.szNextState.empty()) text += " goto " + r.szNextState;
        text += "\n";
    }
    return text;
}
std::vector<std::string> Words(std::string_view text) {
    std::vector<std::string> words;
    for (std::size_t i = 0; i < text.size();) {
        if (std::isspace(static_cast<unsigned char>(text[i]))) { i++; continue; }
        if (text[i] == '(' || text[i] == ')') { words.emplace_back(1, text[i++]); continue; }
        const auto start = i;
        while (i < text.size() && !std::isspace(static_cast<unsigned char>(text[i])) && text[i] != '(' && text[i] != ')') i++;
        words.emplace_back(text.substr(start, i - start));
    }
    return words;
}
struct ConditionParser {
    const std::vector<std::string> &words;
    std::size_t i = 0;
    int nodes = 0;
    std::string Take() { if (i == words.size()) throw std::invalid_argument("Incomplete condition or rule."); return words[i++]; }
    bool Eat(std::string_view word) { if (i < words.size() && words[i] == word) { i++; return true; } return false; }
    void Expect(std::string_view word) { if (!Eat(word)) throw std::invalid_argument("Expected " + std::string(word) + "."); }
    LabCondition Node(LabLogic logic, LabCondition a, std::optional<LabCondition> b = std::nullopt) {
        if (++nodes > 64) throw std::invalid_argument("Too many condition nodes.");
        LabCondition c; c.logic = logic; c.children.push_back(std::move(a)); if (b) c.children.push_back(std::move(*b)); return c;
    }
    LabCondition Parse(int precedence = 0, int depth = 1) {
        if (depth > 32) throw std::invalid_argument("Too many nested parentheses.");
        if (precedence < 2) {
            auto c = Parse(precedence + 1, depth);
            while (Eat(precedence == 0 ? "or" : "and")) c = Node(precedence == 0 ? LabLogic::any : LabLogic::all, std::move(c), Parse(precedence + 1, depth));
            return c;
        }
        if (Eat("not")) return Node(LabLogic::negate, Parse(2, depth + 1));
        if (Eat("(")) { auto c = Parse(0, depth + 1); Expect(")"); return c; }
        if (++nodes > 64) throw std::invalid_argument("Too many condition nodes.");
        LabCondition c; const int signal = IWord(rgSignal, Take());
        if (signal < 0) throw std::invalid_argument("Unknown condition signal.");
        c.mdSignal = static_cast<LABSIGNAL>(signal);
        if (c.mdSignal != LABSIGNAL::always) {
            const auto compare = Take(); if (compare != "<=" && compare != ">=") throw std::invalid_argument("Use <= or >=.");
            c.mdCompare = compare == "<=" ? LABCOMPARE::lessEqual : LABCOMPARE::greaterEqual;
            const auto number = Take(); int n = 0; const auto parsed = std::from_chars(number.data(), number.data() + number.size(), n);
            if (parsed.ec != std::errc{} || parsed.ptr != number.data() + number.size() || n < 0 || n > 100) throw std::invalid_argument("Invalid condition threshold.");
            c.nValue = static_cast<std::int16_t>(n);
        }
        return c;
    }
};
bool Evaluate(const LabCondition &c, const LabObservation &o) {
    if (c.logic == LabLogic::negate) return !Evaluate(c.children[0], o);
    if (c.logic == LabLogic::all) return Evaluate(c.children[0], o) && Evaluate(c.children[1], o);
    if (c.logic == LabLogic::any) return Evaluate(c.children[0], o) || Evaluate(c.children[1], o);
    int value = 0;
    switch (c.mdSignal) {
    case LABSIGNAL::always: return true;
    case LABSIGNAL::round: value = o.iRound; break;
    case LABSIGNAL::shipsPercent: value = o.pctShips; break;
    case LABSIGNAL::shieldsPercent: value = o.pctShields; break;
    case LABSIGNAL::enemyRange: if (o.enemyRange < 0) return false; value = o.enemyRange; break;
    case LABSIGNAL::weaponReach: value = o.weaponReach; break;
    case LABSIGNAL::enemyInRange: value = o.enemyRange >= 0 && o.weaponReach > 0 && o.enemyRange <= o.weaponReach; break;
    case LABSIGNAL::stateRounds: value = o.stateRounds; break;
    }
    return c.mdCompare == LABCOMPARE::lessEqual ? value <= c.nValue : value >= c.nValue;
}
}
std::string CheckLabProgram(const LABPROGRAM &p) {
    if (p.rgRule.size() > 32 || p.rgState.size() > 16) return "Use at most 32 rules and 16 states.";
    std::set<std::string> states;
    for (const auto &state : p.rgState) if (!FStateName(state) || !states.insert(state).second) return "State names must be unique, start with a–z and contain at most 24 letters, digits or hyphens.";
    for (std::size_t i = 0; i < p.rgRule.size(); i++) {
        const auto &r = p.rgRule[i]; int count = 0;
        if (auto error = CheckCondition(r.condition, 1, count); !error.empty()) return "Rule " + std::to_string(i + 1) + ": " + error;
        if (r.orders.mdTactic > mdTacticMaxDamage || r.orders.mdTarget1 > mdTargetFreighters || r.orders.mdTarget2 > mdTargetFreighters) return "Invalid action.";
        if ((!r.szState.empty() && !states.contains(r.szState)) || (!r.szNextState.empty() && !states.contains(r.szNextState))) return "Rule references an undeclared state.";
        for (std::size_t j = 0; j < i; j++) if (p.rgRule[j].condition.logic == LabLogic::atom && p.rgRule[j].condition.mdSignal == LABSIGNAL::always &&
            (p.rgRule[j].szState.empty() || p.rgRule[j].szState == r.szState)) return "An earlier always rule makes this rule unreachable.";
    }
    if (ProgramText(p).size() > 8192) return "Program exceeds 8192 bytes.";
    return {};
}
std::string TextFromLabCondition(const LabCondition &c) { int count = 0; return CheckCondition(c, 1, count).empty() ? ConditionText(c) : std::string{}; }
std::optional<LabCondition> LabConditionFromText(std::string_view text, std::string &error) {
    error.clear();
    try {
        if (text.size() > 4096) throw std::invalid_argument("Condition text is too long.");
        const auto words = Words(text); ConditionParser parser{words}; auto c = parser.Parse();
        if (parser.i != words.size()) throw std::invalid_argument("Unexpected condition text.");
        int count = 0; error = CheckCondition(c, 1, count); if (!error.empty()) return std::nullopt;
        return c;
    } catch (const std::exception &e) { error = e.what(); return std::nullopt; }
}
bool FLabCondition(const LabCondition &c, const LabObservation &o) { int count = 0; return CheckCondition(c, 1, count).empty() && Evaluate(c, o); }
std::string TextFromLabProgram(const LABPROGRAM &p) { return CheckLabProgram(p).empty() ? ProgramText(p) : std::string{}; }
std::optional<LABPROGRAM> LabProgramFromText(std::string_view text, std::string &error) {
    LABPROGRAM p; int lineNumber = 0; std::string line; error.clear();
    try {
        if (text.size() > 8192) throw std::invalid_argument("Program exceeds 8192 bytes.");
        std::istringstream lines{std::string(text)};
        while (std::getline(lines, line)) {
            lineNumber++; if (auto comment = line.find('#'); comment != std::string::npos) line.resize(comment);
            const auto words = Words(line); if (words.empty()) continue;
            ConditionParser parser{words};
            if (parser.Eat("state")) {
                if (!p.rgRule.empty()) throw std::invalid_argument("Declare states before rules.");
                p.rgState.push_back(parser.Take());
            } else {
                LABRULE rule;
                if (parser.Eat("in")) rule.szState = parser.Take();
                parser.Expect("when"); rule.condition = parser.Parse(); parser.Expect("then");
                const auto tactic = IWord(rgTactic, parser.Take()); parser.Expect("target"); const auto target = IWord(rgTarget, parser.Take());
                parser.Expect("fallback"); const auto fallback = IWord(rgTarget, parser.Take());
                if (tactic < 0 || target < 0 || fallback < 0) throw std::invalid_argument("Unknown tactic or target category.");
                rule.orders = {static_cast<BattleTactic>(tactic), static_cast<MdTarget>(target), static_cast<MdTarget>(fallback)};
                if (parser.Eat("goto")) rule.szNextState = parser.Take();
                p.rgRule.push_back(std::move(rule));
            }
            if (parser.i != words.size()) throw std::invalid_argument("Unexpected trailing text.");
            error = CheckLabProgram(p); if (!error.empty()) throw std::invalid_argument(error);
        }
        return p;
    } catch (const std::exception &e) { error = "Line " + std::to_string(lineNumber) + ": " + e.what(); return std::nullopt; }
}
std::int16_t StepLabProgram(const LABPROGRAM &p, LabObservation &o, LabProgramState &state) {
    if (!CheckLabProgram(p).empty()) return -1;
    if (state.szState.empty() && !p.rgState.empty()) { state.szState = p.rgState.front(); state.iEnteredRound = 1; }
    o.stateRounds = static_cast<std::int16_t>(std::clamp<int>(o.iRound - state.iEnteredRound, 0, 15));
    for (std::size_t i = 0; i < p.rgRule.size(); i++) {
        const auto &r = p.rgRule[i];
        if ((!r.szState.empty() && r.szState != state.szState) || !Evaluate(r.condition, o)) continue;
        if (!r.szNextState.empty()) { state.szState = r.szNextState; state.iEnteredRound = o.iRound; }
        return static_cast<std::int16_t>(i);
    }
    return -1;
}
std::int16_t IMatchLabRule(const LABPROGRAM &p, std::int16_t round, std::int16_t ships, std::int16_t shields) {
    LabObservation o{round, ships, shields}; LabProgramState state;
    return StepLabProgram(p, o, state);
}

LABRESULT RunNextLabTrial(LABBATCH &batch) {
    LABRESULT result;
    if (!batch.szError.empty()) { result.szError = batch.szError; return result; }
    if (batch.rgTrial.size() >= static_cast<std::size_t>(batch.experiment.cTrials)) {
        result.szError = "Batch already complete."; return result;
    }
    result.szError = CheckLabSetup(batch.experiment);
    if (!result.szError.empty()) { batch.szError = result.szError; return result; }
    auto experiment = batch.experiment;
    experiment.dwSeed += static_cast<std::uint32_t>(batch.rgTrial.size()) * experiment.dwSeedStep;
    // The schedule was validated against the original first seed. A single run
    // needs no additional schedule extending beyond its selected seed.
    experiment.cTrials = 1;
    result = RunLabExperiment(experiment);
    if (!result.szError.empty()) { batch.szError = result.szError; return result; }
    LABTRIAL trial; trial.dwSeed = experiment.dwSeed;
    for (std::size_t i = 0; i < experiment.rgSide.size(); i++) for (std::size_t j = 0; j < experiment.rgSide[i].rgDesign.size(); j++) {
        trial.rgShips[i] += result.rgcSurvived[i][j];
        trial.rgResourcesLost[i] += (experiment.rgSide[i].rgDesign[j].cShips - result.rgcSurvived[i][j]) * result.rgshdef[i][j].hul.resCost;
    }
    batch.rgTrial.push_back(trial);
    return result;
}
std::string SummarizeLabBatch(const LABBATCH &batch) {
    std::ostringstream sz;
    sz << batch.experiment.szName << " — first seed " << batch.experiment.dwSeed << ", step " << batch.experiment.dwSeedStep << "\n";
    sz << batch.rgTrial.size() << " / " << batch.experiment.cTrials << " trials completed. Survivors include withdrawn ships.\n";
    if (batch.rgTrial.empty()) return sz.str();
    for (std::size_t i = 0; i < batch.experiment.rgSide.size(); i++) {
        int low = 4000, high = 0;
        std::int64_t total = 0, lost = 0;
        for (const auto &trial : batch.rgTrial) {
            low = std::min(low, int(trial.rgShips[i])); high = std::max(high, int(trial.rgShips[i]));
            total += trial.rgShips[i]; lost += trial.rgResourcesLost[i];
        }
        sz << batch.experiment.rgSide[i].szName << ": survivors " << low << "–" << high << ", mean " << std::fixed << std::setprecision(1)
           << double(total) / batch.rgTrial.size() << "; mean resources lost " << double(lost) / batch.rgTrial.size() << "\n";
    }
    return sz.str();
}
