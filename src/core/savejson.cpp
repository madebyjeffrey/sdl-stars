#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <cstring>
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
import stars.core;

namespace {
constexpr std::size_t cbJsonMax = 64 * 1024 * 1024;
void                  Check(bool f, const char *psz) {
    if (!f)
        throw std::invalid_argument(psz);
}
class JSONREADER {
    std::string_view sz;
    std::size_t      ich = 0, cValues = 0;
    void             Space() {
        while (ich < sz.size() && (sz[ich] == ' ' || sz[ich] == '\t' || sz[ich] == '\r' || sz[ich] == '\n'))
            ich++;
    }
    bool Take(char ch) {
        Space();
        if (ich < sz.size() && sz[ich] == ch) {
            ich++;
            return true;
        }
        return false;
    }
    unsigned Hex4() {
        unsigned n = 0;
        for (unsigned i = 0; i < 4; i++) {
            Check(ich < sz.size(), "unfinished Unicode escape");
            const char ch = sz[ich++];
            const int  digit = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
            Check(digit >= 0, "invalid Unicode escape");
            n = n * 16 + digit;
        }
        return n;
    }
    void Codepoint(std::string &out, unsigned n) {
        if (n < 0x80)
            out += char(n);
        else if (n < 0x800) {
            out += char(0xc0 | (n >> 6));
            out += char(0x80 | (n & 63));
        } else if (n < 0x10000) {
            out += char(0xe0 | (n >> 12));
            out += char(0x80 | ((n >> 6) & 63));
            out += char(0x80 | (n & 63));
        } else {
            out += char(0xf0 | (n >> 18));
            out += char(0x80 | ((n >> 12) & 63));
            out += char(0x80 | ((n >> 6) & 63));
            out += char(0x80 | (n & 63));
        }
    }
    std::string String() {
        Check(Take('"'), "expected a JSON string");
        std::string out;
        while (ich < sz.size()) {
            const unsigned char ch = sz[ich++];
            if (ch == '"') {
                Check(FUtf8Valid(out), "invalid UTF-8");
                return out;
            }
            Check(ch >= 32, "unescaped control character");
            if (ch != '\\') {
                out += char(ch);
                continue;
            }
            Check(ich < sz.size(), "unfinished escape");
            switch (sz[ich++]) {
            case '"':
                out += '"';
                break;
            case '\\':
                out += '\\';
                break;
            case '/':
                out += '/';
                break;
            case 'b':
                out += '\b';
                break;
            case 'f':
                out += '\f';
                break;
            case 'n':
                out += '\n';
                break;
            case 'r':
                out += '\r';
                break;
            case 't':
                out += '\t';
                break;
            case 'u': {
                unsigned n = Hex4();
                if (n >= 0xd800 && n <= 0xdbff) {
                    Check(ich + 2 <= sz.size() && sz.substr(ich, 2) == "\\u", "missing low surrogate");
                    ich += 2;
                    const auto low = Hex4();
                    Check(low >= 0xdc00 && low <= 0xdfff, "invalid low surrogate");
                    n = 0x10000 + ((n - 0xd800) << 10) + (low - 0xdc00);
                } else
                    Check(n < 0xdc00 || n > 0xdfff, "unpaired low surrogate");
                Codepoint(out, n);
                break;
            }
            default:
                throw std::invalid_argument("invalid JSON escape");
            }
        }
        throw std::invalid_argument("unfinished string");
    }
    SAVEVALUE Value(unsigned depth) {
        Check(depth <= 64 && ++cValues <= 2000000, "JSON nesting or value limit exceeded");
        Space();
        Check(ich < sz.size(), "missing JSON value");
        if (sz[ich] == '"')
            return SAVEVALUE(String());
        if (Take('{')) {
            auto  v = SAVEVALUE::Object();
            auto &obj = std::get<SAVEVALUE::OBJECT>(v.value);
            if (Take('}'))
                return v;
            do {
                auto key = String();
                Check(Take(':'), "missing colon");
                auto value = Value(depth + 1);
                Check(obj.emplace(std::move(key), std::move(value)).second, "duplicate object key");
                if (Take('}'))
                    return v;
            } while (Take(','));
            throw std::invalid_argument("unfinished object");
        }
        if (Take('[')) {
            auto  v = SAVEVALUE::Array();
            auto &arr = std::get<SAVEVALUE::ARRAY>(v.value);
            if (Take(']'))
                return v;
            do {
                arr.push_back(Value(depth + 1));
                if (Take(']'))
                    return v;
            } while (Take(','));
            throw std::invalid_argument("unfinished array");
        }
        for (auto literal : {std::string_view("null"), std::string_view("true"), std::string_view("false")}) {
            if (sz.substr(ich, literal.size()) == literal) {
                ich += literal.size();
                return literal == "null" ? SAVEVALUE{} : SAVEVALUE(literal == "true");
            }
        }
        const auto begin = ich;
        if (sz[ich] == '-')
            ich++;
        Check(ich < sz.size() && sz[ich] >= '0' && sz[ich] <= '9', "expected integer");
        if (sz[ich] == '0')
            ich++;
        else
            while (ich < sz.size() && sz[ich] >= '0' && sz[ich] <= '9')
                ich++;
        std::int64_t n = 0;
        const auto   result = std::from_chars(sz.data() + begin, sz.data() + ich, n);
        Check(result.ec == std::errc{} && result.ptr == sz.data() + ich, "integer out of range");
        return SAVEVALUE(n);
    }

  public:
    explicit JSONREADER(std::string_view text) : sz(text) {
        Check(sz.size() <= cbJsonMax, "JSON file is too large");
        if (sz.starts_with("\xef\xbb\xbf"))
            ich = 3;
    }
    SAVEVALUE Read() {
        auto v = Value(0);
        Space();
        Check(ich == sz.size(), "trailing data or non-integer number");
        return v;
    }
};
void JsonString(std::string &out, std::string_view sz) {
    Check(FUtf8Valid(sz), "invalid UTF-8");
    out += '"';
    for (unsigned char ch : sz) {
        if (ch == '"' || ch == '\\') {
            out += '\\';
            out += char(ch);
        } else if (ch < 32) {
            out += "\\u00";
            out += "0123456789abcdef"[ch >> 4];
            out += "0123456789abcdef"[ch & 15];
        } else
            out += char(ch);
    }
    out += '"';
}
void EmitJson(std::string &out, const SAVEVALUE &v, unsigned indent = 0) {
    if (std::holds_alternative<std::nullptr_t>(v.value))
        out += "null";
    else if (const auto *f = std::get_if<bool>(&v.value))
        out += *f ? "true" : "false";
    else if (const auto *n = std::get_if<std::int64_t>(&v.value))
        out += std::to_string(*n);
    else if (const auto *sz = std::get_if<std::string>(&v.value))
        JsonString(out, *sz);
    else if (const auto *arr = std::get_if<SAVEVALUE::ARRAY>(&v.value)) {
        out += '[';
        bool first = true;
        for (const auto &item : *arr) {
            if (!first)
                out += ", ";
            EmitJson(out, item, indent);
            first = false;
        }
        out += ']';
    } else {
        out += "{";
        bool first = true;
        for (const auto &[key, value] : std::get<SAVEVALUE::OBJECT>(v.value)) {
            if (!first)
                out += ',';
            out += '\n';
            out.append(indent + 2, ' ');
            JsonString(out, key);
            out += ": ";
            EmitJson(out, value, indent + 2);
            first = false;
        }
        if (!first) {
            out += '\n';
            out.append(indent, ' ');
        }
        out += '}';
    }
    Check(out.size() <= cbJsonMax, "JSON output is too large");
}
constexpr std::array<std::string_view, 47> rgszRecord = {"end",
                                                         "transferCargo8",
                                                         "transferCargo16",
                                                         "deleteWaypoint",
                                                         "insertWaypoint",
                                                         "updateWaypoint",
                                                         "player",
                                                         "universe",
                                                         "header",
                                                         "ordersHeader",
                                                         "repeatOrders",
                                                         "waypointTask",
                                                         "messages",
                                                         "planet",
                                                         "observedPlanet",
                                                         "",
                                                         "fleet",
                                                         "observedFleet",
                                                         "",
                                                         "waypoint",
                                                         "waypointPosition",
                                                         "name",
                                                         "selection",
                                                         "transferShips",
                                                         "splitFleet",
                                                         "transferCargo32",
                                                         "design",
                                                         "changeDesign",
                                                         "productionQueue",
                                                         "changeProductionQueue",
                                                         "battlePlan",
                                                         "battle",
                                                         "historyHeader",
                                                         "messageFilters",
                                                         "research",
                                                         "routing",
                                                         "password",
                                                         "mergeFleets",
                                                         "relations",
                                                         "continuation",
                                                         "playerMessage",
                                                         "aiHistory",
                                                         "fleetBattlePlan",
                                                         "thing",
                                                         "renameFleet",
                                                         "score",
                                                         "productionTemplate"};
void                                       Keys(const SAVEVALUE &v, std::initializer_list<std::string_view> keys) {
    const auto &obj = std::get<SAVEVALUE::OBJECT>(v.value);
    Check(obj.size() == keys.size(), "unexpected or missing object fields");
    for (auto key : keys)
        v.At(key);
}
void ValidateReferences(const SAVEDOCUMENT &document) {
    for (const auto &segment : document.rgSegments) {
        const auto &h = segment.header;
        Check(h.iPlayer >= -1 && h.iPlayer < 16, "invalid player in file header");
        if (h.dt == dtTurn || h.dt == dtLog || h.dt == dtHist)
            Check(h.iPlayer >= 0, "player file requires an owner");
        std::set<int>    planets, fleets, players;
        std::vector<int> routes;
        for (const auto &record : segment.rgRecords) {
            if (const auto *p = std::get_if<SAVEPLANET>(&record.body)) {
                Check(p->prefix.id >= 0 && p->prefix.id < 1024, "invalid planet id");
                Check(planets.insert(p->prefix.id).second, "duplicate planet id");
                Check(p->prefix.iPlayer >= -1 && p->prefix.iPlayer < 16, "invalid planet owner");
                if (p->wRouting && (*p->wRouting & 1023) != 0)
                    routes.push_back(*p->wRouting & 1023);
            } else if (const auto *p = std::get_if<SAVEFLEET>(&record.body)) {
                Check(p->id >= 0 && p->id < 8192 && p->iPlayer >= 0 && p->iPlayer < 16, "invalid fleet identity");
                Check(fleets.insert(p->id).second, "duplicate fleet id");
            } else if (const auto *p = std::get_if<SAVEPLAYER>(&record.body)) {
                Check(p->iPlayer >= (h.dt == dtRace ? -1 : 0) && p->iPlayer < 16, "invalid player id");
                Check(players.insert(p->iPlayer).second, "duplicate player id");
            } else if (const auto *p = std::get_if<SAVEDESIGN>(&record.body)) {
                Check(p->ihuldef <= ihuldefDeathStart, "unknown hull");
            }
        }
        if (h.dt == dtHost)
            for (auto id : routes)
                Check(planets.contains(id), "route refers to a missing planet");
    }
}
SAVEVALUE JsonValue(APPSESSION &app, const SAVEDOCUMENT &document) {
    Check(FValidateSaveDocument(app, document), "inconsistent save document");
    ValidateReferences(document);
    auto root = SAVEVALUE::Object();
    root["format"] = SAVEVALUE("sdl-stars");
    root["schemaVersion"] = SAVEVALUE(std::int64_t{1});
    root["segments"] = SAVEVALUE::Array();
    for (const auto &segment : document.rgSegments) {
        auto       value = SAVEVALUE::Object();
        const auto header = EncodeBinarySaveRecord(app, {rtBOF, segment.header});
        Check(header.has_value(), "invalid header");
        const auto fields = DecodeSaveFields(app, rtBOF, *header);
        Check(fields.has_value(), "unsupported header");
        value["header"] = *fields;
        value["records"] = SAVEVALUE::Array();
        if (segment.header.dt == dtXY) {
            value["stars"] = SAVEVALUE::Array();
            for (const auto &star : segment.rgStars) {
                auto item = SAVEVALUE::Object();
                item["dx"] = SAVEVALUE(std::int64_t(star.dx));
                item["y"] = SAVEVALUE(std::int64_t(star.y));
                item["nameId"] = SAVEVALUE(std::int64_t(star.id));
                std::get<SAVEVALUE::ARRAY>(value["stars"].value).push_back(std::move(item));
            }
        }
        for (const auto &record : segment.rgRecords) {
            const auto rt = static_cast<unsigned>(record.rt);
            Check(rt < rgszRecord.size() && !rgszRecord[rt].empty(), "unknown record type");
            auto item = SAVEVALUE::Object();
            item["type"] = SAVEVALUE(std::string(rgszRecord[rt]));
            const auto encoded = EncodeBinarySaveRecord(app, record);
            Check(encoded.has_value(), "invalid record");
            const auto *extended = std::get_if<SAVEEXTENDED>(&record.body);
            const auto  data = extended ? std::optional(extended->fields) : DecodeSaveFields(app, record.rt, *encoded);
            if (!data)
                throw std::invalid_argument("record has no semantic model: " + std::string(rgszRecord[rt]));
            const auto check = EncodeSaveFields(app, record.rt, *data);
            Check(check && *check == *encoded, "record cannot be represented losslessly");
            if (extended) {
                const auto ai =
                    record.rt == rtAiData ? std::optional<std::int16_t>(data->At("kind").String() == "planetary" ? idAiCybertron : idAiRobotoid) : std::nullopt;
                const auto canonical = DecodeSaveFields(app, record.rt, *encoded, ai);
                Check(canonical && *canonical == *data, "unexpected or inconsistent owned record fields");
            }
            item["data"] = *data;
            if (extended && !extended->rgcbParts.empty()) {
                item["binaryChunks"] = SAVEVALUE::Array();
                for (auto cb : extended->rgcbParts)
                    std::get<SAVEVALUE::ARRAY>(item["binaryChunks"].value).push_back(SAVEVALUE(std::int64_t(cb)));
            }
            std::get<SAVEVALUE::ARRAY>(value["records"].value).push_back(std::move(item));
        }
        std::get<SAVEVALUE::ARRAY>(root["segments"].value).push_back(std::move(value));
    }
    return root;
}
SAVEDOCUMENT Document(APPSESSION &app, const SAVEVALUE &root, bool fEditable = false) {
    Keys(root, {"format", "schemaVersion", "segments"});
    Check(root.At("format").String() == "sdl-stars", "unrecognized JSON file format");
    Check(root.At("schemaVersion").Number() == 1, "unsupported JSON schema version");
    SAVEDOCUMENT document;
    for (const auto &value : std::get<SAVEVALUE::ARRAY>(root.At("segments").value)) {
        SAVESEGMENT segment;
        const auto  header = EncodeSaveFields(app, rtBOF, value.At("header"));
        Check(header && FDecodeBof(*header, segment.header), "invalid file header");
        if (segment.header.dt == dtXY) {
            Keys(value, {"header", "records", "stars"});
            for (const auto &item : std::get<SAVEVALUE::ARRAY>(value.At("stars").value)) {
                Keys(item, {"dx", "y", "nameId"});
                const auto dx = item.At("dx").Number(), y = item.At("y").Number(), id = item.At("nameId").Number();
                Check(dx >= 0 && dx <= 1023 && y >= 0 && y <= 4095 && id >= 0 && id <= 1023, "invalid star coordinates");
                STARPACK star{};
                star.dx = dx;
                star.y = y;
                star.id = id;
                segment.rgStars.push_back(star);
            }
        } else
            Keys(value, {"header", "records"});
        for (const auto &item : std::get<SAVEVALUE::ARRAY>(value.At("records").value)) {
            const auto &obj = std::get<SAVEVALUE::OBJECT>(item.value);
            const bool  parts = obj.contains("binaryChunks");
            if (parts)
                Keys(item, {"type", "data", "binaryChunks"});
            else
                Keys(item, {"type", "data"});
            const auto &type = item.At("type").String();
            const auto  found = std::find(rgszRecord.begin(), rgszRecord.end(), type);
            Check(!type.empty() && found != rgszRecord.end(), "unknown record type");
            const auto  rt = static_cast<RecordType>(found - rgszRecord.begin());
            const auto &data = item.At("data");
            const auto  rgb = EncodeSaveFields(app, rt, data);
            Check(rgb.has_value(), "missing, invalid or out-of-range record field");
            const auto ai = rt == rtAiData ? std::optional<std::int16_t>(data.At("kind").String() == "planetary" ? idAiCybertron : idAiRobotoid) : std::nullopt;
            const auto canonical = DecodeSaveFields(app, rt, *rgb, ai);
            Check(canonical && *canonical == data, "unexpected or inconsistent record fields");
            if (rt == rtBtlData || rt == rtAiData) {
                SAVEEXTENDED ext{data, {}};
                if (parts)
                    for (const auto &part : std::get<SAVEVALUE::ARRAY>(item.At("binaryChunks").value)) {
                        const auto cb = part.Number();
                        Check(cb >= 0 && cb <= 1023, "invalid binary chunk size");
                        ext.rgcbParts.push_back(static_cast<std::uint16_t>(cb));
                    }
                else
                    for (std::size_t ib = 0; ib < rgb->size(); ib += 1023)
                        ext.rgcbParts.push_back(static_cast<std::uint16_t>(std::min<std::size_t>(1023, rgb->size() - ib)));
                if (fEditable && parts) {
                    std::size_t cbTotal = 0;
                    for (auto cb : ext.rgcbParts) cbTotal += cb;
                    if (cbTotal != rgb->size()) {
                        ext.rgcbParts.clear();
                        for (std::size_t ib = 0; ib < rgb->size(); ib += 1023)
                            ext.rgcbParts.push_back(static_cast<std::uint16_t>(std::min<std::size_t>(1023, rgb->size() - ib)));
                    }
                }
                Check(!ext.rgcbParts.empty(), "missing binary chunks");
                segment.rgRecords.push_back({rt, std::move(ext)});
            } else {
                Check(!parts, "unexpected chunk metadata");
                segment.rgRecords.push_back(CaptureSaveRecord(app, rt, *rgb));
            }
        }
        document.rgSegments.push_back(std::move(segment));
    }
    Check(FValidateSaveDocument(app, document), "inconsistent save document");
    ValidateReferences(document);
    // Header keys and all field shapes must survive canonical interpretation.
    const auto canonical = JsonValue(app, document);
    for (std::size_t i = 0; i < document.rgSegments.size(); i++)
        Check(std::get<SAVEVALUE::ARRAY>(canonical.At("segments").value)[i].At("header") ==
                  std::get<SAVEVALUE::ARRAY>(root.At("segments").value)[i].At("header"),
              "unexpected header fields");
    return document;
}
void Error(std::string *psz, const std::exception &error) {
    if (psz)
        *psz = error.what();
}
std::optional<std::string> ReadText(std::string_view path) {
    NATIVEFILEOWNER file(PfNativeOpen(path, NATIVEFILEMODE::read), ICloseNativeFile);
    if (!file)
        return std::nullopt;
    const auto size = CbNativeFile(file.get());
    if (!size || *size < 0 || *size > static_cast<std::int64_t>(cbJsonMax))
        return std::nullopt;
    std::string text(static_cast<std::size_t>(*size), '\0');
    if (CbReadNativeFile(file.get(), std::as_writable_bytes(std::span(text))) != text.size())
        return std::nullopt;
    return text;
}
} // namespace

std::optional<std::string> JsonFromSaveDocument(APPSESSION &app, const SAVEDOCUMENT &document, std::string *pszError) {
    if (pszError)
        pszError->clear();
    try {
        auto        value = EditableSaveValue(JsonValue(app, document));
        std::string out;
        EmitJson(out, value);
        out += '\n';
        return out;
    } catch (const std::exception &error) {
        Error(pszError, error);
        return std::nullopt;
    }
}
std::optional<SAVEDOCUMENT> SaveDocumentFromJson(APPSESSION &app, std::string_view szJson, std::string *pszError) {
    if (pszError)
        pszError->clear();
    try {
        auto value = JSONREADER(szJson).Read();
        const bool fEditable = value.At("schemaVersion").Number() == 2;
        return Document(app, ExpandSaveValue(app, std::move(value)), fEditable);
    } catch (const std::exception &error) {
        Error(pszError, error);
        return std::nullopt;
    }
}
std::optional<SAVEDOCUMENT> ReadSaveDocument(APPSESSION &app, std::string_view szPath, std::string *pszError, std::optional<std::int16_t> idAi) {
    if (pszError)
        pszError->clear();
    std::unique_ptr<NATIVEFAMILY> family;
    if (const auto base = SzNativeFamilyBase(szPath)) {
        family = std::make_unique<NATIVEFAMILY>(*base);
        if (!*family) { if (pszError) *pszError = "save family is busy or recovery failed"; return std::nullopt; }
    }
    const auto text = ReadText(szPath);
    if (!text) {
        if (pszError)
            *pszError = "unable to read save file";
        return std::nullopt;
    }
    if (text->starts_with("\xd9\xd9\xf7"))
        return SaveDocumentFromCbor(app, *text, pszError);
    auto prefix = std::string_view(*text);
    if (prefix.starts_with("\xef\xbb\xbf"))
        prefix.remove_prefix(3);
    const auto first = prefix.find_first_not_of(" \t\r\n");
    if (first != std::string_view::npos && prefix[first] == '{')
        return SaveDocumentFromJson(app, *text, pszError);
    auto document = ReadBinarySaveDocument(app, szPath);
    if (!document) {
        if (pszError)
            *pszError = "invalid binary save file";
        return std::nullopt;
    }
    if (!idAi && document->rgSegments.front().header.dt == dtHist) {
        const auto  owner = document->rgSegments.front().header.iPlayer;
        std::string base(szPath);
        const auto  dot = base.rfind('.');
        if (dot != std::string::npos) {
            base.resize(dot);
            for (const auto &suffix : {".m" + std::to_string(owner + 1), std::string(".hst")}) {
                const auto companionText = ReadText(base + suffix);
                if (!companionText)
                    continue;
                auto prefix = std::string_view(*companionText);
                if (prefix.starts_with("\xef\xbb\xbf"))
                    prefix.remove_prefix(3);
                const auto first = prefix.find_first_not_of(" \t\r\n");
                auto       companion = companionText->starts_with("\xd9\xd9\xf7") ? SaveDocumentFromCbor(app, *companionText) : first != std::string_view::npos && prefix[first] == '{' ? SaveDocumentFromJson(app, *companionText)
                                                                                               : ReadBinarySaveDocument(app, base + suffix);
                if (!companion || companion->rgSegments.front().header.lidGame != document->rgSegments.front().header.lidGame)
                    continue;
                for (const auto &segment : companion->rgSegments)
                    for (const auto &record : segment.rgRecords) {
                        if (const auto *player = std::get_if<SAVEPLAYER>(&record.body); player && player->iPlayer == owner && player->plrDetail)
                            idAi = static_cast<std::int16_t>(player->plrDetail->idAi);
                    }
                if (idAi)
                    break;
            }
        }
    }
    NormalizeSaveDocument(app, *document, idAi);
    return document;
}
static bool FPublishSaveDocument(APPSESSION &app, std::string_view szPath, const SAVEDOCUMENT &document, SAVEFORMAT format, std::string *pszError,
                                 NATIVEFILEOWNER *lpSource = nullptr) {
    if (pszError)
        pszError->clear();
    if (format != SAVEFORMAT::binary && format != SAVEFORMAT::json && format != SAVEFORMAT::cbor) {
        if (pszError)
            *pszError = "unknown save format";
        return false;
    }
    if (FFileExists(szPath) && FFileReadOnly(szPath)) {
        if (pszError)
            *pszError = "save destination is read-only";
        return false;
    }
    if (!FValidateSaveDocument(app, document)) {
        if (pszError)
            *pszError = "invalid save document";
        return false;
    }
    const auto text = format == SAVEFORMAT::cbor ? CborFromSaveDocument(app, document, pszError) : format == SAVEFORMAT::json ? JsonFromSaveDocument(app, document, pszError) : std::optional<std::string>(std::string{});
    if (!text)
        return false;
    auto temp = NftNativeCreateTemp(std::string(szPath) + ".XXXXXX");
    if (!temp.lpfile) {
        if (pszError)
            *pszError = "unable to create save staging file";
        return false;
    }
    bool ok;
    if (format == SAVEFORMAT::binary) {
        temp.lpfile.reset();
        ok = FWriteBinarySaveDocument(app, temp.szPath, document);
        temp.lpfile.reset(PfNativeOpenFlags(temp.szPath, {.mdAccess = NATIVEFILEACCESS::readWrite, .fNative = true}));
        ok = ok && temp.lpfile;
    } else
        ok = CbWriteNativeFile(temp.lpfile.get(), std::as_bytes(std::span(*text))) == text->size();
    ok = ok && (!FFileExists(szPath) || ICopyNativePermissions(temp.lpfile.get(), szPath) == 0) && ISyncNativeFile(temp.lpfile.get()) == 0;
    temp.lpfile.reset();
    if (ok) {
        // Windows replacement requires releasing the source handle. Keep its
        // requested sharing policy through validation and durable staging.
        if (lpSource)
            lpSource->reset();
        ok = IRenameNativePath(temp.szPath, szPath, true, true) == 0;
    }
    if (!ok) {
        IRemoveNativePath(temp.szPath, false);
        if (pszError)
            *pszError = "unable to publish save";
    }
    return ok;
}

bool FWriteSaveDocument(APPSESSION &app, std::string_view szPath, const SAVEDOCUMENT &document, SAVEFORMAT format, std::string *pszError) {
    std::unique_ptr<NATIVEFAMILY> family;
    if (const auto base = SzNativeFamilyBase(szPath)) {
        family = std::make_unique<NATIVEFAMILY>(*base, true);
        if (!*family) { if (pszError) *pszError = "save family is busy or recovery failed"; return false; }
    }
    const bool fSaved = FPublishSaveDocument(app, szPath, document, format, pszError);
    if (!fSaved) return false;
    if (family && !family->Commit()) { if (pszError) *pszError = "save family commit failed"; return false; }
    return true;
}

namespace {
// Recognize structured inputs while preserving ordinary binary/text streams.
bool FJsonPrefix(unsigned char ch) { return ch == '{' || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == 0xef || ch == 0xd9; }
} // namespace
bool FDocumentStream(const APPSESSION &app) noexcept {
    return !app.state.fSaveCodec && app.state.saveStream && !app.state.vlpMemStream;
}
namespace {
void PutDocumentItem(SAVESTREAM &stream, std::variant<SAVERECORD, STARPACK> value, std::size_t cb) {
    if (!stream.fWrite) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    if (stream.iItem == stream.rgItems.size()) {
        stream.rgItems.push_back({std::move(value), stream.cb, cb});
        stream.cb += cb;
    } else {
        auto &item = stream.rgItems[stream.iItem];
        // In-place marks replace a header or player record of the same width.
        if (item.cb != cb) StarsThrowError(starsErrorFile, idsErrorWritingFile);
        item.value = std::move(value);
    }
    stream.iItem++;
}
void PutDocumentRecord(APPSESSION &app, SAVESTREAM &stream, const SAVERECORD &record) {
    const auto rgb = EncodeBinarySaveRecord(app, record);
    if (!rgb) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    if (const auto *extended = std::get_if<SAVEEXTENDED>(&record.body); extended && !extended->rgcbParts.empty()) {
        std::size_t ib = 0;
        for (auto cb : extended->rgcbParts) {
            if (cb > 1023 || ib + cb > rgb->size()) StarsThrowError(starsErrorFile, idsErrorWritingFile);
            const auto rt = ib == 0 ? record.rt : record.rt == rtBtlData ? rtContinue : record.rt;
            PutDocumentItem(stream, SAVERECORD{rt, SAVELEGACY285{{rgb->begin() + ib, rgb->begin() + ib + cb}}}, cb + cbWireHdr);
            ib += cb;
        }
        if (ib != rgb->size()) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    } else {
        if (rgb->size() > 1023) StarsThrowError(starsErrorFile, idsErrorWritingFile);
        PutDocumentItem(stream, record, rgb->size() + cbWireHdr);
    }
}
SAVEDOCUMENT DocumentFromStream(APPSESSION &app, SAVESTREAM &stream) {
    SAVEDOCUMENT document;
    for (auto &item : stream.rgItems) {
        if (auto *record = std::get_if<SAVERECORD>(&item.value)) {
            if (record->rt == rtBOF) {
                const auto *header = std::get_if<RTBOF>(&record->body);
                if (!header) StarsThrowError(starsErrorFile, idsErrorWritingFile);
                document.rgSegments.push_back({*header, {}, {}});
            } else {
                if (document.rgSegments.empty()) StarsThrowError(starsErrorFile, idsErrorWritingFile);
                document.rgSegments.back().rgRecords.push_back(std::move(*record));
            }
        } else {
            if (document.rgSegments.empty() || document.rgSegments.back().header.dt != dtXY ||
                document.rgSegments.back().rgRecords.empty() || document.rgSegments.back().rgRecords.back().rt != rtGame)
                StarsThrowError(starsErrorFile, idsErrorWritingFile);
            document.rgSegments.back().rgStars.push_back(std::get<STARPACK>(item.value));
        }
    }
    NormalizeSaveDocument(app, document);
    if (!FValidateSaveDocument(app, document)) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    return document;
}
}
void ReadDocumentRecord(APPSESSION &app) {
    auto &stream = *app.state.saveStream;
    if (stream.iItem >= stream.rgItems.size()) StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
    const auto *record = std::get_if<SAVERECORD>(&stream.rgItems[stream.iItem].value);
    if (!record) StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
    const auto rgb = EncodeBinarySaveRecord(app, *record);
    if (!rgb || rgb->size() > 1023) StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
    app.state.hdrCur.rt = record->rt;
    app.state.hdrCur.cb = rgb->size();
    if (!rgb->empty()) std::memcpy(app.state.rgbCur, rgb->data(), rgb->size());
    stream.iItem++;
}
void WriteDocumentRecord(APPSESSION &app, const SAVERECORD &record) {
    PutDocumentRecord(app, *app.state.saveStream, record);
}
void ReadDocumentStars(APPSESSION &app, std::span<std::byte> rgb) {
    auto &stream = *app.state.saveStream;
    if (rgb.size() % cbWireStarpack != 0) StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
    while (!rgb.empty()) {
        if (stream.iItem >= stream.rgItems.size()) StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
        const auto *star = std::get_if<STARPACK>(&stream.rgItems[stream.iItem].value);
        if (!star || !FEncodeStarpack(*star, rgb.first(cbWireStarpack))) StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
        stream.iItem++;
        rgb = rgb.subspan(cbWireStarpack);
    }
}
void WriteDocumentStars(APPSESSION &app, std::span<const std::byte> rgb) {
    if (rgb.size() % cbWireStarpack != 0) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    while (!rgb.empty()) {
        STARPACK star{};
        if (!FDecodeStarpack(rgb.first(cbWireStarpack), star)) StarsThrowError(starsErrorFile, idsErrorWritingFile);
        PutDocumentItem(*app.state.saveStream, star, cbWireStarpack);
        rgb = rgb.subspan(cbWireStarpack);
    }
}
std::int64_t LSeekSaveStream(APPSESSION &app, std::int64_t ib, NATIVESEEKORIGIN origin) {
    if (!FDocumentStream(app)) return LSeekFile(app.state.hf, ib, origin);
    auto &stream = *app.state.saveStream;
    const auto ibCur = stream.iItem == stream.rgItems.size() ? stream.cb : stream.rgItems[stream.iItem].ib;
    const auto ibBase = origin == NATIVESEEKORIGIN::begin ? 0 : origin == NATIVESEEKORIGIN::current ? ibCur : stream.cb;
    if (ib < -ibBase || ib > stream.cb - ibBase) return -1;
    ib += ibBase;
    if (ib == stream.cb) { stream.iItem = stream.rgItems.size(); return ib; }
    const auto item = std::lower_bound(stream.rgItems.begin(), stream.rgItems.end(), ib,
        [](const SAVESTREAMITEM &item, std::int64_t offset) { return item.ib < offset; });
    if (item == stream.rgItems.end() || item->ib != ib) return -1;
    stream.iItem = item - stream.rgItems.begin();
    return ib;
}
std::optional<std::int64_t> CbSaveStream(APPSESSION &app) {
    return FDocumentStream(app) ? std::optional(app.state.saveStream->cb) : CbFileSize(app.state.hf);
}
void OpenJsonSaveStream(APPSESSION &app, std::string_view szPath) {
    app.state.saveStream.reset();
    app.state.lpSaveFamily.reset();
    if (const auto base = SzNativeFamilyBase(szPath)) {
        app.state.fSaveFamilyWrite = true;
        app.state.lpSaveFamily = std::make_unique<NATIVEFAMILY>(*base, true);
        if (!*app.state.lpSaveFamily) { app.state.lpSaveFamily.reset(); StarsThrowError(starsErrorFile, idsCantOpenFile); }
    }
    if (FFileExists(szPath) && FFileReadOnly(szPath)) StarsThrowError(starsErrorFile, idsCantOpenFile);
    app.state.hf = -1;
    app.state.saveStream.emplace();
    app.state.saveStream->szPath = szPath;
    app.state.saveStream->format = app.state.saveFormat;
    app.state.saveStream->fWrite = true;
}
void AdaptJsonSaveInput(APPSESSION &app, std::string_view szPath, bool fWrite) {
    std::byte first{};
    const auto count = CbReadFile(app.state.hf, std::span(&first, 1));
    LSeekFile(app.state.hf, 0, NATIVESEEKORIGIN::begin);
    if (!count || *count != 1 || !FJsonPrefix(std::to_integer<unsigned char>(first))) return;
    StarsRecoveryScope recovery;
    try {
        const auto size = CbFileSize(app.state.hf);
        if (!size || *size < 0 || *size > static_cast<std::int64_t>(cbJsonMax))
            StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
        std::string text(static_cast<std::size_t>(*size), '\0');
        if (CbReadFile(app.state.hf, std::as_writable_bytes(std::span(text))) != text.size())
            StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
        auto prefix = std::string_view(text);
        if (prefix.starts_with("\xef\xbb\xbf")) prefix.remove_prefix(3);
        const auto firstValue = prefix.find_first_not_of(" \t\r\n");
        if (!text.starts_with("\xd9\xd9\xf7") && (firstValue == std::string_view::npos || prefix[firstValue] != '{')) {
            LSeekFile(app.state.hf, 0, NATIVESEEKORIGIN::begin);
            return;
        }
        const bool fCbor = text.starts_with("\xd9\xd9\xf7");
        const auto document = fCbor ? SaveDocumentFromCbor(app, text) : SaveDocumentFromJson(app, text);
        if (!document) StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
        SAVESTREAM stream;
        stream.szPath = szPath;
        stream.format = fCbor ? SAVEFORMAT::cbor : SAVEFORMAT::json;
        stream.fWrite = true;
        for (const auto &segment : document->rgSegments) {
            PutDocumentRecord(app, stream, {rtBOF, segment.header});
            for (const auto &record : segment.rgRecords) {
                PutDocumentRecord(app, stream, record);
                if (record.rt == rtGame && segment.header.dt == dtXY)
                    for (const auto &star : segment.rgStars) PutDocumentItem(stream, star, cbWireStarpack);
            }
        }
        stream.iItem = 0;
        stream.fWrite = fWrite;
        app.state.saveStream = std::move(stream);
    } catch (...) {
        CloseFile(app.state.hf);
        app.state.hf = -1;
        throw;
    }
}
void PublishJsonSaveStream(APPSESSION &app) {
    if (!app.state.saveStream) return;
    auto stream = std::move(*app.state.saveStream);
    app.state.saveStream.reset();
    if (!stream.fWrite) return;
    try {
        const auto document = DocumentFromStream(app, stream);
        // Keep the original sharing handle until the adjacent image is durable.
        stream.lpSource = NfoTakeFile(app.state.hf);
        app.state.hf = -1;
        if (!FPublishSaveDocument(app, stream.szPath, document, stream.format, nullptr, &stream.lpSource))
            StarsThrowError(starsErrorFile, idsErrorWritingFile);
    } catch (...) {
        CloseFile(app.state.hf);
        app.state.hf = -1;
        app.state.lpSaveFamily.reset();
        FileError(app, idsErrorWritingFile);
        throw;
    }
}
void AbortJsonSaveStream(APPSESSION &app) noexcept {
    if ((app.state.saveStream || (app.state.lpSaveFamily && app.state.fSaveFamilyWrite)) && app.state.hf != -1) {
        CloseFile(app.state.hf);
        app.state.hf = -1;
    }
    app.state.saveStream.reset();
    app.state.lpSaveFamily.reset();
}

NATIVEFILE *PfOpenSaveImage(std::string_view szPath) {
    std::unique_ptr<NATIVEFAMILY> family;
    if (const auto base = SzNativeFamilyBase(szPath)) {
        family = std::make_unique<NATIVEFAMILY>(*base);
        if (!*family) return nullptr;
    }
    NATIVEFILEOWNER file(PfNativeOpen(szPath, NATIVEFILEMODE::read), ICloseNativeFile);
    if (!file)
        return nullptr;
    std::byte  first{};
    const auto count = CbReadNativeFile(file.get(), std::span(&first, 1));
    LSeekNativeFile(file.get(), 0, NATIVESEEKORIGIN::begin);
    if (!count || *count != 1 || !FJsonPrefix(std::to_integer<unsigned char>(first)))
        {
            if (!family) return file.release();
            auto copy = NfoNativeTemporary();
            if (!copy) return nullptr;
            std::array<std::byte, 65536> rgb;
            for (;;) {
                const auto cb = CbReadNativeFile(file.get(), rgb);
                if (!cb) return nullptr;
                if (*cb == 0) break;
                if (CbWriteNativeFile(copy.get(), std::span(rgb).first(*cb)) != cb) return nullptr;
            }
            if (LSeekNativeFile(copy.get(), 0, NATIVESEEKORIGIN::begin) != 0) return nullptr;
            return copy.release();
        }
    const auto text = ReadText(szPath);
    if (!text)
        return nullptr;
    auto prefix = std::string_view(*text);
    if (prefix.starts_with("\xef\xbb\xbf"))
        prefix.remove_prefix(3);
    const auto firstValue = prefix.find_first_not_of(" \t\r\n");
    if (!text->starts_with("\xd9\xd9\xf7") && (firstValue == std::string_view::npos || prefix[firstValue] != '{'))
        return file.release();
    // Inspection has no gameplay owner. A short-lived session isolates its
    // file tokens and XOR scratch from the open desktop game.
    auto       codec = std::make_unique<APPSESSION>();
    const auto document = text->starts_with("\xd9\xd9\xf7") ? SaveDocumentFromCbor(*codec, *text) : SaveDocumentFromJson(*codec, *text);
    if (!document)
        return nullptr;
    codec->state.hf = HfTemporaryFile();
    if (codec->state.hf == -1)
        return nullptr;
    StarsFileGuard     close(codec->state.hf);
    StarsRecoveryScope recovery;
    try {
        WriteBinarySaveDocument(*codec, *document);
        const auto size = CbFileSize(codec->state.hf);
        if (!size || *size < 0 || *size > static_cast<std::int64_t>(cbJsonMax))
            return nullptr;
        std::vector<std::byte> rgb(static_cast<std::size_t>(*size));
        LSeekFile(codec->state.hf, 0, NATIVESEEKORIGIN::begin);
        if (CbReadFile(codec->state.hf, rgb) != rgb.size())
            return nullptr;
        auto result = NfoNativeTemporary();
        if (!result || CbWriteNativeFile(result.get(), rgb) != rgb.size() || LSeekNativeFile(result.get(), 0, NATIVESEEKORIGIN::begin) != 0)
            return nullptr;
        return result.release();
    } catch (const StarsError &) {
        return nullptr;
    }
}

std::optional<SAVEVALUE> SaveValueFromJson(std::string_view sz, std::string *pszError) {
    if (pszError) pszError->clear();
    try { return JSONREADER(sz).Read(); }
    catch (const std::exception &error) { Error(pszError, error); return std::nullopt; }
}

std::optional<std::string> JsonFromSaveValue(const SAVEVALUE &value, std::string *pszError) {
    if (pszError) pszError->clear();
    try {
        std::string sz;
        EmitJson(sz, value);
        sz += '\n';
        return sz;
    } catch (const std::exception &error) { Error(pszError, error); return std::nullopt; }
}

std::optional<std::string> CborFromSaveDocument(APPSESSION &app, const SAVEDOCUMENT &document, std::string *pszError) {
    if (pszError) pszError->clear();
    try { return CborFromSaveValue(EditableSaveValue(JsonValue(app, document)), pszError); }
    catch (const std::exception &error) { Error(pszError, error); return std::nullopt; }
}
std::optional<SAVEDOCUMENT> SaveDocumentFromCbor(APPSESSION &app, std::string_view rgb, std::string *pszError) {
    if (pszError) pszError->clear();
    try {
        auto value = SaveValueFromCbor(rgb, pszError);
        if (!value) return std::nullopt;
        const bool fEditable = value->At("schemaVersion").Number() == 2;
        return Document(app, ExpandSaveValue(app, std::move(*value)), fEditable);
    } catch (const std::exception &error) { Error(pszError, error); return std::nullopt; }
}

std::int16_t FWritePlayerFiles(APPSESSION &app, std::string_view szBase, std::int16_t iPlayer) {
    const auto fWriteTurnNum = app.state.gd.fWriteTurnNum;
    bool fReported = false;
    NATIVEFAMILY family(szBase, true);
    if (family) {
        if (FWriteLogFile(app, szBase, iPlayer) && FWriteHistFile(app, iPlayer)) {
            if (family.Commit()) return 1;
        } else {
            fReported = family.Rollback();
        }
    } else {
        // A blocked destination can prevent the journal from starting.
        for (const auto dt : {dtHist, dtLog}) {
            SetSzWorkFromDt(app, dt, iPlayer);
            const auto info = IGetNativeFileInfo(app.state.szWork, NATIVELINKMODE::inspect);
            if (info && !info->fRegular) break;
        }
    }
    app.state.game.fDirty = 1;
    app.state.gd.fWriteTurnNum = fWriteTurnNum;
    if (!fReported) FileError(app, idsErrorWritingFile);
    return 0;
}
