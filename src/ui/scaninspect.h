#ifndef STARS_SCAN_INSPECT_H
#define STARS_SCAN_INSPECT_H

#include "win.h"
#include "windows.h"
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#endif

/* UI-thread, copied player-client data. Object keys are (game, turn, player,
 * kind, id), not array indices or pointers. Re-capture after loading a turn.
 * Planet coordinates/names are public even before the planet is explored.
 */
struct SCANOBJECT {
    std::uint16_t grType, id;
    std::int16_t iPlayer, det, ith;
    POINT ptUniverse, ptClient, ptScreen;
    bool fOnScreen, fFiltered, fScanSelected, fMainSelected;
    char szName[360];
};
struct SCANSNAPSHOT {
    std::int32_t lidGame;
    std::uint16_t turn;
    std::int16_t idPlayer, iZoom;
    RECT rcViewport;
    std::unique_ptr<SCANOBJECT[]> rgobj;
    std::size_t cObject;
};
std::optional<SCANSNAPSHOT> RgCaptureScanner(APPSESSION &app);
bool FWriteScannerSnapshot(const SCANSNAPSHOT &snap, NATIVEFILE *lpfile);
/* Select the secondary scanner object through ChangeScanSel; optionally pan.
 * No orders are issued and the main object/waypoint editing mode is untouched.
 * Fail for a stale game/turn/player or absent object, including host data.
 */
bool FSelectScannerObject(APPSESSION &app, const SCANSNAPSHOT &snap, std::uint16_t grType, std::uint16_t id, bool fReveal);
HWND ShowScannerInspector(void);
void CloseScannerInspector(void);

#endif
