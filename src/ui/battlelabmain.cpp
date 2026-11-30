#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <span>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include <SDL3/SDL.h>
#include "version.h"
import stars.ui;
import stars.battlelab;
import stars.controls;

namespace {
enum : int {
    idSide = 3000, idRace, idBudget, idTech = 3010, idTactic = 3020, idPrimary, idSecondary,
    idAdd = 3032, idCopy, idDelete, idName, idCount, idApply,
    idSlots = 3040, idPart, idQuantity, idInstall, idClear,
    idSeed = 3050, idRun, idReplay, idStatus, idResults, idCosts, idEditDesign,
    idPlayerName = 3060, idTeam, idAddPlayer, idRemovePlayer, idSetupName, idSavedSetup, idSaveSetup, idOpenSetup, idNewSetup,
    idLibraryDesign, idSaveDesign, idUseDesign, idAddMenu, idPreview, idSummary, idFleetTitle, idDeleteSetup, idDeleteLibrary, idGenerate, idFleetProgram, idDesignProgram, idBatch, idTrace, idCompare, idCell = 3200
};

struct LABUI {
    APPSESSION &app;
    LABEXPERIMENT experiment = DefaultLabExperiment();
    LABRESULT result;
    LABGENOPTIONS genOptions;
    std::optional<LABBATCH> lastBatch;
    std::optional<LabComparison> lastComparison;
    HWND hwndComparison = nullptr;
    HWND hwndGenerator = nullptr, hwndTactics = nullptr, hwndBatch = nullptr;
    LABLIBRARY library;
    std::string szLibraryPath, szLibraryError, szOpenSetup;
    std::optional<std::string> szLibrarySnapshot;
    NATIVEFILEOWNER libraryLock{nullptr, ICloseNativeFile};
    bool fLibraryAvailable = false, fDirty = false, fSmoke = false;
    std::vector<LABPART> rgHulls, rgParts;
    std::vector<HWND> rghwndTab;
    HWND hwnd = nullptr;
    int iSide = 0, iDesign = 0, iSlot = 0, iHull = 0;
    bool fLoading = false;
    explicit LABUI(APPSESSION &app) : app(app) {}
};
LABUI *lpLab = nullptr;

HWND Hctl(LABUI &lab, int id) { return win32::GetDlgItem(lab.hwnd, id); }
void Text(LABUI &lab, int id, const std::string &sz) {
    if (id != idResults) { ui::SetWindowText(Hctl(lab, id), sz.c_str()); return; }
    ui::SendMessage(Hctl(lab, id), win32::LB_RESETCONTENT, 0, 0);
    for (std::size_t i = 0; i < sz.size();) {
        auto end = sz.find('\n', i);
        if (end == std::string::npos) end = sz.size();
        auto line = sz.substr(i, end - i);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        ui::SendMessage(Hctl(lab, id), win32::LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
        i = end + 1;
    }
}
std::string Text(LABUI &lab, int id) {
    std::array<char, 256> sz{};
    win32::GetWindowTextA(Hctl(lab, id), sz.data(), sz.size());
    return sz.data();
}
int Selection(LABUI &lab, int id, bool fList = false) {
    return static_cast<int>(ui::SendMessage(Hctl(lab, id), (fList || id == idSide) ? win32::LB_GETCURSEL : win32::CB_GETCURSEL, 0, 0));
}
void Select(LABUI &lab, int id, int i, bool fList = false) {
    ui::SendMessage(Hctl(lab, id), (fList || id == idSide) ? win32::LB_SETCURSEL : win32::CB_SETCURSEL, i, 0);
}
void AddText(LABUI &lab, int id, const std::string &sz, bool fList = false) {
    ui::SendMessage(Hctl(lab, id), (fList || id == idSide) ? win32::LB_ADDSTRING : win32::CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(sz.c_str()));
}
void Clear(LABUI &lab, int id, bool fList = false) {
    ui::SendMessage(Hctl(lab, id), (fList || id == idSide) ? win32::LB_RESETCONTENT : win32::CB_RESETCONTENT, 0, 0);
}
bool Number(LABUI &lab, int id, int iMin, int iMax, int &n) {
    const auto sz = Text(lab, id);
    const auto parsed = std::from_chars(sz.data(), sz.data() + sz.size(), n);
    if (parsed.ec != std::errc{} || parsed.ptr != sz.data() + sz.size() || n < iMin || n > iMax) {
        Text(lab, idStatus, "Enter a number from " + std::to_string(iMin) + " to " + std::to_string(iMax) + ".");
        ui::SetFocus(Hctl(lab, id));
        return false;
    }
    return true;
}
LABDESIGN *Pdesign(LABUI &lab) {
    auto &rg = lab.experiment.rgSide[lab.iSide].rgDesign;
    return lab.iDesign >= 0 && lab.iDesign < static_cast<int>(rg.size()) ? &rg[lab.iDesign] : nullptr;
}

void RefreshParts(LABUI &lab) {
    auto *design = Pdesign(lab);
    Clear(lab, idPart);
    lab.rgParts.clear();
    Text(lab, idQuantity, "0");
    if (!design) return;
    lab.rgParts = RgLabParts(lab.experiment.rgSide[lab.iSide], design->ihul, static_cast<std::int16_t>(lab.iSlot));
    for (const auto &part : lab.rgParts) AddText(lab, idPart, part.szName);
    Select(lab, idPart, lab.rgParts.empty() ? -1 : 0);
    if (lab.iSlot < 0 || lab.iSlot >= LphuldefFromId(design->ihul)->hul.chs) return;
    const auto hs = design->rghs[lab.iSlot];
    Text(lab, idQuantity, std::to_string(hs.cItem));
    for (std::size_t i = 0; i < lab.rgParts.size(); i++)
        if (hs.cItem != 0 && lab.rgParts[i].hs.grhst == hs.grhst && lab.rgParts[i].hs.iItem == hs.iItem)
            Select(lab, idPart, static_cast<int>(i));
}

void RefreshDesign(LABUI &lab) {
    auto *design = Pdesign(lab);
    Clear(lab, idSlots, true);
    Text(lab, idName, design ? design->szName : "");
    Text(lab, idCount, design ? std::to_string(design->cShips) : "0");
    if (design) {
        const auto &hul = LphuldefFromId(design->ihul)->hul;
        for (int i = 0; i < hul.chs; i++) {
            const auto hs = design->rghs[i];
            std::string sz = "Empty";
            if (hs.cItem != 0) {
                PART part{};
                lab.app.state.idPlayer = 0;
                lab.app.state.rgplr[0] = vrgplrDef[lab.experiment.rgSide[lab.iSide].iRace];
                part.hs = hs;
                if (FLookupPart(lab.app, &part) != mdPartAvailInvalid && part.pcom()) sz = part.pcom().szName();
            }
            AddText(lab, idSlots, std::to_string(i + 1) + ": " + sz + "  (" + std::to_string(hs.cItem) + "/" + std::to_string(hul.rghs[i].cItem) + ")", true);
        }
        lab.iSlot = std::clamp(lab.iSlot, 0, static_cast<int>(hul.chs) - 1);
        Select(lab, idSlots, lab.iSlot, true);
    }
    RefreshParts(lab);
}

void RefreshPlayers(LABUI &lab) {
    Clear(lab, idSide, true);
    for (std::size_t i = 0; i < lab.experiment.rgSide.size(); i++) {
        const auto &p = lab.experiment.rgSide[i];
        AddText(lab, idSide, std::to_string(i + 1) + ". " + p.szName + (p.iTeam == 0 ? " [independent]" : " [team " + std::to_string(p.iTeam) + "]"), true);
    }
    Select(lab, idSide, lab.iSide, true);
    ui::EnableWindow(Hctl(lab, idAddPlayer), lab.experiment.rgSide.size() < 16);
    ui::EnableWindow(Hctl(lab, idRemovePlayer), lab.experiment.rgSide.size() > 1);
}

SHDEF PreviewShip(APPSESSION &app, const LABDESIGN &design) {
    SHDEF ship{};
    ship.hul = LphuldefFromId(design.ihul)->hul;
    ship.hul.ihuldef = static_cast<HulDef>(design.ihul);
    std::copy(design.rghs.begin(), design.rghs.end(), ship.hul.rghs);
    UpdateShdefCost(app, &ship);
    return ship;
}

void RefreshFleet(LABUI &lab) {
    const bool loading = lab.fLoading; lab.fLoading = true;
    const auto &side = lab.experiment.rgSide[lab.iSide];
    if (side.rgDesign.empty()) lab.iDesign = -1;
    else lab.iDesign = std::clamp(lab.iDesign, 0, static_cast<int>(side.rgDesign.size()) - 1);
    RefreshDesign(lab);
    auto checked = ValidateLabExperiment(lab.experiment);
    auto preview = std::make_unique<APPSESSION>();
    preview->state.idPlayer = 0; preview->state.rgplr[0] = vrgplrDef[side.iRace];
    std::copy(side.rgTech.begin(), side.rgTech.end(), preview->state.rgplr[0].rgTech);
    std::int32_t cost = 0;
    for (const auto &design : side.rgDesign) cost += PreviewShip(*preview, design).hul.resCost * design.cShips;
    Text(lab, idFleetTitle, side.szName + " — fleet composition");
    Text(lab, idCosts, "Fleet cost: " + std::to_string(cost) +
        (side.cResourcesMax == 0 ? " / unlimited" : " / " + std::to_string(side.cResourcesMax)));
    if (auto *d = Pdesign(lab)) {
        const auto ship = PreviewShip(*preview, *d);
        Text(lab, idSummary, std::string(LphuldefFromId(d->ihul)->hul.szClass) + "\r\n" +
            std::to_string(d->cShips) + " ships · " + std::to_string(ship.hul.resCost) + " resources each\r\n" +
            std::to_string(ship.hul.wtEmpty) + " kt · armor " + std::to_string(ship.hul.dp));
    } else Text(lab, idSummary, "Click an empty cell to add ships.");
    Text(lab, idStatus, checked.szError.empty() ? "Ready. Cell positions describe composition, not deployment." : checked.szError);
    for (int i = 0; i < 16; i++) win32::InvalidateRect(Hctl(lab, idCell + i), nullptr, 1);
    win32::InvalidateRect(Hctl(lab, idPreview), nullptr, 1);
    for (int id : {idEditDesign, idDesignProgram, idCopy, idDelete, idSaveDesign, idName, idCount, idSlots, idPart, idQuantity, idInstall, idClear}) ui::EnableWindow(Hctl(lab, id), Pdesign(lab) != nullptr);
    lab.fLoading = loading;
}

bool ApplyDesign(LABUI &lab) {
    int c;
    auto *design = Pdesign(lab);
    if (!design) return true;
    if (!Number(lab, idCount, 1, 1000, c)) return false;
    const auto sz = Text(lab, idName);
    if (sz.empty() || sz.size() > 31 || !FUtf8Valid(sz)) {
        Text(lab, idStatus, "Use a design name of 1–31 UTF-8 bytes.");
        return false;
    }
    design->cShips = static_cast<std::int16_t>(c);
    design->szName = sz;
    return true;
}

bool ApplySide(LABUI &lab) {
    int n;
    auto side = lab.experiment.rgSide[lab.iSide];
    if (!ApplyDesign(lab)) return false;
    if (!Number(lab, idBudget, 0, 100000000, n)) return false;
    side.cResourcesMax = n;
    side.szName = Text(lab, idPlayerName);
    if (side.szName.empty() || side.szName.size() > 31 || !FUtf8Valid(side.szName)) { Text(lab, idStatus, "Player names use 1–31 UTF-8 bytes."); return false; }
    side.iTeam = static_cast<std::int16_t>(Selection(lab, idTeam));
    for (int i = 0; i < 6; i++) {
        if (!Number(lab, idTech + i, 0, 26, n)) return false;
        side.rgTech[i] = static_cast<std::int8_t>(n);
    }
    side.iRace = static_cast<std::int16_t>(Selection(lab, idRace));
    side.mdTactic = static_cast<BattleTactic>(Selection(lab, idTactic));
    side.mdTarget1 = static_cast<MdTarget>(Selection(lab, idPrimary));
    side.mdTarget2 = static_cast<MdTarget>(Selection(lab, idSecondary));
    side.rgDesign = lab.experiment.rgSide[lab.iSide].rgDesign;
    lab.experiment.rgSide[lab.iSide] = side;
    return true;
}

void RefreshSide(LABUI &lab) {
    const auto &side = lab.experiment.rgSide[lab.iSide];
    lab.fLoading = true;
    RefreshPlayers(lab);
    Text(lab, idPlayerName, side.szName);
    Select(lab, idTeam, side.iTeam);
    Select(lab, idRace, side.iRace);
    Text(lab, idBudget, std::to_string(side.cResourcesMax));
    for (int i = 0; i < 6; i++) Text(lab, idTech + i, std::to_string(side.rgTech[i]));
    Select(lab, idTactic, side.mdTactic);
    Select(lab, idPrimary, side.mdTarget1);
    Select(lab, idSecondary, side.mdTarget2);
    lab.rgHulls = RgLabHulls(side);
    lab.iHull = lab.rgHulls.empty() ? -1 : 0;
    RefreshFleet(lab);
    lab.fLoading = false;
}

bool Run(LABUI &lab) {
    int n;
    if (!ApplySide(lab) || !Number(lab, idSeed, 0, 2147483647, n)) return false;
    lab.experiment.dwSeed = static_cast<std::uint32_t>(n);
    auto result = RunLabExperiment(lab.experiment);
    if (!result.szError.empty()) { Text(lab, idStatus, result.szError); return false; }
    lab.result = std::move(result);
    std::string sz = "Last battle — seed " + std::to_string(n) + "\r\n";
    for (std::size_t side = 0; side < lab.experiment.rgSide.size(); side++) {
        sz += lab.experiment.rgSide[side].szName + "\r\n";
        for (std::size_t i = 0; i < lab.experiment.rgSide[side].rgDesign.size(); i++)
            sz += "  " + lab.experiment.rgSide[side].rgDesign[i].szName + ": " + std::to_string(lab.result.rgcSurvived[side][i]) + " / " + std::to_string(lab.experiment.rgSide[side].rgDesign[i].cShips) + " survived\r\n";
    }
    Text(lab, idResults, sz);
    ui::EnableWindow(Hctl(lab, idReplay), true);
    RefreshSide(lab);
    Text(lab, idStatus, "Battle complete. Replay shows the last run; editing the setup does not change it.");
    return true;
}

void PrepareReplay(LABUI &lab) {
    auto &app = lab.app;
    FreeHb(app, app.state.rglphb[htBattle]);
    app.state.rglphb[htBattle] = nullptr;
    auto *lpb = LpAlloc<std::uint8_t>(app, static_cast<std::uint16_t>(lab.result.rgbReplay.size()), htBattle);
    std::copy(lab.result.rgbReplay.begin(), lab.result.rgbReplay.end(), lpb);
    app.state.idPlayer = 0;
    app.state.game.cPlayer = lab.result.cPlayers;
    for (int i = 0; i < lab.result.cPlayers; i++) {
        app.state.rgplr[i] = lab.result.rgplr[i];
        app.state.rglpshdef[i] = lab.result.rgshdef[i].data();
    }
}

struct LABEDIT {
    const LABSIDE &side;
    LABDESIGN design;
};

LABDESIGN LabDesignFromShip(const SHDEF &shdef, std::int16_t cShips) {
    LABDESIGN design;
    design.ihul = shdef.hul.ihuldef;
    design.ibmp = shdef.hul.ibmp;
    design.szName = shdef.hul.szClass;
    design.cShips = cShips;
    std::copy_n(shdef.hul.rghs, design.rghs.size(), design.rghs.begin());
    return design;
}

std::string CheckEditedDesign(const LABEDIT &edit, const LABDESIGN &design) {
    auto experiment = DefaultLabExperiment();
    experiment.rgSide[0] = edit.side;
    experiment.rgSide[0].rgDesign = {design};
    // Fleet budgets and replay limits are checked when running the experiment;
    // saving one design must also work while the rest of a fleet is incomplete.
    experiment.rgSide[0].cResourcesMax = 0;
    experiment.rgSide[0].rgDesign[0].cShips = 1;
    return ValidateLabExperiment(experiment).szError;
}

INT_PTR LabDesignerDlg(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    APPSESSION &app = AppCompatCallbackContext();
    auto *edit = reinterpret_cast<LABEDIT *>(win32::GetWindowLongPtrA(hwnd, win32::GWLP_USERDATA));
    if (msg == win32::WM_INITDIALOG) {
        win32::SetWindowLongPtrA(hwnd, win32::GWLP_USERDATA, lParam);
        SlotDlg(hwnd, msg, wParam, lParam);
        ui::SetWindowText(hwnd, "Battle Lab — Ship Designer");
        ui::SendMessage(hwnd, win32::WM_COMMAND, IDC_EDIT, 0);
        ui::SetFocus(win32::GetDlgItem(hwnd, IDC_DESIGNER_COMPONENT_LIST));
        return 0;
    }
    if (msg == win32::WM_COMMAND && (wParam & 0xffff) == IDOK && edit) {
        win32::GetWindowTextA(win32::GetDlgItem(hwnd, IDC_EDITNAME), app.state.shdefBuild.hul.szClass, 32);
        auto design = LabDesignFromShip(app.state.shdefBuild, edit->design.cShips);
        design.program = edit->design.program;
        const auto szError = CheckEditedDesign(*edit, design);
        if (!szError.empty()) {
            AlertIO().pfnAlertSz(app, szError.c_str(), win32::MB_ICONHAND);
            return 1;
        }
        edit->design = std::move(design);
        // Cancel the game's scratch edit, then close its catalogue view. The
        // accepted value belongs to the workbench, not a game's orders log.
        SlotDlg(hwnd, win32::WM_COMMAND, IDCANCEL, 0);
        SlotDlg(hwnd, win32::WM_COMMAND, IDOK, 0);
        return 1;
    }
    if (msg == win32::WM_CLOSE || (msg == win32::WM_COMMAND && (wParam & 0xffff) == IDCANCEL)) {
        if (app.lpui->mdBuild == mdBuildEdit) SlotDlg(hwnd, win32::WM_COMMAND, IDCANCEL, 0);
        return SlotDlg(hwnd, win32::WM_COMMAND, IDCANCEL, 0);
    }
    return SlotDlg(hwnd, msg, wParam, lParam);
}

bool EditLabDesign(LABUI &lab, LABDESIGN &design) {
    LABEDIT edit{lab.experiment.rgSide[lab.iSide], design};
    APPSESSION &app = lab.app;
    // Owned dialogs inherit their owner's callback session. Keep that session
    // while lending the designer scratch state, then restore the replay view.
    auto state = std::make_unique<APPGAMESTATE>(std::move(app.state));
    COMPATCLEANUPSCOPE cleanup([&] {
        app.state = std::move(*state);
        app.lpui->lpshdefBuild = nullptr;
        app.lpui->hwndSlotDlg = nullptr;
    });
    // File-stream ownership stays in the snapshot while the designer borrows
    // the remaining game arrays and scalar state.
    app.state.saveStream.reset();
    app.state.hf = -1;
    app.state.idPlayer = 0;
    app.state.game.cPlayer = 1;
    app.state.fStarbaseMode = 0;
    app.state.rgplr[0] = vrgplrDef[edit.side.iRace];
    app.state.rgplr[0].iPlayer = 0;
    app.state.rgplr[0].cShDef = 1;
    std::copy(edit.side.rgTech.begin(), edit.side.rgTech.end(), app.state.rgplr[0].rgTech);
    for (auto &shdef : app.state.rgshdef) shdef.fFree = 1;
    auto &shdef = app.state.rgshdef[0];
    shdef = {};
    shdef.hul = LphuldefFromId(design.ihul)->hul;
    shdef.hul.ihuldef = static_cast<HulDef>(design.ihul);
    if (design.ibmp >= 0) shdef.hul.ibmp = design.ibmp;
    shdef.det = detAll;
    CchCopyUtf8(std::span{shdef.hul.szClass}, design.szName);
    std::copy(design.rghs.begin(), design.rghs.end(), shdef.hul.rghs);
    UpdateShdefCost(app, &shdef);
    app.state.rglpshdef[0] = app.state.rgshdef;
    app.lpui->ptslotGlob = {736, static_cast<std::int16_t>(500 + 3 * app.state.dyArial8)};
    app.lpui->lpshdefBuild = &shdef;
    if (ControlIO().pfnDialogBox(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_SLOT), lab.hwnd,
        LabDesignerDlg, reinterpret_cast<LPARAM>(&edit)) != 1) return false;
    design = std::move(edit.design);
    return true;
}

void RefreshLibrary(LABUI &lab) {
    const auto setup = Text(lab, idSavedSetup), design = Text(lab, idLibraryDesign);
    Clear(lab, idSavedSetup); Clear(lab, idLibraryDesign);
    for (const auto &e : lab.library.rgSetup) AddText(lab, idSavedSetup, e.szName);
    for (const auto &d : lab.library.rgDesign) AddText(lab, idLibraryDesign, d.szName);
    Select(lab, idSavedSetup, lab.library.rgSetup.empty() ? -1 : 0);
    Select(lab, idLibraryDesign, lab.library.rgDesign.empty() ? -1 : 0);
    for (std::size_t i = 0; i < lab.library.rgSetup.size(); i++) if (lab.library.rgSetup[i].szName == setup) Select(lab, idSavedSetup, static_cast<int>(i));
    for (std::size_t i = 0; i < lab.library.rgDesign.size(); i++) if (lab.library.rgDesign[i].szName == design) Select(lab, idLibraryDesign, static_cast<int>(i));
    ui::EnableWindow(Hctl(lab, idOpenSetup), !lab.library.rgSetup.empty());
    ui::EnableWindow(Hctl(lab, idUseDesign), !lab.library.rgDesign.empty());
    ui::EnableWindow(Hctl(lab, idDeleteLibrary), !lab.library.rgDesign.empty());
    ui::EnableWindow(Hctl(lab, idDeleteSetup), !lab.library.rgSetup.empty());
}
void InitLibrary(LABUI &lab) {
    std::string root;
    if (lab.fSmoke) {
        const auto dir = SzFilesystemTempDir();
        if (dir) root = *dir;
    } else if (const char *dir = SDL_getenv("STARS_LIBRARY_DIR")) root = dir;
    else if (const char *dir = SDL_getenv("STARS_SETTINGS_DIR")) root = dir;
    else {
        NATIVEOWNER<char, SDL_free> pref(CompatPathIO().pfnGetPrefPath("", "Stars!"));
        if (pref) root = pref.get();
    }
    if (root.empty()) { lab.szLibraryError = "Cannot locate the library folder."; return; }
    if (!lab.fSmoke) root += "/Battle Lab";
    lab.szLibraryPath = root + "/library.json";
    if (!FEnsureNativeDirectory(root)) { lab.szLibraryError = "Cannot create the Battle Lab library folder."; return; }
    lab.libraryLock = NfoNativeLock(lab.szLibraryPath + ".lock");
    if (!lab.libraryLock) lab.szLibraryError = "Library is read-only: another workbench may be using it.";
    const auto info = FNativePathInfo(lab.szLibraryPath);
    if (!info && errno == ENOENT) { lab.fLibraryAvailable = bool(lab.libraryLock); return; }
    if (!info || info->fDirectory || info->fLink) { lab.szLibraryError = "Cannot open the Battle Lab library file."; return; }
    std::string error;
    auto library = ReadLabLibrary(lab.szLibraryPath, error);
    if (library) {
        lab.library = std::move(*library); lab.fLibraryAvailable = bool(lab.libraryLock);
        lab.szLibrarySnapshot = JsonFromLabLibrary(lab.library, error);
    } else lab.szLibraryError = error;
}
bool PublishLibrary(LABUI &lab, LABLIBRARY library) {
    if (!lab.fLibraryAvailable) { Text(lab, idStatus, lab.szLibraryError); return false; }
    std::string error;
    const auto info = FNativePathInfo(lab.szLibraryPath);
    const bool missing = !info && errno == ENOENT;
    auto current = info && !info->fDirectory && !info->fLink ? ReadLabLibrary(lab.szLibraryPath, error) : std::nullopt;
    if ((lab.szLibrarySnapshot && (!current || JsonFromLabLibrary(*current, error) != lab.szLibrarySnapshot)) ||
        (!lab.szLibrarySnapshot && !missing)) {
        Text(lab, idStatus, "Library changed on disk. Reopen Battle Lab before saving."); return false;
    }
    if (!FSaveLabLibrary(lab.szLibraryPath, library, error)) { Text(lab, idStatus, error); return false; }
    lab.library = std::move(library); lab.szLibrarySnapshot = JsonFromLabLibrary(lab.library, error);
    RefreshLibrary(lab); return true;
}
bool ReplaceEntry(LABUI &lab, const std::string &name, HWND owner = nullptr) {
    return lab.fSmoke || CompatChoiceIO().pfnMessageBoxA(owner ? owner : lab.hwnd, ("Replace the saved copy of \"" + name + "\"?").c_str(),
        "Library", win32::MB_YESNO | win32::MB_ICONQUESTION) == win32::IDYES;
}
bool SaveSetup(LABUI &lab) {
    int seed;
    if (!ApplySide(lab) || !Number(lab, idSeed, 0, 2147483647, seed)) return false;
    auto setup = lab.experiment; setup.szName = Text(lab, idSetupName); setup.dwSeed = static_cast<std::uint32_t>(seed);
    const auto error = CheckLabSetup(setup);
    if (!error.empty()) { Text(lab, idStatus, error); return false; }
    auto library = lab.library;
    auto it = std::ranges::find(library.rgSetup, setup.szName, &LABEXPERIMENT::szName);
    if (it != library.rgSetup.end()) {
        if (setup.szName != lab.szOpenSetup && !ReplaceEntry(lab, setup.szName)) return false;
        *it = setup;
    } else library.rgSetup.push_back(setup);
    if (!PublishLibrary(lab, std::move(library))) return false;
    lab.experiment = std::move(setup); lab.szOpenSetup = lab.experiment.szName; lab.fDirty = false;
    for (std::size_t i = 0; i < lab.library.rgSetup.size(); i++) if (lab.library.rgSetup[i].szName == lab.szOpenSetup) Select(lab, idSavedSetup, static_cast<int>(i));
    Text(lab, idStatus, "Saved battle to " + lab.szLibraryPath); return true;
}
bool LeaveSetup(LABUI &lab) {
    if (!lab.fDirty || lab.fSmoke) return true;
    const int answer = CompatChoiceIO().pfnMessageBoxA(lab.hwnd, "Save changes to this battle before continuing?", "Battle Lab",
        win32::MB_YESNOCANCEL | win32::MB_ICONQUESTION);
    return answer == win32::IDNO || (answer == win32::IDYES && SaveSetup(lab));
}
void OpenSetup(LABUI &lab) {
    const int i = Selection(lab, idSavedSetup);
    if (i < 0 || i >= static_cast<int>(lab.library.rgSetup.size())) return;
    const auto setup = lab.library.rgSetup[i];
    if (!LeaveSetup(lab)) return;
    lab.experiment = setup; lab.szOpenSetup = setup.szName;
    lab.iSide = lab.iDesign = lab.iSlot = 0;
    Text(lab, idSetupName, setup.szName); Text(lab, idSeed, std::to_string(setup.dwSeed));
    RefreshSide(lab); lab.fDirty = false;
}
void SaveDesign(LABUI &lab) {
    if (!ApplySide(lab) || !Pdesign(lab)) return;
    auto library = lab.library;
    const auto design = *Pdesign(lab);
    auto it = std::ranges::find(library.rgDesign, design.szName, &LABDESIGN::szName);
    if (it != library.rgDesign.end()) { if (!ReplaceEntry(lab, design.szName)) return; *it = design; }
    else library.rgDesign.push_back(design);
    if (PublishLibrary(lab, std::move(library))) Text(lab, idStatus, "Saved design to library: " + design.szName);
}
void UseDesign(LABUI &lab, int i) {
    if (i < 0 || i >= static_cast<int>(lab.library.rgDesign.size()) || !ApplySide(lab)) return;
    auto &designs = lab.experiment.rgSide[lab.iSide].rgDesign;
    if (designs.size() == 16) { Text(lab, idStatus, "A player can have at most 16 ship groups."); return; }
    designs.push_back(lab.library.rgDesign[i]);
    lab.iDesign = static_cast<int>(designs.size()) - 1; lab.iSlot = 0;
    RefreshFleet(lab); lab.fDirty = true;
}
void Command(LABUI &, int, int);
void AddMenu(LABUI &lab, HWND source) {
    if (!ApplySide(lab)) return;
    lab.rgHulls = RgLabHulls(lab.experiment.rgSide[lab.iSide]);
    auto menu = win32::CreatePopupMenu(), hulls = win32::CreatePopupMenu(), library = win32::CreatePopupMenu();
    for (std::size_t i = 0; i < lab.rgHulls.size(); i++) win32::AppendMenuA(hulls, 0, 4000 + i, lab.rgHulls[i].szName.c_str());
    for (std::size_t i = 0; i < lab.library.rgDesign.size(); i++) win32::AppendMenuA(library, 0, 5000 + i, lab.library.rgDesign[i].szName.c_str());
    win32::AppendMenuA(menu, win32::MF_POPUP, reinterpret_cast<UINT_PTR>(hulls), "New ship design…");
    win32::AppendMenuA(menu, win32::MF_POPUP | (lab.library.rgDesign.empty() ? win32::MF_GRAYED : 0), reinterpret_cast<UINT_PTR>(library), "Copy from library");
    POINT pt{0, 28}; win32::ClientToScreen(source, &pt);
    const int choice = ui::TrackPopupMenu(menu, win32::TPM_RETURNCMD, pt.x, pt.y, 0, lab.hwnd, nullptr);
    win32::DestroyMenu(menu);
    if (choice >= 5000 && choice < 5256) UseDesign(lab, choice - 5000);
    else if (choice >= 4000 && choice < 4000 + static_cast<int>(lab.rgHulls.size())) {
        lab.iHull = choice - 4000; Command(lab, idAdd, 0);
    }
}
LRESULT CellProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto &lab = *lpLab;
    const int id = win32::GetDlgCtrlID(hwnd);
    const bool preview = id == idPreview;
    const int i = preview ? lab.iDesign : id - idCell;
    const auto &designs = lab.experiment.rgSide[lab.iSide].rgDesign;
    const bool occupied = i >= 0 && i < static_cast<int>(designs.size());
    if (msg == win32::WM_PAINT) {
        PAINTSTRUCT ps{}; RECT rc{};
        HDC dc = win32::BeginPaint(hwnd, &ps); win32::GetClientRect(hwnd, &rc);
        const bool selected = occupied && i == lab.iDesign;
        auto brush = win32::CreateSolidBrush(selected ? win32::RGB(16, 77, 88) : win32::RGB(24, 31, 40));
        win32::FillRect(dc, &rc, brush); win32::DeleteObject(brush);
        auto border = win32::CreateSolidBrush(selected || win32::GetFocus() == hwnd ? win32::RGB(59, 204, 218) : win32::RGB(74, 92, 108));
        win32::FrameRect(dc, &rc, border); win32::DeleteObject(border);
        win32::SelectObject(dc, lab.app.lpui->rghfontArial10[0]);
        win32::SetTextColor(dc, win32::RGB(238, 244, 248)); win32::SetBkMode(dc, win32::TRANSPARENT);
        if (occupied) {
            const auto &d = designs[i];
            const int bitmap = d.ibmp < 0 ? LphuldefFromId(d.ihul)->hul.ibmp : d.ibmp;
            DrawFleetBitmap(lab.app, nullptr, dc, static_cast<std::int16_t>((rc.right - 64) / 2), 8, 0, static_cast<std::int16_t>(bitmap), 0, 0, -1, 0);
            RECT text{5, 76, rc.right - 5, rc.bottom - 3};
            auto name = d.szName;
            while (name.size() > 1 && LOWORD(GetTextExtent(dc, name.c_str(), static_cast<int>(name.size()))) > rc.right - 12) {
                name.resize(CchUtf8Prefix(name, name.size() - 1));
            }
            if (name != d.szName) { name.resize(CchUtf8Prefix(name, name.size() > 3 ? name.size() - 3 : 0)); name += "…"; }
            const auto label = name + "\n× " + std::to_string(d.cShips);
            win32::DrawTextA(dc, label.c_str(), -1, &text, win32::DT_CENTER | win32::DT_NOPREFIX);
        } else {
            RECT text{3, 38, rc.right - 3, rc.bottom - 3};
            win32::DrawTextA(dc, preview ? "Select a\nship group" : "+\nAdd ships", -1, &text, win32::DT_CENTER);
        }
        win32::EndPaint(hwnd, &ps); return 0;
    }
    if (!preview && (msg == win32::WM_LBUTTONUP || msg == win32::WM_LBUTTONDBLCLK)) {
        ui::SetFocus(hwnd); Command(lab, id, msg == win32::WM_LBUTTONDBLCLK ? win32::BN_DBLCLK : 0); return 0;
    }
    if (!preview && msg == win32::WM_KEYDOWN) {
        if (wParam == win32::VK_RETURN || wParam == win32::VK_SPACE) { Command(lab, id, win32::BN_DBLCLK); return 0; }
        int next = i;
        if (wParam == win32::VK_LEFT) next--; else if (wParam == win32::VK_RIGHT) next++;
        else if (wParam == win32::VK_UP) next -= 4; else if (wParam == win32::VK_DOWN) next += 4;
        if (next != i && next >= 0 && next < 16) {
            ui::SetFocus(Hctl(lab, idCell + next));
            if (next < static_cast<int>(designs.size())) Command(lab, idCell + next, 0);
            return 0;
        }
    }
    if (msg == win32::WM_SETFOCUS || msg == win32::WM_KILLFOCUS) win32::InvalidateRect(hwnd, nullptr, 1);
    if (msg == win32::WM_GETDLGCODE) return win32::DLGC_WANTARROWS;
    return ui::DefWindowProc(hwnd, msg, wParam, lParam);
}

struct LABGENUI {
    LABUI &lab;
    LABGENOPTIONS options;
    LABGENERATED result;
};
void RefreshGeneration(HWND hwnd, LABGENUI &gen) {
    const auto selected = [&](int id) { return ui::SendMessage(win32::GetDlgItem(hwnd, id), win32::CB_GETCURSEL, 0, 0); };
    const std::array<std::int16_t, 3> rgShips{10, 30, 100};
    const auto iSize = selected(IDC_LAB_GEN_SIZE);
    if (iSize < 0 || iSize >= 3) return;
    gen.options.cShips = rgShips[iSize];
    gen.options.mdStyle = static_cast<LABFLEETSTYLE>(selected(IDC_LAB_GEN_STYLE));
    gen.options.mdHulls = static_cast<LABHULLMIX>(selected(IDC_LAB_GEN_HULLS));
    gen.options.fEconomy = ui::SendMessage(win32::GetDlgItem(hwnd, IDC_LAB_GEN_ECONOMY), win32::BM_GETCHECK, 0, 0) != 0;
    gen.result = GenerateLabFleet(gen.lab.experiment, static_cast<std::int16_t>(gen.lab.iSide), gen.options);
    const auto list = win32::GetDlgItem(hwnd, IDC_LAB_GEN_LIST);
    ui::SendMessage(list, win32::LB_RESETCONTENT, 0, 0);
    for (const auto &design : gen.result.rgDesign) {
        const auto text = std::to_string(design.cShips) + " × " + design.szName;
        ui::SendMessage(list, win32::LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
    }
    const auto summary = gen.result.szError.empty() ? std::to_string(gen.result.cShips) + " ships · " +
        std::to_string(gen.result.cResources) + " resources · variation " + std::to_string(gen.options.dwSeed) + "\r\n" + gen.result.szNote : gen.result.szError;
    ui::SetWindowText(win32::GetDlgItem(hwnd, IDC_LAB_GEN_SUMMARY), summary.c_str());
    ui::EnableWindow(win32::GetDlgItem(hwnd, IDOK), gen.result.szError.empty() && !gen.result.rgDesign.empty());
}
INT_PTR GenerateFleetDlg(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto *gen = reinterpret_cast<LABGENUI *>(win32::GetWindowLongPtrA(hwnd, win32::GWLP_USERDATA));
    if (msg == win32::WM_INITDIALOG) {
        RECT rcOwner{}, rcDialog{};
        gen = reinterpret_cast<LABGENUI *>(lParam);
        gen->lab.hwndGenerator = hwnd;
        // Resource coordinates are screen coordinates; position against the
        // actual owner so moving the workbench also moves the next preview.
        if (win32::GetWindowRect(gen->lab.hwnd, &rcOwner) && win32::GetWindowRect(hwnd, &rcDialog)) {
            ControlIO().pfnSetWindowPos(hwnd, nullptr,
                rcOwner.left + ((rcOwner.right - rcOwner.left) - (rcDialog.right - rcDialog.left)) / 2,
                rcOwner.top + ((rcOwner.bottom - rcOwner.top) - (rcDialog.bottom - rcDialog.top)) / 2,
                0, 0, win32::SWP_NOSIZE | win32::SWP_NOZORDER | win32::SWP_NOACTIVATE);
        }
        const auto add = [&](int id, const char *text) { ui::SendMessage(win32::GetDlgItem(hwnd, id), win32::CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text)); };
        for (const auto *text : {"Skirmish — up to 10", "Task force — up to 30", "Fleet — up to 100"}) add(IDC_LAB_GEN_SIZE, text);
        for (const auto *text : {"Balanced", "Beam weapons", "Torpedoes / missiles", "Durable", "Fast raiders"}) add(IDC_LAB_GEN_STYLE, text);
        for (const auto *text : {"Mixed hulls", "Light (up to 60 kt)", "Heavy (over 60 kt)"}) add(IDC_LAB_GEN_HULLS, text);
        ui::SendMessage(win32::GetDlgItem(hwnd, IDC_LAB_GEN_SIZE), win32::CB_SETCURSEL, gen->options.cShips == 10 ? 0 : gen->options.cShips == 100 ? 2 : 1, 0);
        ui::SendMessage(win32::GetDlgItem(hwnd, IDC_LAB_GEN_STYLE), win32::CB_SETCURSEL, static_cast<int>(gen->options.mdStyle), 0);
        ui::SendMessage(win32::GetDlgItem(hwnd, IDC_LAB_GEN_HULLS), win32::CB_SETCURSEL, static_cast<int>(gen->options.mdHulls), 0);
        ui::SendMessage(win32::GetDlgItem(hwnd, IDC_LAB_GEN_ECONOMY), win32::BM_SETCHECK, gen->options.fEconomy, 0);
        const auto &side = gen->lab.experiment.rgSide[gen->lab.iSide];
        auto info = side.szName + " — uses this player's race and technology limits.\r\nBudget: " +
            (side.cResourcesMax == 0 ? std::string("unlimited") : std::to_string(side.cResourcesMax) + " resources") + ". This replaces their current fleet.";
        ui::SetWindowText(win32::GetDlgItem(hwnd, IDC_LAB_GEN_INFO), info.c_str());
        win32::SetWindowLongPtrA(hwnd, win32::GWLP_USERDATA, lParam);
        RefreshGeneration(hwnd, *gen);
        return 1;
    }
    if (!gen) return 0;
    if (msg == win32::WM_CLOSE || (msg == win32::WM_COMMAND && LOWORD(wParam) == IDCANCEL)) {
        ControlIO().pfnEndDialog(hwnd, 0); return 1;
    }
    if (msg == win32::WM_COMMAND) {
        const int id = LOWORD(wParam);
        if (id == IDOK) {
            if (gen->result.szError.empty() && !gen->result.rgDesign.empty()) ControlIO().pfnEndDialog(hwnd, 1);
            return 1;
        }
        if (id == IDC_LAB_GEN_VARIATION) { gen->options.dwSeed++; RefreshGeneration(hwnd, *gen); return 1; }
        if (HIWORD(wParam) == win32::CBN_SELCHANGE || id == IDC_LAB_GEN_ECONOMY) { RefreshGeneration(hwnd, *gen); return 1; }
    }
    if (msg == win32::WM_DESTROY) gen->lab.hwndGenerator = nullptr;
    return 0;
}
void GenerateFleet(LABUI &lab) {
    int seed;
    if (!ApplySide(lab) || !Number(lab, idSeed, 0, 2147483647, seed)) return;
    LABGENUI gen{lab, lab.genOptions, {}};
    gen.options.dwSeed = static_cast<std::uint32_t>(seed);
    const auto accepted = ControlIO().pfnDialogBox(lab.app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_LAB_GENERATE), lab.hwnd,
        GenerateFleetDlg, reinterpret_cast<LPARAM>(&gen));
    lab.hwndGenerator = nullptr;
    if (accepted != 1) return;
    lab.genOptions = gen.options;
    lab.experiment.rgSide[lab.iSide].rgDesign = std::move(gen.result.rgDesign);
    lab.iDesign = lab.iSlot = 0; lab.fDirty = true;
    RefreshSide(lab);
}

void CenterLabDialog(HWND hwnd, HWND owner) {
    RECT rc{}, rcOwner{};
    if (win32::GetWindowRect(hwnd, &rc) && win32::GetWindowRect(owner, &rcOwner))
        ControlIO().pfnSetWindowPos(hwnd, nullptr, rcOwner.left + ((rcOwner.right - rcOwner.left) - (rc.right - rc.left)) / 2,
            rcOwner.top + ((rcOwner.bottom - rcOwner.top) - (rc.bottom - rc.top)) / 2,
            0, 0, win32::SWP_NOSIZE | win32::SWP_NOZORDER | win32::SWP_NOACTIVATE);
}
constexpr std::array<const char *, 6> rgLabTactics{"Disengage", "Disengage if challenged", "Minimize damage", "Maximize net damage", "Maximize damage ratio", "Maximize damage"};
constexpr std::array<const char *, 8> rgLabTargets{"None", "Any", "Starbase", "Armed ships", "Bombers / freighters", "Unarmed ships", "Fuel transports", "Freighters"};
constexpr std::array<const char *, 8> rgLabSignals{"Always", "Round", "Ships remaining (%)", "Shields remaining (%)", "Nearest enemy range", "Weapon reach", "Enemy in reach (0/1)", "Rounds in state"};
LRESULT DlgSend(HWND hwnd, int id, UINT msg, WPARAM w = 0, LPARAM l = 0) { return ui::SendMessage(win32::GetDlgItem(hwnd, id), msg, w, l); }
void DlgText(HWND hwnd, int id, const std::string &sz) { ui::SetWindowText(win32::GetDlgItem(hwnd, id), sz.c_str()); }
std::string DlgText(HWND hwnd, int id) {
    const auto control = win32::GetDlgItem(hwnd, id);
    std::string sz(static_cast<std::size_t>(ui::SendMessage(control, win32::WM_GETTEXTLENGTH, 0, 0)) + 1, '\0');
    const auto size = win32::GetWindowTextA(control, sz.data(), static_cast<int>(sz.size())); sz.resize(std::max(0, size)); return sz;
}
void DlgAdd(HWND hwnd, int id, const char *sz, bool fList = false) { DlgSend(hwnd, id, fList ? win32::LB_ADDSTRING : win32::CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(sz)); }

struct LABTACTICSUI {
    LABUI &lab;
    LABPROGRAM program;
    bool fDesign, fInherit;
    int mdView = 0;
    bool fLoadingFields = false;
};
void LoadLabRule(HWND hwnd, const LABRULE &r) {
    auto *editor = reinterpret_cast<LABTACTICSUI *>(win32::GetWindowLongPtrA(hwnd, win32::GWLP_USERDATA));
    editor->fLoadingFields = true;
    COMPATCLEANUPSCOPE loading([&] { editor->fLoadingFields = false; });
    DlgText(hwnd, IDC_LAB_CONDITION, TextFromLabCondition(r.condition));
    for (int id : {IDC_LAB_RULE_STATE, IDC_LAB_RULE_NEXT}) {
        const auto &name = id == IDC_LAB_RULE_STATE ? r.szState : r.szNextState;
        const auto row = name.empty() ? 0 : DlgSend(hwnd, id, win32::CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(name.c_str()));
        DlgSend(hwnd, id, win32::CB_SETCURSEL, row);
    }
    DlgSend(hwnd, IDC_LAB_TACTICS_SIGNAL, win32::CB_SETCURSEL, static_cast<int>(r.condition.mdSignal));
    DlgSend(hwnd, IDC_LAB_TACTICS_COMPARE, win32::CB_SETCURSEL, static_cast<int>(r.condition.mdCompare));
    DlgText(hwnd, IDC_LAB_TACTICS_VALUE, std::to_string(r.condition.nValue));
    DlgSend(hwnd, IDC_LAB_TACTICS_ACTION, win32::CB_SETCURSEL, r.orders.mdTactic);
    DlgSend(hwnd, IDC_LAB_TACTICS_PRIMARY, win32::CB_SETCURSEL, r.orders.mdTarget1);
    DlgSend(hwnd, IDC_LAB_TACTICS_SECONDARY, win32::CB_SETCURSEL, r.orders.mdTarget2);
}
void RefreshLabProgram(HWND hwnd, LABTACTICSUI &editor, int iSelected = -1) {
    const auto text = TextFromLabProgram(editor.program);
    std::string states;
    for (const auto &name : editor.program.rgState) { if (!states.empty()) states += " "; states += name; }
    DlgText(hwnd, IDC_LAB_STATES, states);
    for (int id : {IDC_LAB_RULE_STATE, IDC_LAB_RULE_NEXT}) {
        DlgSend(hwnd, id, win32::CB_RESETCONTENT);
        DlgAdd(hwnd, id, id == IDC_LAB_RULE_STATE ? "Any state" : "No transition");
        for (const auto &name : editor.program.rgState) DlgAdd(hwnd, id, name.c_str());
        DlgSend(hwnd, id, win32::CB_SETCURSEL, 0);
    }
    DlgText(hwnd, IDC_LAB_TACTICS_TEXT, text);
    DlgSend(hwnd, IDC_LAB_TACTICS_RULES, win32::LB_RESETCONTENT);
    for (std::size_t i = 0; i < editor.program.rgRule.size(); i++) DlgAdd(hwnd, IDC_LAB_TACTICS_RULES, std::to_string(i + 1).c_str(), true);
    DlgSend(hwnd, IDC_LAB_TACTICS_RULES, win32::LB_SETCURSEL, iSelected);
    const bool fVisual = editor.mdView != 2;
    win32::ShowWindow(win32::GetDlgItem(hwnd, IDC_LAB_TACTICS_RULES), fVisual ? win32::SW_SHOW : win32::SW_HIDE);
    win32::ShowWindow(win32::GetDlgItem(hwnd, IDC_LAB_TACTICS_TEXT), fVisual ? win32::SW_HIDE : win32::SW_SHOW);
    for (int id : {IDC_LAB_TACTICS_SIGNAL, IDC_LAB_TACTICS_COMPARE, IDC_LAB_TACTICS_VALUE, IDC_LAB_TACTICS_ACTION,
        IDC_LAB_TACTICS_PRIMARY, IDC_LAB_TACTICS_SECONDARY, IDC_LAB_TACTICS_ADD, IDC_LAB_TACTICS_UPDATE,
        IDC_LAB_TACTICS_REMOVE, IDC_LAB_TACTICS_UP, IDC_LAB_TACTICS_DOWN,
        IDC_LAB_CONDITION, IDC_LAB_STATES, IDC_LAB_STATES_APPLY, IDC_LAB_RULE_STATE, IDC_LAB_RULE_NEXT})
        ui::EnableWindow(win32::GetDlgItem(hwnd, id), fVisual && !editor.fInherit);
    ui::EnableWindow(win32::GetDlgItem(hwnd, IDC_LAB_TACTICS_TEXT), !editor.fInherit);
    ui::EnableWindow(win32::GetDlgItem(hwnd, IDC_LAB_TACTICS_EXAMPLE), !editor.fInherit);
    DlgText(hwnd, IDC_LAB_TACTICS_ERROR, editor.fInherit ? "Using the fleet program. Uncheck inheritance to override it for this design." :
        editor.program.rgRule.empty() ? "Empty program: ordinary battle orders. Add rules or load an example." : "Changes are a draft until Use program. Rules run from top to bottom.");
    if (iSelected >= 0 && iSelected < static_cast<int>(editor.program.rgRule.size())) LoadLabRule(hwnd, editor.program.rgRule[iSelected]);
}
bool ReadLabText(HWND hwnd, LABTACTICSUI &editor) {
    if (editor.mdView != 2 || editor.fInherit) return true;
    std::string error;
    auto program = LabProgramFromText(DlgText(hwnd, IDC_LAB_TACTICS_TEXT), error);
    if (!program) { DlgText(hwnd, IDC_LAB_TACTICS_ERROR, error); return false; }
    editor.program = std::move(*program); return true;
}
void DrawLabRule(const DRAWITEMSTRUCT &draw, const LABTACTICSUI &editor) {
    if (draw.itemID >= editor.program.rgRule.size()) return;
    const auto &r = editor.program.rgRule[draw.itemID];
    const auto dc = draw.hDC;
    const auto rc = draw.rcItem;
    const bool selected = (draw.itemState & win32::ODS_SELECTED) != 0;
    auto brush = win32::CreateSolidBrush(win32::GetSysColor(selected ? win32::COLOR_HIGHLIGHT : win32::COLOR_WINDOW));
    win32::FillRect(dc, &rc, brush); win32::DeleteObject(brush);
    win32::SetBkMode(dc, win32::TRANSPARENT);
    const auto oldPen = win32::SelectObject(dc, win32::GetStockObject(win32::BLACK_PEN));
    const auto oldBrush = win32::SelectObject(dc, win32::GetStockObject(win32::WHITE_BRUSH));
    const int left = rc.left + 36, right = rc.right - 12, y = (rc.top + rc.bottom) / 2;
    const auto line = [&](int x, int yy, int xx, int yyy) { win32::MoveToEx(dc, x, yy, nullptr); win32::LineTo(dc, xx, yyy); };
    const auto box = [&](int x, int width, const std::string &label) {
        win32::Rectangle(dc, x, rc.top + 5, x + width, rc.bottom - 5);
        RECT text{x + 5, rc.top + 9, x + width - 5, rc.bottom - 7};
        win32::SetTextColor(dc, win32::RGB(0, 0, 0));
        win32::DrawTextA(dc, label.c_str(), -1, &text, win32::DT_CENTER | win32::DT_WORDBREAK | win32::DT_NOPREFIX);
    };
    std::string condition = TextFromLabCondition(r.condition);
    if (!r.szState.empty()) condition = "In " + r.szState + "\n" + condition;
    const std::string action = std::string(rgLabTactics[r.orders.mdTactic]) + "\n" + rgLabTargets[r.orders.mdTarget1] + " / " + rgLabTargets[r.orders.mdTarget2] + (r.szNextState.empty() ? "" : "\nTransition: " + r.szNextState);
    const int width = right - left;
    if (editor.mdView == 0) {
        line(left, rc.top, left, rc.bottom); line(right, rc.top, right, rc.bottom); line(left, y, right, y);
        box(left + 15, width / 3, condition);
        box(left + width / 3 + 48, width * 2 / 3 - 62, action);
    } else {
        line(left, y, right, y);
        box(left, width / 3 - 18, condition);
        box(left + width / 3, 90, "First match\npriority " + std::to_string(draw.itemID + 1));
        box(left + width / 3 + 110, width * 2 / 3 - 110, action);
    }
    RECT number{rc.left + 3, rc.top + 18, left - 3, rc.bottom};
    win32::SetTextColor(dc, win32::GetSysColor(selected ? win32::COLOR_HIGHLIGHTTEXT : win32::COLOR_WINDOWTEXT));
    win32::DrawTextA(dc, std::to_string(draw.itemID + 1).c_str(), -1, &number, win32::DT_CENTER);
    win32::SelectObject(dc, oldPen); win32::SelectObject(dc, oldBrush);
}
void RefreshProgramLibrary(HWND hwnd, LABUI &lab) {
    controls::ComboBox saved(hwnd, IDC_LAB_PROGRAM_LIBRARY);
    DlgSend(hwnd, IDC_LAB_PROGRAM_LIBRARY, win32::CB_RESETCONTENT);
    for (const auto &p : lab.library.rgProgram) saved.Add(p.szName);
    saved.Select(lab.library.rgProgram.empty() ? std::nullopt : std::optional<int>(0));
    for (int id : {IDC_LAB_PROGRAM_SAVE, IDC_LAB_PROGRAM_RENAME, IDC_LAB_PROGRAM_DELETE})
        ui::EnableWindow(win32::GetDlgItem(hwnd, id), lab.fLibraryAvailable);
}
bool ProgramLibraryCommand(HWND hwnd, LABTACTICSUI &editor, int id) {
    if (id < IDC_LAB_PROGRAM_LIBRARY || id > IDC_LAB_PROGRAM_DELETE) return false;
    auto &lab = editor.lab;
    const auto selected = controls::ComboBox(hwnd, IDC_LAB_PROGRAM_LIBRARY).Selection();
    const bool has = selected && *selected < static_cast<int>(lab.library.rgProgram.size());
    if (id == IDC_LAB_PROGRAM_LIBRARY && has) { DlgText(hwnd, IDC_LAB_PROGRAM_NAME, lab.library.rgProgram[*selected].szName); return true; }
    if (id == IDC_LAB_PROGRAM_LOAD && has) {
        if (!ReadLabText(hwnd, editor)) return true;
        editor.program = lab.library.rgProgram[*selected].program; editor.fInherit = false;
        DlgSend(hwnd, IDC_LAB_TACTICS_INHERIT, win32::BM_SETCHECK, 0);
        DlgText(hwnd, IDC_LAB_PROGRAM_NAME, lab.library.rgProgram[*selected].szName);
        RefreshLabProgram(hwnd, editor); return true;
    }
    if (id != IDC_LAB_PROGRAM_SAVE && id != IDC_LAB_PROGRAM_RENAME && id != IDC_LAB_PROGRAM_DELETE) return true;
    auto library = lab.library;
    const auto name = DlgText(hwnd, IDC_LAB_PROGRAM_NAME);
    if (id == IDC_LAB_PROGRAM_SAVE) {
        if (!ReadLabText(hwnd, editor)) return true;
        auto it = std::ranges::find(library.rgProgram, name, &NamedLabProgram::szName);
        if (it != library.rgProgram.end()) { if (!ReplaceEntry(lab, name, hwnd)) return true; it->program = editor.program; }
        else library.rgProgram.push_back({name, editor.program});
    } else {
        if (!has) return true;
        if (id == IDC_LAB_PROGRAM_RENAME) library.rgProgram[*selected].szName = name;
        else {
            if (!lab.fSmoke && CompatChoiceIO().pfnMessageBoxA(hwnd, ("Delete saved program \"" + library.rgProgram[*selected].szName + "\"? Fleet copies remain unchanged.").c_str(), "Program library", win32::MB_YESNO | win32::MB_ICONQUESTION) != win32::IDYES) return true;
            library.rgProgram.erase(library.rgProgram.begin() + *selected);
        }
    }
    if (PublishLibrary(lab, std::move(library))) {
        RefreshProgramLibrary(hwnd, lab); DlgText(hwnd, IDC_LAB_TACTICS_ERROR, "Program library saved. Fleet and design copies remain independent.");
    } else DlgText(hwnd, IDC_LAB_TACTICS_ERROR, Text(lab, idStatus));
    return true;
}
INT_PTR LabTacticsDlg(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    auto *editor = reinterpret_cast<LABTACTICSUI *>(win32::GetWindowLongPtrA(hwnd, win32::GWLP_USERDATA));
    if (msg == win32::WM_MEASUREITEM) { reinterpret_cast<MEASUREITEMSTRUCT *>(l)->itemHeight = 110; return 1; }
    if (msg == win32::WM_INITDIALOG) {
        editor = reinterpret_cast<LABTACTICSUI *>(l); editor->lab.hwndTactics = hwnd;
        win32::SetWindowLongPtrA(hwnd, win32::GWLP_USERDATA, l); CenterLabDialog(hwnd, editor->lab.hwnd);
        ui::SetWindowText(hwnd, editor->fDesign ? "Selected design — programmable tactics" : "Fleet — programmable tactics");
        for (const auto *sz : {"Ladder", "Function blocks", "Text"}) DlgAdd(hwnd, IDC_LAB_TACTICS_VIEW, sz);
        for (const auto *sz : rgLabSignals) DlgAdd(hwnd, IDC_LAB_TACTICS_SIGNAL, sz);
        for (const auto *sz : {"<=", ">="}) DlgAdd(hwnd, IDC_LAB_TACTICS_COMPARE, sz);
        for (const auto *sz : rgLabTactics) DlgAdd(hwnd, IDC_LAB_TACTICS_ACTION, sz);
        for (const auto *sz : rgLabTargets) { DlgAdd(hwnd, IDC_LAB_TACTICS_PRIMARY, sz); DlgAdd(hwnd, IDC_LAB_TACTICS_SECONDARY, sz); }
        DlgSend(hwnd, IDC_LAB_TACTICS_VIEW, win32::CB_SETCURSEL, 0);
        DlgSend(hwnd, IDC_LAB_TACTICS_INHERIT, win32::BM_SETCHECK, editor->fInherit);
        ui::EnableWindow(win32::GetDlgItem(hwnd, IDC_LAB_TACTICS_INHERIT), editor->fDesign);
        DlgSend(hwnd, IDC_LAB_TACTICS_TEXT, win32::EM_LIMITTEXT, 8192);
        controls::TextEdit(hwnd, IDC_LAB_PROGRAM_NAME).LimitBytes(64);
        RefreshProgramLibrary(hwnd, editor->lab);
        LoadLabRule(hwnd, LABRULE{}); RefreshLabProgram(hwnd, *editor);
        return 1;
    }
    if (!editor) return 0;
    if (msg == win32::WM_DRAWITEM && w == IDC_LAB_TACTICS_RULES) { DrawLabRule(*reinterpret_cast<const DRAWITEMSTRUCT *>(l), *editor); return 1; }
    if (msg == win32::WM_CLOSE || (msg == win32::WM_COMMAND && LOWORD(w) == IDCANCEL)) { ControlIO().pfnEndDialog(hwnd, 0); return 1; }
    if (msg == win32::WM_DESTROY) { editor->lab.hwndTactics = nullptr; return 0; }
    if (msg != win32::WM_COMMAND) return 0;
    const int id = LOWORD(w), iRule = static_cast<int>(DlgSend(hwnd, IDC_LAB_TACTICS_RULES, win32::LB_GETCURSEL));
    if (ProgramLibraryCommand(hwnd, *editor, id)) return 1;
    if (id == IDOK) { if (ReadLabText(hwnd, *editor)) ControlIO().pfnEndDialog(hwnd, 1); return 1; }
    if (id == IDC_LAB_TACTICS_VIEW && HIWORD(w) == win32::CBN_SELCHANGE) {
        if (!ReadLabText(hwnd, *editor)) { DlgSend(hwnd, id, win32::CB_SETCURSEL, editor->mdView); return 1; }
        editor->mdView = static_cast<int>(DlgSend(hwnd, id, win32::CB_GETCURSEL)); RefreshLabProgram(hwnd, *editor, iRule); return 1;
    }
    if (id == IDC_LAB_TACTICS_INHERIT) {
        if (!ReadLabText(hwnd, *editor)) { DlgSend(hwnd, id, win32::BM_SETCHECK, editor->fInherit); return 1; }
        editor->fInherit = DlgSend(hwnd, id, win32::BM_GETCHECK) != 0;
        if (editor->fInherit) editor->program = editor->lab.experiment.rgSide[editor->lab.iSide].program;
        RefreshLabProgram(hwnd, *editor, iRule); return 1;
    }
    if (id == IDC_LAB_TACTICS_EXAMPLE && !editor->fInherit) {
        std::string error;
        editor->program = *LabProgramFromText("when ships-percent <= 50 then disengage target armed fallback any\nwhen round >= 6 then maximize-damage target armed fallback any\nwhen always then maximize-ratio target armed fallback any\n", error);
        RefreshLabProgram(hwnd, *editor, 0); return 1;
    }
    if (id == IDC_LAB_TACTICS_RULES && HIWORD(w) == win32::LBN_SELCHANGE && iRule >= 0) { LoadLabRule(hwnd, editor->program.rgRule[iRule]); return 1; }
    if (editor->fInherit || editor->mdView == 2) return 0;
    auto candidate = editor->program;
    int selected = iRule;
    if (id == IDC_LAB_STATES_APPLY) {
        candidate.rgState.clear(); std::istringstream input(DlgText(hwnd, IDC_LAB_STATES)); std::string name;
        while (input >> name) candidate.rgState.push_back(name);
        const auto error = CheckLabProgram(candidate);
        if (!error.empty()) { DlgText(hwnd, IDC_LAB_TACTICS_ERROR, error); return 1; }
        editor->program = std::move(candidate); RefreshLabProgram(hwnd, *editor, selected); return 1;
    }
    if (!editor->fLoadingFields && (((id == IDC_LAB_TACTICS_SIGNAL || id == IDC_LAB_TACTICS_COMPARE) && HIWORD(w) == win32::CBN_SELCHANGE) ||
        (id == IDC_LAB_TACTICS_VALUE && HIWORD(w) == win32::EN_CHANGE))) {
        LabCondition condition;
        condition.mdSignal = static_cast<LABSIGNAL>(DlgSend(hwnd, IDC_LAB_TACTICS_SIGNAL, win32::CB_GETCURSEL));
        condition.mdCompare = static_cast<LABCOMPARE>(DlgSend(hwnd, IDC_LAB_TACTICS_COMPARE, win32::CB_GETCURSEL));
        condition.nValue = condition.mdSignal == LABSIGNAL::round ? 1 : 0;
        if (condition.mdSignal == LABSIGNAL::always) { condition.nValue = 0; condition.mdCompare = LABCOMPARE::lessEqual; }
        auto expression = TextFromLabCondition(condition);
        if (condition.mdSignal != LABSIGNAL::always) {
            // Preserve invalid drafts so Add/Update can report the parser's error.
            expression.resize(expression.rfind(' ') + 1);
            expression += DlgText(hwnd, IDC_LAB_TACTICS_VALUE);
        }
        DlgText(hwnd, IDC_LAB_CONDITION, expression); return 1;
    }
    if (id == IDC_LAB_TACTICS_ADD || id == IDC_LAB_TACTICS_UPDATE) {
        LABRULE rule;
        std::string error;
        auto condition = LabConditionFromText(DlgText(hwnd, IDC_LAB_CONDITION), error);
        if (!condition) { DlgText(hwnd, IDC_LAB_TACTICS_ERROR, error); return 1; }
        rule.condition = std::move(*condition);
        const auto from = DlgSend(hwnd, IDC_LAB_RULE_STATE, win32::CB_GETCURSEL), next = DlgSend(hwnd, IDC_LAB_RULE_NEXT, win32::CB_GETCURSEL);
        if (from > 0 && from <= static_cast<LRESULT>(candidate.rgState.size())) rule.szState = candidate.rgState[from - 1];
        if (next > 0 && next <= static_cast<LRESULT>(candidate.rgState.size())) rule.szNextState = candidate.rgState[next - 1];
        rule.orders = {static_cast<BattleTactic>(DlgSend(hwnd, IDC_LAB_TACTICS_ACTION, win32::CB_GETCURSEL)),
            static_cast<MdTarget>(DlgSend(hwnd, IDC_LAB_TACTICS_PRIMARY, win32::CB_GETCURSEL)), static_cast<MdTarget>(DlgSend(hwnd, IDC_LAB_TACTICS_SECONDARY, win32::CB_GETCURSEL))};
        if (id == IDC_LAB_TACTICS_UPDATE) { if (iRule < 0) return 1; candidate.rgRule[iRule] = rule; }
        else {
            selected = static_cast<int>(candidate.rgRule.size());
            if (selected > 0 && candidate.rgRule.back().condition.logic == LabLogic::atom && candidate.rgRule.back().condition.mdSignal == LABSIGNAL::always && candidate.rgRule.back().szState.empty()) selected--;
            candidate.rgRule.insert(candidate.rgRule.begin() + selected, rule);
        }
    } else if (id == IDC_LAB_TACTICS_REMOVE && iRule >= 0) { candidate.rgRule.erase(candidate.rgRule.begin() + iRule); selected = -1; }
    else if ((id == IDC_LAB_TACTICS_UP || id == IDC_LAB_TACTICS_DOWN) && iRule >= 0) {
        selected += id == IDC_LAB_TACTICS_UP ? -1 : 1;
        if (selected < 0 || selected >= static_cast<int>(candidate.rgRule.size())) return 1;
        std::swap(candidate.rgRule[iRule], candidate.rgRule[selected]);
    } else return 0;
    const auto error = CheckLabProgram(candidate);
    if (!error.empty()) { DlgText(hwnd, IDC_LAB_TACTICS_ERROR, error); return 1; }
    editor->program = std::move(candidate); RefreshLabProgram(hwnd, *editor, selected); return 1;
}
void EditLabProgram(LABUI &lab, bool fDesign) {
    if (!ApplySide(lab) || (fDesign && !Pdesign(lab))) return;
    const auto &side = lab.experiment.rgSide[lab.iSide];
    const bool inherit = fDesign && !Pdesign(lab)->program;
    LABTACTICSUI editor{lab, fDesign && !inherit ? *Pdesign(lab)->program : side.program, fDesign, inherit};
    const auto accepted = ControlIO().pfnDialogBox(lab.app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_LAB_TACTICS), lab.hwnd, LabTacticsDlg, reinterpret_cast<LPARAM>(&editor));
    lab.hwndTactics = nullptr;
    if (accepted != 1) return;
    if (fDesign) Pdesign(lab)->program = editor.fInherit ? std::nullopt : std::optional<LABPROGRAM>(std::move(editor.program));
    else lab.experiment.rgSide[lab.iSide].program = std::move(editor.program);
    lab.fDirty = true;
    Text(lab, idStatus, fDesign ? "Design program updated. Uncheck inheritance to use its own rules; an empty override uses ordinary orders." : "Fleet program updated. Designs inherit these rules unless overridden.");
}

constexpr int idReplayGroup = 3500, idReplayExplanation = 3501, idReplayRules = 3502;
struct LabReplayInspector {
    LABUI &lab;
    std::vector<std::pair<int, int>> groups;
    std::string szProgram, szExplanation;
};
void RefreshReplayInspector(void *context, HWND hwnd) {
    auto &view = *static_cast<LabReplayInspector *>(context);
    auto &lab = view.lab;
    if (!win32::GetDlgItem(hwnd, idReplayGroup)) {
        CenterLabDialog(hwnd, lab.app.lpui->hwndFrame);
        RECT rc{}; win32::GetClientRect(hwnd, &rc);
        const int x = rc.right - 350;
        const auto create = [&](const char *type, int id, int y, int h, DWORD style) {
            auto child = win32::CreateWindowExA(0, type, "", win32::WS_CHILD | win32::WS_VISIBLE | win32::WS_TABSTOP | style,
                x, y, 340, h, hwnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), lab.app.lpui->hInst, nullptr);
            ui::SendMessage(child, win32::WM_SETFONT, reinterpret_cast<WPARAM>(lab.app.lpui->rghfontArial8[0]), 0);
        };
        create("ComboBox", idReplayGroup, 8, 140, win32::CBS_DROPDOWNLIST | win32::WS_VSCROLL);
        create("Edit", idReplayExplanation, 38, 126, win32::WS_BORDER | win32::WS_VSCROLL | win32::ES_MULTILINE | win32::ES_READONLY | win32::ES_AUTOVSCROLL);
        create("ListBox", idReplayRules, 172, std::max(80, rc.bottom - 182), win32::WS_BORDER | win32::WS_VSCROLL | win32::WS_HSCROLL);
        DlgAdd(hwnd, idReplayGroup, "Follow board selection");
        for (std::size_t p = 0; p < lab.result.experiment.rgSide.size(); p++) for (std::size_t d = 0; d < lab.result.experiment.rgSide[p].rgDesign.size(); d++) {
            view.groups.emplace_back(static_cast<int>(p), static_cast<int>(d));
            DlgAdd(hwnd, idReplayGroup, (lab.result.experiment.rgSide[p].szName + " / " + lab.result.experiment.rgSide[p].rgDesign[d].szName).c_str());
        }
        DlgSend(hwnd, idReplayGroup, win32::CB_SETCURSEL, 0); DlgSend(hwnd, idReplayRules, win32::LB_SETHORIZONTALEXTENT, 2200);
    }
    int player = -1, design = -1;
    const auto selected = DlgSend(hwnd, idReplayGroup, win32::CB_GETCURSEL);
    if (selected > 0 && selected <= static_cast<LRESULT>(view.groups.size())) {
        player = view.groups[selected - 1].first; design = view.groups[selected - 1].second;
    } else if (lab.app.lpui->viVCRFocus >= 0 && lab.app.lpui->viVCRFocus < BdvFromLp(lab.app, lab.app.lpui->vlpbdVCR).ctok()) {
        const auto &tok = lab.app.state.vrgtok[lab.app.lpui->viVCRFocus]; player = tok.iplr; design = tok.ishdef;
    }
    const int round = lab.app.lpui->viRound + 1;
    const LABDECISION *decision = nullptr;
    for (const auto &d : lab.result.rgDecision) if (d.iplr == player && d.ishdef == design && d.iRound == round) { decision = &d; break; }
    std::string explanation = "Round " + std::to_string(round) + " — start-of-round decision\r\n", programText;
    if (player >= 0 && player < static_cast<int>(lab.result.experiment.rgSide.size()) && design >= 0 && design < static_cast<int>(lab.result.experiment.rgSide[player].rgDesign.size())) {
        const auto &side = lab.result.experiment.rgSide[player]; const auto &ship = side.rgDesign[design];
        const auto &program = ship.program ? *ship.program : side.program;
        programText = TextFromLabProgram(program);
        explanation += side.szName + " / " + ship.szName + (ship.program ? "\r\nDesign override. " : "\r\nInherited fleet program. ");
        if (decision) {
            explanation += "Ships " + std::to_string(decision->pctShips) + "%, shields " + std::to_string(decision->pctShields) + "%.\r\n";
            explanation += "Nearest enemy " + (decision->enemyRange < 0 ? std::string("none") : std::to_string(decision->enemyRange)) + ", reach " + std::to_string(decision->weaponReach) + ".\r\n";
            if (!decision->szState.empty()) explanation += "State " + decision->szState + " (" + std::to_string(decision->stateRounds) + " rounds) -> " + decision->szNextState + ".\r\n";
            explanation += decision->iRule < 0 ? "No match; retained previous orders." : "Rule " + std::to_string(decision->iRule + 1) + ": " + rgLabTactics[decision->orders.mdTactic];
            if (decision->fRetreating) explanation += " Withdrawal already active and cannot be cancelled.";
        } else explanation += program.rgRule.empty() ? "Ordinary orders; no program decisions." : "No recorded decision for this round (inactive group or unavailable trace).";
    } else explanation += "Select a group to inspect its captured program.";
    if (view.szExplanation != explanation) { DlgText(hwnd, idReplayExplanation, explanation); view.szExplanation = explanation; }
    if (view.szProgram != programText) {
        DlgSend(hwnd, idReplayRules, win32::LB_RESETCONTENT);
        const auto list = win32::GetDlgItem(hwnd, idReplayRules);
        const auto dc = win32::GetDC(list);
        const auto oldFont = win32::SelectObject(dc, lab.app.lpui->rghfontArial8[0]);
        COMPATCLEANUPSCOPE release([&] { win32::SelectObject(dc, oldFont); win32::ReleaseDC(list, dc); });
        int width = 340;
        std::size_t start = 0;
        while (start < programText.size()) {
            const auto end = programText.find('\n', start); const auto row = programText.substr(start, end - start);
            DlgAdd(hwnd, idReplayRules, row.c_str(), true);
            SIZE extent{};
            if (win32::GetTextExtentPoint32A(dc, row.c_str(), static_cast<int>(row.size()), &extent)) width = std::max(width, static_cast<int>(extent.cx) + 12);
            if (end == std::string::npos) break;
            start = end + 1;
        }
        DlgSend(hwnd, idReplayRules, win32::LB_SETHORIZONTALEXTENT, width);
        view.szProgram = programText;
    }
    int highlighted = -1;
    if (decision && decision->iRule >= 0) {
        const auto &side = lab.result.experiment.rgSide[player]; const auto &ship = side.rgDesign[design];
        highlighted = decision->iRule + static_cast<int>((ship.program ? *ship.program : side.program).rgState.size());
    }
    if (DlgSend(hwnd, idReplayRules, win32::LB_GETCURSEL) != highlighted) DlgSend(hwnd, idReplayRules, win32::LB_SETCURSEL, highlighted);
}
bool ReplayInspectorCommand(void *context, HWND hwnd, WPARAM w, LPARAM) {
    if (LOWORD(w) != idReplayGroup) return false;
    RefreshReplayInspector(context, hwnd); return true;
}
void PlayLabReplay(LABUI &lab) {
    LabReplayInspector view{lab, {}, {}, {}};
    const VcrInspector inspector{&view, 360, RefreshReplayInspector, ReplayInspectorCommand};
    BattleVCR(lab.app, 0, &inspector);
}

struct LABBATCHUI { LABUI &lab; LABBATCH batch; bool fRunning = false; };
void AddLabTrialRow(HWND hwnd, const LABBATCH &batch, const LABTRIAL &trial) {
    std::string row = "Seed " + std::to_string(trial.dwSeed);
    for (std::size_t i = 0; i < batch.experiment.rgSide.size(); i++) row += " | " + batch.experiment.rgSide[i].szName + ": " + std::to_string(trial.rgShips[i]) + " survived";
    DlgAdd(hwnd, IDC_LAB_BATCH_LIST, row.c_str(), true);
}
void UpdateLabBatch(HWND hwnd, LABBATCHUI &ui) {
    DlgText(hwnd, IDC_LAB_BATCH_SUMMARY, ui.batch.szError.empty() ? SummarizeLabBatch(ui.batch) : ui.batch.szError);
    for (int id : {IDC_LAB_BATCH_COUNT, IDC_LAB_BATCH_STEP, IDC_LAB_BATCH_RUN}) ui::EnableWindow(win32::GetDlgItem(hwnd, id), !ui.fRunning);
    ui::EnableWindow(win32::GetDlgItem(hwnd, IDC_LAB_BATCH_STOP), ui.fRunning);
    ui::EnableWindow(win32::GetDlgItem(hwnd, IDC_LAB_BATCH_REPLAY), !ui.fRunning && !ui.batch.rgTrial.empty());
}
INT_PTR LabBatchDlg(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    auto *batch = reinterpret_cast<LABBATCHUI *>(win32::GetWindowLongPtrA(hwnd, win32::GWLP_USERDATA));
    if (msg == win32::WM_INITDIALOG) {
        batch = reinterpret_cast<LABBATCHUI *>(l); batch->lab.hwndBatch = hwnd;
        win32::SetWindowLongPtrA(hwnd, win32::GWLP_USERDATA, l); CenterLabDialog(hwnd, batch->lab.hwnd);
        DlgText(hwnd, IDC_LAB_BATCH_COUNT, std::to_string(batch->batch.experiment.cTrials));
        DlgText(hwnd, IDC_LAB_BATCH_STEP, std::to_string(batch->batch.experiment.dwSeedStep));
        DlgSend(hwnd, IDC_LAB_BATCH_LIST, win32::LB_SETHORIZONTALEXTENT, 2200);
        for (const auto &trial : batch->batch.rgTrial) AddLabTrialRow(hwnd, batch->batch, trial);
        if (!batch->batch.rgTrial.empty()) DlgSend(hwnd, IDC_LAB_BATCH_LIST, win32::LB_SETCURSEL, 0);
        UpdateLabBatch(hwnd, *batch); return 1;
    }
    if (!batch) return 0;
    if (msg == win32::WM_DESTROY) { win32::KillTimer(hwnd, 1); batch->lab.hwndBatch = nullptr; return 0; }
    if (msg == win32::WM_CLOSE || (msg == win32::WM_COMMAND && LOWORD(w) == IDCANCEL)) { win32::KillTimer(hwnd, 1); ControlIO().pfnEndDialog(hwnd, 0); return 1; }
    if (msg == win32::WM_TIMER && w == 1 && batch->fRunning) {
        auto result = RunNextLabTrial(batch->batch);
        if (result.szError.empty()) {
            const auto &trial = batch->batch.rgTrial.back();
            AddLabTrialRow(hwnd, batch->batch, trial);
            DlgSend(hwnd, IDC_LAB_BATCH_LIST, win32::LB_SETCURSEL, batch->batch.rgTrial.size() - 1);
        }
        if (!result.szError.empty() || batch->batch.rgTrial.size() == static_cast<std::size_t>(batch->batch.experiment.cTrials)) {
            win32::KillTimer(hwnd, 1); batch->fRunning = false;
        }
        UpdateLabBatch(hwnd, *batch); return 1;
    }
    if (msg != win32::WM_COMMAND) return 0;
    if (LOWORD(w) == IDC_LAB_BATCH_STOP) { win32::KillTimer(hwnd, 1); batch->fRunning = false; UpdateLabBatch(hwnd, *batch); return 1; }
    if (LOWORD(w) == IDC_LAB_BATCH_RUN && !batch->fRunning) {
        auto experiment = batch->lab.experiment;
        int count = 0, step = 0;
        const auto parse = [&](int id, int &n) { const auto sz = DlgText(hwnd, id); const auto p = std::from_chars(sz.data(), sz.data() + sz.size(), n); return p.ec == std::errc{} && p.ptr == sz.data() + sz.size(); };
        if (!parse(IDC_LAB_BATCH_COUNT, count) || count < 1 || count > 100 || !parse(IDC_LAB_BATCH_STEP, step) || step < 1) { DlgText(hwnd, IDC_LAB_BATCH_SUMMARY, "Enter 1–100 trials and a positive seed step."); return 1; }
        experiment.cTrials = static_cast<std::int16_t>(count); experiment.dwSeedStep = static_cast<std::uint32_t>(step);
        const auto checked = ValidateLabExperiment(experiment);
        if (!checked.szError.empty()) { DlgText(hwnd, IDC_LAB_BATCH_SUMMARY, checked.szError); return 1; }
        batch->batch = LABBATCH{experiment, {}, {}};
        batch->lab.experiment.cTrials = experiment.cTrials; batch->lab.experiment.dwSeedStep = experiment.dwSeedStep; batch->lab.fDirty = true;
        DlgSend(hwnd, IDC_LAB_BATCH_LIST, win32::LB_RESETCONTENT);
        batch->fRunning = win32::SetTimer(hwnd, 1, 15, nullptr) != 0;
        if (!batch->fRunning) batch->batch.szError = "Cannot start batch timer.";
        UpdateLabBatch(hwnd, *batch); return 1;
    }
    if (LOWORD(w) == IDC_LAB_BATCH_REPLAY && !batch->fRunning) {
        const auto selected = DlgSend(hwnd, IDC_LAB_BATCH_LIST, win32::LB_GETCURSEL);
        if (selected < 0 || selected >= static_cast<LRESULT>(batch->batch.rgTrial.size())) return 1;
        auto experiment = batch->batch.experiment; experiment.dwSeed = batch->batch.rgTrial[selected].dwSeed; experiment.cTrials = 1;
        auto result = RunLabExperiment(experiment);
        if (!result.szError.empty()) { DlgText(hwnd, IDC_LAB_BATCH_SUMMARY, result.szError); return 1; }
        batch->lab.result = std::move(result); PrepareReplay(batch->lab);
        ui::EnableWindow(Hctl(batch->lab, idReplay), true);
        Text(batch->lab, idStatus, "Last replay and decisions: batch seed " + std::to_string(experiment.dwSeed));
        const auto owner = batch->lab.app.lpui->hwndFrame;
        COMPATCLEANUPSCOPE restoreOwner([&] { batch->lab.app.lpui->hwndFrame = owner; });
        batch->lab.app.lpui->hwndFrame = hwnd;
        PlayLabReplay(batch->lab); return 1;
    }
    return 0;
}
void RunLabBatchDialog(LABUI &lab) {
    int seed;
    if (!ApplySide(lab) || !Number(lab, idSeed, 0, 2147483647, seed)) return;
    lab.experiment.dwSeed = static_cast<std::uint32_t>(seed);
    lab.experiment.szName = Text(lab, idSetupName);
    LABBATCHUI batch{lab, lab.lastBatch.value_or(LABBATCH{lab.experiment, {}, {}})};
    ControlIO().pfnDialogBox(lab.app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_LAB_BATCH), lab.hwnd, LabBatchDlg, reinterpret_cast<LPARAM>(&batch));
    lab.hwndBatch = nullptr;
    lab.lastBatch = std::move(batch.batch);
}
INT_PTR LabTraceDlg(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == win32::WM_INITDIALOG) {
        auto &lab = *reinterpret_cast<LABUI *>(l); CenterLabDialog(hwnd, lab.hwnd);
        DlgSend(hwnd, IDC_LAB_TRACE_LIST, win32::LB_SETHORIZONTALEXTENT, 2400);
        if (lab.result.rgDecision.empty()) DlgAdd(hwnd, IDC_LAB_TRACE_LIST, "No programmable decisions in the last replay. Assign a fleet or design program and run a battle.", true);
        for (const auto &d : lab.result.rgDecision) {
            auto sz = "Round " + std::to_string(d.iRound) + " | " + lab.result.rgplr[d.iplr].szName + " / " + lab.result.rgshdef[d.iplr][d.ishdef].hul.szClass +
                " | ships " + std::to_string(d.pctShips) + "% shields " + std::to_string(d.pctShields) + "% | " + (d.fDesignOverride ? "design" : "fleet") +
                (d.iRule < 0 ? " no match: keep orders" : " rule " + std::to_string(d.iRule + 1) + ": " + rgLabTactics[d.orders.mdTactic] + ", target " + rgLabTargets[d.orders.mdTarget1] + ", fallback " + rgLabTargets[d.orders.mdTarget2]);
            sz += " | enemy range " + std::to_string(d.enemyRange) + ", reach " + std::to_string(d.weaponReach);
            if (!d.szState.empty()) sz += " | state " + d.szState + " -> " + d.szNextState + ", elapsed " + std::to_string(d.stateRounds);
            if (d.fRetreating) sz += " (withdrawal already active)";
            DlgAdd(hwnd, IDC_LAB_TRACE_LIST, sz.c_str(), true);
        }
        return 1;
    }
    if (msg == win32::WM_CLOSE || (msg == win32::WM_COMMAND && LOWORD(w) == IDCANCEL)) { ControlIO().pfnEndDialog(hwnd, 0); return 1; }
    return 0;
}

struct LabComparisonUI {
    LABUI &lab;
    std::optional<LabComparison> comparison;
    std::vector<NamedLabProgram> choices;
    bool fRunning = false;
};
void RefreshComparisonChoices(HWND hwnd, LabComparisonUI &ui) {
    const auto &side = ui.lab.experiment.rgSide[ui.lab.iSide];
    ui.choices = {{"Current fleet program", side.program}};
    if (const auto *design = Pdesign(ui.lab)) ui.choices.push_back({"Current design program", design->program.value_or(side.program)});
    ui.choices.insert(ui.choices.end(), ui.lab.library.rgProgram.begin(), ui.lab.library.rgProgram.end());
    if (ui.comparison) for (const auto &p : ui.comparison->rgProgram) ui.choices.push_back(p);
    for (int id : {IDC_LAB_COMPARE_A, IDC_LAB_COMPARE_B}) {
        DlgSend(hwnd, id, win32::CB_RESETCONTENT);
        for (const auto &p : ui.choices) DlgAdd(hwnd, id, p.szName.c_str());
        DlgSend(hwnd, id, win32::CB_SETCURSEL, ui.comparison ? ui.choices.size() - (id == IDC_LAB_COMPARE_A ? 2 : 1) : 0);
    }
    DlgSend(hwnd, IDC_LAB_COMPARE_SAVED, win32::CB_RESETCONTENT);
    for (const auto &c : ui.lab.library.rgComparison) DlgAdd(hwnd, IDC_LAB_COMPARE_SAVED, c.szName.c_str());
    DlgSend(hwnd, IDC_LAB_COMPARE_SAVED, win32::CB_SETCURSEL, ui.lab.library.rgComparison.empty() ? -1 : 0);
}
void RefreshComparison(HWND hwnd, LabComparisonUI &ui) {
    const auto &side = ui.lab.experiment.rgSide[ui.lab.iSide];
    int overrides = 0;
    for (const auto &d : side.rgDesign) if (d.program) overrides++;
    const auto scope = DlgSend(hwnd, IDC_LAB_COMPARE_SCOPE, win32::CB_GETCURSEL);
    DlgText(hwnd, IDC_LAB_COMPARE_INFO, "New runs: " + side.szName + (scope == 0 ? " / fleet; " + std::to_string(overrides) + " design overrides stay effective." : " / selected design; its override is replaced.") + " First seed " + std::to_string(ui.lab.experiment.dwSeed));
    const bool compatible = ui.comparison && ui.comparison->szEngine == LabEngineIdentity();
    for (int id : {IDC_LAB_COMPARE_A, IDC_LAB_COMPARE_B, IDC_LAB_COMPARE_SCOPE, IDC_LAB_COMPARE_NAME, IDC_LAB_COMPARE_COUNT,
        IDC_LAB_COMPARE_STEP, IDC_LAB_COMPARE_RUN, IDC_LAB_COMPARE_LOAD, IDC_LAB_COMPARE_SAVED, IDC_LAB_COMPARE_DELETE})
        controls::ControlRef(hwnd, id).Enable(!ui.fRunning);
    controls::ControlRef(hwnd, IDC_LAB_COMPARE_STOP).Enable(ui.fRunning);
    controls::ControlRef(hwnd, IDC_LAB_COMPARE_SAVE).Enable(!ui.fRunning && ui.comparison.has_value() && ui.lab.fLibraryAvailable);
    controls::ControlRef(hwnd, IDC_LAB_COMPARE_EXPORT).Enable(ui.comparison.has_value() && !ui.fRunning);
    controls::ControlRef(hwnd, IDC_LAB_COMPARE_RESUME).Enable(!ui.fRunning && compatible && ui.comparison->rgTrial[1].size() < static_cast<std::size_t>(ui.comparison->experiment.cTrials));
    const auto selected = DlgSend(hwnd, IDC_LAB_COMPARE_TRIAL, win32::CB_GETCURSEL);
    for (int v = 0; v < 2; v++) controls::ControlRef(hwnd, v == 0 ? IDC_LAB_COMPARE_REPLAY_A : IDC_LAB_COMPARE_REPLAY_B).Enable(
        !ui.fRunning && compatible && selected >= 0 && selected < static_cast<LRESULT>(ui.comparison->rgTrial[v].size()));
    DlgText(hwnd, IDC_LAB_COMPARE_REPORT, ui.comparison ? SummarizeLabComparison(*ui.comparison) : "Choose programs and an assignment scope, then Start new. Each pair uses the same setup and initial seed.");
}
void RefreshComparisonTrials(HWND hwnd, LabComparisonUI &ui) {
    const auto selected = DlgSend(hwnd, IDC_LAB_COMPARE_TRIAL, win32::CB_GETCURSEL);
    DlgSend(hwnd, IDC_LAB_COMPARE_TRIAL, win32::CB_RESETCONTENT);
    if (ui.comparison) for (std::size_t i = 0; i < ui.comparison->rgTrial[0].size(); i++)
        DlgAdd(hwnd, IDC_LAB_COMPARE_TRIAL, ("Seed " + std::to_string(ui.comparison->rgTrial[0][i].dwSeed) +
            (i < ui.comparison->rgTrial[1].size() ? " — paired" : " — B pending")).c_str());
    DlgSend(hwnd, IDC_LAB_COMPARE_TRIAL, win32::CB_SETCURSEL, selected >= 0 ? selected : 0);
    RefreshComparison(hwnd, ui);
}
INT_PTR LabComparisonDlg(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    auto *ui = reinterpret_cast<LabComparisonUI *>(win32::GetWindowLongPtrA(hwnd, win32::GWLP_USERDATA));
    if (msg == win32::WM_INITDIALOG) {
        ui = reinterpret_cast<LabComparisonUI *>(l); win32::SetWindowLongPtrA(hwnd, win32::GWLP_USERDATA, l); ui->lab.hwndComparison = hwnd;
        CenterLabDialog(hwnd, ui->lab.hwnd);
        DlgAdd(hwnd, IDC_LAB_COMPARE_SCOPE, "Selected fleet"); if (Pdesign(ui->lab)) DlgAdd(hwnd, IDC_LAB_COMPARE_SCOPE, "Selected design");
        DlgSend(hwnd, IDC_LAB_COMPARE_SCOPE, win32::CB_SETCURSEL, 0);
        DlgText(hwnd, IDC_LAB_COMPARE_NAME, ui->comparison ? ui->comparison->szName : "Tactics comparison");
        DlgText(hwnd, IDC_LAB_COMPARE_COUNT, std::to_string(ui->lab.experiment.cTrials));
        DlgText(hwnd, IDC_LAB_COMPARE_STEP, std::to_string(ui->lab.experiment.dwSeedStep));
        controls::TextEdit(hwnd, IDC_LAB_COMPARE_NAME).LimitBytes(64);
        RefreshComparisonChoices(hwnd, *ui); RefreshComparisonTrials(hwnd, *ui); return 1;
    }
    if (!ui) return 0;
    if (msg == win32::WM_DESTROY) { win32::KillTimer(hwnd, 1); ui->lab.hwndComparison = nullptr; return 0; }
    if (msg == win32::WM_CLOSE || (msg == win32::WM_COMMAND && LOWORD(w) == IDCANCEL)) { win32::KillTimer(hwnd, 1); ControlIO().pfnEndDialog(hwnd, 0); return 1; }
    if (msg == win32::WM_TIMER && w == 1 && ui->fRunning) {
        const bool success = RunNextLabComparison(*ui->comparison);
        if (!success || ui->comparison->rgTrial[1].size() == static_cast<std::size_t>(ui->comparison->experiment.cTrials)) {
            win32::KillTimer(hwnd, 1); ui->fRunning = false;
        }
        RefreshComparisonTrials(hwnd, *ui); return 1;
    }
    if (msg != win32::WM_COMMAND) return 0;
    const int id = LOWORD(w);
    if (id == IDC_LAB_COMPARE_STOP) { win32::KillTimer(hwnd, 1); ui->fRunning = false; RefreshComparison(hwnd, *ui); return 1; }
    if (ui->fRunning) return 0;
    if (id == IDC_LAB_COMPARE_SCOPE || id == IDC_LAB_COMPARE_TRIAL) { RefreshComparison(hwnd, *ui); return 1; }
    if (id == IDC_LAB_COMPARE_RUN) {
        LabComparison c; c.szName = DlgText(hwnd, IDC_LAB_COMPARE_NAME); c.szEngine = LabEngineIdentity(); c.experiment = ui->lab.experiment;
        c.iPlayer = static_cast<std::int16_t>(ui->lab.iSide);
        c.iDesign = DlgSend(hwnd, IDC_LAB_COMPARE_SCOPE, win32::CB_GETCURSEL) == 0 ? -1 : static_cast<std::int16_t>(ui->lab.iDesign);
        int count = 0, step = 0;
        const auto parse = [&](int id, int &n) { const auto t = DlgText(hwnd, id); const auto p = std::from_chars(t.data(), t.data() + t.size(), n); return p.ec == std::errc{} && p.ptr == t.data() + t.size(); };
        if (!parse(IDC_LAB_COMPARE_COUNT, count) || !parse(IDC_LAB_COMPARE_STEP, step) || count < 1 || count > 100 || step < 1) {
            DlgText(hwnd, IDC_LAB_COMPARE_REPORT, "Enter 1–100 pairs and a positive seed step."); return 1;
        }
        c.experiment.cTrials = static_cast<std::int16_t>(count); c.experiment.dwSeedStep = static_cast<std::uint32_t>(step);
        for (int v = 0; v < 2; v++) {
            const auto selected = DlgSend(hwnd, v == 0 ? IDC_LAB_COMPARE_A : IDC_LAB_COMPARE_B, win32::CB_GETCURSEL);
            if (selected < 0 || selected >= static_cast<LRESULT>(ui->choices.size())) return 1;
            c.rgProgram[v] = ui->choices[selected];
        }
        LABLIBRARY validation; validation.rgComparison.push_back(c); std::string error;
        if (!JsonFromLabLibrary(validation, error)) { DlgText(hwnd, IDC_LAB_COMPARE_REPORT, error); return 1; }
        for (int v = 0; v < 2; v++) {
            error = ValidateLabExperiment(LabComparisonExperiment(c, v, c.experiment.dwSeed)).szError;
            if (!error.empty()) { DlgText(hwnd, IDC_LAB_COMPARE_REPORT, error); return 1; }
        }
        ui->comparison = std::move(c); DlgSend(hwnd, IDC_LAB_COMPARE_TRIAL, win32::CB_RESETCONTENT);
    }
    if (id == IDC_LAB_COMPARE_RUN || id == IDC_LAB_COMPARE_RESUME) {
        if (!ui->comparison || ui->comparison->szEngine != LabEngineIdentity()) return 1;
        ui->comparison->szError.clear(); ui->fRunning = win32::SetTimer(hwnd, 1, 15, nullptr) != 0;
        if (!ui->fRunning) ui->comparison->szError = "Cannot start comparison timer.";
        RefreshComparison(hwnd, *ui); return 1;
    }
    if (id == IDC_LAB_COMPARE_LOAD || id == IDC_LAB_COMPARE_DELETE) {
        const auto selected = DlgSend(hwnd, IDC_LAB_COMPARE_SAVED, win32::CB_GETCURSEL);
        if (selected < 0 || selected >= static_cast<LRESULT>(ui->lab.library.rgComparison.size())) return 1;
        if (id == IDC_LAB_COMPARE_LOAD) {
            ui->comparison = ui->lab.library.rgComparison[selected]; DlgText(hwnd, IDC_LAB_COMPARE_NAME, ui->comparison->szName);
            RefreshComparisonChoices(hwnd, *ui); RefreshComparisonTrials(hwnd, *ui);
        } else {
            if (!ui->lab.fSmoke && CompatChoiceIO().pfnMessageBoxA(hwnd, "Delete the selected saved comparison?", "Comparison library", win32::MB_YESNO | win32::MB_ICONQUESTION) != win32::IDYES) return 1;
            auto library = ui->lab.library; library.rgComparison.erase(library.rgComparison.begin() + selected);
            if (PublishLibrary(ui->lab, std::move(library))) RefreshComparisonChoices(hwnd, *ui);
            else DlgText(hwnd, IDC_LAB_COMPARE_REPORT, Text(ui->lab, idStatus));
        }
        return 1;
    }
    if (!ui->comparison) return 0;
    if (id == IDC_LAB_COMPARE_SAVE) {
        auto c = *ui->comparison; c.szName = DlgText(hwnd, IDC_LAB_COMPARE_NAME); c.szError.clear();
        auto library = ui->lab.library;
        auto found = std::ranges::find(library.rgComparison, c.szName, &LabComparison::szName);
        if (found != library.rgComparison.end()) { if (!ReplaceEntry(ui->lab, c.szName, hwnd)) return 1; *found = c; }
        else library.rgComparison.push_back(c);
        if (PublishLibrary(ui->lab, std::move(library))) { ui->comparison = std::move(c); RefreshComparisonChoices(hwnd, *ui); RefreshComparison(hwnd, *ui); }
        else DlgText(hwnd, IDC_LAB_COMPARE_REPORT, Text(ui->lab, idStatus));
        return 1;
    }
    if (id == IDC_LAB_COMPARE_EXPORT) {
        const auto path = ui->lab.szLibraryPath + ".comparison.txt";
        if (FNativePathInfo(path) && !ReplaceEntry(ui->lab, path, hwnd)) return 1;
        const auto text = SummarizeLabComparison(*ui->comparison);
        auto temp = NftNativeCreateTemp(path + ".XXXXXX");
        bool saved = temp.lpfile && CbWriteNativeFile(temp.lpfile.get(), std::as_bytes(std::span(text))) == text.size() && ISyncNativeFile(temp.lpfile.get()) == 0;
        temp.lpfile.reset();
        if (saved) saved = IRenameNativePath(temp.szPath, path, true, true) == 0;
        if (!saved && !temp.szPath.empty()) IRemoveNativePath(temp.szPath, false);
        DlgText(hwnd, IDC_LAB_COMPARE_REPORT, saved ? "Exported readable report to " + path : "Cannot export report; existing file preserved."); return 1;
    }
    if (id == IDC_LAB_COMPARE_REPLAY_A || id == IDC_LAB_COMPARE_REPLAY_B) {
        const int v = id == IDC_LAB_COMPARE_REPLAY_A ? 0 : 1;
        const auto selected = DlgSend(hwnd, IDC_LAB_COMPARE_TRIAL, win32::CB_GETCURSEL);
        if (ui->comparison->szEngine != LabEngineIdentity() || selected < 0 || selected >= static_cast<LRESULT>(ui->comparison->rgTrial[v].size())) return 1;
        auto result = RunLabExperiment(LabComparisonExperiment(*ui->comparison, v, ui->comparison->rgTrial[v][selected].dwSeed));
        if (!result.szError.empty()) { DlgText(hwnd, IDC_LAB_COMPARE_REPORT, result.szError); return 1; }
        ui->lab.result = std::move(result); PrepareReplay(ui->lab); controls::ControlRef(Hctl(ui->lab, idReplay)).Enable(true);
        const auto owner = ui->lab.app.lpui->hwndFrame;
        COMPATCLEANUPSCOPE restore([&] { ui->lab.app.lpui->hwndFrame = owner; }); ui->lab.app.lpui->hwndFrame = hwnd;
        PlayLabReplay(ui->lab); return 1;
    }
    return 0;
}
void RunLabComparisonDialog(LABUI &lab) {
    int seed;
    if (!ApplySide(lab) || !Number(lab, idSeed, 0, 2147483647, seed)) return;
    lab.experiment.dwSeed = static_cast<std::uint32_t>(seed); lab.experiment.szName = Text(lab, idSetupName);
    LabComparisonUI ui{lab, lab.lastComparison, {}, false};
    ControlIO().pfnDialogBox(lab.app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_LAB_COMPARE), lab.hwnd, LabComparisonDlg, reinterpret_cast<LPARAM>(&ui));
    lab.lastComparison = std::move(ui.comparison); lab.hwndComparison = nullptr;
}

void Command(LABUI &lab, int id, int code) {
    int i, n;
    if (lab.fLoading) return;
    if ((code == win32::EN_CHANGE && (id == idName || id == idCount || id == idPlayerName || id == idSetupName || id == idSeed || id == idBudget || (id >= idTech && id < idTech + 6))) ||
        (code == win32::CBN_SELCHANGE && (id == idRace || id == idTeam || id == idTactic || id == idPrimary || id == idSecondary))) lab.fDirty = true;
    if (id >= idCell && id < idCell + 16) {
        i = id - idCell;
        if (i >= static_cast<int>(lab.experiment.rgSide[lab.iSide].rgDesign.size())) { AddMenu(lab, Hctl(lab, id)); return; }
        if (!ApplyDesign(lab)) return;
        lab.iDesign = i; lab.iSlot = 0; RefreshFleet(lab);
        if (code == win32::BN_DBLCLK) Command(lab, idEditDesign, 0);
        return;
    }
    if (id == idDeleteSetup || id == idDeleteLibrary) {
        const bool setup = id == idDeleteSetup;
        i = Selection(lab, setup ? idSavedSetup : idLibraryDesign);
        if (i < 0) return;
        const auto name = setup ? lab.library.rgSetup[i].szName : lab.library.rgDesign[i].szName;
        if (!lab.fSmoke && CompatChoiceIO().pfnMessageBoxA(lab.hwnd, ("Delete \"" + name + "\" from the library?").c_str(), "Library", win32::MB_YESNO | win32::MB_ICONQUESTION) != win32::IDYES) return;
        auto library = lab.library;
        if (setup) library.rgSetup.erase(library.rgSetup.begin() + i); else library.rgDesign.erase(library.rgDesign.begin() + i);
        if (PublishLibrary(lab, std::move(library))) {
            if (setup && name == lab.szOpenSetup) { lab.szOpenSetup.clear(); lab.fDirty = true; }
            Text(lab, idStatus, "Deleted library entry. Copies already in fleets are unchanged.");
        }
        return;
    }
    if (id == idGenerate) { GenerateFleet(lab); return; }
    if (id == idCompare) { RunLabComparisonDialog(lab); return; }
    if (id == idFleetProgram || id == idDesignProgram) { EditLabProgram(lab, id == idDesignProgram); return; }
    if (id == idBatch) { RunLabBatchDialog(lab); return; }
    if (id == idTrace) { ControlIO().pfnDialogBox(lab.app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_LAB_TRACE), lab.hwnd, LabTraceDlg, reinterpret_cast<LPARAM>(&lab)); return; }
    if (id == idSaveSetup) { SaveSetup(lab); return; }
    if (id == idOpenSetup) { OpenSetup(lab); return; }
    if (id == idNewSetup) {
        if (!LeaveSetup(lab)) return;
        lab.experiment = DefaultLabExperiment(); lab.szOpenSetup.clear(); lab.iSide = lab.iDesign = lab.iSlot = 0;
        Text(lab, idSetupName, lab.experiment.szName); Text(lab, idSeed, std::to_string(lab.experiment.dwSeed));
        RefreshSide(lab); lab.fDirty = false; return;
    }
    if (id == idSaveDesign) { SaveDesign(lab); return; }
    if (id == idUseDesign) { UseDesign(lab, Selection(lab, idLibraryDesign)); return; }
    if (id == idAddMenu) { AddMenu(lab, Hctl(lab, id)); return; }
    if (id == idAddPlayer) {
        if (!ApplySide(lab) || lab.experiment.rgSide.size() >= 16) return;
        LABSIDE side; side.szName = "Player " + std::to_string(lab.experiment.rgSide.size() + 1);
        lab.experiment.rgSide.push_back(std::move(side)); lab.iSide = static_cast<int>(lab.experiment.rgSide.size()) - 1;
        lab.iDesign = -1; lab.iSlot = 0; RefreshSide(lab); lab.fDirty = true; return;
    }
    if (id == idRemovePlayer) {
        if (lab.experiment.rgSide.size() <= 1) return;
        if (!lab.fSmoke && CompatChoiceIO().pfnMessageBoxA(lab.hwnd, "Remove this player and their fleet?", "Remove player", win32::MB_YESNO | win32::MB_ICONQUESTION) != win32::IDYES) return;
        lab.experiment.rgSide.erase(lab.experiment.rgSide.begin() + lab.iSide);
        lab.iSide = std::min(lab.iSide, static_cast<int>(lab.experiment.rgSide.size()) - 1); lab.iDesign = 0; lab.iSlot = 0;
        RefreshSide(lab); lab.fDirty = true; return;
    }
    if (id == idSide && (code == win32::LBN_SELCHANGE || code == win32::CBN_SELCHANGE)) {
        i = Selection(lab, idSide);
        if (!ApplySide(lab)) { Select(lab, idSide, lab.iSide); return; }
        if (i < 0 || i >= static_cast<int>(lab.experiment.rgSide.size())) return;
        lab.iSide = i; lab.iDesign = 0; lab.iSlot = 0;
        RefreshSide(lab);
    } else if (id == idSlots && code == win32::LBN_SELCHANGE) {
        lab.iSlot = Selection(lab, idSlots, true); RefreshParts(lab);
    } else if (id == idApply) {
        if (ApplySide(lab)) { RefreshSide(lab); lab.fDirty = true; }
    } else if (id == idEditDesign) {
        if (!ApplySide(lab) || !Pdesign(lab)) return;
        if (EditLabDesign(lab, *Pdesign(lab))) lab.fDirty = true;
        RefreshFleet(lab);
    } else if (id == idAdd || id == idCopy) {
        if (!ApplySide(lab)) return;
        auto &rg = lab.experiment.rgSide[lab.iSide].rgDesign;
        if (rg.size() >= 16) { Text(lab, idStatus, "Each fleet can contain at most 16 designs."); return; }
        if (id == idCopy && Pdesign(lab)) rg.push_back(*Pdesign(lab));
        else {
            i = lab.iHull;
            if (i < 0 || i >= static_cast<int>(lab.rgHulls.size())) return;
            auto design = NewLabDesign(lab.rgHulls[i].hs.iItem);
            if (!EditLabDesign(lab, design)) return;
            rg.push_back(std::move(design));
        }
        lab.iDesign = static_cast<int>(rg.size()) - 1; lab.iSlot = 0; RefreshFleet(lab); lab.fDirty = true;
    } else if (id == idDelete) {
        auto &rg = lab.experiment.rgSide[lab.iSide].rgDesign;
        if (Pdesign(lab)) { rg.erase(rg.begin() + lab.iDesign); lab.fDirty = true; }
        RefreshFleet(lab);
    } else if (id == idInstall || id == idClear) {
        auto *design = Pdesign(lab);
        if (!design || lab.iSlot < 0) return;
        if (!ApplyDesign(lab)) return;
        if (id == idClear) design->rghs[lab.iSlot] = {};
        else {
            i = Selection(lab, idPart);
            if (i < 0 || i >= static_cast<int>(lab.rgParts.size())) return;
            if (!Number(lab, idQuantity, 1, LphuldefFromId(design->ihul)->hul.rghs[lab.iSlot].cItem, n)) return;
            design->rghs[lab.iSlot] = lab.rgParts[i].hs;
            design->rghs[lab.iSlot].cItem = static_cast<std::uint8_t>(n);
        }
        RefreshFleet(lab); lab.fDirty = true;
    } else if (id == idRun) {
        Run(lab);
    } else if (id == idReplay && !lab.result.rgbReplay.empty()) {
        PrepareReplay(lab);
        PlayLabReplay(lab);
    }
}

LRESULT LabWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == win32::WM_PAINT) {
        PAINTSTRUCT ps{};
        RECT rc{};
        HDC hdc = win32::BeginPaint(hwnd, &ps);
        win32::GetClientRect(hwnd, &rc);
        win32::FillRect(hdc, &rc, lpLab->app.lpui->hbrButtonFace);
        win32::EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == win32::WM_COMMAND && lpLab) {
        Command(*lpLab, static_cast<int>(wParam & 0xffff), static_cast<int>((wParam >> 16) & 0xffff));
        return 0;
    }
    if (msg == win32::WM_CLOSE) { if (LeaveSetup(*lpLab)) ui::DestroyWindow(hwnd); return 0; }
    if (msg == win32::WM_DESTROY) { win32::PostQuitMessage(0); return 0; }
    return ui::DefWindowProc(hwnd, msg, wParam, lParam);
}

void Control(LABUI &lab, const char *pszClass, const char *psz, int id, int x, int y, int dx, int dy, DWORD style = 0) {
    HWND hwnd;
    hwnd = ui::CreateWindowEx(0, pszClass, psz, win32::WS_CHILD | win32::WS_VISIBLE | style,
        x, y, dx, dy, lab.hwnd, reinterpret_cast<HMENU>(static_cast<std::intptr_t>(id)), lab.app.lpui->hInst, nullptr);
    ui::SendMessage(hwnd, win32::WM_SETFONT, reinterpret_cast<WPARAM>(lab.app.lpui->rghfontArial10[0]), 0);
    if (style & win32::WS_TABSTOP) lab.rghwndTab.push_back(hwnd);
}

bool FTab(LABUI &lab, const win32::MSG &msg) {
    int i, di, c;
    HWND hwnd;
    if (msg.message != win32::WM_KEYDOWN || msg.wParam != win32::VK_TAB) return false;
    if (msg.hwnd != lab.hwnd && !win32::IsChild(lab.hwnd, msg.hwnd)) return false;
    if (ui::SendMessage(msg.hwnd, win32::WM_GETDLGCODE, msg.wParam, reinterpret_cast<LPARAM>(&msg)) &
        (win32::DLGC_WANTALLKEYS | win32::DLGC_WANTTAB)) return false;
    hwnd = win32::GetFocus();
    c = static_cast<int>(lab.rghwndTab.size());
    i = static_cast<int>(std::find(lab.rghwndTab.begin(), lab.rghwndTab.end(), hwnd) - lab.rghwndTab.begin());
    di = (win32::GetKeyState(win32::VK_SHIFT) & 0x8000) ? -1 : 1;
    if (i == c) i = di == 1 ? c - 1 : 0;
    for (int j = 0; j < c; j++) {
        i = (i + di + c) % c;
        hwnd = lab.rghwndTab[i];
        if (win32::IsWindowEnabled(hwnd) && win32::IsWindowVisible(hwnd)) {
            ui::SetFocus(hwnd);
            return true;
        }
    }
    return false;
}
void Label(LABUI &lab, const char *psz, int x, int y, int dx = 280) { Control(lab, "STATIC", psz, 0, x, y, dx, 22); }
void Button(LABUI &lab, const char *psz, int id, int x, int y, int dx = 100) { Control(lab, "BUTTON", psz, id, x, y, dx, 28, win32::WS_TABSTOP); }
void Edit(LABUI &lab, const char *psz, int id, int x, int y, int dx) { Control(lab, "EDIT", psz, id, x, y, dx, 25, win32::WS_TABSTOP | win32::WS_BORDER | win32::ES_AUTOHSCROLL); }
void Combo(LABUI &lab, int id, int x, int y, int dx) { Control(lab, "COMBOBOX", "", id, x, y, dx, 240, win32::WS_TABSTOP | win32::WS_VSCROLL | win32::CBS_DROPDOWNLIST); }

void CreateControls(LABUI &lab) {
    lab.fLoading = true;
    Label(lab, "Battle", 16, 18, 48); Edit(lab, lab.experiment.szName.c_str(), idSetupName, 65, 14, 245);
    Button(lab, "Save battle", idSaveSetup, 322, 13, 112); Button(lab, "New", idNewSetup, 442, 13, 65);
    Label(lab, "Library", 540, 18, 60); Combo(lab, idSavedSetup, 604, 14, 390); Button(lab, "Open battle", idOpenSetup, 1006, 13, 104); Button(lab, "Delete", idDeleteSetup, 1120, 13, 62);
    Label(lab, "PLAYERS", 16, 63, 220);
    Control(lab, "LISTBOX", "", idSide, 16, 90, 224, 125, win32::WS_BORDER | win32::WS_TABSTOP | win32::WS_VSCROLL | win32::LBS_NOTIFY);
    Button(lab, "+ Player", idAddPlayer, 16, 224, 106); Button(lab, "Remove", idRemovePlayer, 132, 224, 108);
    Label(lab, "Player name", 16, 268, 220); Edit(lab, "", idPlayerName, 16, 292, 224);
    Label(lab, "Team", 16, 332, 48); Combo(lab, idTeam, 68, 328, 172);
    AddText(lab, idTeam, "Independent"); for (int i = 1; i <= 16; i++) AddText(lab, idTeam, "Team " + std::to_string(i));
    Label(lab, "Race preset", 16, 370, 220); Combo(lab, idRace, 16, 394, 224);
    for (int i = 0; i < 6; i++) {
        std::array<char, 100> sz{}; TextIO().pfnCchGetString(lab.app, static_cast<StringId>(idsHumanoid + i), sz); AddText(lab, idRace, sz.data());
    }
    Label(lab, "Technology (0–26)", 16, 434, 224);
    const char *names[] = {"Energy", "Weapons", "Propulsion", "Construction", "Electronics", "Biotech"};
    for (int i = 0; i < 6; i++) {
        const int x = 16 + (i % 2) * 116, y = 462 + (i / 2) * 53;
        Label(lab, names[i], x, y, 112); Edit(lab, "10", idTech + i, x, y + 21, 104);
    }
    Label(lab, "Budget (0 = unlimited)", 16, 630, 224); Edit(lab, "0", idBudget, 16, 655, 224);
    Button(lab, "Apply settings", idApply, 16, 695, 224);
    Control(lab, "STATIC", "Same team = allies.\nIndependent players fight each other.", 0, 16, 739, 224, 40);

    Control(lab, "STATIC", "", idFleetTitle, 260, 63, 420, 25);
    Button(lab, "Generate…", idGenerate, 696, 60, 116);
    Control(lab, "STATIC", "", idCosts, 260, 92, 558, 24);
    for (int i = 0; i < 16; i++) Control(lab, "StarsFleetCell", "", idCell + i, 260 + (i % 4) * 140, 126 + (i / 4) * 120, 132, 112, win32::WS_TABSTOP);
    Button(lab, "+ Add ships", idAddMenu, 260, 612, 166); Button(lab, "Duplicate", idCopy, 436, 612, 166); Button(lab, "Remove", idDelete, 612, 612, 200);
    Label(lab, "DESIGN LIBRARY", 260, 659, 558); Combo(lab, idLibraryDesign, 260, 686, 250);
    Button(lab, "Add copy", idUseDesign, 520, 685, 88); Button(lab, "Save design", idSaveDesign, 618, 685, 98); Button(lab, "Delete", idDeleteLibrary, 726, 685, 86);
    Label(lab, "Seed", 260, 743, 42); Edit(lab, "12345", idSeed, 306, 738, 115);
    Button(lab, "Run battle", idRun, 436, 736, 80); Button(lab, "Batch…", idBatch, 522, 736, 80); Button(lab, "Replay last battle", idReplay, 612, 736, 150); Button(lab, "Compare…", idCompare, 770, 736, 92);
    ui::EnableWindow(Hctl(lab, idReplay), false);

    Label(lab, "SELECTED SHIP GROUP", 840, 63, 224); Button(lab, "Decisions…", idTrace, 1080, 60, 102);
    Control(lab, "StarsFleetCell", "", idPreview, 840, 93, 132, 112);
    Control(lab, "STATIC", "", idSummary, 984, 99, 198, 104);
    Label(lab, "Design name", 840, 220, 250); Label(lab, "Ships", 1110, 220, 70);
    Edit(lab, "", idName, 840, 244, 256); Edit(lab, "10", idCount, 1110, 244, 72);
    Button(lab, "Edit in ship designer…", idEditDesign, 840, 283, 342);
    Label(lab, "Slots — installed / capacity", 840, 326, 342);
    Control(lab, "LISTBOX", "", idSlots, 840, 351, 342, 100, win32::WS_BORDER | win32::WS_TABSTOP | win32::WS_VSCROLL | win32::LBS_NOTIFY);
    Combo(lab, idPart, 840, 463, 256); Edit(lab, "1", idQuantity, 1110, 463, 72);
    Button(lab, "Install", idInstall, 840, 501, 166); Button(lab, "Clear slot", idClear, 1016, 501, 166);
    Button(lab, "Fleet program…", idFleetProgram, 840, 535, 166); Button(lab, "Design program…", idDesignProgram, 1016, 535, 166); Combo(lab, idTactic, 840, 568, 342);
    for (const auto *sz : {"Disengage", "Disengage if challenged", "Minimize damage to self", "Maximize net damage", "Maximize damage ratio", "Maximize damage"}) AddText(lab, idTactic, sz);
    Label(lab, "Primary / secondary target", 840, 607, 342);
    Combo(lab, idPrimary, 840, 631, 166); Combo(lab, idSecondary, 1016, 631, 166);
    for (const auto *sz : {"None", "Any", "Starbase", "Armed ships", "Bombers/freighters", "Unarmed ships", "Fuel transports", "Freighters"}) { AddText(lab, idPrimary, sz); AddText(lab, idSecondary, sz); }
    Control(lab, "LISTBOX", "", idResults, 840, 677, 342, 89, win32::WS_BORDER | win32::WS_VSCROLL | win32::WS_TABSTOP);
    Text(lab, idResults, "Run a battle to compare survivors.");
    Control(lab, "STATIC", "", idStatus, 16, 790, 1166, 45);
    RefreshLibrary(lab); RefreshSide(lab); lab.fLoading = false; lab.fDirty = false;
    if (!lab.szLibraryError.empty()) Text(lab, idStatus, lab.szLibraryError + " Library writes disabled.");
}

#ifdef STARS_TEST_BATTLELAB
bool fReplayChecked = false;
void CaptureLab(HWND hwnd, const char *pszVariable) {
    const char *pszPath = std::getenv(pszVariable);
    win32::MSG msg{};
    for (int i = 0; i < 500 && ui::PeekMessage(&msg, nullptr, 0, 0, win32::PM_REMOVE); i++) {
        ui::DispatchMessage(&msg);
    }
    ui::UpdateWindow(hwnd);
    CompatFlushPresent();
    FCompatPresent(hwnd);
    if (pszPath && hwnd->lpComposite) SDL_SaveBMP(hwnd->lpComposite.get(), pszPath);
}

void ReplayTimer(HWND hwnd, UINT, UINT_PTR id, DWORD) {
    auto &lab = *lpLab;
    HWND hwndVCR = lab.app.lpui->hwndVCRDlg;
    if (!hwndVCR) return;
    win32::KillTimer(hwnd, id);
    lab.app.lpui->viSpeedVCR = 4;
    ui::SendMessage(hwndVCR, win32::WM_COMMAND, IDC_VCR_FWD_ALL, 0);
    fReplayChecked = true;
    const auto data = BtlDataGet(lab.app, 0);
    if (!data) fReplayChecked = false;
    else for (int i = 0; i < data->ctok(); i++) {
        const auto &tok = lab.app.state.vrgtok[i];
        // The VCR displays the current event before committing its kills to TOK.
        if (GetVCRStats(lab.app, static_cast<std::int16_t>(i)).csh != lab.result.rgcSurvived[tok.iplr][tok.ishdef]) fReplayChecked = false;
    }
    ui::SendMessage(hwndVCR, win32::WM_COMMAND, IDC_VCR_REW_ALL, 0);
    auto *inspector = reinterpret_cast<const VcrInspector *>(win32::GetWindowLongPtrA(hwndVCR, win32::GWLP_USERDATA));
    fReplayChecked = fReplayChecked && inspector && win32::GetDlgItem(hwndVCR, idReplayExplanation);
    if (inspector) {
        auto &view = *static_cast<LabReplayInspector *>(inspector->lpContext);
        const auto check = [&] {
            for (std::size_t i = 0; i < view.groups.size(); i++) {
                DlgSend(hwndVCR, idReplayGroup, win32::CB_SETCURSEL, i + 1);
                ui::SendMessage(hwndVCR, win32::WM_COMMAND, win32::MAKEWPARAM(idReplayGroup, win32::CBN_SELCHANGE), 0);
                int expected = -1;
                for (const auto &d : lab.result.rgDecision) if (d.iplr == view.groups[i].first && d.ishdef == view.groups[i].second && d.iRound == lab.app.lpui->viRound + 1 && d.iRule >= 0) {
                    const auto &side = lab.result.experiment.rgSide[d.iplr]; const auto &ship = side.rgDesign[d.ishdef];
                    expected = d.iRule + static_cast<int>((ship.program ? *ship.program : side.program).rgState.size());
                }
                fReplayChecked = fReplayChecked && DlgSend(hwndVCR, idReplayRules, win32::LB_GETCURSEL) == expected;
            }
        };
        check();
        for (int i = 0; i < 4; i++) { ui::SendMessage(hwndVCR, win32::WM_COMMAND, IDC_VCR_FWD, 0); check(); }
        ui::SendMessage(hwndVCR, win32::WM_COMMAND, IDC_VCR_FWD_ALL, 0); check();
        ui::SendMessage(hwndVCR, win32::WM_COMMAND, IDC_VCR_REW_ALL, 0); check();
        DlgSend(hwndVCR, idReplayGroup, win32::CB_SETCURSEL, 1);
        ui::SendMessage(hwndVCR, win32::WM_COMMAND, win32::MAKEWPARAM(idReplayGroup, win32::CBN_SELCHANGE), 0);
        if (!lab.result.rgDecision.empty()) {
            const auto &first = lab.result.rgDecision.front();
            const auto group = std::ranges::find(view.groups, std::pair<int, int>{first.iplr, first.ishdef});
            if (group != view.groups.end()) {
                DlgSend(hwndVCR, idReplayGroup, win32::CB_SETCURSEL, group - view.groups.begin() + 1);
                ui::SendMessage(hwndVCR, win32::WM_COMMAND, win32::MAKEWPARAM(idReplayGroup, win32::CBN_SELCHANGE), 0);
                CaptureLab(hwndVCR, "STARS_LAB_PROGRAM_REPLAY_BMP");
            }
        }
    }
    CaptureLab(hwndVCR, "STARS_LAB_REPLAY_BMP");
    ui::SendMessage(hwndVCR, win32::WM_COMMAND, IDOK, 0);
}

int mdDesignerTest = 0;
int iDesignerStep = 0;
bool fDesignerChecked = false;
std::string szDesignerAlert;
bool fDragPreview = false, fScrollPaint = false;
bool fDragOverList = false;
std::atomic<int> iDragStage{0};
std::atomic<bool> fDragCaptured{false};
bool fDesignerFrame = false, fFirstScrollPaint = false;
bool fDesignerListFocus = false;
std::jthread dragInput;

bool DesignerScrollbar(HWND hwnd);

bool DesignerDragPixels(HWND hwnd, int xFirst) {
    int cColored = 0;
    Uint8 r, g, b, a;
    if (!hwnd->lpComposite) return false;
    for (int y = 190; y < 250; y++) for (int x = xFirst; x < xFirst + 60; x++) {
        if (SDL_ReadSurfacePixel(hwnd->lpComposite.get(), x * hwnd->iCanvasScale, y * hwnd->iCanvasScale, &r, &g, &b, &a) &&
            r > 100 && g > 80 && b < 80) cColored++;
    }
    return cColored > 15;
}

bool DesignerPresent(SDL_Renderer *renderer) {
    HWND hwnd = lpLab->app.lpui->hwndSlotDlg;
    if (hwnd && hwnd->lpRenderer.get() == renderer && hwnd->lpComposite && !fDesignerFrame) {
        fDesignerFrame = true;
        fFirstScrollPaint = DesignerScrollbar(hwnd);
        if (const char *psz = std::getenv("STARS_LAB_FIRST_DESIGNER_BMP")) SDL_SaveBMP(hwnd->lpComposite.get(), psz);
    }
    if (hwnd && win32::GetCapture() == hwnd && hwnd->lpComposite) {
        fDragCaptured.store(true);
        const bool fOverList = iDragStage.load() == 0;
        const int xFirst = fOverList ? 110 : 300;
        if (DesignerDragPixels(hwnd, xFirst)) {
            if (fOverList) { fDragOverList = true; iDragStage.store(1); }
            else { fDragPreview = true; iDragStage.store(2); }
        }
    }
    return SDL_RenderPresent(renderer);
}

bool DesignerScrollbar(HWND hwnd) {
    HWND list = win32::GetDlgItem(hwnd, IDC_DESIGNER_COMPONENT_LIST);
    HWND bar = list->rghwndScroll[win32::SB_VERT];
    RECT rc{};
    POINT pt{};
    Uint8 r, g, b, a;
    int cLight = 0, cTotal = 0;
    if (!bar || !hwnd->lpComposite) return false;
    win32::GetClientRect(bar, &rc);
    pt = {rc.right / 2, 0};
    win32::ClientToScreen(bar, &pt);
    win32::ScreenToClient(hwnd, &pt);
    for (int y = 20; y < rc.bottom - 20; y++) {
        cTotal++;
        if (SDL_ReadSurfacePixel(hwnd->lpComposite.get(), pt.x * hwnd->iCanvasScale, (pt.y + y) * hwnd->iCanvasScale, &r, &g, &b, &a) &&
            r > 80 && g > 80 && b > 80) cLight++;
    }
    std::fprintf(stderr, "Designer scrollbar: %d/%d light track pixels\n", cLight, cTotal);
    return cTotal != 0 && cLight * 2 > cTotal;
}
bool PushDesignerEngine(APPSESSION &app, HWND hwndDesigner) {
    HWND hwndList = win32::GetDlgItem(hwndDesigner, IDC_DESIGNER_COMPONENT_LIST);
    POINT ptStart{32, 34}, ptEnd{};
    RECT rcItem{};
    SDL_Event event{};
    std::array<char, 256> sz{};
    const auto &rc = app.lpui->vrgrcSlot[0];
    const auto c = ui::SendMessage(hwndList, win32::LB_GETCOUNT, 0, 0);
    for (int i = 0; i < c; i++) {
        ui::SendMessage(hwndList, win32::LB_GETTEXT, i, reinterpret_cast<LPARAM>(sz.data()));
        if (sz[0] != 'A' || i == 0) continue;
        ui::SendMessage(hwndList, win32::LB_SETTOPINDEX, i, 0);
        // Keep the chosen engine fully visible below a clipped preceding row.
        // Its drag origin must use the real item rectangle, not y / 66.
        ui::SendMessage(hwndList, win32::WM_MOUSEWHEEL, win32::MAKEWPARAM(0, 15), 0);
        if (ui::SendMessage(hwndList, win32::LB_GETITEMRECT, i, reinterpret_cast<LPARAM>(&rcItem)) != 1 || rcItem.top != 6) return false;
        ptStart.y = rcItem.top + 32;
        ptEnd = {(rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2};
        win32::ClientToScreen(hwndList, &ptStart);
        win32::ScreenToClient(hwndDesigner, &ptStart);
        event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.windowID = hwndDesigner->id;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = true;
        event.button.x = static_cast<float>(ptStart.x);
        event.button.y = static_cast<float>(ptStart.y);
        if (!SDL_PushEvent(&event)) return false;
        const auto idWindow = hwndDesigner->id;
        dragInput = std::jthread([idWindow, ptEnd] {
            auto WaitForStage = [](int iStage) {
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
                while (iDragStage.load() < iStage && std::chrono::steady_clock::now() < deadline)
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
            };
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
            while (!fDragCaptured.load() && std::chrono::steady_clock::now() < deadline)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            SDL_Event move{};
            move.type = SDL_EVENT_MOUSE_MOTION;
            move.motion.windowID = idWindow;
            move.motion.state = SDL_BUTTON_LMASK;
            move.motion.x = 140;
            move.motion.y = 220;
            SDL_PushEvent(&move);
            WaitForStage(1);
            iDragStage.store(1);
            move.motion.x = 330;
            SDL_PushEvent(&move);
            WaitForStage(2);
            move.motion.x = static_cast<float>(ptEnd.x);
            move.motion.y = static_cast<float>(ptEnd.y);
            SDL_PushEvent(&move);
            SDL_Event up{};
            up.type = SDL_EVENT_MOUSE_BUTTON_UP;
            up.button.windowID = idWindow;
            up.button.button = SDL_BUTTON_LEFT;
            up.button.x = static_cast<float>(ptEnd.x);
            up.button.y = static_cast<float>(ptEnd.y);
            SDL_PushEvent(&up);
        });
        return true;
    }
    return false;
}

bool DesignerPartPopup(APPSESSION &app, HWND hwndDesigner) {
    HWND list = win32::GetDlgItem(hwndDesigner, IDC_DESIGNER_COMPONENT_LIST);
    std::array<char, 256> text{};
    RECT row{}, client{};
    const int count = static_cast<int>(ui::SendMessage(list, win32::LB_GETCOUNT, 0, 0));
    if (count < 3) { std::fprintf(stderr, "Part popup: only %d rows\n", count); return false; }
    ui::SendMessage(list, win32::LB_SETTOPINDEX, 1, 0);
    ui::SendMessage(list, win32::WM_MOUSEWHEEL, win32::MAKEWPARAM(0, static_cast<WORD>(-15)), 0);
    // Exercise both the icon and the label, on a clipped row and the next row.
    for (int item : {1, 2}) for (int x : {32, 120}) {
        if (ui::SendMessage(list, win32::LB_GETITEMRECT, item, reinterpret_cast<LPARAM>(&row)) != 1) return false;
        ui::SendMessage(list, win32::LB_GETTEXT, item, reinterpret_cast<LPARAM>(text.data()));
        ui::SendMessage(list, win32::WM_RBUTTONDOWN, win32::MK_RBUTTON, win32::MAKELPARAM(x, std::max(4, row.top + 12)));
        const auto popup = app.lpui->hwndPopup;
        const auto &part = app.lpui->GlobalPD.part;
        const bool correct = popup && app.lpui->GlobalPD.grPopup == grPopupComponent && part.pcom() &&
            part.hs.grhst == (1 << (text[0] - 'A')) && part.hs.iItem == text[1] - 'A' && part.hs.cItem == 1 &&
            part.pcom().szName() == std::string_view(text.data() + 4);
        if (popup) {
            CaptureLab(popup, "STARS_LAB_PART_BMP");
            ui::SendMessage(popup, win32::WM_RBUTTONUP, 0, 0);
        }
        if (!correct || app.lpui->hwndPopup || win32::GetCapture()) {
            std::fprintf(stderr, "Part popup: item %d, x %d, row top %d, opened %d, correct %d, captured %d\n", item, x, row.top, popup != nullptr, correct, win32::GetCapture() != nullptr);
            return false;
        }
    }
    win32::GetClientRect(list, &client);
    ui::SendMessage(list, win32::WM_RBUTTONDOWN, win32::MK_RBUTTON, win32::MAKELPARAM(-1, -1));
    if (app.lpui->hwndPopup) return false;
    ui::SendMessage(list, win32::LB_SETTOPINDEX, count - 1, 0);
    ui::SendMessage(list, win32::LB_GETITEMRECT, count - 1, reinterpret_cast<LPARAM>(&row));
    if (row.bottom < client.bottom - 2) {
        ui::SendMessage(list, win32::WM_RBUTTONDOWN, win32::MK_RBUTTON, win32::MAKELPARAM(120, row.bottom + 1));
        if (app.lpui->hwndPopup) return false;
    }
    return true;
}

void DesignerTimer(HWND hwnd, UINT, UINT_PTR id, DWORD) {
    HWND hwndDesigner = lpLab->app.lpui->hwndSlotDlg;
    if (!hwndDesigner) return;
    APPSESSION &app = *static_cast<APPSESSION *>(hwndDesigner->lpvCallbackContext);
    COMPATCALLBACKCONTEXTSCOPE context(&app);
    if (iDesignerStep == 0) {
        fScrollPaint = DesignerScrollbar(hwndDesigner);
        fDesignerListFocus = win32::GetFocus() == win32::GetDlgItem(hwndDesigner, IDC_DESIGNER_COMPONENT_LIST);
    }
    if (mdDesignerTest == 1 && iDesignerStep++ == 0) {
        fDesignerChecked = PushDesignerEngine(app, hwndDesigner);
        return;
    }
    win32::KillTimer(hwnd, id);
    fDesignerChecked = app.state.rglpshdef[0] != lpLab->result.rgshdef[0].data() && app.lpui->mdBuild == mdBuildEdit &&
        ui::SendMessage(win32::GetDlgItem(hwndDesigner, IDC_DESIGNER_COMPONENT_LIST), win32::LB_GETCOUNT, 0, 0) > 0;
    if (mdDesignerTest == 6) {
        fDesignerChecked = fDesignerChecked && DesignerPartPopup(app, hwndDesigner);
        if (app.lpui->hwndPopup) ui::SendMessage(app.lpui->hwndPopup, win32::WM_RBUTTONUP, 0, 0);
        ui::SendMessage(hwndDesigner, win32::WM_COMMAND, IDCANCEL, 0);
        return;
    }
    if (mdDesignerTest == 4 || mdDesignerTest == 5) {
        ALERTIO io;
        io.pfnAlertSz = [](APPSESSION &, std::string_view sz, std::int16_t) -> std::int16_t {
            szDesignerAlert = sz;
            return 1;
        };
        ALERTIOSCOPE scope(io);
        szDesignerAlert.clear();
        if (mdDesignerTest == 5) app.state.shdefBuild.hul.rghs[0] = {hstEngine, iengineGalaxyScoop, 1};
        ui::SendMessage(hwndDesigner, win32::WM_COMMAND, IDOK, 0);
        fDesignerChecked = fDesignerChecked && win32::IsWindow(hwndDesigner) && app.lpui->mdBuild == mdBuildEdit &&
            szDesignerAlert.find(mdDesignerTest == 4 ? "engine" : "unavailable") != std::string::npos;
        ui::SendMessage(hwndDesigner, win32::WM_COMMAND, IDCANCEL, 0);
        return;
    }
    if (mdDesignerTest == 1 && app.state.shdefBuild.hul.rghs[0].cItem != LphuldefFromId(app.state.shdefBuild.hul.ihuldef)->hul.rghs[0].cItem) {
        fDesignerChecked = false;
        ui::SendMessage(hwndDesigner, win32::WM_COMMAND, IDCANCEL, 0);
        return;
    }
    app.state.shdefBuild.hul.ibmp = (app.state.shdefBuild.hul.ibmp & ~3) | 1;
    ui::SetWindowText(win32::GetDlgItem(hwndDesigner, IDC_EDITNAME), mdDesignerTest == 1 ? "Lab ship" : "Edited ship");
    if (mdDesignerTest == 1) {
        CaptureLab(hwndDesigner, "STARS_LAB_DESIGNER_BMP");
        if (win32::GetCapture() || DesignerDragPixels(hwndDesigner, 110) || DesignerDragPixels(hwndDesigner, 300)) fDesignerChecked = false;
    }
    if (mdDesignerTest == 3) ui::SendMessage(hwndDesigner, win32::WM_CLOSE, 0, 0);
    else ui::SendMessage(hwndDesigner, win32::WM_COMMAND, mdDesignerTest == 0 ? IDCANCEL : IDOK, 0);
}

bool TestDesigner(LABUI &lab, int id, int md, bool fRetina = false) {
    const auto *lpshdef = lab.app.state.rglpshdef[0];
    const auto *lphb = lab.app.state.rglphb[htLog];
    COMPATRENDERIO io;
    COMPATINPUTIO input;
    io.pfnRenderPresent = DesignerPresent;
    if (fRetina) {
        input.pfnGetCurrentVideoDriver = []() -> const char * { return "cocoa"; };
        io.pfnGetWindowSizeInPixels = [](SDL_Window *window, int *cx, int *cy) {
            if (!SDL_GetWindowSize(window, cx, cy)) return false;
            *cx *= 2; *cy *= 2;
            return true;
        };
    }
    COMPATRENDERIOSCOPE rendering(io);
    COMPATINPUTIOSCOPE inputScope(input);
    fDragPreview = false;
    fDragOverList = false;
    iDragStage.store(0);
    fDragCaptured.store(false);
    fScrollPaint = false;
    fDesignerFrame = fFirstScrollPaint = false;
    fDesignerListFocus = false;
    mdDesignerTest = md;
    iDesignerStep = 0;
    fDesignerChecked = false;
    if (!win32::SetTimer(lab.hwnd, 5402, 30, DesignerTimer)) return false;
    Command(lab, id, 0);
    if (dragInput.joinable()) dragInput.join();
    if (md == 1) std::fprintf(stderr, "Designer drag preview: over list %s, over hull area %s\n",
        fDragOverList ? "visible" : "missing", fDragPreview ? "visible" : "missing");
    return fDesignerListFocus && fFirstScrollPaint && fScrollPaint && (md != 1 || (fDragOverList && fDragPreview)) && fDesignerChecked && &AppCompatCallbackContext() == &lab.app &&
        !lab.app.lpui->hwndSlotDlg && !lab.app.lpui->lpshdefBuild && win32::IsWindowEnabled(lab.hwnd) &&
        lab.app.state.rglpshdef[0] == lpshdef && lab.app.state.rglphb[htLog] == lphb;
}

bool SmokeFailure(std::source_location at = std::source_location::current()) {
    std::fprintf(stderr, "Workbench smoke check failed at line %u\n", at.line());
    return false;
}

int mdGeneratorTest = 0;
bool fGeneratorChecked = false;
void GeneratorTimer(HWND hwnd, UINT, UINT_PTR id, DWORD) {
    auto &lab = *lpLab;
    const auto dialog = lab.hwndGenerator;
    if (!dialog) return;
    win32::KillTimer(hwnd, id);
    RECT rcOwner{}, rcDialog{};
    const bool fCentered = win32::GetWindowRect(lab.hwnd, &rcOwner) && win32::GetWindowRect(dialog, &rcDialog) &&
        std::abs((rcOwner.left + rcOwner.right) - (rcDialog.left + rcDialog.right)) <= 1 &&
        std::abs((rcOwner.top + rcOwner.bottom) - (rcDialog.top + rcDialog.bottom)) <= 1;
    auto &gen = *reinterpret_cast<LABGENUI *>(win32::GetWindowLongPtrA(dialog, win32::GWLP_USERDATA));
    if (mdGeneratorTest == 2) {
        fGeneratorChecked = !gen.result.szError.empty() && !win32::IsWindowEnabled(win32::GetDlgItem(dialog, IDOK));
        ui::SendMessage(dialog, win32::WM_COMMAND, IDOK, 0);
        fGeneratorChecked = fGeneratorChecked && win32::IsWindow(dialog);
    } else {
        ui::SendMessage(win32::GetDlgItem(dialog, IDC_LAB_GEN_STYLE), win32::CB_SETCURSEL, static_cast<int>(LABFLEETSTYLE::fast), 0);
        ui::SendMessage(win32::GetDlgItem(dialog, IDC_LAB_GEN_HULLS), win32::CB_SETCURSEL, static_cast<int>(LABHULLMIX::light), 0);
        ui::SendMessage(win32::GetDlgItem(dialog, IDC_LAB_GEN_SIZE), win32::CB_SETCURSEL, 0, 0);
        ui::SendMessage(win32::GetDlgItem(dialog, IDC_LAB_GEN_ECONOMY), win32::BM_SETCHECK, 1, 0);
        ui::SendMessage(dialog, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_LAB_GEN_STYLE, win32::CBN_SELCHANGE), 0);
        const auto seed = gen.options.dwSeed;
        ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_GEN_VARIATION, 0);
        fGeneratorChecked = gen.options.dwSeed == seed + 1 && gen.result.szError.empty() &&
            gen.result.cShips > 0 && gen.result.cShips <= 10 && gen.options.fEconomy &&
            win32::IsWindowEnabled(win32::GetDlgItem(dialog, IDOK)) &&
            ui::SendMessage(win32::GetDlgItem(dialog, IDC_LAB_GEN_LIST), win32::LB_GETCOUNT, 0, 0) == static_cast<LRESULT>(gen.result.rgDesign.size());
        CaptureLab(dialog, "STARS_LAB_GENERATOR_BMP");
    }
    fGeneratorChecked = fGeneratorChecked && fCentered;
    ui::SendMessage(dialog, win32::WM_COMMAND, mdGeneratorTest == 1 ? IDOK : IDCANCEL, 0);
}
bool GeneratorSmokeTest(LABUI &lab) {
    RECT rcOwner{};
    if (!win32::GetWindowRect(lab.hwnd, &rcOwner)) return SmokeFailure();
    const auto experiment = lab.experiment;
    const auto replay = lab.result.rgbReplay;
    const int side = lab.iSide, design = lab.iDesign;
    const auto snapshot = [&] {
        auto library = lab.library; library.rgSetup = {lab.experiment}; std::string error;
        return JsonFromLabLibrary(library, error);
    };
    const auto before = snapshot();
    for (int mode : {0, 1, 2}) {
        mdGeneratorTest = mode; fGeneratorChecked = false;
        win32::SetWindowPos(lab.hwnd, nullptr, rcOwner.left + mode * 73, rcOwner.top + mode * 41,
            0, 0, win32::SWP_NOSIZE | win32::SWP_NOZORDER | win32::SWP_NOACTIVATE);
        if (mode == 2) { Text(lab, idBudget, "1"); if (!ApplySide(lab)) return SmokeFailure(); }
        const auto current = snapshot();
        if (!win32::SetTimer(lab.hwnd, 5403, 30, GeneratorTimer)) return SmokeFailure();
        Command(lab, idGenerate, 0);
        if (!fGeneratorChecked || lab.hwndGenerator || !win32::IsWindowEnabled(lab.hwnd) || lab.result.rgbReplay != replay) return SmokeFailure();
        if (mode != 1 && snapshot() != current) return SmokeFailure();
        if (mode == 1) {
            if (!lab.fDirty || !ValidateLabExperiment(lab.experiment).szError.empty() || snapshot() == before) return SmokeFailure();
            for (const auto &d : lab.experiment.rgSide[lab.iSide].rgDesign) if (LphuldefFromId(d.ihul)->hul.wtEmpty > 60) return SmokeFailure();
        }
    }
    win32::SetWindowPos(lab.hwnd, nullptr, rcOwner.left, rcOwner.top,
        0, 0, win32::SWP_NOSIZE | win32::SWP_NOZORDER | win32::SWP_NOACTIVATE);
    lab.experiment = experiment; lab.iSide = side; lab.iDesign = design; RefreshSide(lab);
    return snapshot() == before;
}

int mdProgramTest = 0;
bool fProgramChecked = false, fBatchChecked = false;
void ProgramTimer(HWND hwnd, UINT, UINT_PTR id, DWORD) {
    auto &lab = *lpLab;
    const auto dialog = lab.hwndTactics;
    if (!dialog) return;
    win32::KillTimer(hwnd, id);
    auto &editor = *reinterpret_cast<LABTACTICSUI *>(win32::GetWindowLongPtrA(dialog, win32::GWLP_USERDATA));
    if (editor.fInherit) { DlgSend(dialog, IDC_LAB_TACTICS_INHERIT, win32::BM_SETCHECK, 0); ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_TACTICS_INHERIT, 0); }
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_TACTICS_EXAMPLE, 0);
    const auto expected = editor.program;
    fProgramChecked = expected.rgRule.size() == 3;
    CaptureLab(dialog, "STARS_LAB_LADDER_BMP");
    for (int view : {1, 2}) {
        DlgSend(dialog, IDC_LAB_TACTICS_VIEW, win32::CB_SETCURSEL, view);
        ui::SendMessage(dialog, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_LAB_TACTICS_VIEW, win32::CBN_SELCHANGE), 0);
        fProgramChecked = fProgramChecked && editor.mdView == view && editor.program == expected;
        CaptureLab(dialog, view == 1 ? "STARS_LAB_BLOCKS_BMP" : "STARS_LAB_TEXT_BMP");
    }
    DlgText(dialog, IDC_LAB_TACTICS_TEXT, "when nonsense then destroy-everything");
    ui::SendMessage(dialog, win32::WM_COMMAND, IDOK, 0);
    fProgramChecked = fProgramChecked && win32::IsWindow(dialog) && editor.program == expected && DlgText(dialog, IDC_LAB_TACTICS_ERROR).find("Line 1") != std::string::npos;
    DlgSend(dialog, IDC_LAB_TACTICS_VIEW, win32::CB_SETCURSEL, 0);
    ui::SendMessage(dialog, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_LAB_TACTICS_VIEW, win32::CBN_SELCHANGE), 0);
    fProgramChecked = fProgramChecked && editor.mdView == 2 && DlgSend(dialog, IDC_LAB_TACTICS_VIEW, win32::CB_GETCURSEL) == 2;
    DlgText(dialog, IDC_LAB_TACTICS_TEXT, mdProgramTest == 2 ? "" : TextFromLabProgram(expected));
    DlgSend(dialog, IDC_LAB_TACTICS_VIEW, win32::CB_SETCURSEL, 0);
    ui::SendMessage(dialog, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_LAB_TACTICS_VIEW, win32::CBN_SELCHANGE), 0);
    fProgramChecked = fProgramChecked && editor.mdView == 0 && (mdProgramTest == 2 ? editor.program.rgRule.empty() : editor.program == expected);
    if (mdProgramTest == 3) { DlgSend(dialog, IDC_LAB_TACTICS_INHERIT, win32::BM_SETCHECK, 1); ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_TACTICS_INHERIT, 0); }
    ui::SendMessage(dialog, win32::WM_COMMAND, mdProgramTest == 0 ? IDCANCEL : IDOK, 0);
}
void BatchTimer(HWND hwnd, UINT, UINT_PTR id, DWORD) {
    auto &lab = *lpLab;
    const auto dialog = lab.hwndBatch;
    if (!dialog) return;
    win32::KillTimer(hwnd, id);
    auto &batch = *reinterpret_cast<LABBATCHUI *>(win32::GetWindowLongPtrA(dialog, win32::GWLP_USERDATA));
    DlgText(dialog, IDC_LAB_BATCH_COUNT, "0");
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_BATCH_RUN, 0);
    fBatchChecked = !batch.fRunning && batch.batch.rgTrial.empty();
    DlgText(dialog, IDC_LAB_BATCH_COUNT, "2"); DlgText(dialog, IDC_LAB_BATCH_STEP, "3");
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_BATCH_RUN, 0); win32::KillTimer(dialog, 1);
    ui::SendMessage(dialog, win32::WM_TIMER, 1, 0);
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_BATCH_STOP, 0);
    fBatchChecked = fBatchChecked && !batch.fRunning && batch.batch.rgTrial.size() == 1;
    const auto first = batch.batch.rgTrial.front();
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_BATCH_RUN, 0); win32::KillTimer(dialog, 1);
    ui::SendMessage(dialog, win32::WM_TIMER, 1, 0); ui::SendMessage(dialog, win32::WM_TIMER, 1, 0);
    fBatchChecked = fBatchChecked && !batch.fRunning && batch.batch.rgTrial.size() == 2 && batch.batch.rgTrial[0] == first &&
        batch.batch.rgTrial[1].dwSeed == first.dwSeed + 3 && DlgSend(dialog, IDC_LAB_BATCH_LIST, win32::LB_GETCOUNT) == 2;
    CaptureLab(dialog, "STARS_LAB_BATCH_BMP");
    fReplayChecked = false;
    win32::SetTimer(lab.hwnd, 5401, 30, ReplayTimer);
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_BATCH_REPLAY, 0);
    fBatchChecked = fBatchChecked && fReplayChecked && win32::IsWindowEnabled(dialog) && lab.app.lpui->hwndFrame == lab.hwnd;
    ui::SendMessage(dialog, win32::WM_COMMAND, IDCANCEL, 0);
}
bool ProgramSmokeTest(LABUI &lab) {
    const auto experiment = lab.experiment;
    const auto result = lab.result;
    const auto original = lab.experiment.rgSide[lab.iSide].program;
    for (int mode : {0, 1, 2, 3}) {
        mdProgramTest = mode; fProgramChecked = false;
        if (!win32::SetTimer(lab.hwnd, 5404, 30, ProgramTimer)) return SmokeFailure();
        Command(lab, mode < 2 ? idFleetProgram : idDesignProgram, 0);
        if (!fProgramChecked || lab.hwndTactics || !win32::IsWindowEnabled(lab.hwnd)) return SmokeFailure();
        if (mode == 0 && lab.experiment.rgSide[lab.iSide].program != original) return SmokeFailure();
        if (mode == 1 && lab.experiment.rgSide[lab.iSide].program.rgRule.size() != 3) return SmokeFailure();
        if (mode == 2 && (!Pdesign(lab)->program || !Pdesign(lab)->program->rgRule.empty())) return SmokeFailure();
        if (mode == 3 && Pdesign(lab)->program) return SmokeFailure();
    }
    Pdesign(lab)->program = lab.experiment.rgSide[lab.iSide].program;
    const auto designProgram = Pdesign(lab)->program;
    if (!TestDesigner(lab, idEditDesign, 2) || Pdesign(lab)->program != designProgram) return SmokeFailure();
    if (!win32::SetTimer(lab.hwnd, 5405, 30, BatchTimer)) return SmokeFailure();
    Command(lab, idBatch, 0);
    if (!fBatchChecked || lab.hwndBatch || !win32::IsWindowEnabled(lab.hwnd) || !lab.lastBatch || lab.lastBatch->rgTrial.size() != 2) return SmokeFailure();
    lab.experiment.rgSide[0].szName = "Changed after batch";
    if (lab.iSide == 0) Text(lab, idPlayerName, lab.experiment.rgSide[0].szName);
    if (!win32::SetTimer(lab.hwnd, 5406, 30, [](HWND hwnd, UINT, UINT_PTR id, DWORD) {
        auto &lab = *lpLab;
        if (!lab.hwndBatch) return;
        win32::KillTimer(hwnd, id);
        auto &batch = *reinterpret_cast<LABBATCHUI *>(win32::GetWindowLongPtrA(lab.hwndBatch, win32::GWLP_USERDATA));
        fBatchChecked = batch.batch.rgTrial == lab.lastBatch->rgTrial && DlgSend(lab.hwndBatch, IDC_LAB_BATCH_LIST, win32::LB_GETCOUNT) == 2 &&
            batch.batch.experiment.rgSide[0].szName != lab.experiment.rgSide[0].szName;
        ui::SendMessage(lab.hwndBatch, win32::WM_COMMAND, IDCANCEL, 0);
    })) return SmokeFailure();
    RunLabBatchDialog(lab);
    if (!fBatchChecked) return SmokeFailure();
    lab.lastBatch.reset();
    lab.experiment = experiment; lab.result = result; RefreshSide(lab);
    return true;
}

bool fGoalChecked = false;
void GoalProgramTimer(HWND hwnd, UINT, UINT_PTR id, DWORD) {
    auto &lab = *lpLab; const auto dialog = lab.hwndTactics;
    if (!dialog) return;
    win32::KillTimer(hwnd, id);
    auto &editor = *reinterpret_cast<LABTACTICSUI *>(win32::GetWindowLongPtrA(dialog, win32::GWLP_USERDATA));
    std::string error;
    const auto program = *LabProgramFromText("state approach\nstate engage\nin approach when enemy-in-range >= 1 and not ships-percent <= 50 then maximize-damage target armed fallback any goto engage\nin engage when state-rounds >= 2 then disengage target any fallback any\n", error);
    editor.program = program; RefreshLabProgram(dialog, editor, 0);
    fGoalChecked = true;
    for (int view : {1, 2, 0}) {
        DlgSend(dialog, IDC_LAB_TACTICS_VIEW, win32::CB_SETCURSEL, view);
        ui::SendMessage(dialog, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_LAB_TACTICS_VIEW, win32::CBN_SELCHANGE), 0);
        fGoalChecked = fGoalChecked && editor.program == program;
        if (view != 2) {
            ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_TACTICS_UPDATE, 0);
            fGoalChecked = fGoalChecked && editor.program == program;
        }
    }
    CaptureLab(dialog, "STARS_LAB_STATE_BMP");
    DlgText(dialog, IDC_LAB_PROGRAM_NAME, "Stateful tactics");
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_PROGRAM_SAVE, 0);
    DlgText(dialog, IDC_LAB_PROGRAM_NAME, "Independent copy");
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_PROGRAM_SAVE, 0);
    fGoalChecked = fGoalChecked && lab.library.rgProgram.size() == 2;
    DlgSend(dialog, IDC_LAB_PROGRAM_LIBRARY, win32::CB_SETCURSEL, 1);
    DlgText(dialog, IDC_LAB_PROGRAM_NAME, "Renamed copy");
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_PROGRAM_RENAME, 0);
    fGoalChecked = fGoalChecked && lab.library.rgProgram[1].szName == "Renamed copy";
    editor.program = {}; RefreshLabProgram(dialog, editor);
    DlgSend(dialog, IDC_LAB_PROGRAM_LIBRARY, win32::CB_SETCURSEL, 0);
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_PROGRAM_LOAD, 0);
    fGoalChecked = fGoalChecked && editor.program == program;
    DlgSend(dialog, IDC_LAB_PROGRAM_LIBRARY, win32::CB_SETCURSEL, 1);
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_PROGRAM_DELETE, 0);
    fGoalChecked = fGoalChecked && editor.program == program && lab.library.rgProgram.size() == 1;
    RefreshLabProgram(dialog, editor, 1);
    DlgText(dialog, IDC_LAB_TACTICS_VALUE, "invalid");
    ui::SendMessage(dialog, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_LAB_TACTICS_VALUE, win32::EN_CHANGE), 0);
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_TACTICS_UPDATE, 0);
    fGoalChecked = fGoalChecked && editor.program == program && !DlgText(dialog, IDC_LAB_TACTICS_ERROR).empty();
    DlgText(dialog, IDC_LAB_TACTICS_VALUE, "3");
    ui::SendMessage(dialog, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_LAB_TACTICS_VALUE, win32::EN_CHANGE), 0);
    ui::SendMessage(dialog, win32::WM_COMMAND, IDC_LAB_TACTICS_UPDATE, 0);
    fGoalChecked = fGoalChecked && editor.program.rgRule[1].condition.nValue == 3 && lab.library.rgProgram[0].program == program;
    ui::SendMessage(dialog, win32::WM_COMMAND, IDOK, 0);
}
void GoalComparisonTimer(HWND hwnd, UINT, UINT_PTR id, DWORD) {
    auto &lab = *lpLab; const auto dialog = lab.hwndComparison;
    if (!dialog) return;
    win32::KillTimer(hwnd, id);
    auto &ui = *reinterpret_cast<LabComparisonUI *>(win32::GetWindowLongPtrA(dialog, win32::GWLP_USERDATA));
    const auto command = [&](int id) { ui::SendMessage(dialog, win32::WM_COMMAND, id, 0); };
    DlgText(dialog, IDC_LAB_COMPARE_COUNT, "2"); DlgText(dialog, IDC_LAB_COMPARE_NAME, "Smoke comparison");
    command(IDC_LAB_COMPARE_RUN); win32::KillTimer(dialog, 1);
    if (!ui.comparison) { fGoalChecked = false; command(IDCANCEL); return; }
    ui::SendMessage(dialog, win32::WM_TIMER, 1, 0); command(IDC_LAB_COMPARE_STOP);
    fGoalChecked = fGoalChecked && ui.comparison->rgTrial[0].size() == 1 && ui.comparison->rgTrial[1].empty();
    command(IDC_LAB_COMPARE_SAVE);
    ui.comparison.reset(); command(IDC_LAB_COMPARE_LOAD);
    fGoalChecked = fGoalChecked && ui.comparison && ui.comparison->rgTrial[0].size() == 1;
    command(IDC_LAB_COMPARE_RESUME); win32::KillTimer(dialog, 1);
    for (int i = 0; i < 3; i++) ui::SendMessage(dialog, win32::WM_TIMER, 1, 0);
    fGoalChecked = fGoalChecked && !ui.fRunning && ui.comparison->rgTrial[0] == ui.comparison->rgTrial[1] && ui.comparison->rgTrial[1].size() == 2;
    command(IDC_LAB_COMPARE_SAVE); command(IDC_LAB_COMPARE_EXPORT);
    fGoalChecked = fGoalChecked && FNativePathInfo(lab.szLibraryPath + ".comparison.txt").has_value();
    RefreshComparison(dialog, ui); CaptureLab(dialog, "STARS_LAB_COMPARE_BMP");
    for (int replay : {IDC_LAB_COMPARE_REPLAY_A, IDC_LAB_COMPARE_REPLAY_B}) {
        fReplayChecked = false; win32::SetTimer(lab.hwnd, 5401, 30, ReplayTimer); command(replay);
        fGoalChecked = fGoalChecked && fReplayChecked && win32::IsWindowEnabled(dialog);
    }
    command(IDC_LAB_COMPARE_DELETE);
    fGoalChecked = fGoalChecked && lab.library.rgComparison.empty() && ui.comparison.has_value();
    command(IDCANCEL);
}
bool GoalSmokeTest(LABUI &lab) {
    const auto experiment = lab.experiment; const auto result = lab.result;
    win32::SetTimer(lab.hwnd, 5407, 30, GoalProgramTimer); EditLabProgram(lab, false);
    if (!fGoalChecked) return SmokeFailure();
    win32::SetTimer(lab.hwnd, 5408, 30, GoalComparisonTimer); RunLabComparisonDialog(lab);
    if (!fGoalChecked || !lab.lastComparison || lab.lastComparison->rgTrial[1].size() != 2) return SmokeFailure();
    lab.lastComparison.reset(); lab.experiment = experiment; lab.result = result; RefreshSide(lab);
    IRemoveNativePath(lab.szLibraryPath + ".comparison.txt", false);
    return true;
}

bool LibrarySmokeTest(LABUI &lab) {
    if (!lab.fLibraryAvailable || !lab.library.rgSetup.empty() || !lab.library.rgDesign.empty()) return SmokeFailure();
    Text(lab, idName, "Library destroyer");
    Command(lab, idSaveDesign, 0);
    if (lab.library.rgDesign.size() != 1 || lab.library.rgDesign[0].szName != "Library destroyer") return SmokeFailure();
    const auto count = lab.library.rgDesign[0].cShips;
    Command(lab, idAddPlayer, 0);
    if (lab.iSide != 2 || lab.experiment.rgSide.size() != 3 || Pdesign(lab)) return SmokeFailure();
    COMPATCHOICEIO choice;
    choice.pfnTrackPopupMenu = [](HMENU menu, UINT flags, int, int, int, HWND, const RECT *) -> BOOL {
        if (!(flags & win32::TPM_RETURNCMD) || win32::GetMenuItemCount(menu) != 2 || !win32::GetSubMenu(menu, 1)) return 0;
        return 5000;
    };
    {
        COMPATCHOICEIOSCOPE choices(choice);
        ui::SendMessage(Hctl(lab, idCell), win32::WM_LBUTTONUP, 0, 0);
    }
    if (!Pdesign(lab) || Pdesign(lab)->szName != "Library destroyer") return SmokeFailure();
    Text(lab, idCount, "3"); Text(lab, idPlayerName, "Third player"); Select(lab, idTeam, 2);
    Command(lab, idApply, 0);
    if (lab.library.rgDesign[0].cShips != count || Pdesign(lab)->cShips != 3) return SmokeFailure();
    // The plus button and empty cells share the same add menu.
    {
        COMPATCHOICEIOSCOPE choices(choice);
        Command(lab, idAddMenu, 0);
    }
    if (lab.experiment.rgSide[2].rgDesign.size() != 2) return SmokeFailure();
    ui::SendMessage(Hctl(lab, idCell), win32::WM_LBUTTONUP, 0, 0);
    if (lab.iDesign != 0 || Text(lab, idCount) != "3") return SmokeFailure();
    ui::SendMessage(Hctl(lab, idCell), win32::WM_KEYDOWN, win32::VK_RIGHT, 0);
    if (lab.iDesign != 1 || win32::GetFocus() != Hctl(lab, idCell + 1)) return SmokeFailure();
    for (int i = 0; i < 2; i++) {
        Select(lab, idSide, i); Command(lab, idSide, win32::LBN_SELCHANGE);
        Select(lab, idTeam, 1); Command(lab, idApply, 0);
    }
    Select(lab, idSide, 2); Command(lab, idSide, win32::LBN_SELCHANGE);
    Text(lab, idSetupName, "Allies and an opponent");
    if (!SaveSetup(lab) || lab.fDirty || lab.library.rgSetup.size() != 1 || !Run(lab) || lab.result.cPlayers != 3) return SmokeFailure();
    std::string error;
    const auto disk = ReadLabLibrary(lab.szLibraryPath, error);
    if (!disk || disk->rgSetup.size() != 1 || disk->rgSetup[0].rgSide.size() != 3 || disk->rgSetup[0].rgSide[2].iTeam != 2) return SmokeFailure();
    const auto replay = lab.result.rgbReplay;
    Command(lab, idNewSetup, 0);
    if (lab.experiment.rgSide.size() != 2 || lab.fDirty) return SmokeFailure();
    Command(lab, idOpenSetup, 0);
    if (lab.experiment.rgSide.size() != 3 || lab.fDirty || lab.result.rgbReplay != replay) return SmokeFailure();
    Select(lab, idSide, 2); Command(lab, idSide, win32::LBN_SELCHANGE);
    CaptureLab(lab.hwnd, "STARS_LAB_SCREEN_BMP");
    // Check actual rendered labels, not just the paint branch. Unsupported
    // DrawText flags used to suppress the name and count while showing the ship.
    int bright = 0;
    for (int y = 204; y < 234; y++) for (int x = 266; x < 386; x++) {
        Uint8 r, g, b, a;
        if (SDL_ReadSurfacePixel(lab.hwnd->lpComposite.get(), x * lab.hwnd->iCanvasScale, y * lab.hwnd->iCanvasScale, &r, &g, &b, &a) && r > 190 && g > 190 && b > 190) bright++;
    }
    if (bright < 40) return SmokeFailure();
    Command(lab, idRemovePlayer, 0);
    if (lab.experiment.rgSide.size() != 2 || lab.result.cPlayers != 3) return SmokeFailure();
    fReplayChecked = false;
    if (!win32::SetTimer(lab.hwnd, 5401, 30, ReplayTimer)) return SmokeFailure();
    Command(lab, idReplay, 0);
    if (!fReplayChecked) return SmokeFailure();
    Command(lab, idOpenSetup, 0);
    Text(lab, idName, "Unsaved name");
    choice.pfnMessageBoxA = [](HWND, LPCSTR, LPCSTR, UINT) -> int { return win32::IDCANCEL; };
    {
        COMPATCHOICEIOSCOPE choices(choice); lab.fSmoke = false;
        const bool leave = LeaveSetup(lab); lab.fSmoke = true;
        if (leave || !lab.fDirty) return SmokeFailure();
    }
    Command(lab, idOpenSetup, 0);
    Command(lab, idDeleteLibrary, 0);
    if (!lab.library.rgDesign.empty() || lab.experiment.rgSide[2].rgDesign.size() != 2) return SmokeFailure();
    Command(lab, idDeleteSetup, 0);
    if (!lab.library.rgSetup.empty() || lab.experiment.rgSide.size() != 3 || !lab.fDirty) return SmokeFailure();
    auto external = lab.library; external.rgSetup.push_back(DefaultLabExperiment());
    if (!FSaveLabLibrary(lab.szLibraryPath, external, error) || SaveSetup(lab)) return SmokeFailure();
    const auto preserved = ReadLabLibrary(lab.szLibraryPath, error);
    if (!preserved || preserved->rgSetup.size() != 1 || preserved->rgSetup[0].szName != "Untitled battle") return SmokeFailure();
    return true;
}

bool SmokeTest(LABUI &lab) {
    win32::MSG msg{};
    std::array<char, 32> szMovement{};
    const char *rgszMovement[] = {"--", "½", "¾", "1", "1¼", "1½", "1¾", "2", "2¼", "2½"};
    for (int i = 0; i < 10; i++) {
        if (CchSprintf(szMovement, "%d / %s", 5, lab.app.lpui->rgszSpeed[i]) < 0 ||
            std::string(szMovement.data()) != std::string("5 / ") + rgszMovement[i]) return SmokeFailure();
    }
    msg.hwnd = Hctl(lab, idSide);
    msg.message = win32::WM_KEYDOWN;
    msg.wParam = win32::VK_TAB;
    ui::SetFocus(msg.hwnd);
    if (!FTab(lab, msg) || win32::GetFocus() != Hctl(lab, idAddPlayer)) return SmokeFailure();
    if (!Run(lab)) return SmokeFailure();
    const auto rgbReplay = lab.result.rgbReplay;
    Text(lab, idCount, "0");
    if (Run(lab) || lab.result.rgbReplay != rgbReplay) return SmokeFailure();
    Text(lab, idCount, "12");
    Select(lab, idSide, 1);
    ui::SendMessage(lab.hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(idSide, win32::CBN_SELCHANGE), 0);
    if (lab.iSide != 1 || lab.experiment.rgSide[0].rgDesign[0].cShips != 12) return SmokeFailure();
    ui::SendMessage(lab.hwnd, win32::WM_COMMAND, idCopy, 0);
    if (lab.experiment.rgSide[1].rgDesign.size() != 2) return SmokeFailure();
    ui::SendMessage(lab.hwnd, win32::WM_COMMAND, idDelete, 0);
    if (lab.experiment.rgSide[1].rgDesign.size() != 1) return SmokeFailure();
    if (!TestDesigner(lab, idEditDesign, 6)) return SmokeFailure();
    if (!TestDesigner(lab, idAdd, 0) || lab.experiment.rgSide[1].rgDesign.size() != 1) return SmokeFailure();
    if (!TestDesigner(lab, idAdd, 0, true) || lab.experiment.rgSide[1].rgDesign.size() != 1) return SmokeFailure();
    if (!TestDesigner(lab, idAdd, 4) || lab.experiment.rgSide[1].rgDesign.size() != 1) return SmokeFailure();
    if (!TestDesigner(lab, idAdd, 1) || lab.experiment.rgSide[1].rgDesign.size() != 2) return SmokeFailure();
    if (Pdesign(lab)->szName != "Lab ship" || (Pdesign(lab)->ibmp & 3) != 1 || !ValidateLabExperiment(lab.experiment).szError.empty()) return SmokeFailure();
    if (!TestDesigner(lab, idAdd, 1, true) || lab.experiment.rgSide[1].rgDesign.size() != 3) return SmokeFailure();
    Command(lab, idDelete, 0);
    if (!TestDesigner(lab, idEditDesign, 5) || !ValidateLabExperiment(lab.experiment).szError.empty()) return SmokeFailure();
    if (!TestDesigner(lab, idEditDesign, 0) || Pdesign(lab)->szName != "Lab ship") return SmokeFailure();
    if (!TestDesigner(lab, idEditDesign, 3) || Pdesign(lab)->szName != "Lab ship") return SmokeFailure();
    if (!TestDesigner(lab, idEditDesign, 2) || Pdesign(lab)->szName != "Edited ship" || Pdesign(lab)->cShips != 10) return SmokeFailure();
    ui::SendMessage(lab.hwnd, win32::WM_COMMAND, idClear, 0);
    if (ValidateLabExperiment(lab.experiment).szError.empty()) return SmokeFailure();
    Text(lab, idQuantity, "1");
    ui::SendMessage(lab.hwnd, win32::WM_COMMAND, idInstall, 0);
    if (!ValidateLabExperiment(lab.experiment).szError.empty()) return SmokeFailure();
    ui::SendMessage(lab.hwnd, win32::WM_COMMAND, idClear, 0);
    if (ValidateLabExperiment(lab.experiment).szError.empty()) return SmokeFailure();
    ui::SendMessage(lab.hwnd, win32::WM_COMMAND, idDelete, 0);
    Text(lab, idBudget, "1");
    if (Run(lab) || lab.result.rgbReplay != rgbReplay) return SmokeFailure();
    Text(lab, idBudget, "0");
    if (!Run(lab)) return SmokeFailure();
    CaptureLab(lab.hwnd, "STARS_LAB_SCREEN_BMP");
    // The replay owns its designs even after the editor deletes one.
    ui::SendMessage(lab.hwnd, win32::WM_COMMAND, idDelete, 0);
    if (!lab.experiment.rgSide[1].rgDesign.empty()) return SmokeFailure();
    if (!win32::SetTimer(lab.hwnd, 5401, 30, ReplayTimer)) return SmokeFailure();
    Command(lab, idReplay, 0);
    if (!fReplayChecked) return SmokeFailure();
    // Opening and seeking a replay must not affect the next battle.
    const auto rgb = lab.result.rgbReplay;
    lab.experiment.rgSide[1].rgDesign = DefaultLabExperiment().rgSide[1].rgDesign;
    RefreshSide(lab);
    if (!TestDesigner(lab, idEditDesign, 0)) return SmokeFailure();
    if (!Run(lab) || lab.result.rgbReplay != rgb) return SmokeFailure();
    if (!GeneratorSmokeTest(lab) || !ProgramSmokeTest(lab) || !GoalSmokeTest(lab) || !LibrarySmokeTest(lab)) return SmokeFailure();
    std::puts("Workbench grid, multiplayer, library, designer, validation and VCR smoke checks passed");
    return true;
}
#endif
}

#ifdef STARS_TEST_UI_HARNESS
bool FStartUiHarness();
#endif

int main(int argc, char **argv) try {
    bool fSmoke = false;
#ifdef STARS_TEST_BATTLELAB
    fSmoke = argc == 2 && std::string_view(argv[1]) == "--smoke-test";
#endif
    WNDCLASSA wc{};
    win32::MSG msg{};
    int nResult = 0;
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE context(&app);
    StarsRecoveryScope recovery;
    if (argc == 2 && std::string_view(argv[1]) == "--version") { std::printf("Stars! Battle Lab %s\n", STARS_VERSION_DISPLAY); return 0; }
#ifdef STARS_TEST_UI_HARNESS
    if (argc == 2 && std::string_view(argv[1]) == "--ui-harness") {
        if (!FStartUiHarness()) return 2;
    } else
#endif
    if (argc > 1 && !fSmoke) { std::fputs("Usage: stars-battle-lab [--version]\n", stderr); return 2; }
    SDL_SetAppMetadata("Stars! Battle Lab", STARS_VERSION_STRING, "org.starsgame.BattleLab");
    app.lpui->hInst = win32::GetModuleHandleA(nullptr);
    if (!app.lpui->hInst || !FCreateStuff(app) || !FGetSystemColors(app)) return 1;
    LABUI lab{app};
    lab.fSmoke = fSmoke;
    InitLibrary(lab);
    lpLab = &lab;
    wc.lpfnWndProc = LabWndProc;
    wc.hInstance = app.lpui->hInst;
    wc.hbrBackground = reinterpret_cast<HBRUSH>(static_cast<std::intptr_t>(win32::COLOR_BTNFACE + 1));
    wc.lpszClassName = "StarsBattleLab";
    if (!win32::RegisterClassA(&wc)) return 1;
    wc.lpfnWndProc = CellProc; wc.lpszClassName = "StarsFleetCell"; wc.style = win32::CS_DBLCLKS;
    if (!win32::RegisterClassA(&wc)) return 1;
    // The workbench uses the game's component information popups without
    // creating its MDI frame, which normally registers this class.
    wc.lpfnWndProc = PopupWndProc; wc.lpszClassName = app.lpui->szPopup; wc.style = 0;
    wc.hbrBackground = static_cast<HBRUSH>(win32::GetStockObject(win32::WHITE_BRUSH));
    if (!win32::RegisterClassA(&wc)) return 1;
    lab.hwnd = ui::CreateWindowEx(0, "StarsBattleLab", "Stars! Battle Lab", win32::WS_OVERLAPPED | win32::WS_CAPTION | win32::WS_SYSMENU | win32::WS_MINIMIZEBOX,
        50, 50, 1210, 870, nullptr, nullptr, app.lpui->hInst, nullptr);
    app.lpui->hwndFrame = lab.hwnd;
    if (!lab.hwnd) return 1;
    {
        HDC hdc = win32::GetDC(lab.hwnd);
        FCreateFonts(app, hdc);
        win32::ReleaseDC(lab.hwnd, hdc);
    }
    CreateControls(lab);
    ui::ShowWindow(lab.hwnd, win32::SW_SHOW);
    if (fSmoke) {
#ifdef STARS_TEST_BATTLELAB
        if (!SmokeTest(lab)) nResult = 1;
#endif
        ui::DestroyWindow(lab.hwnd);
    } else {
        while (ui::GetMessage(&msg, nullptr, 0, 0)) {
            if (!FTab(lab, msg)) {
                win32::TranslateMessage(&msg);
                ui::DispatchMessage(&msg);
            }
        }
    }
    lab.libraryLock.reset();
    if (lab.fSmoke && !lab.szLibraryPath.empty()) {
        IRemoveNativePath(lab.szLibraryPath + ".lock", false);
        IRemoveNativePath(lab.szLibraryPath, false);
        IRemoveNativePath(lab.szLibraryPath.substr(0, lab.szLibraryPath.rfind('/')), true);
    }
    lpLab = nullptr;
    app.lpui->hwndFrame = nullptr;
    FreeStuff(app);
    StarsCompatProcessExit();
    SDL_Quit();
    return nResult;
} catch (...) {
    StarsCompatProcessExit();
    SDL_Quit();
    std::fputs("Battle Lab could not complete the operation.\n", stderr);
    return 1;
}
