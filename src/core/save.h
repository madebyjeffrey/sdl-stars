#ifndef STARS_DECOMPILED_SAVE_H
#define STARS_DECOMPILED_SAVE_H

#include "common.h"
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#include <optional>
#endif

void    WriteOrders(APPSESSION &app, FLEET *lpfl);
void    WriteRtPlr(APPSESSION &app, PLAYER *pplr);
// Encoding borrows the destination for this call and leaves it unchanged on
// failure. A successful byte count excludes unused staging bytes.
std::optional<std::size_t> CbEncodeRtShDef(APPSESSION &app, const SHDEF *lpshdef, std::span<std::byte> rgbOut);
void    WriteRtShDef(APPSESSION &app, SHDEF *lpshdef);
// Requires a loaded host/player state and a valid player or iplrNone. Mutates
// visibility, generated-turn orders and messages; performs no record/file I/O.
// Call once per save attempt, then restore host visibility with SetVisiblePlanFleet.
// Battle disclosure is still applied per replay by WriteBattles, after opening.
void    PrepareDataFile(APPSESSION &app, std::int16_t iPlayer);
std::int16_t FWriteDataFile(APPSESSION &app, std::string_view pszFileBase, std::int16_t iPlayer, std::int16_t fAppend);
std::int16_t FAppendFile(APPSESSION &app, std::int16_t iPlayer);
void    WriteBattles(APPSESSION &app, std::int16_t iPlayer);
void    WritePlanet(APPSESSION &app, PLANET *lppl, RecordType rt, std::int16_t fHistory);
void    WriteFleet(APPSESSION &app, FLEET *lpfl);
void    WriteRtString(APPSESSION &app, std::string_view szName);
void    MarkFleet(APPSESSION &app, FLEET *lpfl, DetType det);
void    WriteBattlePlan(APPSESSION &app, BTLPLAN *lpbtlplan, std::int16_t fLog);
void    MarkPlanet(APPSESSION &app, PLANET *lppl, std::int16_t iPlr, DetType det);
void    SetSzWorkFromDt(APPSESSION &app, DtFileType dt, std::int16_t iPlayer);
std::int16_t FCreateFile(APPSESSION &app, DtFileType dt, std::int16_t iPlayer, std::optional<std::string_view> szForceName);
void    WriteBOF(APPSESSION &app, std::int16_t iPlayer, std::int16_t dt, std::int16_t fMulti);
std::int16_t FMarkFile(APPSESSION &app, DtFileType dt, std::int16_t iPlayer, MdMark mdMark, std::int16_t f);
// Payloads above 1024 bytes fail before scratch/seed changes or publication.
void    WriteRt(APPSESSION &app, RecordType rt, std::span<const std::byte> rg);
void    WriteRtEof(APPSESSION &app, std::uint16_t w);
void    WriteRtThing(APPSESSION &app, const THING *pth);
void    WriteRtScore(APPSESSION &app, const SCOREX *psx);
void    RgToStream(APPSESSION &app, std::span<const std::byte> rg);
void    SetVisiblePlanFleet(APPSESSION &app, std::int16_t iPlr);
void    SetVisPFInit(APPSESSION &app, std::int16_t iPlr);
void    SetVisPFFleets(APPSESSION &app, std::int16_t iPlr);
void    SetVisPFPlanets(APPSESSION &app, std::int16_t iPlr);
void    SetVisPFThings(APPSESSION &app, std::int16_t iPlr);
void    SetVisPFFinish(APPSESSION &app, std::int16_t iPlr);


#endif
