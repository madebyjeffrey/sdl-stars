#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
import stars.core;

namespace {
void Require(bool f) {
    if (!f)
        throw std::invalid_argument("invalid editable save metadata");
}
// Hints retain a lossless binary representation, but never override edited values.
// Paths address only fields this adapter knows how to derive. Arbitrary metadata
// cannot inject fields into the underlying record schema.
void Fields(APPSESSION *lpApp, SAVEVALUE &v, SAVEVALUE::OBJECT &hints, bool fExpand, const std::string &path, std::string_view type) {
    auto *obj = std::get_if<SAVEVALUE::OBJECT>(&v.value);
    if (!obj) {
        if (auto *arr = std::get_if<SAVEVALUE::ARRAY>(&v.value))
            for (std::size_t i = 0; i < arr->size(); i++)
                Fields(lpApp, (*arr)[i], hints, fExpand, path + "/" + std::to_string(i), {});
        return;
    }
    auto present = [&](std::string_view key) { return obj->contains(key); };
    auto count = [&](std::string_view key) { return std::get<SAVEVALUE::ARRAY>(v.At(key).value).size(); };
    auto derived = [&](std::string_view key, SAVEVALUE value, bool fHint) {
        const auto location = path + "/" + std::string(key);
        if (!fExpand) {
            if (auto it = obj->find(key); it != obj->end()) {
                hints.emplace(location, it->second);
                obj->erase(it);
            }
        } else {
            Require(!present(key));
            if (auto it = hints.find(location); it != hints.end()) {
                if (fHint)
                    value = it->second;
                hints.erase(it);
            }
            v[key] = std::move(value);
        }
    };
    auto number = [&](std::string_view key, std::int64_t n) { derived(key, SAVEVALUE(n), false); };
    auto mask = [&](std::string_view key, std::string_view array, unsigned bits, bool fWidths, bool fWords) {
        if (!present(array) || !std::holds_alternative<SAVEVALUE::ARRAY>(v.At(array).value))
            return;
        const auto   location = path + "/" + std::string(key);
        std::int64_t n = 0;
        if (fExpand) {
            if (const auto it = hints.find(location); it != hints.end())
                n = it->second.Number();
            Require(n >= 0 && n <= 65535);
            const auto &items = std::get<SAVEVALUE::ARRAY>(v.At(array).value);
            Require(items.size() <= 16 / bits);
            for (std::size_t i = 0; i < items.size(); i++) {
                const auto value = items[i].Number();
                unsigned   need = fWords ? (value > 255 ? 1 : 0) : value != 0 ? 1 : 0;
                if (fWidths)
                    need = value == 0 ? 0 : value < 0 || value > 65535 ? 3 : value > 255 ? 2 : 1;
                const auto old = (n >> (bits * i)) & ((1u << bits) - 1);
                if (old < need)
                    n = (n & ~(std::int64_t((1u << bits) - 1) << (bits * i))) | (std::int64_t(need) << (bits * i));
            }
        }
        number(key, n);
    };
    // Recurse before deriving enclosing lengths, leaving game quantities such as
    // production counts and player totals authoritative rather than guessing.
    for (auto &[key, item] : *obj)
        Fields(lpApp, item, hints, fExpand, path + "/" + key, {});
    for (const auto &[key, array] : {std::pair{"slotCount", "slots"}, {"tokenCount", "tokens"}, {"killCount", "kills"}})
        if (present(array))
            number(key, static_cast<std::int64_t>(count(array)));
    if (present("filters")) {
        Require(count("filters") % 8 == 0);
        number("byteCount", count("filters") / 8);
    }
    if (present("text")) {
        derived("packed", SAVEVALUE(false), true);
        if (fExpand && std::get<bool>(v.At("packed").value)) {
            std::array<std::byte, 1011> rgb;
            const auto                  packed = FCompressUserString(*lpApp, v.At("text").String(), std::span(rgb).first(type == "playerMessage" ? 1011 : 31));
            if (!packed || *packed == 0)
                v["packed"] = SAVEVALUE(false);
        }
    }
    if (present("namePadding") || (fExpand && type == "universe")) {
        const auto cb = v.At("name").String().size();
        Require(cb <= 31);
        auto padding = SAVEVALUE::Array();
        std::get<SAVEVALUE::ARRAY>(padding.value).resize(31 - cb, SAVEVALUE(std::int64_t{0}));
        derived("namePadding", std::move(padding), true);
        if (fExpand)
            std::get<SAVEVALUE::ARRAY>(v["namePadding"].value).resize(31 - cb, SAVEVALUE(std::int64_t{0}));
    }
    mask("shipMask", "ships", 1, false, false);
    // Battle tokens have scalar ships/damage, whereas fleets have arrays.
    if (present("ships") && std::holds_alternative<SAVEVALUE::ARRAY>(v.At("ships").value)) {
        derived("byteCounts", SAVEVALUE(std::int64_t{1}), true);
        if (fExpand)
            for (const auto &n : std::get<SAVEVALUE::ARRAY>(v.At("ships").value))
                if (n.Number() < 0 || n.Number() > 255)
                    v["byteCounts"] = SAVEVALUE(std::int64_t{0});
    }
    if (present("damage") && std::holds_alternative<SAVEVALUE::ARRAY>(v.At("damage").value))
        mask("damageMask", "damage", 1, false, false);
    mask("itemMask", "quantities", 1, false, false);
    mask("wordMask", "parameters", 1, false, true);
    mask("miningLevelMask", "miningLevels", 2, false, false);
    if (present("cargo") && std::holds_alternative<SAVEVALUE::ARRAY>(v.At("cargo").value))
        mask("cargoWidths", "cargo", 2, true, false);
    if (present("mineralWidths") || (fExpand && (type == "planet" || type == "observedPlanet") && present("minerals")))
        mask("mineralWidths", "minerals", 2, true, false);
    if (type == "battle") {
        std::size_t cb = 14 + 29 * count("tokens");
        for (const auto &event : std::get<SAVEVALUE::ARRAY>(v.At("events").value))
            cb += 6 + 8 * std::get<SAVEVALUE::ARRAY>(event.At("kills").value).size();
        number("binaryLength", cb);
    } else if (type == "aiHistory") {
        if (present("starbases")) {
            number("count", count("starbases"));
            number("binaryLength", 4 + 20 * count("starbases"));
        } else
            number("binaryLength", 2 + 2 * count("planets"));
    } else if (type == "productionTemplate") {
        number("binaryLength", present("items") ? 2 + 2 * count("items") + (present("partialItem") ? 1 : 0) : present("noResearch") ? 1 : 0);
    }
}
SAVEVALUE Transform(APPSESSION *lpApp, SAVEVALUE root, bool fExpand) {
    if (fExpand && root.At("schemaVersion").Number() == 1)
        return root;
    Require(root.At("schemaVersion").Number() == (fExpand ? 2 : 1));
    for (auto &segment : std::get<SAVEVALUE::ARRAY>(root["segments"].value))
        for (auto &record : std::get<SAVEVALUE::ARRAY>(segment["records"].value)) {
            auto             &obj = std::get<SAVEVALUE::OBJECT>(record.value);
            SAVEVALUE::OBJECT hints;
            if (fExpand)
                if (auto it = obj.find("encoding"); it != obj.end()) {
                    hints = std::get<SAVEVALUE::OBJECT>(it->second.value);
                    obj.erase(it);
                }
            Fields(lpApp, record["data"], hints, fExpand, "", record.At("type").String());
            if (fExpand)
                Require(hints.empty());
            else if (!hints.empty()) {
                SAVEVALUE value;
                value.value = std::move(hints);
                record["encoding"] = std::move(value);
            }
        }
    root["schemaVersion"] = SAVEVALUE(std::int64_t(fExpand ? 1 : 2));
    return root;
}
} // namespace
SAVEVALUE EditableSaveValue(SAVEVALUE value) { return Transform(nullptr, std::move(value), false); }
SAVEVALUE ExpandSaveValue(APPSESSION &app, SAVEVALUE value) { return Transform(&app, std::move(value), true); }
