#ifndef STARS_SAVEDOCUMENT_H
#define STARS_SAVEDOCUMENT_H
#include "structs.h"
#include "savevalue.h"
#ifndef STARS_MODULE_INTERFACE
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
#endif

// Save values own their storage. Only disclosed fields enter these values;
// absent detail is different from a disclosed zero. Native pointer-bearing
// PLANET/FLEET and heap-linked messages never belong in a document.
struct SAVETEXT {
    std::string sz;
    bool fPacked = false; // 2.85 spelling, retained for byte-exact re-emission.
};
struct SAVEPLAYER {
    std::int8_t iPlayer = 0, cShDef = 0;
    std::int16_t cPlanet = 0;
    std::uint16_t cFleet = 0, cshdefSB = 0, wMdPlr = 0;
    // PLAYER has no pointers. Only its fixed detailed prefix is used here;
    // public fields, names and relations have their own representation below.
    std::optional<PLAYER> plrDetail;
    std::vector<std::int8_t> rgmdRelation;
    SAVETEXT name, names;
};
struct SAVEDESIGNDETAIL {
    std::uint16_t dp = 0, turn = 0;
    std::uint32_t cBuilt = 0, cExist = 0;
    std::vector<HS> rghs;
};
struct SAVEDESIGN {
    std::uint16_t wFlags = 0;
    std::uint8_t ihuldef = 0, ibmp = 0;
    std::optional<SAVEDESIGNDETAIL> detail;
    std::optional<std::uint16_t> wtEmpty;
    SAVETEXT name;
};
struct SAVEMINERALS {
    std::uint16_t grWidth = 0; // two bits per value in the binary adapter
    std::array<std::int32_t, 5> rgwt{};
};
struct SAVEPLANETENV {
    std::uint8_t grLevel = 0;
    std::array<std::uint8_t, 3> rgpctMinLevel{}, rgMinConc{}, rgEnvVar{};
    std::optional<std::array<std::uint8_t, 3>> rgEnvVarOrig;
    std::optional<std::uint16_t> wGuesses;
};
struct SAVEPLANET {
    RTPLANET prefix{};
    std::optional<SAVEPLANETENV> environment;
    std::optional<SAVEMINERALS> minerals;
    std::optional<std::array<std::uint8_t, 8>> rgImprovements;
    std::optional<std::uint32_t> lStarbase;
    std::optional<std::uint8_t> isb;
    std::optional<std::uint16_t> wRouting;
    std::optional<std::int16_t> turn;
};
struct SAVEFLEETDETAIL {
    std::uint16_t grDamage = 0;
    std::array<std::uint16_t, 16> rgDamage{};
    std::uint8_t iplan = 0, cord = 0;
};
struct SAVEFLEETOBSERVATION {
    std::int32_t dirLong = 0, wtFleet = 0;
};
struct SAVEFLEET {
    std::int16_t id = 0, iPlayer = 0, idPlanet = 0;
    POINT16 pt{};
    std::uint16_t wFlags = 0, grShips = 0;
    std::array<std::int16_t, 16> rgcsh{};
    std::optional<SAVEMINERALS> cargo;
    std::variant<SAVEFLEETOBSERVATION, SAVEFLEETDETAIL> detail;
};
struct SAVEQUEUE { std::vector<PROD> rgprod; };
struct SAVEWAYPOINT { ORDER ord{}; };
struct SAVEBATTLEPLAN {
    BTLPLAN plan{};
    std::optional<SAVETEXT> name; // deletion records have no name or target word
};
struct SAVEWORD { std::uint16_t w = 0; };
struct SAVEDWORD { std::int32_t l = 0; };
struct SAVEEMPTY {};
// Explicit compatibility escape hatch for unsupported or noncanonical 2.85
// records. JSON requires a lossless semantic model and rejects these blobs.
struct SAVELEGACY285 { std::vector<std::byte> rgb; };
// Complete logical payloads with schema-checked named fields. Battle/AI values
// own their complete arrays; binary chunk lengths preserve original framing.
struct SAVEEXTENDED {
    SAVEVALUE fields = SAVEVALUE::Object();
    std::vector<std::uint16_t> rgcbParts;
};
using SAVEBODY = std::variant<SAVELEGACY285, SAVEEXTENDED, RTBOF, SAVEPLAYER, SAVEDESIGN,
    SAVEPLANET, SAVEFLEET, SAVEQUEUE, SAVEWAYPOINT, SAVEBATTLEPLAN, SAVETEXT,
    SCOREX, THING, RTHISTHDR, RTLOGHDR, SAVEWORD, SAVEDWORD, SAVEEMPTY>;
struct SAVERECORD {
    RecordType rt = rtEOF;
    SAVEBODY body = SAVEEMPTY{};
};
struct SAVESEGMENT {
    RTBOF header{}; // dtHost/dtTurn/dtLog/dtHist identify the snapshot's role
    std::vector<SAVERECORD> rgRecords; // EOF included; order is significant
    std::vector<STARPACK> rgStars; // XY coordinates follow the universe record without framing
};
struct SAVEDOCUMENT {
    std::vector<SAVESEGMENT> rgSegments; // retains appended player-turn segments
};

// Producer-side conversion, not an untrusted-file validator. Unmodeled or
// noncanonical payloads remain explicitly tagged SAVELEGACY285, losslessly.
SAVERECORD CaptureSaveRecord(APPSESSION &app, RecordType rt, std::span<const std::byte> rgb);
std::optional<std::vector<std::byte>> EncodeBinarySaveRecord(APPSESSION &app, const SAVERECORD &record);
// Writes to an already-open stream, without gameplay preparation or fresh RNG.
void WriteBinarySaveRecord(APPSESSION &app, const SAVERECORD &record);
void WriteBinarySaveDocument(APPSESSION &app, const SAVEDOCUMENT &document);
// Reject inconsistent envelopes before opening a destination. Uses the native
// file service; existing direct-write failure semantics, not atomic replacement.
bool FWriteBinarySaveDocument(APPSESSION &app, std::string_view szPath, const SAVEDOCUMENT &document);

// Reads an owned 2.85 image without publishing it into gameplay state. Checks
// framing/envelope only; normal game loaders still enforce semantic contracts.
std::optional<SAVEDOCUMENT> ReadOpenBinarySaveDocument(APPSESSION &app);
std::optional<SAVEDOCUMENT> ReadBinarySaveDocument(APPSESSION &app, std::string_view szPath);

// Captures a producer's plaintext records with scoped, thread-local effects.
// No document escapes if production fails. Producers must not open files.
SAVEDOCUMENT CaptureSaveDocument(APPSESSION &app, const std::function<void()> &pfnProduce);
// These are explicit preparation operations. They can update orders/messages
// and consume RNG once. Serialize the returned value to retry without repeating
// those effects. Data capture restores host visibility on exit.
SAVEDOCUMENT CaptureDataSave(APPSESSION &app, std::int16_t iPlayer);
SAVEDOCUMENT CaptureOrdersSave(APPSESSION &app, std::int16_t iPlayer);
SAVEDOCUMENT CaptureHistorySave(APPSESSION &app, std::int16_t iPlayer);
std::optional<SAVEVALUE> DecodeSaveFields(APPSESSION &app, RecordType rt, std::span<const std::byte> rgb, std::optional<std::int16_t> idAi = std::nullopt);
std::optional<std::vector<std::byte>> EncodeSaveFields(APPSESSION &app, RecordType rt, const SAVEVALUE &fields);
void NormalizeSaveDocument(APPSESSION &app, SAVEDOCUMENT &document, std::optional<std::int16_t> idAi = std::nullopt);
bool FValidateSaveDocument(APPSESSION &app, const SAVEDOCUMENT &document);
#endif
