#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
import stars.battlelab;

namespace {
constexpr std::size_t cbLibraryMax = 32 * 1024 * 1024;
void Require(bool f, const char *psz) { if (!f) throw std::invalid_argument(psz); }
void Name(std::string_view sz, std::size_t cchMax) {
    Require(!sz.empty() && sz.size() <= cchMax && FUtf8Valid(sz) &&
        std::ranges::none_of(sz, [](unsigned char ch) { return ch < 32 || ch == 127; }), "Invalid or overlong name.");
}
void Keys(const SAVEVALUE &v, std::initializer_list<std::string_view> names) {
    const auto &obj = std::get<SAVEVALUE::OBJECT>(v.value);
    Require(obj.size() == names.size(), "Unknown or missing library field.");
    for (auto name : names) static_cast<void>(v.At(name));
}
std::int64_t Number(const SAVEVALUE &v, std::int64_t low, std::int64_t high) {
    const auto n = v.Number();
    Require(n >= low && n <= high, "Library number out of range.");
    return n;
}
const SAVEVALUE::ARRAY &Array(const SAVEVALUE &v, std::size_t cMax) {
    const auto &rg = std::get<SAVEVALUE::ARRAY>(v.value);
    Require(rg.size() <= cMax, "Too many library entries.");
    return rg;
}
void CheckDesign(APPSESSION &app, const LABDESIGN &d) {
    PART part{};
    Name(d.szName, 31);
    if (d.program) { const auto error = CheckLabProgram(*d.program); Require(error.empty(), error.c_str()); }
    Require(d.ihul >= 0 && d.ihul < ihuldefOrbitalFort && d.cShips >= 1 && d.cShips <= 1000, "Invalid hull or ship count.");
    const auto &hul = LphuldefFromId(d.ihul)->hul;
    Require(d.ibmp == -1 || (d.ibmp >= 0 && (d.ibmp & ~3) == (hul.ibmp & ~3)), "Invalid ship image.");
    for (int i = 0; i < 16; i++) {
        const auto hs = d.rghs[i];
        if (hs.cItem == 0) continue;
        const auto type = static_cast<std::uint16_t>(hs.grhst);
        Require(i < hul.chs && hs.cItem <= hul.rghs[i].cItem && type != 0 && (type & (type - 1)) == 0 &&
            (type & hul.rghs[i].grhst), "Component does not fit its hull slot.");
        Require(FLookupPartX(app, &part, hs.grhst, hs.iItem) != mdPartAvailInvalid, "Unknown component.");
    }
}
void CheckSetup(APPSESSION &app, const LABEXPERIMENT &e) {
    Name(e.szName, 64);
    Require(e.dwSeed <= 2147483647, "Seed must be 0–2147483647.");
    Require(e.cTrials >= 1 && e.cTrials <= 100 && e.dwSeedStep >= 1 && e.dwSeedStep <= 2147483647 &&
        std::uint64_t(e.dwSeed) + std::uint64_t(e.cTrials - 1) * e.dwSeedStep <= 2147483647,
        "Use 1–100 trials and a positive seed step; the last seed must be at most 2147483647.");
    Require(!e.rgSide.empty() && e.rgSide.size() <= 16, "Use 1–16 players.");
    for (const auto &side : e.rgSide) {
        Name(side.szName, 31);
        const auto error = CheckLabProgram(side.program); Require(error.empty(), error.c_str());
        Require(side.iRace >= 0 && side.iRace < 6 && side.iTeam >= 0 && side.iTeam <= 16 && side.cResourcesMax >= 0 && side.cResourcesMax <= 100000000, "Invalid player settings.");
        Require(std::ranges::all_of(side.rgTech, [](auto n) { return n >= 0 && n <= 26; }), "Technology must be 0–26.");
        Require(side.mdTactic <= mdTacticMaxDamage && side.mdTarget1 <= mdTargetFreighters && side.mdTarget2 <= mdTargetFreighters, "Invalid battle orders.");
        Require(side.rgDesign.size() <= 16, "Use at most 16 designs per player.");
        for (const auto &d : side.rgDesign) CheckDesign(app, d);
    }
}
SAVEVALUE DesignValue(const LABDESIGN &d) {
    auto v = SAVEVALUE::Object();
    v["name"] = d.szName; v["hull"] = SAVEVALUE(std::int64_t(d.ihul)); v["image"] = SAVEVALUE(std::int64_t(d.ibmp));
    v["program"] = d.program ? SAVEVALUE(TextFromLabProgram(*d.program)) : SAVEVALUE();
    v["count"] = SAVEVALUE(std::int64_t(d.cShips)); v["slots"] = SAVEVALUE::Array();
    for (const auto hs : d.rghs) {
        auto slot = SAVEVALUE::Object();
        slot["type"] = SAVEVALUE(std::int64_t(hs.grhst)); slot["part"] = SAVEVALUE(std::int64_t(hs.iItem)); slot["count"] = SAVEVALUE(std::int64_t(hs.cItem));
        std::get<SAVEVALUE::ARRAY>(v["slots"].value).push_back(std::move(slot));
    }
    return v;
}
LABDESIGN Design(const SAVEVALUE &v, int version) {
    LABDESIGN d;
    if (version == 1) Keys(v, {"name", "hull", "image", "count", "slots"});
    else {
        Keys(v, {"name", "hull", "image", "count", "slots", "program"});
        if (!std::holds_alternative<std::nullptr_t>(v.At("program").value)) {
            std::string error; d.program = LabProgramFromText(v.At("program").String(), error);
            Require(d.program.has_value(), error.c_str());
        }
    }
    d.szName = v.At("name").String(); d.ihul = static_cast<std::int16_t>(Number(v.At("hull"), 0, ihuldefOrbitalFort - 1));
    d.ibmp = static_cast<std::int16_t>(Number(v.At("image"), -1, 32767)); d.cShips = static_cast<std::int16_t>(Number(v.At("count"), 1, 1000));
    const auto &slots = Array(v.At("slots"), 16);
    Require(slots.size() == 16, "Expected 16 slots.");
    for (std::size_t i = 0; i < slots.size(); i++) {
        Keys(slots[i], {"type", "part", "count"});
        d.rghs[i] = {static_cast<HullSlotType>(Number(slots[i].At("type"), 0, 65535)),
            static_cast<std::uint8_t>(Number(slots[i].At("part"), 0, 255)), static_cast<std::uint8_t>(Number(slots[i].At("count"), 0, 255))};
    }
    return d;
}
SAVEVALUE SetupValue(const LABEXPERIMENT &e) {
    auto v = SAVEVALUE::Object();
    v["trials"] = SAVEVALUE(std::int64_t(e.cTrials)); v["seed_step"] = SAVEVALUE(std::int64_t(e.dwSeedStep));
    v["name"] = e.szName; v["seed"] = SAVEVALUE(std::int64_t(e.dwSeed)); v["players"] = SAVEVALUE::Array();
    for (const auto &side : e.rgSide) {
        auto p = SAVEVALUE::Object();
        p["program"] = TextFromLabProgram(side.program);
        p["name"] = side.szName; p["team"] = SAVEVALUE(std::int64_t(side.iTeam)); p["race"] = SAVEVALUE(std::int64_t(side.iRace));
        p["budget"] = SAVEVALUE(std::int64_t(side.cResourcesMax)); p["tactic"] = SAVEVALUE(std::int64_t(side.mdTactic));
        p["primary"] = SAVEVALUE(std::int64_t(side.mdTarget1)); p["secondary"] = SAVEVALUE(std::int64_t(side.mdTarget2));
        p["tech"] = SAVEVALUE::Array(); p["designs"] = SAVEVALUE::Array();
        for (auto n : side.rgTech) std::get<SAVEVALUE::ARRAY>(p["tech"].value).push_back(SAVEVALUE(std::int64_t(n)));
        for (const auto &d : side.rgDesign) std::get<SAVEVALUE::ARRAY>(p["designs"].value).push_back(DesignValue(d));
        std::get<SAVEVALUE::ARRAY>(v["players"].value).push_back(std::move(p));
    }
    return v;
}
LABEXPERIMENT Setup(const SAVEVALUE &v, int version) {
    LABEXPERIMENT e;
    if (version == 1) { Keys(v, {"name", "seed", "players"}); e.cTrials = 1; }
    else {
        Keys(v, {"name", "seed", "players", "trials", "seed_step"});
        e.cTrials = static_cast<std::int16_t>(Number(v.At("trials"), 1, 100));
        e.dwSeedStep = static_cast<std::uint32_t>(Number(v.At("seed_step"), 1, 2147483647));
    }
    e.szName = v.At("name").String(); e.dwSeed = static_cast<std::uint32_t>(Number(v.At("seed"), 0, 2147483647)); e.rgSide.clear();
    for (const auto &p : Array(v.At("players"), 16)) {
        LABSIDE side;
        if (version == 1) Keys(p, {"name", "team", "race", "budget", "tactic", "primary", "secondary", "tech", "designs"});
        else {
            Keys(p, {"name", "team", "race", "budget", "tactic", "primary", "secondary", "tech", "designs", "program"});
            std::string error; const auto program = LabProgramFromText(p.At("program").String(), error);
            Require(program.has_value(), error.c_str()); side.program = *program;
        }
        side.szName = p.At("name").String(); side.iTeam = static_cast<std::int16_t>(Number(p.At("team"), 0, 16));
        side.iRace = static_cast<std::int16_t>(Number(p.At("race"), 0, 5)); side.cResourcesMax = static_cast<std::int32_t>(Number(p.At("budget"), 0, 100000000));
        side.mdTactic = static_cast<BattleTactic>(Number(p.At("tactic"), 0, 5));
        side.mdTarget1 = static_cast<MdTarget>(Number(p.At("primary"), 0, 7)); side.mdTarget2 = static_cast<MdTarget>(Number(p.At("secondary"), 0, 7));
        const auto &tech = Array(p.At("tech"), 6); Require(tech.size() == 6, "Expected six technology levels.");
        for (std::size_t i = 0; i < 6; i++) side.rgTech[i] = static_cast<std::int8_t>(Number(tech[i], 0, 26));
        for (const auto &d : Array(p.At("designs"), 16)) side.rgDesign.push_back(Design(d, version));
        e.rgSide.push_back(std::move(side));
    }
    return e;
}
SAVEVALUE ProgramValue(const NamedLabProgram &p) {
    auto v = SAVEVALUE::Object(); v["name"] = p.szName; v["text"] = TextFromLabProgram(p.program); return v;
}
NamedLabProgram ProgramValueRead(const SAVEVALUE &v) {
    Keys(v, {"name", "text"}); std::string error;
    auto p = LabProgramFromText(v.At("text").String(), error); Require(p.has_value(), error.c_str());
    return {std::string(v.At("name").String()), *p};
}
SAVEVALUE ComparisonValue(const LabComparison &c) {
    auto v = SAVEVALUE::Object(); v["name"] = c.szName; v["engine"] = c.szEngine; v["setup"] = SetupValue(c.experiment);
    v["player"] = SAVEVALUE(std::int64_t(c.iPlayer)); v["design"] = SAVEVALUE(std::int64_t(c.iDesign));
    for (int side = 0; side < 2; side++) {
        auto a = SAVEVALUE::Object(); a["program"] = ProgramValue(c.rgProgram[side]); a["trials"] = SAVEVALUE::Array();
        for (const auto &trial : c.rgTrial[side]) {
            auto t = SAVEVALUE::Object(); t["seed"] = SAVEVALUE(std::int64_t(trial.dwSeed));
            t["survivors"] = SAVEVALUE::Array(); t["lost_resources"] = SAVEVALUE::Array();
            for (std::size_t i = 0; i < c.experiment.rgSide.size(); i++) {
                std::get<SAVEVALUE::ARRAY>(t["survivors"].value).emplace_back(std::int64_t(trial.rgShips[i]));
                std::get<SAVEVALUE::ARRAY>(t["lost_resources"].value).emplace_back(std::int64_t(trial.rgResourcesLost[i]));
            }
            std::get<SAVEVALUE::ARRAY>(a["trials"].value).push_back(std::move(t));
        }
        v[side == 0 ? "a" : "b"] = std::move(a);
    }
    return v;
}
LabComparison ComparisonValueRead(const SAVEVALUE &v) {
    Keys(v, {"name", "engine", "setup", "player", "design", "a", "b"});
    LabComparison c; c.szName = v.At("name").String(); c.szEngine = v.At("engine").String(); c.experiment = Setup(v.At("setup"), 3);
    c.iPlayer = static_cast<std::int16_t>(Number(v.At("player"), 0, 15)); c.iDesign = static_cast<std::int16_t>(Number(v.At("design"), -1, 15));
    for (int side = 0; side < 2; side++) {
        const auto &a = v.At(side == 0 ? "a" : "b"); Keys(a, {"program", "trials"}); c.rgProgram[side] = ProgramValueRead(a.At("program"));
        for (const auto &t : Array(a.At("trials"), 100)) {
            Keys(t, {"seed", "survivors", "lost_resources"}); LABTRIAL trial;
            trial.dwSeed = static_cast<std::uint32_t>(Number(t.At("seed"), 0, 2147483647));
            const auto &ships = Array(t.At("survivors"), 16), &lost = Array(t.At("lost_resources"), 16);
            Require(ships.size() == c.experiment.rgSide.size() && lost.size() == ships.size(), "Trial player counts differ.");
            for (std::size_t i = 0; i < ships.size(); i++) {
                trial.rgShips[i] = static_cast<std::int32_t>(Number(ships[i], 0, 4000));
                trial.rgResourcesLost[i] = static_cast<std::int32_t>(Number(lost[i], 0, 2147483647));
            }
            c.rgTrial[side].push_back(trial);
        }
    }
    return c;
}
void CheckLibrary(const LABLIBRARY &library) {
    std::set<std::string> names;
    Require(library.rgDesign.size() <= 256 && library.rgSetup.size() <= 64 && library.rgProgram.size() <= 256 && library.rgComparison.size() <= 64, "Library is full (256 designs / 64 battles).");
    auto app = std::make_unique<APPSESSION>();
    app->state.idPlayer = 0;
    for (const auto &d : library.rgDesign) {
        CheckDesign(*app, d); Require(names.insert(d.szName).second, "Duplicate design name.");
    }
    names.clear();
    for (const auto &p : library.rgProgram) {
        Name(p.szName, 64); const auto error = CheckLabProgram(p.program); Require(error.empty(), error.c_str());
        Require(names.insert(p.szName).second, "Duplicate program name.");
    }
    names.clear();
    for (const auto &c : library.rgComparison) {
        Name(c.szName, 64); for (const auto &p : c.rgProgram) Name(p.szName, 64);
        const auto error = CheckLabComparison(c); Require(error.empty(), error.c_str());
        Require(names.insert(c.szName).second, "Duplicate comparison name.");
    }
    names.clear();
    for (const auto &e : library.rgSetup) {
        CheckSetup(*app, e); Require(names.insert(e.szName).second, "Duplicate battle name.");
    }
}
}
std::string CheckLabSetup(const LABEXPERIMENT &e) {
    try {
        auto app = std::make_unique<APPSESSION>(); app->state.idPlayer = 0;
        CheckSetup(*app, e); return {};
    } catch (const std::exception &error) { return error.what(); }
}
std::optional<std::string> JsonFromLabLibrary(const LABLIBRARY &library, std::string &szError) {
    szError.clear();
    try {
        CheckLibrary(library);
        auto v = SAVEVALUE::Object(); v["format"] = "stars-battle-lab"; v["version"] = SAVEVALUE(std::int64_t(3));
        v["designs"] = SAVEVALUE::Array(); v["battles"] = SAVEVALUE::Array();
        for (const auto &d : library.rgDesign) std::get<SAVEVALUE::ARRAY>(v["designs"].value).push_back(DesignValue(d));
        for (const auto &e : library.rgSetup) std::get<SAVEVALUE::ARRAY>(v["battles"].value).push_back(SetupValue(e));
        v["programs"] = SAVEVALUE::Array(); v["comparisons"] = SAVEVALUE::Array();
        for (const auto &p : library.rgProgram) std::get<SAVEVALUE::ARRAY>(v["programs"].value).push_back(ProgramValue(p));
        for (const auto &c : library.rgComparison) std::get<SAVEVALUE::ARRAY>(v["comparisons"].value).push_back(ComparisonValue(c));
        auto sz = JsonFromSaveValue(v, &szError);
        Require(!sz || sz->size() <= cbLibraryMax, "Library file too large.");
        return sz;
    } catch (const std::exception &error) { szError = error.what(); return std::nullopt; }
}
std::optional<LABLIBRARY> LabLibraryFromJson(std::string_view sz, std::string &szError) {
    szError.clear();
    try {
        Require(sz.size() <= cbLibraryMax, "Library file too large.");
        const auto v = SaveValueFromJson(sz, &szError);
        if (!v) return std::nullopt;
        const int version = static_cast<int>(Number(v->At("version"), 1, 3));
        if (version < 3) Keys(*v, {"format", "version", "designs", "battles"});
        else Keys(*v, {"format", "version", "designs", "battles", "programs", "comparisons"});
        Require(v->At("format").String() == "stars-battle-lab", "Unsupported workbench library format.");
        LABLIBRARY library;
        for (const auto &d : Array(v->At("designs"), 256)) library.rgDesign.push_back(Design(d, version));
        for (const auto &e : Array(v->At("battles"), 64)) library.rgSetup.push_back(Setup(e, version));
        if (version >= 3) {
            for (const auto &p : Array(v->At("programs"), 256)) library.rgProgram.push_back(ProgramValueRead(p));
            for (const auto &c : Array(v->At("comparisons"), 64)) library.rgComparison.push_back(ComparisonValueRead(c));
        }
        CheckLibrary(library); return library;
    } catch (const std::exception &error) { szError = error.what(); return std::nullopt; }
}
std::optional<LABLIBRARY> ReadLabLibrary(std::string_view path, std::string &szError) {
    NATIVEFILEOWNER file(PfNativeOpen(path, NATIVEFILEMODE::read), ICloseNativeFile);
    const auto cb = file ? CbNativeFile(file.get()) : std::nullopt;
    if (!cb || *cb < 0 || *cb > static_cast<std::int64_t>(cbLibraryMax)) { szError = "Cannot read workbench library."; return std::nullopt; }
    std::string sz(static_cast<std::size_t>(*cb), '\0');
    if (CbReadNativeFile(file.get(), std::as_writable_bytes(std::span(sz))) != sz.size()) { szError = "Cannot read complete workbench library."; return std::nullopt; }
    return LabLibraryFromJson(sz, szError);
}
bool FSaveLabLibrary(std::string_view path, const LABLIBRARY &library, std::string &szError) {
    const auto sz = JsonFromLabLibrary(library, szError);
    if (!sz) return false;
    auto temp = NftNativeCreateTemp(std::string(path) + ".XXXXXX");
    if (!temp.lpfile) { szError = "Cannot create library staging file."; return false; }
    bool fSaved = CbWriteNativeFile(temp.lpfile.get(), std::as_bytes(std::span(*sz))) == sz->size() && ISyncNativeFile(temp.lpfile.get()) == 0;
    temp.lpfile.reset();
    if (fSaved) fSaved = IRenameNativePath(temp.szPath, path, true, true) == 0;
    if (!fSaved) { IRemoveNativePath(temp.szPath, false); szError = "Cannot finish publishing the workbench library."; }
    return fSaved;
}
