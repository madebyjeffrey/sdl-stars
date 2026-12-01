#ifndef STARS_SAVEFORMAT_H
#define STARS_SAVEFORMAT_H
#include "fileio.h"
#include "filefamily.h"
#include "savedocument.h"
#ifndef STARS_MODULE_INTERFACE
#include <optional>
#include <string>
#include <string_view>
#endif

enum class SAVEFORMAT : std::uint8_t { binary, json, cbor };
struct SAVESTREAMITEM {
    std::variant<SAVERECORD, STARPACK> value;
    std::int64_t ib = 0;
    std::size_t cb = 0;
};
struct SAVESTREAM {
    std::string     szPath;
    NATIVEFILEOWNER lpSource{nullptr, ICloseNativeFile}; // retain the original sharing policy until publication
    SAVEFORMAT     format = SAVEFORMAT::json;
    std::vector<SAVESTREAMITEM> rgItems;
    std::size_t iItem = 0;
    std::int64_t cb = 0;
    bool fWrite = false;
};
// Record positions retain the legacy seek contract, without a framed/encrypted
// image. Only the current payload crosses the existing record-application seam.
bool FDocumentStream(const APPSESSION &app) noexcept;
void ReadDocumentRecord(APPSESSION &app);
void WriteDocumentRecord(APPSESSION &app, const SAVERECORD &record);
void ReadDocumentStars(APPSESSION &app, std::span<std::byte> rgb);
void WriteDocumentStars(APPSESSION &app, std::span<const std::byte> rgb);
std::int64_t LSeekSaveStream(APPSESSION &app, std::int64_t ib, NATIVESEEKORIGIN origin);
std::optional<std::int64_t> CbSaveStream(APPSESSION &app);
std::int16_t FWritePlayerFiles(APPSESSION &app, std::string_view szBase, std::int16_t iPlayer);
NATIVEFILE *PfOpenSaveImage(std::string_view szPath);
void        OpenJsonSaveStream(APPSESSION &app, std::string_view szPath);
void        AdaptJsonSaveInput(APPSESSION &app, std::string_view szPath, bool fWrite);
void        PublishJsonSaveStream(APPSESSION &app);
void        AbortJsonSaveStream(APPSESSION &app) noexcept;
// JSON schema 1 contains named, bounded fields. Compatibility blobs, unknown
// fields/versions and inconsistent references are rejected, not discarded.
std::optional<std::string>  JsonFromSaveDocument(APPSESSION &app, const SAVEDOCUMENT &document, std::string *pszError = nullptr);
std::optional<SAVEDOCUMENT> SaveDocumentFromJson(APPSESSION &app, std::string_view szJson, std::string *pszError = nullptr);
std::optional<std::string> CborFromSaveDocument(APPSESSION &app, const SAVEDOCUMENT &document, std::string *pszError = nullptr);
std::optional<SAVEDOCUMENT> SaveDocumentFromCbor(APPSESSION &app, std::string_view rgb, std::string *pszError = nullptr);
SAVEVALUE EditableSaveValue(SAVEVALUE value);
SAVEVALUE ExpandSaveValue(APPSESSION &app, SAVEVALUE value);
std::optional<SAVEDOCUMENT> ReadSaveDocument(APPSESSION &app, std::string_view szPath, std::string *pszError = nullptr,
                                             std::optional<std::int16_t> idAi = std::nullopt);
bool                        FWriteSaveDocument(APPSESSION &app, std::string_view szPath, const SAVEDOCUMENT &document, SAVEFORMAT format = SAVEFORMAT::binary,
                                               std::string *pszError = nullptr);
#endif
