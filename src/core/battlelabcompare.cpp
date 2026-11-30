#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
import stars.battlelab;

std::string LabEngineIdentity() { return STARS_LAB_ENGINE_ID; }

std::string CheckLabComparison(const LabComparison &c) {
    auto error = CheckLabSetup(c.experiment);
    if (!error.empty()) return error;
    if (c.iPlayer < 0 || c.iPlayer >= static_cast<int>(c.experiment.rgSide.size()) || c.iDesign < -1 ||
        c.iDesign >= static_cast<int>(c.experiment.rgSide[c.iPlayer].rgDesign.size())) return "Invalid comparison assignment scope.";
    if (c.szEngine.empty() || c.szEngine.size() > 128) return "Missing or invalid engine identity.";
    for (const auto &p : c.rgProgram) if (auto why = CheckLabProgram(p.program); !why.empty()) return why;
    if (c.rgTrial[1].size() > c.rgTrial[0].size() || c.rgTrial[0].size() > c.rgTrial[1].size() + 1 ||
        c.rgTrial[0].size() > static_cast<std::size_t>(c.experiment.cTrials)) return "Invalid paired trial sequence.";
    for (const auto &trials : c.rgTrial) for (std::size_t i = 0; i < trials.size(); i++) {
        if (trials[i].dwSeed != c.experiment.dwSeed + i * c.experiment.dwSeedStep) return "Trial seed does not match its schedule.";
        for (std::size_t j = 0; j < 16; j++) {
            int initial = 0;
            if (j < c.experiment.rgSide.size()) for (const auto &d : c.experiment.rgSide[j].rgDesign) initial += d.cShips;
            if (trials[i].rgShips[j] < 0 || trials[i].rgShips[j] > initial || trials[i].rgResourcesLost[j] < 0 ||
                (j >= c.experiment.rgSide.size() && trials[i].rgResourcesLost[j] != 0)) return "Invalid trial result.";
        }
    }
    return {};
}
LABEXPERIMENT LabComparisonExperiment(const LabComparison &c, int variant, std::uint32_t seed) {
    auto e = c.experiment;
    auto &side = e.rgSide.at(c.iPlayer);
    if (c.iDesign < 0) side.program = c.rgProgram.at(variant).program;
    else side.rgDesign.at(c.iDesign).program = c.rgProgram.at(variant).program;
    e.dwSeed = seed; e.cTrials = 1;
    return e;
}
bool RunNextLabComparison(LabComparison &c) {
    c.szError = CheckLabComparison(c);
    if (c.szError.empty() && c.szEngine != LabEngineIdentity()) c.szError = "Engine build differs. Saved results remain readable; start a new comparison to run this build.";
    if (!c.szError.empty()) return false;
    const int variant = c.rgTrial[0].size() == c.rgTrial[1].size() ? 0 : 1;
    const auto index = c.rgTrial[variant].size();
    if (index >= static_cast<std::size_t>(c.experiment.cTrials)) { c.szError = "Comparison already complete."; return false; }
    LABBATCH batch{LabComparisonExperiment(c, variant, c.experiment.dwSeed + static_cast<std::uint32_t>(index) * c.experiment.dwSeedStep), {}, {}};
    const auto result = RunNextLabTrial(batch);
    c.szError = result.szError;
    if (!c.szError.empty()) return false;
    c.rgTrial[variant].push_back(batch.rgTrial.front());
    return true;
}
std::string SummarizeLabComparison(const LabComparison &c) {
    std::ostringstream sz;
    const auto pairs = std::min(c.rgTrial[0].size(), c.rgTrial[1].size());
    sz << c.szName << "\nA: " << c.rgProgram[0].szName << " | B: " << c.rgProgram[1].szName
       << "\n";
    if (c.iPlayer >= 0 && c.iPlayer < static_cast<int>(c.experiment.rgSide.size())) {
        const auto &side = c.experiment.rgSide[c.iPlayer];
        sz << "Assignment: " << side.szName;
        if (c.iDesign >= 0 && c.iDesign < static_cast<int>(side.rgDesign.size())) sz << " / design " << side.rgDesign[c.iDesign].szName << " (replaces its override)";
        else sz << " / fleet (" << std::ranges::count_if(side.rgDesign, [](const auto &d) { return d.program.has_value(); }) << " design overrides retained)";
        sz << "\n";
    }
    sz << pairs << " / " << c.experiment.cTrials << " complete pairs; "
       << c.rgTrial[0].size() - pairs << " incomplete (excluded).\n";
    sz << "First seed " << c.experiment.dwSeed << ", step " << c.experiment.dwSeedStep << ". Survivors include withdrawn ships.\n"
       << "Differences are B minus A: more survivors / fewer resources lost is better.\n";
    if (pairs != 0) for (std::size_t player = 0; player < c.experiment.rgSide.size(); player++) {
        int loShips = 4000, hiShips = -4000, loLoss = 2147483647, hiLoss = -2147483647;
        std::int64_t ships = 0, loss = 0;
        for (std::size_t i = 0; i < pairs; i++) {
            const auto ds = c.rgTrial[1][i].rgShips[player] - c.rgTrial[0][i].rgShips[player];
            const auto dl = c.rgTrial[1][i].rgResourcesLost[player] - c.rgTrial[0][i].rgResourcesLost[player];
            ships += ds; loss += dl; loShips = std::min(loShips, int(ds)); hiShips = std::max(hiShips, int(ds));
            loLoss = std::min(loLoss, int(dl)); hiLoss = std::max(hiLoss, int(dl));
        }
        sz << c.experiment.rgSide[player].szName << ": survivor difference " << loShips << ".." << hiShips << ", mean "
           << std::fixed << std::setprecision(2) << double(ships) / pairs << "; loss difference " << loLoss << ".." << hiLoss
           << ", mean " << double(loss) / pairs << "\n";
    }
    for (std::size_t i = 0; i < c.rgTrial[0].size(); i++) {
        sz << "\nSeed " << c.rgTrial[0][i].dwSeed;
        if (i >= pairs) { sz << ": A complete; B pending\n"; continue; }
        for (std::size_t p = 0; p < c.experiment.rgSide.size(); p++)
            sz << "\n  " << c.experiment.rgSide[p].szName << ": survivors A " << c.rgTrial[0][i].rgShips[p] << ", B " << c.rgTrial[1][i].rgShips[p]
               << "; lost resources A " << c.rgTrial[0][i].rgResourcesLost[p] << ", B " << c.rgTrial[1][i].rgResourcesLost[p];
    }
    sz << "\n\nEngine: " << c.szEngine << "\nMatching seeds do not guarantee identical subsequent random events.\n";
    if (c.szEngine != LabEngineIdentity()) sz << "Build mismatch: replay and resume are disabled.\n";
    if (!c.szError.empty()) sz << c.szError << "\n";
    return sz.str();
}
