#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import stars.ui;
import stars.core;
import stars.errors;
#include <string>

static void EscapePopupMenuLabel(std::string &szTarget, std::string_view szText) {
    szTarget.clear();
    for (char ch : szText) {
        szTarget.push_back(ch);
        if (ch == '&') szTarget.push_back('&');
    }
}

BattleUnitFlags mpimdgrbitBU[8] = {grBuClassUnarmed, grBuClassUnarmed, grBuClassScout,   grBuClassWarship,
                                   grBuClassUtility, grBuClassBomber,  grBuClassUnarmed, grBuClassUnarmed};

LRESULT  PopupWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    APPSESSION &app = AppCompatCallbackContext();

    HDC         hdc;
    PAINTSTRUCT ps;
    RECT        rc;

    switch (message) {
    case win32::WM_CREATE:
        return 0;
    case win32::WM_DESTROY:
        // Native close paths do not pass through the mouse-release handler.
        if (app.lpui->hwndPopup == hwnd) {
            app.lpui->hwndPopup = nullptr;
            app.lpui->GlobalPD.grPopup = static_cast<GrPopupType>(0);
        }
        return 0;
    case win32::WM_ERASEBKGND:
        switch (app.lpui->GlobalPD.grPopup) {
        case grPopupComponent:
        case grPopupShdef:
        case grPopupShdefSB:
            ControlIO().pfnGetClientRect(hwnd, &rc);
            win32::FillRect(reinterpret_cast<HDC>(wParam), &rc, app.lpui->hbrButtonFace);
            return 1;
        default:
            goto Default;
        }
    case win32::WM_PAINT:
        hdc = win32::BeginPaint(hwnd, &ps);
        DrawPopup(app, hwnd, hdc);
        win32::EndPaint(hwnd, &ps);
        return 0;
    case win32::WM_LBUTTONUP:
    case win32::WM_RBUTTONUP:
        if (!app.lpui->hwndPopup) {
            return 0;
        }
        ControlIO().pfnDestroyWindow(app.lpui->hwndPopup);
        app.lpui->hwndPopup = nullptr;
        app.lpui->GlobalPD.grPopup = static_cast<GrPopupType>(0);
        win32::ReleaseCapture();
        if (!app.state.gd.fTutorial) {
            return 0;
        }
        app.state.tutor.fProgress = 1;
        PresentationIO().pfnTutor(app);
        return 0;
    default:
    Default:
        return ui::DefWindowProc(hwnd, message, wParam, lParam);
    }
}

std::int16_t FIsPopupHullType(APPSESSION &app, std::int16_t ishdef) {
    HullCategory imd;

    if (app.lpui->GlobalPD.grbit == 0 || app.lpui->GlobalPD.grbit == 0xff) {
        return 1;
    }
    imd = static_cast<HullCategory>(PartQueryIO().pfnHull(app.state.rglpshdef[app.lpui->GlobalPD.lpfl->iPlayer][ishdef].hul.ihuldef)->imdCategory);
    return mpimdgrbitBU[imd] & app.lpui->GlobalPD.grbit;
}

void DrawPopup(APPSESSION &app, HWND hwnd, HDC hdc) {
    PLANETNAMERESULT szPlanetName{};
    std::array<char, cchCatalogText> szCatalogPsz{};
    COLORREF crBack;
    char     szT[80];
    std::int16_t  yCur;
    std::int16_t  i;
    std::int16_t  c;
    std::int16_t  bkMode;
    HFONT    hfontSav;
    char    *psz;
    std::int16_t  dx;
    COLORREF crFore;
    RECT     rc;
    std::int16_t  csh;
    std::int16_t  dpT;

    crBack = win32::SetBkColor(hdc, 0xffffff);
    crFore = win32::SetTextColor(hdc, 0);
    bkMode = win32::SetBkMode(hdc, win32::OPAQUE);
    hfontSav = static_cast<HFONT>(win32::SelectObject(hdc, app.lpui->rghfontArial8[1]));
    ControlIO().pfnGetClientRect(hwnd, &rc);
    switch (app.lpui->GlobalPD.grPopup) {
    default:
        break;
    case grPopupMineral:
        CtrTextOut(hdc, rc.right >> 1, 4, std::string_view{app.state.rgszMinerals[app.lpui->GlobalPD.rgi[0]]});
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        c = TextIO().pfnCchGetString(app, idsMineralConcentration, std::span{szCatalogPsz});
        psz = szCatalogPsz.data();
        dx = LOWORD(GetTextExtent(hdc, psz, c)) + 4;
        RightTextOut(app, hdc, dx, app.state.dyArial8 + 4, TextIO().pfnCompressed(app, idsSurface).data(), 0, 0);
        if (app.lpui->GlobalPD.rgi[2] >= 0) {
            c = CchSprintf(app.state.szWork, "%ldkT", app.lpui->GlobalPD.rgi[2]);
        } else {
            c = CchCopyUtf8Prefix(std::span{app.state.szWork}, TextIO().pfnCompressed(app, idsUnknown2).data());
        }
        win32::TextOutA(hdc, dx, app.state.dyArial8 + 4, app.state.szWork, c);
        RightTextOut(app, hdc, dx, app.state.dyArial8 * 2 + 4, TextIO().pfnCompressed(app, idsMineralConcentration).data(), 0, 0);
        if (app.lpui->GlobalPD.rgi[3] > 0) {
            c = CchSprintf(app.state.szWork, app.state.PCTLD, app.lpui->GlobalPD.rgi[3]);
            if (app.lpui->GlobalPD.rgi[1] != 0) {
                c += CchSprintf(std::span{app.state.szWork}.subspan(static_cast<std::size_t>(c)), TextIO().pfnCompressed(app, app.lpui->GlobalPD.rgi[3] < 30 ? idsN30 : idsHw).data());
            }
        } else {
            c = CchSprintf(app.state.szWork, TextIO().pfnCompressed(app, idsUnknown2).data());
        }
        win32::TextOutA(hdc, dx, app.state.dyArial8 * 2 + 4, app.state.szWork, c);
        if (app.lpui->GlobalPD.rgi[4] < 0)
            break;
        RightTextOut(app, hdc, dx, 3 * app.state.dyArial8 + 4, TextIO().pfnCompressed(app, idsMiningRate).data(), 0, 0);
        TextIO().pfnCchGetString(app, idsLdktYr, std::span{szT});
        c = CchSprintf(app.state.szWork, szT, app.lpui->GlobalPD.rgi[4]);
        win32::TextOutA(hdc, dx, 3 * app.state.dyArial8 + 4, app.state.szWork, c);
        break;
    case grPopupPlayer:
        CtrTextOut(hdc, rc.right >> 1, 4, TextIO().pfnPlayerName(app, app.lpui->GlobalPD.iPlayer, 1, 1, 1, 0, nullptr).data());
        c = CchSprintf(app.state.szWork, TextIO().pfnCompressed(app, idsPlayerD).data(), app.lpui->GlobalPD.iPlayer + 1);
        CtrTextOut(hdc, rc.right >> 1, app.state.dyArial8 + 4, std::string_view{app.state.szWork, static_cast<std::size_t>(c)});
        break;
    case grPopupFleet:
        if (rc.bottom - rc.top < app.state.dyArial8 * 2) {
            c = TextIO().pfnCchGetString(app, idsNone2, std::span{app.state.szWork});
            win32::TextOutA(hdc, 4, 4, app.state.szWork, c);
            win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
            break;
        }
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        c = TextIO().pfnCchGetString(app, idsShipName, std::span{app.state.szWork});
        win32::TextOutA(hdc, 4, 4, app.state.szWork, c);
        RightTextOut(app, hdc, rc.right - 4 - app.lpui->GlobalPD.dxDamage, 4, "#", 1, 0);
        if (app.lpui->GlobalPD.dxDamage != 0) {
            c = TextIO().pfnCchGetString(app, idsDamage2, std::span{app.state.szWork});
            RightTextOut(app, hdc, rc.right - 4, 4, app.state.szWork, c, 0);
            win32::PatBlt(hdc, 4, app.state.dyArial8 + 2, rc.right - 8, 1, win32::BLACKNESS);
        }
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        yCur = app.state.dyArial8 + 4;
        for (i = 0; i < 16; i++) {
            if (app.lpui->GlobalPD.lpfl->rgcsh[i] > 0 && (app.lpui->GlobalPD.grbit == 0 || FIsPopupHullType(app, i))) {
                if (app.lpui->GlobalPD.fRedDamage) {
                    if (app.lpui->GlobalPD.lpfl->rgdv[i].dp != 0) {
                        win32::SetTextColor(hdc, 0xff);
                    } else {
                        win32::SetTextColor(hdc, 0);
                    }
                }
                const auto szHullName = DecorateHullNameResult(app, app.lpui->GlobalPD.lpfl->iplr(), i);
                win32::TextOutA(hdc, 4, yCur, szHullName.data(), static_cast<int>(szHullName.size()));
                c = CchSprintf(app.state.szWork, app.state.PCTD, app.lpui->GlobalPD.lpfl->rgcsh[i]);
                RightTextOut(app, hdc, rc.right - 4 - app.lpui->GlobalPD.dxDamage, yCur, app.state.szWork, c, 0);
                if (app.lpui->GlobalPD.fRedDamage && app.lpui->GlobalPD.lpfl->rgdv[i].dp != 0) {
                    csh = app.lpui->GlobalPD.lpfl->rgcsh[i];
                    csh = LOWORD(static_cast<std::int32_t>((static_cast<std::uint32_t>((app.lpui->GlobalPD.lpfl->rgdv[i].dp & 0x7f)) * csh)) / 0x64);
                    if (csh <= 0) {
                        csh = 1;
                    }
                    dpT = static_cast<std::uint32_t>((app.lpui->GlobalPD.lpfl->rgdv[i].dp >> 7 & 0x1ff)) / 5;
                    if (dpT == 0) {
                        dpT = 1;
                    }
                    c = CchSprintf(app.state.szWork, "%d@%d%%", csh, dpT);
                    RightTextOut(app, hdc, rc.right - 4, yCur, app.state.szWork, c, 0);
                }
                yCur += app.state.dyArial8;
            }
        }
        if (!app.lpui->GlobalPD.fRedDamage)
            break;
        win32::SetTextColor(hdc, 0);
        break;
    case grPopupUnknownObj:
        c = TextIO().pfnCchGetString(app, idsPlanet, std::span{szCatalogPsz});
        psz = szCatalogPsz.data();
        dx = LOWORD(GetTextExtent(hdc, psz, c)) + 4;
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        RightTextOut(app, hdc, dx, 4, psz, c, 0);
        RightTextOut(app, hdc, dx, app.state.dyArial8 + 4, TextIO().pfnCompressed(app, idsId).data(), 0, 0);
        RightTextOut(app, hdc, dx, app.state.dyArial8 * 2 + 4, TextIO().pfnCompressed(app, idsX).data(), 0, 0);
        RightTextOut(app, hdc, dx, 3 * app.state.dyArial8 + 4, TextIO().pfnCompressed(app, idsY).data(), 0, 0);
        szPlanetName = TextIO().pfnPlanetName(app, app.state.sel.scan.idpl);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        win32::TextOutA(hdc, dx, 4, szPlanetName.data(), static_cast<int>(szPlanetName.size()));
        c = CchSprintf(app.state.szWork, app.state.PCTD, app.state.sel.scan.idpl + 1);
        win32::TextOutA(hdc, dx, app.state.dyArial8 + 4, app.state.szWork, c);
        c = CchSprintf(app.state.szWork, app.state.PCTD, app.state.sel.scan.pt.x);
        win32::TextOutA(hdc, dx, app.state.dyArial8 * 2 + 4, app.state.szWork, c);
        c = CchSprintf(app.state.szWork, app.state.PCTD, app.state.sel.scan.pt.y);
        win32::TextOutA(hdc, dx, 3 * app.state.dyArial8 + 4, app.state.szWork, c);
        break;
    case grPopupPlanetEnv:
        PtDisplayPlanetStateInfo(app, hdc, 1);
        break;
    case grPopupShipOrders:
        PtDisplayZipOrdInfo(app, hdc, rc.right >> 1, 1);
        break;
    case grPopupPlanet:
        PtDisplayPlanetPopInfo(app, hdc, 1);
        break;
    case grPopupPlanetIndustry:
        PtDisplayFactoryMineInfo(app, hdc, rc.right, 1);
        break;
    case grPopupResources:
        PtDisplayResourceInfo(app, hdc, rc.right, 1);
        break;
    case grPopupComponent:
        DisplayComponentInfo(app, hdc, rc.right, rc.bottom, &app.lpui->GlobalPD.part);
        break;
    case grPopupString:
        PtDisplayString(app, hdc, rc.right, 1);
        break;
    case grPopupShdef:
    case grPopupShdefSB:
        app.state.fStarbaseMode = static_cast<std::int16_t>(app.lpui->GlobalPD.lpshdef->hul.ihuldef) >= ihuldefOrbitalFort;
        DrawSlotDlg(app, hwnd, hdc, &rc, -1);
        rc.top = app.state.dyArial8 + 306;
        rc.left += 6;
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        win32::SetBkMode(hdc, win32::TRANSPARENT);
        CchCopyUtf8Prefix(std::span{app.state.szWork}, app.lpui->GlobalPD.lpshdef->hul.szClass);
        CtrTextOut(hdc, ((rc.right - 0x4c) >> 1) + 0x4c, 6, std::string_view{std::span{app.state.szWork}.data()});
        DrawBuildSelHull(app, hwnd, hdc, -1, &rc);
    }
    win32::SelectObject(hdc, hfontSav);
    win32::SetBkMode(hdc, bkMode);
    win32::SetTextColor(hdc, crFore);
    win32::SetBkColor(hdc, crBack);
    return;
}

void Popup(APPSESSION &app, HWND hwnd, std::int16_t x, std::int16_t y) {
    PLANETNAMERESULT szPlanetName{};
    std::array<char, cchCatalogText> szCatalogPsz{};
    PLAYERNAMERESULT szPlayerName{};
    HDC     hdc;
    POINT16 pt;
    std::int16_t dy;
    std::int16_t i;
    std::int16_t c;
    HFONT   hfontSav;
    char   *psz;
    std::int16_t dx;
    POINT16 ptT;
    std::int16_t dx2;
    std::int16_t dxDamage;
    std::int16_t dxL;
    std::int16_t dxR;
    std::int16_t dxName;
    std::int16_t dxCoord;

    pt.x = x;
    pt.y = y;
    pt = ClientToScreen16(hwnd, pt).pt;
    hdc = win32::GetDC(hwnd);
    hfontSav = static_cast<HFONT>(win32::SelectObject(hdc, app.lpui->rghfontArial8[0]));
    switch (app.lpui->GlobalPD.grPopup) {
    default:
        break;
    case grPopupMineral:
        c = TextIO().pfnCchGetString(app, idsMineralConcentration0000000kt, std::span{szCatalogPsz});
        psz = szCatalogPsz.data();
        dx = LOWORD(GetTextExtent(hdc, psz, c)) + 8;
        dy = 3 * app.state.dyArial8 + 8;
        if (app.lpui->GlobalPD.rgi[4] < 0)
            break;
        dy += app.state.dyArial8;
        break;
    case grPopupPlayer:
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        szPlayerName = TextIO().pfnPlayerName(app, app.lpui->GlobalPD.iPlayer, 1, 1, 1, 0, nullptr);
        psz = szPlayerName.data();
        dx = LOWORD(GetTextExtent(hdc, psz, static_cast<int>(szPlayerName.size()))) + 8;
        dx2 = LOWORD(GetTextExtent(hdc, "Player #16", 10)) + 8;
        if (dx2 > dx) {
            dx = dx2;
        }
        dy = app.state.dyArial8 * 2 + 8;
        break;
    case grPopupFleet:
        dxR = 0;
        dxDamage = 0;
        dy = app.state.dyArial8 + 8;
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        c = TextIO().pfnCchGetString(app, idsShipName, std::span{szCatalogPsz});
        psz = szCatalogPsz.data();
        dxL = LOWORD(GetTextExtent(hdc, psz, c));
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        for (i = 0; i < 16; i++) {
            if (app.lpui->GlobalPD.lpfl->rgcsh[i] > 0 && (app.lpui->GlobalPD.grbit == 0 || FIsPopupHullType(app, i))) {
                dy += app.state.dyArial8;
                const auto szHullName = DecorateHullNameResult(app, app.lpui->GlobalPD.lpfl->iplr(), i);
                dx = LOWORD(GetTextExtent(hdc, szHullName.data(), static_cast<int>(szHullName.size())));
                dxL = dxL <= dx ? dx : dxL;
                c = CchSprintf(app.state.szWork, app.state.PCTD, app.lpui->GlobalPD.lpfl->rgcsh[i]);
                dx = LOWORD(GetTextExtent(hdc, app.state.szWork, c));
                dxR = dxR <= dx ? dx : dxR;
                if (app.lpui->GlobalPD.fRedDamage && (app.lpui->GlobalPD.lpfl->rgdv[i].dp >> 7 & 0x1ff) && dxDamage == 0) {
                    c = TextIO().pfnCchGetString(app, idsN9999999, std::span{szCatalogPsz});
                    psz = szCatalogPsz.data();
                    dxDamage = LOWORD(GetTextExtent(hdc, psz, c)) + 4;
                }
            }
        }
        if (dy == app.state.dyArial8 + 8) {
            c = TextIO().pfnCchGetString(app, idsShipName, std::span{szCatalogPsz});
            psz = szCatalogPsz.data();
            dxL = LOWORD(GetTextExtent(hdc, psz, c));
        }
        app.lpui->GlobalPD.dxDamage = dxDamage;
        dx = dxL + dxR + 16 + dxDamage;
        break;
    case grPopupUnknownObj:
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        dy = app.state.dyArial8 * 4 + 8;
        c = TextIO().pfnCchGetString(app, idsPlanet, std::span{szCatalogPsz});
        psz = szCatalogPsz.data();
        dx = LOWORD(GetTextExtent(hdc, psz, c)) + 8;
        szPlanetName = TextIO().pfnPlanetName(app, app.state.sel.scan.idpl);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        dxName = LOWORD(GetTextExtent(hdc, szPlanetName.data(), static_cast<int>(szPlanetName.size())));
        dxCoord = LOWORD(GetTextExtent(hdc, TextIO().pfnCompressed(app, idsN9999).data(), 4));
        dx += dxName <= dxCoord ? dxCoord : dxName;
        break;
    case grPopupPlanetEnv:
        ptT = PtDisplayPlanetStateInfo(app, hdc, 0);
        goto SetDxDy;
    case grPopupShipOrders:
        ptT = PtDisplayZipOrdInfo(app, hdc, 0, 0);
        goto SetDxDy;
    case grPopupPlanet:
        ptT = PtDisplayPlanetPopInfo(app, hdc, 0);
        goto SetDxDy;
    case grPopupResources:
        ptT = PtDisplayResourceInfo(app, hdc, 200, 0);
        goto SetDxDy;
    case grPopupPlanetIndustry:
        ptT = PtDisplayFactoryMineInfo(app, hdc, 200, 0);
    SetDxDy:
        dx = ptT.x + 2;
        dy = ptT.y + 2;
        break;
    case grPopupComponent:
        dx = (app.state.dyArial8 <= 14 ? 0 : 40) + 344;
        dy = app.lpui->dyArial10 + 72 + 12 * app.state.dyArial8 + 6;
        break;
    case grPopupString:
        ptT = PtDisplayString(app, hdc, app.lpui->GlobalPD.dxOut, 0);
        goto SetDxDy;
    case grPopupShdef:
    case grPopupShdefSB:
        app.lpui->mdBuild = app.lpui->GlobalPD.grPopup == grPopupShdef ? mdBuildShdef : mdBuildHuldef;
        app.lpui->lpshdefBuild = app.lpui->GlobalPD.lpshdef;
        UpdateSlotGlobals(app);
        dx = 340;
        dy = app.state.dyArial8 + 306 + 6 * app.state.dyArial8 + 8;
        if (app.state.gd.mdScreenSize <= 0 || app.lpui->GlobalPD.grPopup != grPopupShdef)
            break;
        dy += 3 * app.state.dyArial8;
        break;
    case grPopupUnknown:
        dx = 120;
        dy = 80;
    }
    win32::SelectObject(hdc, hfontSav);
    win32::ReleaseDC(hwnd, hdc);
    pt.x -= dx;
    pt.y -= dy;
    pt.x = (((0) > ((((pt.x) < (win32::GetSystemMetrics(win32::SM_CXSCREEN) - dx)) ? (pt.x) : (win32::GetSystemMetrics(win32::SM_CXSCREEN) - dx)))) ? (0) : ((((pt.x) < (win32::GetSystemMetrics(win32::SM_CXSCREEN) - dx)) ? (pt.x) : (win32::GetSystemMetrics(win32::SM_CXSCREEN) - dx))));
    pt.y = (((0) > ((((pt.y) < (win32::GetSystemMetrics(win32::SM_CYSCREEN) - dy)) ? (pt.y) : (win32::GetSystemMetrics(win32::SM_CYSCREEN) - dy)))) ? (0) : ((((pt.y) < (win32::GetSystemMetrics(win32::SM_CYSCREEN) - dy)) ? (pt.y) : (win32::GetSystemMetrics(win32::SM_CYSCREEN) - dy))));
    // Popup drawing reads hwndPopup, so publish the handle before the first paint.
    app.lpui->hwndPopup = ui::CreateWindowEx(win32::WS_EX_NOACTIVATE, app.lpui->szPopup, nullptr, win32::WS_POPUP | win32::WS_BORDER,
                               pt.x, pt.y, dx, dy, hwnd, nullptr, app.lpui->hInst, nullptr);
    ControlIO().pfnSendMessage(app.lpui->hwndPopup, win32::WM_SETFONT, reinterpret_cast<WPARAM>(app.lpui->rghfontArial8[0]), 0);
    ui::ShowWindow(app.lpui->hwndPopup, win32::SW_SHOW);
    win32::SetCapture(app.lpui->hwndPopup);
    return;
}

std::int16_t PopupMenu(APPSESSION &app, HWND hwnd, std::int16_t x, std::int16_t y, std::int16_t cString,
                       std::span<const std::int32_t> rgids,
                       std::span<const std::optional<std::string_view>> rgsz,
                       std::int16_t iChecked, std::int16_t fRightBtn) {
    std::array<char, 360> szObjectName{};
    std::array<char, cchCatalogText> szCatalogPsz{};
    std::string szTitle;
    std::int16_t tpm;
    POINT16 pt;
    std::int16_t i;
    std::string szTemp;
    HMENU   hmenuSub;
    HMENU   hmenuPopup;
    std::string_view szText;
    int     id;
    std::int16_t fChecked;
    std::int16_t fCheckedCur;

    if (cString < 0 || (cString > 0 && rgids.empty() && rgsz.empty()) ||
        (!rgids.empty() && static_cast<std::size_t>(cString) > rgids.size()) ||
        (!rgsz.empty() && static_cast<std::size_t>(cString) > rgsz.size())) return -1;
    hmenuSub = nullptr;
    pt.x = x;
    pt.y = y;
    pt = ClientToScreen16(hwnd, pt).pt;
    hmenuPopup = win32::CreatePopupMenu();
    app.lpui->iPopMenuSel = -1;
    for (i = 0; i < cString; i++) {
        if (!rgids.empty() && (iChecked != -2 || rgsz.empty())) {
            if (rgids[i] == -1) {
                win32::AppendMenuA(hmenuPopup, win32::MF_SEPARATOR, 0, nullptr);
            } else {
                if (rgids[i] & 0x10000000) {
                    szText = "Deep Space";
                } else if (rgids[i] & 0x40000000) {
                    szCatalogPsz = TextIO().pfnCompressed(app, static_cast<StringId>(LOWORD(rgids[i])));
                    szText = szCatalogPsz.data();
                } else if (rgids[i] & 0x20000000) {
                    szObjectName = PszGetThingName(app, LOWORD(rgids[i]));
                    szText = szObjectName.data();
                } else if (rgids[i] & 0x80000000) {
                    szObjectName = PszGetFleetName(app, LOWORD(rgids[i]) | 0x8000);
                    szText = szObjectName.data();
                } else {
                    szObjectName = TextIO().pfnPlanetName(app, LOWORD(rgids[i])).rgch;
                    szText = szObjectName.data();
                }
                EscapePopupMenuLabel(szTemp, szText);
                win32::AppendMenuA(hmenuPopup, i == iChecked ? win32::MF_CHECKED : win32::MF_BYCOMMAND, i + 15000, szTemp.c_str());
            }
        } else if (!rgsz[i]) {
            if (static_cast<std::size_t>(i + 1) >= static_cast<std::size_t>(cString) || !rgsz[i + 1]) {
                win32::DestroyMenu(hmenuPopup);
                return -1;
            }
            szTitle = *rgsz[i + 1];
            fChecked = rgids.empty() ? 0 : LOWORD(rgids[i + 1]);
            hmenuSub = win32::CreatePopupMenu();
            for (i += 2; i < cString && rgsz[i].has_value(); i++) {
                if (rgids.empty()) {
                    fCheckedCur = i == iChecked;
                    fChecked |= fCheckedCur;
                } else {
                    fCheckedCur = LOWORD(rgids[i]);
                }
                if (rgsz[i]->size() == 1 && static_cast<unsigned char>((*rgsz[i])[0]) == 0xff) {
                    win32::AppendMenuA(hmenuSub, win32::MF_SEPARATOR, 0, nullptr);
                } else {
                    EscapePopupMenuLabel(szTemp, *rgsz[i]);
                    win32::AppendMenuA(hmenuSub, !fCheckedCur ? win32::MF_BYCOMMAND : win32::MF_CHECKED, i + 15000, szTemp.c_str());
                }
            }
            win32::AppendMenuA(hmenuPopup, (!fChecked ? 0 : 8) | 0x10, reinterpret_cast<UINT_PTR>(hmenuSub), szTitle.c_str());
        } else if (rgsz[i]->size() == 1 && static_cast<unsigned char>((*rgsz[i])[0]) == 0xff) {
            win32::AppendMenuA(hmenuPopup, win32::MF_SEPARATOR, 0, nullptr);
        } else {
            EscapePopupMenuLabel(szTemp, *rgsz[i]);
            win32::AppendMenuA(hmenuPopup, (iChecked == -2 ? rgids[i] : i == iChecked) == 0 ? win32::MF_BYCOMMAND : win32::MF_CHECKED, i + 15000, szTemp.c_str());
        }
    }
    if (fRightBtn) {
        tpm = win32::TPM_RIGHTBUTTON;
    } else {
        tpm = win32::TPM_LEFTBUTTON;
    }
    // SDL routes modal input through the popup's window ownership chain.
    id = ui::TrackPopupMenu(hmenuPopup, tpm | win32::TPM_RETURNCMD, pt.x, pt.y, 0, HwndCompatRoot(hwnd), nullptr);
    win32::DestroyMenu(hmenuPopup);
    if (hmenuSub) {
        win32::DestroyMenu(hmenuSub);
    }
    /* The original accepted only the first 100 items; the target popups now
       list every object at a location. */
    if (id >= 15000 && id < 15000 + cString) {
        app.lpui->iPopMenuSel = id - 15000;
    }
    return app.lpui->iPopMenuSel;
}

POINT16 PtDisplayPlanetStateInfo(APPSESSION &app, HDC hdc, std::int16_t fPrint) {
    POINT16  pt;
    std::int16_t  y;
    std::int16_t  xMax;
    std::int16_t  cch;
    std::int16_t  x;
    std::int16_t  iNewVal;
    PLANET  *lppl;
    std::int16_t  pctDesireOld;
    std::int16_t  pctDesire;
    std::int16_t  iValSav;
    StringId ids;
    std::int16_t  dChg;
    char     szOut[90];

    y = 4;
    xMax = 4;
    x = 4;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    DxStreamTextOut(hdc, x, y, std::string_view{app.state.rgszPlanetAttr[app.lpui->GlobalPD.iPlanetVar]}, fPrint);
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsCurrently).data()}, fPrint);
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    if (app.lpui->GlobalPD.iPlanVal >= 0) {
        DxStreamTextOut(hdc, x, y, PszCalcEnvVar(app, static_cast<EnvType>(app.lpui->GlobalPD.iPlanetVar), app.lpui->GlobalPD.iPlanVal).view(), fPrint);
    } else {
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsUnknown2).data()}, fPrint);
    }
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    DxStreamTextOut(hdc, x, y, std::string_view{".", static_cast<std::size_t>(1)}, fPrint);
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += app.state.dyArial8;
    if (app.lpui->GlobalPD.iPlrMin == envImmune) {
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsColonistsImmune).data()}, fPrint);
        if (x > xMax) {
            xMax = x;
        }
        x = 4;
        y += app.state.dyArial8;
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsEffects).data()}, fPrint);
        DxStreamTextOut(hdc, x, y, std::string_view{app.state.rgszPlanetAttr[app.lpui->GlobalPD.iPlanetVar]}, fPrint);
        DxStreamTextOut(hdc, x, y, std::string_view{".", static_cast<std::size_t>(1)}, fPrint);
    } else {
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsColonistsPreferPlanetsWhere).data()}, fPrint);
        if (x > xMax) {
            xMax = x;
        }
        x = 4;
        y += app.state.dyArial8;
        DxStreamTextOut(hdc, x, y, std::string_view{app.state.rgszPlanetAttr[app.lpui->GlobalPD.iPlanetVar]}, fPrint);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsBetween).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, PszCalcEnvVar(app, static_cast<EnvType>(app.lpui->GlobalPD.iPlanetVar), app.lpui->GlobalPD.iPlrMin).view(), fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsAnd).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, PszCalcEnvVar(app, static_cast<EnvType>(app.lpui->GlobalPD.iPlanetVar), app.lpui->GlobalPD.iPlrMax).view(), fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{".", static_cast<std::size_t>(1)}, fPrint);
    }
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += app.state.dyArial8;
    if (app.lpui->GlobalPD.iPlanMin > -1) {
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsCurrentlyPossessTechnology).data()}, fPrint);
        if (x > xMax) {
            xMax = x;
        }
        x = 4;
        y += app.state.dyArial8;
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsModify).data()}, fPrint);
        DxStreamTextOut(hdc, x, y, std::string_view{app.state.rgszPlanetAttr[app.lpui->GlobalPD.iPlanetVar]}, fPrint);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsOn2).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnPlanetName(app, app.lpui->GlobalPD.idPlanet).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        if (x > xMax) {
            xMax = x;
        }
        x = 4;
        y += app.state.dyArial8;
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsWithinRange).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, PszCalcEnvVar(app, static_cast<EnvType>(app.lpui->GlobalPD.iPlanetVar), app.lpui->GlobalPD.iPlanMin).view(), fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsTo).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, PszCalcEnvVar(app, static_cast<EnvType>(app.lpui->GlobalPD.iPlanetVar), app.lpui->GlobalPD.iPlanMax).view(), fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{".", static_cast<std::size_t>(1)}, fPrint);
        if (x > xMax) {
            xMax = x;
        }
        y += app.state.dyArial8;
    }
    x = 4;
    if (app.lpui->GlobalPD.iPlanMin > -1 && app.lpui->GlobalPD.iPlrMin != envImmune && app.lpui->GlobalPD.iPlanVal != app.lpui->GlobalPD.iPlrVal) {
        iNewVal = envNone;
        if (app.lpui->GlobalPD.iPlanVal < app.lpui->GlobalPD.iPlrVal) {
            if (app.lpui->GlobalPD.iPlanMax > app.lpui->GlobalPD.iPlanVal) {
                iNewVal = app.lpui->GlobalPD.iPlrVal >= app.lpui->GlobalPD.iPlanMax ? app.lpui->GlobalPD.iPlanMax : app.lpui->GlobalPD.iPlrVal;
            }
        } else if (app.lpui->GlobalPD.iPlanMin < app.lpui->GlobalPD.iPlanVal) {
            iNewVal = app.lpui->GlobalPD.iPlrVal <= app.lpui->GlobalPD.iPlanMin ? app.lpui->GlobalPD.iPlanMin : app.lpui->GlobalPD.iPlrVal;
        }
        if (iNewVal != envNone) {
            lppl = LpplFromId(app, app.lpui->GlobalPD.idPlanet);
            pctDesireOld = PlanetQueryIO().pfnDesirability(app, lppl, app.state.idPlayer);
            iValSav = lppl->rgEnvVar[app.lpui->GlobalPD.iPlanetVar];
            lppl->rgEnvVar[app.lpui->GlobalPD.iPlanetVar] = iNewVal;
            pctDesire = PlanetQueryIO().pfnDesirability(app, lppl, app.state.idPlayer);
            lppl->rgEnvVar[app.lpui->GlobalPD.iPlanetVar] = iValSav;
            if (pctDesireOld < pctDesire) {
                cch = TextIO().pfnCchGetString(app, idsIfTerraform, std::span{app.state.szWork});
                WrapTextOut(app, hdc, x, y, std::string_view{std::span{app.state.szWork}.data(), static_cast<std::size_t>(cch)}, 4, xMax - 4, nullptr, 0, fPrint);
                win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
                WrapTextOut(app, hdc, x, y, std::string_view{app.state.rgszPlanetAttr[app.lpui->GlobalPD.iPlanetVar]}, 4, xMax - 4, nullptr, 0, fPrint);
                win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
                WrapTextOut(app, hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsTo).data()}, 4, xMax - 4, nullptr, 0, fPrint);
                win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
                WrapTextOut(app, hdc, x, y, PszCalcEnvVar(app, static_cast<EnvType>(app.lpui->GlobalPD.iPlanetVar), iNewVal).view(), 4, xMax - 4, nullptr, 0, fPrint);
                win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
                cch = TextIO().pfnCchGetString(app, idsPlanetsValueWouldImprove, std::span{app.state.szWork});
                WrapTextOut(app, hdc, x, y, std::string_view{std::span{app.state.szWork}.data(), static_cast<std::size_t>(cch)}, 4, xMax - 4, nullptr, 0, fPrint);
                win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
                cch = CchSprintf(app.state.szWork, "%d%%.  ", pctDesire);
                WrapTextOut(app, hdc, x, y, std::string_view{std::span{app.state.szWork}.data(), static_cast<std::size_t>(cch)}, 4, xMax - 4, nullptr, 0, fPrint);
            }
        }
    }
    if (app.lpui->GlobalPD.iPlrMin != envImmune && app.lpui->GlobalPD.iPlanVal != app.lpui->GlobalPD.iPlrVal && app.lpui->GlobalPD.iPlanVal != envNone) {
        if (app.lpui->GlobalPD.iPlanVal < app.lpui->GlobalPD.iPlrMin) {
            dChg = app.lpui->GlobalPD.iPlrMin - app.lpui->GlobalPD.iPlanVal;
        } else if (app.lpui->GlobalPD.iPlanVal > app.lpui->GlobalPD.iPlrMax) {
            dChg = app.lpui->GlobalPD.iPlanVal - app.lpui->GlobalPD.iPlrMax;
        } else {
            dChg = -std::abs(app.lpui->GlobalPD.iPlanVal - app.lpui->GlobalPD.iPlrVal);
        }
        if (dChg < 0) {
            dChg = -dChg;
            ids = idsValueDAwayIdealValueRace;
        } else {
            ids = idsValueDOutsideHabitableRangeRace;
        }
        TextIO().pfnCchGetString(app, ids, std::span{app.state.szWork});
        cch = CchSprintf(szOut, app.state.szWork, dChg);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        WrapTextOut(app, hdc, x, y, std::string_view{szOut, static_cast<std::size_t>(cch)}, 4, xMax - 4, nullptr, 0, fPrint);
    }
    if (x > 4) {
        y += app.state.dyArial8;
    }
    pt.x = xMax + 4;
    pt.y = y + 4;
    return pt;
}

POINT16 PtDisplayPlanetPopInfo(APPSESSION &app, HDC hdc, std::int16_t fPrint) {
    std::array<char, 360> szObjectName{};
    std::array<char, cchCatalogText> szCatalogPsz{};
    PLANET  pl;
    char    szT[150];
    POINT16 pt;
    std::int16_t y;
    std::int16_t xMax;
    std::int16_t c;
    char   *psz;
    std::int32_t lMax;
    std::int16_t pctDesire;
    std::int16_t x;
    std::int32_t lPopChg;

    y = 4;
    xMax = 4;
    x = 4;
    PlanetQueryIO().pfnLookup(app, app.lpui->GlobalPD.idPlanet, &pl);
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    if (pl.iPlayer == app.state.idPlayer) {
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsPopulation3).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnPlanetName(app, app.lpui->GlobalPD.idPlanet).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsIs).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        CchSprintf(app.state.szWork, app.lpui->PCTLD00, pl.rgwtMin[3]);
        if (pl.rgwtMin[3] == 0) {
            app.state.szWork[1] = 0;
        }
        DxStreamTextOut(hdc, x, y, std::string_view{std::span{app.state.szWork}.data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{".", static_cast<std::size_t>(1)}, fPrint);
    } else if (pl.iPlayer != iplrNone) {
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsEnemyPopulation).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnPlanetName(app, app.lpui->GlobalPD.idPlanet).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        if (pl.det >= detSome) {
            DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsApproximately).data()}, fPrint);
            win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
            CchSprintf(app.state.szWork, "%d00", pl.uPopGuess * 4);
            if (pl.uPopGuess == 0) {
                app.state.szWork[1] = 0;
            }
            DxStreamTextOut(hdc, x, y, std::string_view{std::span{app.state.szWork}.data()}, fPrint);
            win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        } else {
            DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsUnknown).data()}, fPrint);
        }
        DxStreamTextOut(hdc, x, y, std::string_view{".", static_cast<std::size_t>(1)}, fPrint);
    } else {
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnPlanetName(app, app.lpui->GlobalPD.idPlanet).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsUninhabited2).data()}, fPrint);
    }
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += app.state.dyArial8;
    if (pl.det < detSome)
        goto AfterDesire;
    lMax = CalcPlanetMaxPop(app, app.lpui->GlobalPD.idPlanet, app.state.idPlayer);
    pctDesire = PlanetQueryIO().pfnDesirability(app, &pl, app.state.idPlayer);
    if (pctDesire < 0) {
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnPlanetName(app, app.lpui->GlobalPD.idPlanet).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsWillKillOffApproximately).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        c = CchSprintf(app.state.szWork, app.state.PCTDXPCTDPCTPCT, static_cast<std::int16_t>(-pctDesire) / 10, static_cast<std::int16_t>(-pctDesire) % 10);
        DxStreamTextOut(hdc, x, y, std::string_view{std::span{app.state.szWork}.data(), static_cast<std::size_t>(c)}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsOf).data()}, fPrint);
        if (x > xMax) {
            xMax = x;
        }
        x = 4;
        y += app.state.dyArial8;
        if (pl.iPlayer == app.state.idPlayer) {
            DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsColonistsEachTurn).data()}, fPrint);
        } else {
            DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsColonistsSettleEveryTurn).data()}, fPrint);
        }
    } else if (pl.iPlayer == app.state.idPlayer && lMax > 0) {
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnPlanetName(app, app.lpui->GlobalPD.idPlanet).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsWillSupportPopulation).data()}, fPrint);
        if (x > xMax) {
            xMax = x;
        }
        x = 4;
        y += app.state.dyArial8;
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        c = CchSprintf(app.state.szWork, app.lpui->PCTLD00, lMax);
        DxStreamTextOut(hdc, x, y, std::string_view{std::span{app.state.szWork}.data(), static_cast<std::size_t>(c)}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsColonists3).data()}, fPrint);
    } else if (lMax > 0) {
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsIfColonize).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnPlanetName(app, app.lpui->GlobalPD.idPlanet).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsWould).data()}, fPrint);
        if (x > xMax) {
            xMax = x;
        }
        x = 4;
        y += app.state.dyArial8;
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsSupport).data()}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        c = CchSprintf(app.state.szWork, app.lpui->PCTLD00, lMax);
        DxStreamTextOut(hdc, x, y, std::string_view{std::span{app.state.szWork}.data(), static_cast<std::size_t>(c)}, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsColonists3).data()}, fPrint);
    } else {
        y -= app.state.dyArial8;
    }
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += app.state.dyArial8;
    if (pl.iPlayer == app.state.idPlayer && pctDesire >= 0 && pl.rgwtMin[3] < lMax) {
        c = TextIO().pfnCchGetString(app, idsPopulation, std::span{szT});
        WrapTextOut(app, hdc, x, y, std::string_view{szT, static_cast<std::size_t>(c)}, 4, xMax, nullptr, 0, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        szObjectName = TextIO().pfnPlanetName(app, pl.id).rgch;
        psz = szObjectName.data();
        WrapTextOut(app, hdc, x, y, std::string_view{psz}, 4, xMax, nullptr, 0, fPrint);
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        lPopChg = PlanetQueryIO().pfnGrowth(app, &pl, 0);
        if (pctDesire == 0 || lPopChg <= 0) {
            c = TextIO().pfnCchGetString(app, idsWillGrowYear, std::span{szT});
        } else {
            szCatalogPsz = TextIO().pfnCompressed(app, idsWillGrowLd00Ld00Year);
            psz = szCatalogPsz.data();
            c = CchSprintf(szT, psz, lPopChg, pl.rgwtMin[3] + lPopChg);
        }
        WrapTextOut(app, hdc, x, y, std::string_view{szT, static_cast<std::size_t>(c)}, 4, xMax, nullptr, 0, fPrint);
        x = 4;
        y += app.state.dyArial8;
        goto AfterDesire;
    }
    if (pl.iPlayer == app.state.idPlayer || pl.iPlayer == iplrNone)
        goto AfterDesire;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    szObjectName = TextIO().pfnPlanetName(app, pl.id).rgch;
    psz = szObjectName.data();
    WrapTextOut(app, hdc, x, y, std::string_view{psz}, 4, xMax, nullptr, 0, fPrint);
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    if (pl.uDefGuess == 0) {
        c = TextIO().pfnCchGetString(app, idsAppearsHavePlanetaryDefenses, std::span{app.state.szWork});
    } else {
        szCatalogPsz = TextIO().pfnCompressed(app, idsHasPlanetaryDefensesApproximatelyDCoverage);
        psz = szCatalogPsz.data();
        c = CchSprintf(szT, psz, pl.uDefGuess * 6 + 3);
        psz = szT;
    }
    WrapTextOut(app, hdc, x, y, std::string_view{psz, static_cast<std::size_t>(c)}, 4, xMax, nullptr, 0, fPrint);
    x = 4;
    y += app.state.dyArial8;
AfterDesire:
    pt.x = xMax + 4;
    pt.y = y + 4;
    return pt;
}

POINT16 PtDisplayZipOrdInfo(APPSESSION &app, HDC hdc, std::int16_t xCtr, std::int16_t fPrint) {
    std::array<char, cchCatalogText> szCatalogPsz{};
    POINT16 pt;
    std::int16_t y;
    std::int16_t xMax;
    char   *psz;
    std::int16_t x;

    y = 4;
    xMax = 4;
    x = 4;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    if (fPrint) {
        szCatalogPsz = TextIO().pfnCompressed(app, idsZipord);
        psz = szCatalogPsz.data();
        CtrTextOut(hdc, xCtr, y, std::string_view{psz});
    }
    y += app.state.dyArial8;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsZipordProvidesAbilityQuicklySetFleets).data()}, fPrint);
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += app.state.dyArial8;
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsTransportOrdersOne3CommonSetsSelect).data()}, fPrint);
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += app.state.dyArial8;
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsZipordClickDiamondRightMouse).data()}, fPrint);
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += app.state.dyArial8;
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsButtonClickOrderChoice).data()}, fPrint);
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += app.state.dyArial8 * 2;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsQuikload).data()}, fPrint);
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsLoadMineralsAvailable).data()}, fPrint);
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += (app.state.dyArial8 >> 1) + app.state.dyArial8;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsQuikdrop).data()}, fPrint);
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsUnloadEverythingFleetCarrying).data()}, fPrint);
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += (app.state.dyArial8 >> 1) + app.state.dyArial8;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsWaitload).data()}, fPrint);
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsWaitFullLoadMinerals).data()}, fPrint);
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += (app.state.dyArial8 >> 1) + app.state.dyArial8;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsClear2).data()}, fPrint);
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    DxStreamTextOut(hdc, x, y, std::string_view{TextIO().pfnCompressed(app, idsRemoveTransportOrders).data()}, fPrint);
    if (x > xMax) {
        xMax = x;
    }
    x = 4;
    y += app.state.dyArial8;
    pt.x = xMax + 4;
    pt.y = y + 4;
    return pt;
}

POINT16 PtDisplayFactoryMineInfo(APPSESSION &app, HDC hdc, std::int16_t dx, std::int16_t fPrint) {
    std::array<char, 360> szObjectName{};
    std::array<char, cchCatalogText> szCatalogPsz{};
    const char *pszTypes;
    char     szT[40];
    POINT16  pt;
    StringId ids;
    const char *pszType;
    std::int16_t  y;
    std::int16_t  xMax;
    std::int16_t  i;
    std::int16_t  c;
    char    *psz;
    std::int16_t  cnt;
    std::int16_t  x;

    ids = idsHave;
    dx -= 8;
    xMax = 4;
    x = 4;
    y = 2;
    if (app.lpui->GlobalPD.grbit != 0) {
        pszType = "Factory";
        pszTypes = "Factories";
    } else {
        pszType = "Mine";
        pszTypes = "Mines";
    }
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    if (fPrint) {
        TextIO().pfnCchGetString(app, idsSInfo, std::span{szT});
        c = CchSprintf(app.state.szWork, szT, pszType);
        CtrTextOut(hdc, dx >> 1, y, std::string_view{app.state.szWork, static_cast<std::size_t>(c)});
    }
    y += app.state.dyArial8 + 4;
    if (RaceQueryIO().pfnStat(&app.state.rgplr[app.state.idPlayer], rsMajorAdv) == raMacintosh) {
        win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
        szCatalogPsz = TextIO().pfnCompressed(app, app.lpui->GlobalPD.grbit == 0 ? idsRaceIncapableBuildingMinesHoweverColonistsHave : idsRaceIncapableBuildingFactories);
        psz = szCatalogPsz.data();
        WrapTextOut(app, hdc, x, y, std::string_view{psz}, 4, dx, &xMax, 0, fPrint);
        goto LDone;
    }
    for (i = 0; i <= 8; i++) {
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        switch (i) {
        case 0:
        case 2:
        case 4:
        case 6:
        case 8:
            win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
            szCatalogPsz = TextIO().pfnCompressed(app, ids);
            psz = szCatalogPsz.data();
            ids = static_cast<StringId>(ids + 1);
            break;
        case 1:
            cnt = app.lpui->GlobalPD.cCur;
        SetQuan:
            CchSprintf(app.state.szWork, "%d %s", cnt, cnt == 1 ? pszType : pszTypes);
            psz = app.state.szWork;
            break;
        case 3:
            szObjectName = TextIO().pfnPlanetName(app, app.lpui->GlobalPD.idPlan).rgch;
            psz = szObjectName.data();
            break;
        case 5:
            cnt = app.lpui->GlobalPD.cMax;
            goto SetQuan;
        case 7:
            CchSprintf(app.state.szWork, app.state.PCTD, app.lpui->GlobalPD.cOperate);
            psz = app.state.szWork;
            break;
        }
        WrapTextOut(app, hdc, x, y, std::string_view{psz}, 4, dx, &xMax, 0, fPrint);
    }
LDone:
    pt.x = xMax + 4;
    pt.y = y + app.state.dyArial8 + 2;
    return pt;
}

POINT16 PtDisplayResourceInfo(APPSESSION &app, HDC hdc, std::int16_t dx, std::int16_t fPrint) {
    std::array<char, 360> szObjectName{};
    std::array<char, cchCatalogText> szCatalogPsz{};
    std::int16_t  iMax;
    POINT16  pt;
    StringId ids;
    std::int16_t  y;
    std::int16_t  xMax;
    std::int16_t  i;
    char    *psz;
    std::int16_t  cnt;
    std::int16_t  x;

    iMax = (RaceQueryIO().pfnStat(&app.state.rgplr[app.state.idPlayer], rsMajorAdv) == raMacintosh) + 8;
    ids = idsGenerates;
    dx -= 8;
    xMax = 4;
    x = 4;
    y = 2;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
    if (fPrint) {
        szCatalogPsz = TextIO().pfnCompressed(app, idsResourceInfo);
        psz = szCatalogPsz.data();
        CtrTextOut(hdc, dx >> 1, y, std::string_view{psz});
    }
    y += app.state.dyArial8 + 4;
    for (i = 0; i <= iMax; i++) {
        win32::SelectObject(hdc, app.lpui->rghfontArial8[1]);
        switch (i) {
        case 6:
            if (app.lpui->GlobalPD.iPlanVal == app.lpui->GlobalPD.iPlanetVar)
                goto OutOfFor;
            /* fallthrough */
        case 1:
        case 3:
        case 5:
        case 8:
        case 9:
            win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
            szCatalogPsz = TextIO().pfnCompressed(app, ids);
            psz = szCatalogPsz.data();
            ids = static_cast<StringId>(ids + 1);
            break;
        case 2:
            cnt = app.lpui->GlobalPD.iPlanetVar;
        SetQuan:
            CchSprintf(app.state.szWork, app.state.PCTD, cnt);
            psz = app.state.szWork;
            break;
        case 0:
            szObjectName = TextIO().pfnPlanetName(app, app.lpui->GlobalPD.idPlanet).rgch;
            psz = szObjectName.data();
            break;
        case 4:
            cnt = app.lpui->GlobalPD.iPlanetVar - app.lpui->GlobalPD.iPlanVal;
            if (cnt > 0)
                goto SetQuan;
            szCatalogPsz = TextIO().pfnCompressed(app, idsNone2);
            psz = szCatalogPsz.data();
            break;
        case 7:
            cnt = app.lpui->GlobalPD.iPlanVal;
            goto SetQuan;
        }
        WrapTextOut(app, hdc, x, y, std::string_view{psz}, 4, dx, &xMax, 0, fPrint);
    }
OutOfFor:
    pt.x = xMax + 4;
    pt.y = y + app.state.dyArial8 + 2;
    return pt;
}

POINT16 PtDisplayString(APPSESSION &app, HDC hdc, std::int16_t dx, std::int16_t fPrint) {
    POINT16 pt;
    std::int16_t y;
    std::int16_t xMax;
    std::int16_t x;

    dx -= 8;
    xMax = 4;
    x = 4;
    y = 2;
    win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    WrapTextOut(app, hdc, x, y, std::string_view{app.lpui->GlobalPD.psz}, 4, dx, &xMax, 0, fPrint);
    pt.x = xMax + 4;
    pt.y = y + app.state.dyArial8 + 2;
    return pt;
}
