#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <map>
#include <optional>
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
        throw std::invalid_argument("invalid save fields");
}
struct FIELD {
    const char *psz;
    unsigned    cBit;
    bool        fSigned = false;
};
class FIELDS {
  public:
    APPSESSION                 &app;
    bool                        fRead;
    std::vector<std::byte>      rgb;
    std::size_t                 ib = 0;
    std::optional<std::int16_t> idAi;
    FIELDS(APPSESSION &a, bool f, std::span<const std::byte> bytes = {}, std::optional<std::int16_t> ai = {})
        : app(a), fRead(f), rgb(bytes.begin(), bytes.end()), idAi(ai) {}
    std::uint64_t Word(unsigned cb, std::uint64_t n = 0) {
        Require(cb <= 4);
        if (fRead) {
            Require(ib <= rgb.size() && cb <= rgb.size() - ib);
            n = 0;
            for (unsigned i = 0; i < cb; i++)
                n |= std::uint64_t(std::to_integer<unsigned char>(rgb[ib++])) << (8 * i);
        } else {
            Require(rgb.size() + cb <= 65535);
            for (unsigned i = 0; i < cb; i++)
                rgb.push_back(std::byte((n >> (8 * i)) & 255));
            ib += cb;
        }
        return n;
    }
    std::int64_t Integer(SAVEVALUE &v, std::string_view key, std::int64_t n, unsigned bits, bool sign = false) {
        const auto lo = sign ? -(std::int64_t(1) << (bits - 1)) : 0;
        const auto hi = (std::int64_t(1) << (bits - (sign ? 1 : 0))) - 1;
        if (fRead) {
            if (sign && n > hi)
                n -= std::int64_t(1) << bits;
            v[key] = SAVEVALUE(n);
        } else
            n = v.At(key).Number();
        Require(n >= lo && n <= hi);
        return n;
    }
    std::int64_t N(SAVEVALUE &v, std::string_view key, unsigned cb, bool sign = false) {
        auto n = Integer(v, key, fRead ? static_cast<std::int64_t>(Word(cb)) : 0, cb * 8, sign);
        if (!fRead)
            Word(cb, static_cast<std::uint64_t>(n));
        return n;
    }
    void Bits(SAVEVALUE &v, unsigned cb, std::initializer_list<FIELD> fields) {
        auto     word = fRead ? Word(cb) : 0;
        unsigned shift = 0;
        for (const auto &field : fields) {
            const auto mask = (std::uint64_t(1) << field.cBit) - 1;
            const auto n = Integer(v, field.psz, static_cast<std::int64_t>((word >> shift) & mask), field.cBit, field.fSigned);
            if (!fRead)
                word |= (static_cast<std::uint64_t>(n) & mask) << shift;
            shift += field.cBit;
        }
        Require(shift == cb * 8);
        if (!fRead)
            Word(cb, word);
    }
    template <class Fn> void Object(SAVEVALUE &v, std::string_view key, Fn fn) {
        if (fRead)
            v[key] = SAVEVALUE::Object();
        auto &obj = fRead ? v[key] : const_cast<SAVEVALUE &>(v.At(key));
        fn(obj);
    }
    template <class Fn> void Array(SAVEVALUE &v, std::string_view key, std::size_t c, Fn fn) {
        Require(c <= 65535);
        if (fRead) {
            v[key] = SAVEVALUE::Array();
            std::get<SAVEVALUE::ARRAY>(v[key].value).resize(c, SAVEVALUE::Object());
        }
        auto &arr = std::get<SAVEVALUE::ARRAY>((fRead ? v[key] : const_cast<SAVEVALUE &>(v.At(key))).value);
        Require(arr.size() == c);
        for (std::size_t i = 0; i < c; i++)
            fn(arr[i], i);
    }
    void Numbers(SAVEVALUE &v, std::string_view key, std::size_t c, unsigned cb, bool sign = false) {
        Array(v, key, c, [&](SAVEVALUE &item, std::size_t) {
            SAVEVALUE obj = SAVEVALUE::Object();
            if (!fRead)
                obj["n"] = item;
            N(obj, "n", cb, sign);
            if (fRead)
                item = obj.At("n");
        });
    }
    std::size_t Count(SAVEVALUE &v, std::string_view key) const { return std::get<SAVEVALUE::ARRAY>(v.At(key).value).size(); }
    std::size_t Remaining() const { return rgb.size() - ib; }
    void        Text(SAVEVALUE &v, std::string_view key, std::size_t max = 31) {
        Object(v, key, [&](SAVEVALUE &text) {
            char                   sz[1001]{};
            std::vector<std::byte> packed(max + 1);
            if (fRead) {
                Require(ib < rgb.size());
                const auto cb = FReadUserString(app, std::span(rgb).subspan(ib), std::span(sz).first(max + 1));
                Require(cb.has_value());
                text["packed"] = SAVEVALUE(rgb[ib] != std::byte{0});
                text["text"] = SAVEVALUE(sz);
                ib += *cb;
            } else {
                const auto &name = text.At("text").String();
                Require(name.size() <= max && name.find('\0') == std::string::npos && FUtf8Valid(name));
                if (std::get<bool>(text.At("packed").value)) {
                    const auto cb = FCompressUserString(app, name, packed);
                    Require(cb && *cb != 0 && *cb <= 255);
                    Word(1, *cb);
                    for (std::size_t i = 0; i < *cb; i++)
                        Word(1, std::to_integer<unsigned char>(packed[i]));
                } else {
                    Word(1);
                    for (unsigned char ch : name)
                        Word(1, ch);
                    Word(1);
                }
            }
        });
    }
};

void Order(FIELDS &c, SAVEVALUE &v, bool full) {
    c.N(v, "x", 2, true);
    c.N(v, "y", 2, true);
    c.N(v, "id", 2, true);
    c.Bits(v, 2, {{"task", 4}, {"warp", 4}, {"objectType", 4}, {"validTask", 1}, {"noAutoTrack", 1}, {"reserved", 2}});
    if (!full)
        return;
    switch (v.At("task").Number()) {
    case grTaskXfer:
        c.Array(v, "transport", 5, [&](SAVEVALUE &item, std::size_t) { c.Bits(item, 2, {{"quantity", 12}, {"action", 4}}); });
        break;
    case grTaskLayMines:
        c.N(v, "years", 2);
        c.N(v, "previousYears", 2);
        c.Numbers(v, "reservedTaskWords", 3, 2);
        break;
    case grTaskPatrol:
        c.N(v, "patrolWarp", 2);
        c.N(v, "patrolDistance", 2);
        c.Numbers(v, "reservedTaskWords", 3, 2);
        break;
    case grTaskGive:
        c.N(v, "recipient", 2);
        c.Numbers(v, "reservedTaskWords", 4, 2);
        break;
    default:
        c.Numbers(v, "reservedTaskWords", 5, 2);
        break;
    }
}
void Production(FIELDS &c, SAVEVALUE &v) { c.Bits(v, 4, {{"count", 10}, {"item", 7}, {"objectType", 3}, {"percent", 7}, {"reserved", 5}}); }
void Template(FIELDS &c, SAVEVALUE &v) {
    c.N(v, "noResearch", 1);
    c.N(v, "count", 1);
    c.Array(v, "items", 12, [&](SAVEVALUE &item, std::size_t) { c.Bits(item, 2, {{"item", 6}, {"count", 10}}); });
}
void Design(FIELDS &c, SAVEVALUE &v) {
    c.Bits(v, 2, {{"detail", 8}, {"include", 1}, {"free", 1}, {"designId", 5}, {"gift", 1}});
    c.N(v, "hull", 1);
    c.N(v, "image", 1);
    if (v.At("detail").Number() == detAll) {
        c.N(v, "armor", 2);
        const auto count = c.N(v, "slotCount", 1);
        Require(count <= 16);
        c.N(v, "turn", 2);
        c.N(v, "built", 4);
        c.N(v, "existing", 4);
        c.Array(v, "slots", count, [&](SAVEVALUE &slot, std::size_t) {
            c.N(slot, "category", 2);
            c.N(slot, "item", 1);
            c.N(slot, "count", 1);
        });
    } else
        c.N(v, "emptyMass", 2);
    c.Text(v, "name");
}
void Token(FIELDS &c, SAVEVALUE &v) {
    c.N(v, "id", 2);
    for (auto key : {"player", "objectType", "designId", "position", "initiativeBase", "initiativeMin", "initiativeMax", "target", "cloak", "jam",
                     "battleComputer", "capacitors", "beamDefense"})
        c.N(v, key, 1);
    for (auto key : {"mass", "shield", "ships", "damage"})
        c.N(v, key, 2);
    c.Bits(v, 2, {{"primaryTarget", 4}, {"secondaryTarget", 4}, {"tactic", 4}, {"initialTarget", 4}});
    c.Bits(v, 2, {{"distanceLimit", 4}, {"distanceMax", 4}, {"speed", 4}, {"targetCount", 4}});
    c.Bits(v, 2, {{"active", 1}, {"detector", 1}, {"torpedo", 1}, {"regenerates", 1}, {"moved", 1}, {"disengagement", 5}, {"massChange", 4}, {"movesLeft", 2}});
}
void Extended(FIELDS &c, RecordType rt, SAVEVALUE &v) {
    switch (static_cast<unsigned>(rt)) {
    case rtEOF:
        if (c.fRead ? c.Remaining() != 0 : std::get<SAVEVALUE::OBJECT>(v.value).contains("turn"))
            c.N(v, "turn", 2);
        break;
    case rtBOF:
        for (char ch : std::string_view("J3J3")) {
            if (c.fRead)
                Require(c.Word(1) == static_cast<unsigned char>(ch));
            else
                c.Word(1, ch);
        }
        c.N(v, "gameId", 4, true);
        c.Bits(v, 2, {{"versionPatch", 5}, {"versionMinor", 7}, {"versionMajor", 4}});
        c.N(v, "turn", 2);
        c.Bits(v, 2, {{"player", 5, true}, {"salt", 11, true}});
        c.Bits(v, 2, {{"fileType", 8}, {"submitted", 1}, {"inUse", 1}, {"multiTurn", 1}, {"gameOver", 1}, {"crippled", 1}, {"generation", 3}});
        break;
    case rtGame: {
        c.N(v, "gameId", 4, true);
        c.N(v, "size", 2, true);
        c.N(v, "density", 2, true);
        c.N(v, "playerCount", 2, true);
        c.N(v, "planetCount", 2, true);
        c.N(v, "startDistance", 2, true);
        c.N(v, "dirty", 2, true);
        c.Bits(v, 2,
               {{"extraFuel", 1},
                {"slowTechnology", 1},
                {"singlePlayer", 1},
                {"tutorial", 1},
                {"alliedAis", 1},
                {"accelerated", 1},
                {"publicScores", 1},
                {"noRandomEvents", 1},
                {"clumping", 1},
                {"generation", 3},
                {"reserved", 4}});
        c.N(v, "turn", 2);
        c.Numbers(v, "victoryConditions", 12, 1);
        std::string name;
        if (c.fRead) {
            while (name.size() < 32) {
                const auto ch = c.Word(1);
                if (ch == 0)
                    break;
                name += static_cast<char>(ch);
            }
            Require(name.size() < 32 && FUtf8Valid(name));
            v["name"] = SAVEVALUE(name);
        } else {
            name = v.At("name").String();
            Require(name.size() < 32 && name.find('\0') == std::string::npos && FUtf8Valid(name));
            for (unsigned char ch : name)
                c.Word(1, ch);
            c.Word(1);
        }
        c.Numbers(v, "namePadding", 31 - name.size(), 1);
        break;
    }
    case rtPlr: {
        c.N(v, "player", 1, true);
        c.N(v, "designCount", 1, true);
        c.N(v, "planetCount", 2, true);
        c.Bits(v, 2, {{"fleetCount", 12}, {"starbaseDesignCount", 4}});
        c.Bits(v, 2, {{"detail", 3}, {"portrait", 5}, {"include", 1}, {"ai", 1}, {"aiLevel", 3}, {"aiType", 3}});
        if (v.At("detail").Number() == detAll) {
            c.N(v, "homeworld", 2, true);
            c.N(v, "score", 2);
            c.N(v, "passwordHash", 4, true);
            for (auto key : {"environment", "environmentMinimum", "environmentMaximum"})
                c.Numbers(v, key, 3, 1, true);
            c.N(v, "growth", 1, true);
            c.Numbers(v, "technology", 6, 1, true);
            c.Numbers(v, "researchSpent", 6, 4);
            c.N(v, "researchPercent", 1, true);
            c.Bits(v, 1, {{"researchCurrent", 4}, {"researchNext", 4, true}});
            c.N(v, "lastYearResources", 4, true);
            c.Numbers(v, "attributes", 16, 1, true);
            c.N(v, "traits", 4);
            c.N(v, "traderGifts", 2);
            c.Bits(v, 2, {{"dead", 1}, {"crippled", 1}, {"unused", 1}, {"learned", 1}, {"hacker", 1}, {"reserved", 11}});
            c.Object(v, "productionTemplate", [&](SAVEVALUE &t) { Template(c, t); });
            const auto count = c.N(v, "relationCount", 1);
            c.Numbers(v, "relations", count, 1, true);
        }
        c.Text(v, "name");
        c.Text(v, "pluralName");
        break;
    }
    case rtShDef:
        Design(c, v);
        break;
    case rtProdQ:
        c.Array(v, "queue", c.fRead ? c.Remaining() / 4 : c.Count(v, "queue"), [&](SAVEVALUE &p, std::size_t) { Production(c, p); });
        break;
    case rtOrderA:
    case rtOrderB:
        Order(c, v, rt == rtOrderA);
        break;
    case rtString:
        c.Text(v, "name");
        break;
    case rtBtlPlan:
        c.Bits(v, 2, {{"player", 4}, {"plan", 4}, {"tactic", 4}, {"reserved1", 2}, {"delete", 1}, {"dumpCargo", 1}});
        if (!v.At("delete").Number()) {
            c.Bits(v, 2, {{"primaryTarget", 4}, {"secondaryTarget", 4}, {"attackPlayer", 5}, {"reserved2", 3}});
            c.Text(v, "name");
        }
        break;
    case rtHistHdr:
        c.N(v, "planetCount", 2, true);
        c.N(v, "extraPlanetCount", 2, true);
        break;
    case 9:
        c.N(v, "commandBytes", 2, true);
        c.Numbers(v, "reserved", 15, 1);
        break;
    case rtChgPassword:
        c.N(v, "passwordHash", 4, true);
        break;
    case rtLogResearch:
        c.N(v, "percent", 1);
        c.Bits(v, 1, {{"current", 4}, {"next", 4}});
        break;
    case rtScore:
        c.Bits(v, 2, {{"player", 5}, {"valid", 1}, {"victoryConditions", 8}, {"winner", 1}, {"history", 1}});
        c.N(v, "turn", 2);
        c.N(v, "score", 4, true);
        c.N(v, "resources", 4, true);
        c.N(v, "planets", 2, true);
        c.N(v, "starbases", 2, true);
        c.Numbers(v, "shipCounts", 3, 2);
        c.N(v, "techLevels", 2, true);
        break;
    case rtPlanet:
    case rtPlanetB: {
        c.Bits(v, 2, {{"id", 11, true}, {"player", 5, true}});
        c.Bits(v, 2,
               {{"detail", 7},
                {"homeworld", 1},
                {"include", 1},
                {"starbase", 1},
                {"originalEnvironment", 1},
                {"improvements", 1},
                {"artifact", 1},
                {"surfaceMinerals", 1},
                {"routing", 1},
                {"firstYear", 1}});
        const auto detail = v.At("detail").Number();
        if (detail > detMinimal) {
            const auto mask = c.N(v, "miningLevelMask", 1);
            c.Array(v, "miningLevels", 3, [&](SAVEVALUE &item, std::size_t i) {
                SAVEVALUE scalar = SAVEVALUE::Object();
                if (!c.fRead)
                    scalar["n"] = item;
                if ((mask >> (2 * i)) & 3)
                    c.N(scalar, "n", 1);
                else if (c.fRead)
                    scalar["n"] = SAVEVALUE(std::int64_t{0});
                else
                    Require(item.Number() == 0);
                if (c.fRead)
                    item = scalar.At("n");
            });
            c.Numbers(v, "mineralConcentrations", 3, 1);
            c.Numbers(v, "environment", 3, 1);
            if (v.At("originalEnvironment").Number())
                c.Numbers(v, "environmentOriginal", 3, 1);
            if (v.At("player").Number() != iplrNone)
                c.Bits(v, 2, {{"populationEstimate", 12}, {"defenseEstimate", 4}});
            if (detail > detSome && v.At("surfaceMinerals").Number()) {
                const auto widths = c.N(v, "mineralWidths", 1);
                c.Array(v, "minerals", 4, [&](SAVEVALUE &item, std::size_t i) {
                    SAVEVALUE scalar = SAVEVALUE::Object();
                    if (!c.fRead)
                        scalar["n"] = item;
                    const auto width = (widths >> (2 * i)) & 3;
                    if (width)
                        c.N(scalar, "n", width == 3 ? 4 : width, width == 3);
                    else if (c.fRead)
                        scalar["n"] = SAVEVALUE(std::int64_t{0});
                    else
                        Require(item.Number() == 0);
                    if (c.fRead)
                        item = scalar.At("n");
                });
            }
        }
        if (rt == rtPlanetB) {
            if (v.At("starbase").Number())
                c.N(v, "starbaseDesign", 1);
            if (c.fRead ? c.Remaining() != 0 : std::get<SAVEVALUE::OBJECT>(v.value).contains("observedTurn"))
                c.N(v, "observedTurn", 2, true);
        } else {
            if (v.At("improvements").Number()) {
                c.Object(v, "installation", [&](SAVEVALUE &p) {
                    c.Bits(p, 4, {{"populationChange", 8}, {"mines", 12}, {"factories", 12}});
                    c.Bits(p, 4, {{"defenses", 12}, {"scanner", 5}, {"reserved1", 5}, {"artifact", 1}, {"noResearch", 1}, {"reserved2", 8}});
                });
            }
            if (v.At("player").Number() != iplrNone) {
                if (v.At("starbase").Number())
                    c.Bits(v, 4,
                           {{"starbaseDesign", 4}, {"starbaseDamage", 12}, {"packetTarget", 10}, {"packetWarp", 4}, {"noHeal", 1}, {"reservedStarbase", 1}});
                if (v.At("routing").Number())
                    c.Bits(v, 2, {{"route", 10}, {"reservedRoute", 6}});
            }
        }
        break;
    }
    case rtFleetA:
    case rtFleetB: {
        c.N(v, "id", 2, true);
        c.N(v, "player", 2, true);
        c.Bits(v, 2,
               {{"detail", 8},
                {"include", 1},
                {"repeatOrders", 1},
                {"dead", 1},
                {"byteCounts", 1},
                {"bombed", 1},
                {"hereAllTurn", 1},
                {"noHeal", 1},
                {"mark", 1}});
        c.N(v, "planet", 2, true);
        c.N(v, "x", 2, true);
        c.N(v, "y", 2, true);
        const auto mask = c.N(v, "shipMask", 2);
        c.Array(v, "ships", 16, [&](SAVEVALUE &item, std::size_t i) {
            SAVEVALUE scalar = SAVEVALUE::Object();
            if (!c.fRead)
                scalar["n"] = item;
            if (mask & (1u << i))
                c.N(scalar, "n", v.At("byteCounts").Number() ? 1 : 2, !v.At("byteCounts").Number());
            else if (c.fRead)
                scalar["n"] = SAVEVALUE(std::int64_t{0});
            else
                Require(item.Number() == 0);
            if (c.fRead)
                item = scalar.At("n");
        });
        if (v.At("detail").Number() >= detMore) {
            const auto widths = c.N(v, "cargoWidths", 2);
            c.Array(v, "cargo", 5, [&](SAVEVALUE &item, std::size_t i) {
                SAVEVALUE scalar = SAVEVALUE::Object();
                if (!c.fRead)
                    scalar["n"] = item;
                const auto width = (widths >> (2 * i)) & 3;
                if (width)
                    c.N(scalar, "n", width == 3 ? 4 : width, width == 3);
                else if (c.fRead)
                    scalar["n"] = SAVEVALUE(std::int64_t{0});
                else
                    Require(item.Number() == 0);
                if (c.fRead)
                    item = scalar.At("n");
            });
        }
        if (v.At("detail").Number() < detAll) {
            c.N(v, "direction", 4, true);
            c.N(v, "mass", 4, true);
        } else {
            const auto damage = c.N(v, "damageMask", 2);
            c.Array(v, "damage", 16, [&](SAVEVALUE &item, std::size_t i) {
                SAVEVALUE scalar = SAVEVALUE::Object();
                if (!c.fRead)
                    scalar["n"] = item;
                if (damage & (1u << i))
                    c.N(scalar, "n", 2);
                else if (c.fRead)
                    scalar["n"] = SAVEVALUE(std::int64_t{0});
                else
                    Require(item.Number() == 0);
                if (c.fRead)
                    item = scalar.At("n");
            });
            c.N(v, "battlePlan", 1);
            c.N(v, "orderCount", 1);
        }
        break;
    }
    case rtThing: {
        const auto size = c.fRead                                                     ? c.Remaining()
                          : std::get<SAVEVALUE::OBJECT>(v.value).contains("count")    ? 2u
                          : std::get<SAVEVALUE::OBJECT>(v.value).contains("detonate") ? 4u
                                                                                      : 18u;
        if (size == 2) {
            c.N(v, "count", 2);
            break;
        }
        if (size == 4) {
            c.N(v, "id", 2);
            c.N(v, "detonate", 2, true);
            break;
        }
        c.Bits(v, 2, {{"id", 9}, {"player", 4}, {"kind", 3}});
        c.N(v, "x", 2, true);
        c.N(v, "y", 2, true);
        switch (v.At("kind").Number()) {
        case ithMinefield:
            c.N(v, "mines", 4, true);
            c.N(v, "playerMask", 2);
            c.N(v, "mineType", 1);
            c.N(v, "detonateFlag", 1);
            c.N(v, "currentPlayerMask", 2);
            break;
        case ithMineralPacket:
            c.Bits(v, 2, {{"destinationPlanet", 10}, {"warp", 4}, {"moved", 1}, {"include", 1}});
            c.Numbers(v, "minerals", 3, 2, true);
            c.Bits(v, 2, {{"maximumMass", 14}, {"decay", 2}});
            break;
        case ithWormhole:
            c.Bits(v, 2, {{"stability", 2}, {"lastMove", 10}, {"destinationKnown", 1}, {"include", 1}, {"reserved", 2}});
            c.N(v, "playerMask", 2);
            c.N(v, "travelMask", 2);
            c.N(v, "partner", 2);
            c.N(v, "reservedTail", 2);
            break;
        case ithMysteryTrader:
            c.N(v, "destinationX", 2, true);
            c.N(v, "destinationY", 2, true);
            c.Bits(v, 2, {{"warp", 4}, {"include", 1}, {"reserved", 11}});
            c.N(v, "playerMask", 2);
            c.N(v, "gifts", 2);
            break;
        default:
            throw std::invalid_argument("unsupported thing kind");
        }
        c.N(v, "turn", 2);
        break;
    }
    case rtLogFleetOrderDelete:
    case rtLogFleetFlagBit9:
    case rtLogFleetPlan:
        c.N(v, "fleet", 2);
        c.N(v, "value", 2);
        break;
    case rtLogFleetOrderAttrNib:
        c.N(v, "fleet", 2);
        c.N(v, "waypoint", 2);
        c.N(v, "task", 2);
        break;
    case rtLogFleetOrderInsert:
    case rtLogFleetOrderUpdate: {
        const auto size = c.fRead ? c.rgb.size() : static_cast<std::size_t>(v.At("binaryLength").Number());
        Require(size <= 22);
        if (c.fRead) {
            c.rgb.resize(22);
            v["binaryLength"] = SAVEVALUE(static_cast<std::int64_t>(size));
        }
        c.N(v, "fleet", 2);
        c.N(v, "waypoint", 2);
        c.Object(v, "order", [&](SAVEVALUE &o) { Order(c, o, true); });
        if (!c.fRead)
            Require(std::all_of(c.rgb.begin() + size, c.rgb.end(), [](auto b) { return b == std::byte{0}; }));
        c.rgb.resize(size);
        c.ib = size;
        break;
    }
    case rtLogCargoXfer8:
    case rtLogCargoXfer16:
    case rtLogCargoXfer32:
    case rtLogFleetCargoXfer: {
        c.N(v, "source", 2);
        c.N(v, "destination", 2);
        c.Bits(v, 1, {{"sourceType", 4}, {"destinationType", 4}});
        const auto mask = c.N(v, "itemMask", rt == rtLogFleetCargoXfer ? 2 : 1);
        const auto n = rt == rtLogFleetCargoXfer ? 16u : 5u;
        c.Array(v, "quantities", n, [&](SAVEVALUE &item, std::size_t i) {
            SAVEVALUE scalar = SAVEVALUE::Object();
            if (!c.fRead)
                scalar["n"] = item;
            if (mask & (1u << i))
                c.N(scalar, "n", rt == rtLogCargoXfer8 ? 1 : rt == rtLogCargoXfer32 ? 4 : 2, true);
            else if (c.fRead)
                scalar["n"] = SAVEVALUE(std::int64_t{0});
            else
                Require(item.Number() == 0);
            if (c.fRead)
                item = scalar.At("n");
        });
        break;
    }
    case rtLogFleetSplit:
        c.N(v, "fleet", 2);
        break;
    case rtLogFleetMerge:
        c.Numbers(v, "fleets", c.fRead ? c.Remaining() / 2 : c.Count(v, "fleets"), 2);
        break;
    case rtLogRelations:
        c.Numbers(v, "relations", c.fRead ? c.Remaining() : c.Count(v, "relations"), 1);
        break;
    case rtLogPlanetProdQ:
        c.N(v, "planet", 2, true);
        c.Array(v, "queue", c.fRead ? c.Remaining() / 4 : c.Count(v, "queue"), [&](SAVEVALUE &p, std::size_t) { Production(c, p); });
        break;
    case rtLogShDef:
        c.Bits(v, 2, {{"change", 4}, {"player", 4}, {"designId", 5}, {"reserved", 3}});
        if (v.At("change").Number() != 0)
            c.Object(v, "design", [&](SAVEVALUE &d) { Design(c, d); });
        break;
    case rtLogFleetName:
        c.N(v, "fleet", 2, true);
        c.N(v, "objectType", 2, true);
        c.Text(v, "name");
        break;
    case rtLogPlanetRouting:
        c.N(v, "planet", 2, true);
        c.Bits(v, 4, {{"noResearch", 1}, {"packetTarget", 10}, {"packetWarp", 4}, {"routeTarget", 10}, {"reserved", 7}});
        break;
    case rtLogPlayerZpq1: {
        const auto size = c.fRead ? c.Remaining() : static_cast<std::size_t>(v.At("binaryLength").Number());
        Require(size <= cbWireZipProdQ1);
        if (c.fRead)
            v["binaryLength"] = SAVEVALUE(static_cast<std::int64_t>(size));
        // Orders patch only the supplied prefix. Omitted slots retain the
        // existing template when replayed; they are not disclosed zeroes.
        if (size >= 1)
            c.N(v, "noResearch", 1);
        if (size >= 2) {
            c.N(v, "count", 1);
            c.Array(v, "items", (size - 2) / 2, [&](SAVEVALUE &item, std::size_t) { c.Bits(item, 2, {{"item", 6}, {"count", 10}}); });
            if (size & 1)
                c.Object(v, "partialItem", [&](SAVEVALUE &item) { c.Bits(item, 1, {{"item", 6}, {"countLowBits", 2}}); });
        }
        break;
    }
    case rtMsgFilt: {
        const auto count = c.fRead ? c.Remaining() : static_cast<std::size_t>(v.At("byteCount").Number());
        if (c.fRead)
            v["byteCount"] = SAVEVALUE(static_cast<std::int64_t>(count));
        c.Array(v, "filters", count * 8, [&](SAVEVALUE &, std::size_t) {});
        auto &filters = std::get<SAVEVALUE::ARRAY>(v["filters"].value);
        for (std::size_t i = 0; i < count; i++) {
            auto b = c.fRead ? c.Word(1) : 0;
            for (unsigned bit = 0; bit < 8; bit++) {
                if (c.fRead)
                    filters[i * 8 + bit] = SAVEVALUE(bool(b & (1u << bit)));
                else if (std::get<bool>(filters[i * 8 + bit].value))
                    b |= 1u << bit;
            }
            if (!c.fRead)
                c.Word(1, b);
        }
        break;
    }
    case rtMsg: {
        if (c.fRead)
            v["messages"] = SAVEVALUE::Array();
        auto       &messages = std::get<SAVEVALUE::ARRAY>(v["messages"].value);
        std::size_t i = 0;
        while (c.fRead ? c.Remaining() != 0 : i < messages.size()) {
            if (c.fRead)
                messages.push_back(SAVEVALUE::Object());
            auto &msg = messages[i++];
            c.Bits(msg, 2, {{"message", 9}, {"wordMask", 7}});
            c.N(msg, "goto", 2);
            const auto id = msg.At("message").Number();
            Require(id >= 0 && id < cMessage);
            const auto count = rgcMsgArgs[id];
            Require(count >= 0 && count <= 7);
            c.Array(msg, "parameters", count, [&](SAVEVALUE &param, std::size_t j) {
                SAVEVALUE scalar = SAVEVALUE::Object();
                if (!c.fRead)
                    scalar["n"] = param;
                c.N(scalar, "n", (msg.At("wordMask").Number() & (1u << j)) ? 2 : 1);
                if (c.fRead)
                    param = scalar.At("n");
            });
        }
        break;
    }
    case rtPlrMsg: {
        c.N(v, "reservedLink", 4);
        c.N(v, "from", 2, true);
        c.N(v, "to", 2, true);
        c.N(v, "inReplyTo", 2, true);
        if (c.fRead) {
            const auto size = static_cast<std::int16_t>(c.Word(2));
            const auto count = static_cast<std::size_t>(size < 0 ? -int(size) : size);
            Require(c.Remaining() == count && count <= 1011);
            char text[1001]{};
            if (size >= 0)
                Require(FDecompressUserString(c.app, std::span(c.rgb).subspan(c.ib), text).has_value());
            else {
                Require(count != 0 && c.rgb.back() == std::byte{0});
                Require(count <= sizeof(text));
                std::memcpy(text, c.rgb.data() + c.ib, count);
                Require(std::strlen(text) + 1 == count);
            }
            v["packed"] = SAVEVALUE(size >= 0);
            v["text"] = SAVEVALUE(text);
            c.ib += count;
        } else {
            const auto &text = v.At("text").String();
            Require(text.size() <= 1000 && text.find('\0') == std::string::npos && FUtf8Valid(text));
            if (std::get<bool>(v.At("packed").value)) {
                std::array<std::byte, 1011> bytes{};
                const auto                  count = FCompressUserString(c.app, text, bytes);
                Require(count.has_value());
                c.Word(2, *count);
                for (std::size_t i = 0; i < *count; i++)
                    c.Word(1, std::to_integer<unsigned char>(bytes[i]));
            } else {
                c.Word(2, static_cast<std::uint16_t>(-static_cast<int>(text.size()) - 1));
                for (unsigned char ch : text)
                    c.Word(1, ch);
                c.Word(1);
            }
        }
        break;
    }
    case rtBtlData: {
        c.N(v, "id", 2);
        c.N(v, "players", 1);
        const auto count = c.N(v, "tokenCount", 1);
        c.N(v, "playerMask", 2);
        const auto size = c.N(v, "binaryLength", 2);
        c.N(v, "planet", 2);
        c.N(v, "x", 2, true);
        c.N(v, "y", 2, true);
        c.Array(v, "tokens", count, [&](SAVEVALUE &t, std::size_t) { Token(c, t); });
        if (c.fRead)
            v["events"] = SAVEVALUE::Array();
        auto       &events = std::get<SAVEVALUE::ARRAY>(v["events"].value);
        std::size_t i = 0;
        while (c.fRead ? c.Remaining() != 0 : i < events.size()) {
            if (c.fRead)
                events.push_back(SAVEVALUE::Object());
            auto &event = events[i++];
            c.N(event, "token", 1);
            c.N(event, "destination", 1);
            const auto kills = c.N(event, "killCount", 2, true);
            Require(kills >= 0);
            c.Bits(event, 2, {{"round", 4}, {"disengagement", 4}, {"attacker", 8}});
            c.Array(event, "kills", kills, [&](SAVEVALUE &k, std::size_t) {
                c.N(k, "token", 1);
                c.N(k, "weapon", 1);
                c.N(k, "ships", 2);
                c.N(k, "shield", 2);
                c.N(k, "damage", 2);
            });
        }
        Require(c.ib == static_cast<std::size_t>(size));
        break;
    }
    case rtAiData: {
        const auto size = c.N(v, "binaryLength", 2);
        if (c.fRead) {
            Require(c.rgb.size() == static_cast<std::size_t>(size));
            // History files don't carry their owner's race. An explicit owner
            // context disambiguates the Cybertron/Macinti planetary layout.
            Require(c.idAi.has_value());
            v["kind"] = SAVEVALUE(*c.idAi == idAiCybertron || *c.idAi == idAiMacinti ? "planetary" : "starbases");
        }
        if (v.At("kind").String() == "planetary") {
            c.Array(v, "planets", c.fRead ? c.Remaining() / 2 : c.Count(v, "planets"), [&](SAVEVALUE &p, std::size_t) {
                c.Bits(
                    p, 2,
                    {{"lastPacketDirection", 3}, {"builtColony", 1}, {"launchedPacket", 1}, {"packetTarget", 2}, {"needsScannerPacket", 1}, {"reserved", 8}});
            });
        } else {
            Require(v.At("kind").String() == "starbases");
            const auto count = c.N(v, "count", 2, true);
            Require(count >= 0 && count <= 64);
            c.Array(v, "starbases", count, [&](SAVEVALUE &b, std::size_t) {
                c.N(b, "planet", 2, true);
                c.N(b, "freighters", 2, true);
                c.Numbers(b, "fleetIds", 8, 2, true);
            });
        }
        Require(c.ib == static_cast<std::size_t>(size));
        break;
    }
    default:
        throw std::invalid_argument("unsupported save record");
    }
}
} // namespace

std::optional<SAVEVALUE> DecodeSaveFields(APPSESSION &app, RecordType rt, std::span<const std::byte> rgb, std::optional<std::int16_t> idAi) {
    try {
        FIELDS    c(app, true, rgb, idAi);
        SAVEVALUE v = SAVEVALUE::Object();
        Extended(c, rt, v);
        Require(c.ib == c.rgb.size());
        return v;
    } catch (const std::exception &) {
        return std::nullopt;
    }
}
std::optional<std::vector<std::byte>> EncodeSaveFields(APPSESSION &app, RecordType rt, const SAVEVALUE &fields) {
    try {
        FIELDS c(app, false);
        auto   v = fields;
        Extended(c, rt, v);
        return c.rgb;
    } catch (const std::exception &) {
        return std::nullopt;
    }
}
