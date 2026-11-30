// Test-build endpoint. A UI thread timer also runs inside modal dialog and menu pumps.
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdint>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
import stars.win32;
import stars.ui;

std::optional<POINT> PtUiHarnessMenuItem(HWND hwnd, std::string_view szLabel);

namespace {
std::string szDirectory;
unsigned iRequest = 1;

std::string SzInput(std::istringstream &args, HWND hwnd, const std::string &op) {
    HWND hwndRoot = HwndCompatRoot(hwnd);
    SDL_Event event{};
    int x, y, button, clicks, mask;
    POINT pt{};
    if (!hwndRoot || !win32::IsWindowVisible(hwnd) || !win32::IsWindowEnabled(hwnd) ||
        !win32::IsWindowEnabled(hwndRoot)) return "target is hidden or disabled";
    if (op == "close" || op == "resize") {
        if (hwnd != hwndRoot) return "expected a top-level window";
        if (op == "resize") {
            int cx, cy;
            if (!(args >> cx >> cy) || cx <= 0 || cy <= 0) return "expected positive window dimensions";
            return SDL_SetWindowSize(hwndRoot->lpWindow.get(), cx, cy) ? "" : SDL_GetError();
        }
        event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
        event.window.windowID = hwndRoot->id;
    } else if (op == "key" || op == "press") {
        unsigned mod;
        std::string szKey;
        int down;
        if (!(args >> down >> mod >> std::ws) || !std::getline(args, szKey)) return "expected key state, modifiers and SDL scancode name";
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.windowID = hwndRoot->id;
        event.key.down = down != 0;
        event.key.mod = static_cast<SDL_Keymod>(mod);
        event.key.scancode = SDL_GetScancodeFromName(szKey.c_str());
        if (event.key.scancode == SDL_SCANCODE_UNKNOWN) return "unknown SDL scancode name";
        if (hwnd != hwndRoot && win32::GetFocus() != hwnd) return "key target does not have focus";
        if (op == "press") {
            if (!SDL_PushEvent(&event)) return SDL_GetError();
            event.type = SDL_EVENT_KEY_UP;
            event.key.down = false;
            event.key.mod = SDL_KMOD_NONE;
        }
    } else if (op == "text") {
        std::string szText;
        // Exactly one separating space. Leading spaces in the payload are text.
        if (args.get() != ' ' || !std::getline(args, szText, '\0')) return "missing text";
        if (win32::GetFocus() != hwnd) return "text target does not have focus";
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = hwndRoot->id;
        event.text.text = szText.c_str();
        // The SDL text pointer is borrowed during routing. WM_CHAR enters the normal queue.
        CompatRouteEvent(&event);
        return {};
    } else {
        if (!(args >> x >> y)) return "expected client coordinates";
        pt = {x, y};
        if (!win32::ClientToScreen(hwnd, &pt) || !win32::ScreenToClient(hwndRoot, &pt)) return "cannot map client coordinates";
        if (op == "down" && hwnd != hwndRoot && !win32::GetCapture()) {
            HWND hwndHit = HwndCompatMouse(hwndRoot, pt).hwnd;
            if (hwndHit != hwnd && !win32::IsChild(hwnd, hwndHit)) return "another control covers the point";
        }
        pt.y += CyCompatMenuBar(hwndRoot);
        if (op == "move") {
            if (!(args >> mask)) return "expected button mask";
            event.type = SDL_EVENT_MOUSE_MOTION;
            event.motion.windowID = hwndRoot->id;
            event.motion.state = mask;
            event.motion.x = static_cast<float>(pt.x);
            event.motion.y = static_cast<float>(pt.y);
        } else if (op == "wheel") {
            if (!(args >> event.wheel.x >> event.wheel.y)) return "expected scroll deltas";
            event.type = SDL_EVENT_MOUSE_WHEEL;
            event.wheel.windowID = hwndRoot->id;
            event.wheel.mouse_x = static_cast<float>(pt.x);
            event.wheel.mouse_y = static_cast<float>(pt.y);
        } else if (op == "down" || op == "up") {
            if (!(args >> button >> clicks) || button < 1 || button > 3 || clicks < 1 || clicks > 2) return "invalid mouse button or click count";
            event.type = op == "down" ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            event.button.windowID = hwndRoot->id;
            event.button.down = op == "down";
            event.button.button = static_cast<Uint8>(button);
            event.button.clicks = static_cast<Uint8>(clicks);
            event.button.x = static_cast<float>(pt.x);
            event.button.y = static_cast<float>(pt.y);
        } else return "unknown action";
    }
    return SDL_PushEvent(&event) ? "" : SDL_GetError();
}

void Tick(HWND, UINT, UINT_PTR, DWORD) {
    const auto szBase = szDirectory + "/" + std::to_string(iRequest);
    NATIVEFILEOWNER input(PfNativeOpen(szBase + ".in", NATIVEFILEMODE::read), ICloseNativeFile);
    if (!input) return;
    ++iRequest;
    const auto szLine = SzGetNativeLine(input.get());
    input.reset();
    std::istringstream args(szLine.value_or(""));
    std::string op, szError;
    std::uint64_t id;
    args >> op;
    NATIVEFILEOWNER out(PfNativeOpen(szBase + ".tmp", NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
    if (!out) { win32::PostQuitMessage(2); return; }
    if (op == "snapshot") {
        const auto snap = StarsCompatCaptureHierarchy();
        if (!snap || !StarsCompatWriteHierarchy(*snap, out.get())) szError = "cannot capture window hierarchy";
    } else if (op == "scanner") {
        const auto snap = RgCaptureScanner(ui::app);
        if (!snap || !FWriteScannerSnapshot(*snap, out.get())) szError = "no active player scanner";
    } else if (op == "report") {
        const auto &ui = *ui::app.lpui;
        const auto *report = ui.vprptCur;
        if (!ui.hwndReportDlg || !report || !ui.vlprgidRep) szError = "no open summary report";
        else {
            CchNativePrintf(out.get(), "{\"sort\":%d,\"ascending\":%d,\"visible\":%d,\"topRow\":%d,\"visibleRows\":%d,\"rowHeight\":%d,\"first\":%d,\"widths\":[",
                            report->icolSort, !!report->fAscending, report->grbitVisible, report->irowFirst, report->cRowsVis, ui::app.state.dyArial8 + 4, report->cFieldFirst);
            for (int i = 0; i < report->cFields; ++i)
                CchNativePrintf(out.get(), "%s%d", i ? "," : "", 2 * report->rgbdx[i]);
            IPutNativeString("],\"rows\":[", out.get());
            for (int i = 0; i < report->cRows; ++i) {
                const auto row = ui.vlprgidRep[i];
                unsigned idObject = row;
                if (report->irpt == rptPlanets) idObject = ui::app.state.lpPlanets[row].id;
                if (report->irpt == rptFleets || report->irpt == rptEnemyFleets) idObject = ui::app.state.rglpfl[row]->id;
                CchNativePrintf(out.get(), "%s%u", i ? "," : "", idObject);
            }
            IPutNativeString("]}", out.get());
        }
    } else if (op == "colony-panel") {
        const auto &ui = *ui::app.lpui;
        if (ui::app.state.sel.grobj != grobjPlanet) szError = "no selected planet";
        else {
            CchNativePrintf(out.get(), "{\"planet\":%d,\"height\":%d,\"rects\":[", ui::app.state.sel.pl.id, ui::app.state.dyArial8);
            for (int i = 6; i <= 11; ++i) {
                const auto &r = ui.rgrcRef[i];
                CchNativePrintf(out.get(), "%s[%ld,%ld,%ld,%ld]", i == 6 ? "" : ",", static_cast<long>(r.left),
                                static_cast<long>(r.top), static_cast<long>(r.right), static_cast<long>(r.bottom));
            }
            IPutNativeString("]}", out.get());
        }
    } else if (op == "colony-popup") {
        const auto &pd = ui::app.lpui->GlobalPD;
        CchNativePrintf(out.get(), "{\"type\":%d", static_cast<int>(pd.grPopup));
        switch (pd.grPopup) {
        case grPopupMineral:
            CchNativePrintf(out.get(), ",\"mineral\":%ld,\"stock\":%ld,\"concentration\":%ld", static_cast<long>(pd.rgi[0]),
                            static_cast<long>(pd.rgi[2]), static_cast<long>(pd.rgi[3]));
            break;
        case grPopupPlanetIndustry:
            CchNativePrintf(out.get(), ",\"planet\":%d,\"factories\":%d,\"installed\":%d", pd.idPlan, !!pd.fFactory, pd.cCur);
            break;
        case grPopupResources:
            CchNativePrintf(out.get(), ",\"total\":%d,\"available\":%d", pd.iPlanetVar, pd.iPlanVal);
            [[fallthrough]];
        case grPopupPlanet:
            CchNativePrintf(out.get(), ",\"planet\":%d", pd.idPlanet);
            break;
        case grPopupComponent:
            CchNativePrintf(out.get(), ",\"category\":%d,\"item\":%d", static_cast<int>(pd.part.hs.grhst), pd.part.hs.iItem);
            break;
        default: break;
        }
        IPutNativeString("}", out.get());
    } else if (op == "route") {
        const auto &sel = ui::app.state.sel;
        if (sel.grobj != grobjFleet || !sel.fl.lpplord) szError = "no selected fleet";
        else {
            CchNativePrintf(out.get(), "{\"fleet\":%d,\"waypoints\":[", sel.fl.id);
            for (int i = 0; i < sel.fl.cord; ++i) {
                const auto &ord = sel.fl.lpplord->rgord()[i];
                CchNativePrintf(out.get(), "%s[%d,%d]", i ? "," : "", ord.pt.x, ord.pt.y);
            }
            IPutNativeString("],\"tasks\":[", out.get());
            for (int i = 0; i < sel.fl.cord; ++i)
                CchNativePrintf(out.get(), "%s%d", i ? "," : "", sel.fl.lpplord->rgord()[i].grTask);
            IPutNativeString("]}", out.get());
        }
    } else if (op == "waypoint-editor") {
        const auto &sel = ui::app.state.sel;
        if (sel.grobj != grobjFleet || !sel.fl.lpplord || sel.iwpAct < 0 || sel.iwpAct >= sel.fl.cord) {
            szError = "no selected fleet waypoint";
        } else {
            const auto &order = sel.fl.lpplord->rgord()[sel.iwpAct];
            const auto &diamond = ui::app.lpui->rgrcRef[12];
            const auto &speed = ui::app.lpui->rgrcRef[0];
            CchNativePrintf(out.get(), "{\"index\":%d,\"target\":[%d,%d],\"warp\":%d,"
                            "\"diamond\":[%ld,%ld],\"speedGauge\":[%ld,%ld,%ld,%ld]}",
                            sel.iwpAct, static_cast<int>(order.grobj), order.id, static_cast<int>(order.iWarp),
                            static_cast<long>((diamond.left + diamond.right) / 2),
                            static_cast<long>((diamond.top + diamond.bottom) / 2), static_cast<long>(speed.left),
                            static_cast<long>(speed.top), static_cast<long>(speed.right), static_cast<long>(speed.bottom));
        }
    } else if (op == "race") {
        const auto &ui = *ui::app.lpui;
        const auto &plr = ui::app.state.vplr;
        CchNativePrintf(out.get(), "{\"growth\":%d,\"ranges\":[", plr.pctIdealGrowth);
        for (int i = 0; i < 3; ++i)
            CchNativePrintf(out.get(), "%s[%d,%d]", i ? "," : "", plr.rgEnvVarMin[i], plr.rgEnvVarMax[i]);
        IPutNativeString("],\"stats\":[", out.get());
        for (int i = 0; i <= rsMajorAdv; ++i)
            CchNativePrintf(out.get(), "%s%d", i ? "," : "", plr.rgAttr[i]);
        IPutNativeString("],\"rects\":[", out.get());
        if (ui.vrgrcRCW && (ui.iPanelActive == rwPageHabitability || ui.iPanelActive == rwPageEconomy)) {
            for (int i = 0; i < ui.crcRCW; ++i) {
                const auto &rc = ui.vrgrcRCW[i];
                CchNativePrintf(out.get(), "%s[%ld,%ld,%ld,%ld]", i ? "," : "", static_cast<long>(rc.left),
                                static_cast<long>(rc.top), static_cast<long>(rc.right), static_cast<long>(rc.bottom));
            }
        }
        IPutNativeString("]}", out.get());
    } else if (op == "transport") {
        const auto &sel = ui::app.state.sel;
        const auto &rc = ui::app.lpui->rgrcRef[5];
        if (sel.grobj != grobjFleet || !sel.fl.lpplord || sel.iwpAct < 0 || sel.iwpAct >= sel.fl.cord ||
            sel.fl.lpplord->rgord()[sel.iwpAct].grTask != grTaskXfer) szError = "no transport waypoint selected";
        else {
            const auto &transfer = sel.fl.lpplord->rgord()[sel.iwpAct].txp;
            CchNativePrintf(out.get(), "{\"point\":[%ld,%ld],\"actions\":[", static_cast<long>((rc.left + rc.right) / 2), static_cast<long>((rc.top + rc.bottom) / 2));
            for (int i = 0; i < 5; ++i)
                CchNativePrintf(out.get(), "%s[%d,%d]", i ? "," : "", transfer.rgia[i].iAction(), transfer.rgia[i].cQuan());
            IPutNativeString("]}", out.get());
        }
    } else if (op == "colony-transfer" || op == "fleet-transfer" || op == "fleet-cargo") {
        const auto &ui = *ui::app.lpui;
        const auto *xfer = ui::app.state.pxfer;
        const bool fFleet = op != "colony-transfer";
        const bool fShips = op == "fleet-transfer";
        if (!xfer || xfer[0].grobj != grobjFleet ||
            xfer[1].grobj != (fFleet ? grobjFleet : grobjPlanet) || ui.mdXferDlg != (fShips ? mdXferShips : mdXferCargo))
            szError = "unexpected transfer participants or mode";
        else {
            const auto &fleet = xfer[0].fl();
            if (fShips) {
                CchNativePrintf(out.get(), "{\"fleets\":[%d,%d],\"ships\":[", xfer[0].id, xfer[1].id);
                for (int i = 0; i < 16; ++i)
                    CchNativePrintf(out.get(), "%s[%d,%d]", i ? "," : "", fleet.rgcsh[i], xfer[1].fl().rgcsh[i]);
            } else if (fFleet) {
                CchNativePrintf(out.get(), "{\"fleets\":[%d,%d],\"cargo\":[", xfer[0].id, xfer[1].id);
                for (int i = 0; i < 5; ++i)
                    CchNativePrintf(out.get(), "%s[%ld,%ld]", i ? "," : "", static_cast<long>(fleet.rgwtMin[i]), static_cast<long>(xfer[1].fl().rgwtMin[i]));
            } else {
                CchNativePrintf(out.get(), "{\"fleet\":%d,\"planet\":%d,\"cargo\":[", xfer[0].id, xfer[1].id);
                for (int i = 0; i < 4; ++i)
                    CchNativePrintf(out.get(), "%s[%ld,%ld]", i ? "," : "", static_cast<long>(fleet.rgwtMin[i]), static_cast<long>(xfer[1].pl().rgwtMin[i]));
            }
            IPutNativeString("],\"arrows\":[", out.get());
            bool fFirst = true;
            for (int i = 0; i < ui.crgbtnXfer; ++i) {
                const auto &btn = ui.rgbtnXfer[i];
                if (!btn.fVisible) continue;
                CchNativePrintf(out.get(), "%s[%d,%d,%ld,%ld]", fFirst ? "" : ",", btn.iVal, btn.iSide,
                                static_cast<long>((btn.rc.left + btn.rc.right) / 2), static_cast<long>((btn.rc.top + btn.rc.bottom) / 2));
                fFirst = false;
            }
            IPutNativeString("]}", out.get());
        }
    } else if (op == "research") {
        const auto &ui = *ui::app.lpui;
        CchNativePrintf(out.get(), "{\"budget\":%d,\"field\":%d,\"spending\":%ld,\"up\":[%ld,%ld],\"down\":[%ld,%ld]}",
                             ui.pctResGlob, static_cast<int>(ui.iResTechNow), static_cast<long>(ui.lResBudget),
                             static_cast<long>(ui.rcSpinTop.left + 2), static_cast<long>(ui.rcSpinTop.top + 2),
                             static_cast<long>(ui.rcSpinBot.left + 2), static_cast<long>(ui.rcSpinBot.top + 2));
    } else if (op == "layout") {
        const auto &ui = *ui::app.lpui;
        CchNativePrintf(out.get(), "{\"mode\":%d,\"x\":%d,\"y1\":%d,\"y2\":%d}",
                        static_cast<int>(ui.iWindowLayout), ui.vfs.xTop, ui.vfs.y1, ui.vfs.y2);
    } else if (op == "browser") {
        const auto &ui = *ui::app.lpui;
        if (!ui.hwndBrowser) szError = "no open technology browser";
        else CchNativePrintf(out.get(), "{\"slot\":%d,\"item\":%d,\"present\":%d}",
                             static_cast<int>(ui.vpartBrowser.hs.grhst), ui.vpartBrowser.hs.iItem, static_cast<int>(bool(ui.vpartBrowser.pcom())));
    } else if (op == "replay") {
        const auto &ui = *ui::app.lpui;
        if (!ui.vlpbdVCR) szError = "no open battle replay";
        else CchNativePrintf(out.get(), "{\"id\":%u,\"step\":%d,\"steps\":%d,\"round\":%d}", static_cast<unsigned>(BdvFromLp(ui::app, ui.vlpbdVCR).id()), ui.viStepVCRCur, ui.vcStepVCR, ui.viRound);
    } else if (op == "quit") {
        win32::PostQuitMessage(0);
    } else if (args >> id) {
        HWND hwnd = StarsCompatResolveWindow(id);
        if (!hwnd) szError = "target no longer exists";
        else if (op == "menu-point") {
            std::string label;
            args >> std::ws;
            std::getline(args, label);
            const auto pt = PtUiHarnessMenuItem(hwnd, label);
            if (!pt) szError = "expected one enabled menu item named " + label;
            else CchNativePrintf(out.get(), "%d %d", pt->x, pt->y);
        } else if (op == "gesture") {
            int x, y, xEnd, yEnd, button;
            if (!(args >> x >> y >> xEnd >> yEnd >> button) || button < 1 || button > 3) szError = "expected drag coordinates and button";
            else {
                std::istringstream down(std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(button) + " 1");
                std::istringstream move(std::to_string(xEnd) + " " + std::to_string(yEnd) + " " + std::to_string(SDL_BUTTON_MASK(button)));
                std::istringstream up(std::to_string(xEnd) + " " + std::to_string(yEnd) + " " + std::to_string(button) + " 1");
                szError = SzInput(down, hwnd, "down");
                if (szError.empty()) szError = SzInput(move, hwnd, "move");
                if (szError.empty()) szError = SzInput(up, hwnd, "up");
            }
        } else if (op == "item-text") {
            int iItem;
            const bool fList = hwnd->iControl == 4;
            if ((!fList && hwnd->iControl != 6) || !(args >> iItem)) szError = "expected a list or combo and row";
            else {
                const auto cch = win32::SendMessageA(hwnd, fList ? win32::LB_GETTEXTLEN : win32::CB_GETLBTEXTLEN, iItem, 0);
                if (cch < 0) szError = "row does not exist";
                else {
                    std::string szItem(static_cast<std::size_t>(cch) + 1, '\0');
                    win32::SendMessageA(hwnd, fList ? win32::LB_GETTEXT : win32::CB_GETLBTEXT, iItem, reinterpret_cast<LPARAM>(szItem.data()));
                    IPutNativeString(szItem.c_str(), out.get());
                }
            }
        } else if (op == "state") {
            if (hwnd->iControl == 1) {
                CchNativePrintf(out.get(), "{\"checked\":%d}", static_cast<int>(win32::SendMessageA(hwnd, win32::BM_GETCHECK, 0, 0)));
            } else if (hwnd->iControl == 4 || hwnd->iControl == 6) {
                const bool fList = hwnd->iControl == 4;
                const auto count = win32::SendMessageA(hwnd, fList ? win32::LB_GETCOUNT : win32::CB_GETCOUNT, 0, 0);
                const auto selected = win32::SendMessageA(hwnd, fList ? win32::LB_GETCURSEL : win32::CB_GETCURSEL, 0, 0);
                CchNativePrintf(out.get(), "{\"count\":%d,\"selected\":%d}", static_cast<int>(count), static_cast<int>(selected));
            } else if (hwnd->iControl == 7) {
                const int count = static_cast<int>(win32::SendMessageA(hwnd, win32::TB_BUTTONCOUNT, 0, 0));
                IPutNativeString("{\"buttons\":[", out.get());
                for (int i = 0; i < count; ++i) {
                    TBBUTTON btn{};
                    RECT rc{};
                    win32::SendMessageA(hwnd, win32::TB_GETBUTTON, i, reinterpret_cast<LPARAM>(&btn));
                    win32::SendMessageA(hwnd, win32::TB_GETITEMRECT, i, reinterpret_cast<LPARAM>(&rc));
                    CchNativePrintf(out.get(), "%s{\"button\":%d,\"checked\":%d,\"x\":%ld,\"y\":%ld}", i ? "," : "",
                                    btn.idCommand - IDC_STARS_TOOLBUTTON_FIRST, !!(btn.fsState & win32::TBSTATE_CHECKED),
                                    static_cast<long>(rc.left + 3), static_cast<long>((rc.top + rc.bottom) / 2));
                }
                IPutNativeString("]}", out.get());
            } else szError = "expected a button, list, combo or toolbar";
        } else if (op == "screenshot") {
            HWND root = HwndCompatRoot(hwnd);
            if (!FCompatPaintTree(root) || !FCompatPresent(root) || !root->lpComposite.get() ||
                !SDL_SaveBMP(root->lpComposite.get(), (szBase + ".bmp").c_str())) szError = "cannot save window screenshot";
        } else szError = SzInput(args, hwnd, op);
    } else szError = "expected a logical window ID";
    if (!szError.empty()) CchNativePrintf(out.get(), "ERROR %s", szError.c_str());
    if (ICloseNativeFile(out.release()) != 0 || IRenameNativePath(szBase + ".tmp", szBase + ".out", false, false) != 0)
        win32::PostQuitMessage(2);
}
}

bool FStartUiHarness() {
    const char *psz = SDL_getenv("STARS_UI_HARNESS_DIR");
    if (psz && *psz) {
        szDirectory = psz;
        if (win32::SetTimer(nullptr, 0, 15, Tick)) return true;
    }
    std::fputs("UI harness requires a run directory and SDL event timer\n", stderr);
    return false;
}
