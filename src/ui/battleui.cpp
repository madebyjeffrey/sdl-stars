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
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import stars.ui;
import stars.controls;
#include <algorithm>
#include <iterator>
import stars.core;
import stars.errors;

static constexpr int idRelationsGroup = 0x7f01;

static void SelectRelationRadio(HWND hwnd, int iRelation) {
    // Legacy CheckRadioButton clears the group for an unrecognized saved value.
    controls::RadioGroup(hwnd, IDC_RELATIONS_NEUTRAL, IDC_RELATIONS_ENEMY).Select(
        static_cast<unsigned>(iRelation) < 3 ? std::optional<int>(iRelation) : std::nullopt);
}

INT_PTR  RelationsDlg(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    APPSESSION &app = AppCompatCallbackContext();

    std::int16_t     i;
    RECT        rc;
    ScanView    mdSBase;

    switch (message) {
    case win32::WM_INITDIALOG:
        ControlIO().pfnStickyDlgPos(hwnd, &app.lpui->ptStickyRelationsDlg, 1);
        SelectRelationRadio(hwnd, app.state.rgplr[app.state.idPlayer].rgmdRelation[app.state.idPlayer == 0]);
        for (i = 0; i < app.state.game.cPlayer; i++) {
            if (i != app.state.idPlayer) {
                controls::ListBox(hwnd, IDC_RELATIONS_PLAYER_LIST).Add(TextIO().pfnPlayerName(app, i, 0, 0, 0, 0, nullptr).data());
            }
        }
        controls::ListBox(hwnd, IDC_RELATIONS_PLAYER_LIST).Select(0);
        app.lpui->fDirtyPlan = 0;
        {
            auto frame = controls::RadioButton(hwnd, IDC_RELATIONS_FRIEND).Bounds();
            const auto last = controls::RadioButton(hwnd, IDC_RELATIONS_ENEMY).Bounds();
            frame.right = last.right; frame.bottom = last.bottom;
            ExpandRc(&frame, app.state.dyArial8, app.state.dyArial8 >> 1);
            // GroupBox's top includes its title, unlike the old painted frame.
            frame.top -= app.state.dyArial8 >> 1;
            controls::GroupBox::Create(hwnd, idRelationsGroup, frame, TextIO().pfnCompressed(app, idsRelation).data());
        }
        /* fallthrough */
    case win32::WM_ERASEBKGND:
        ControlIO().pfnGetClientRect(hwnd, &rc);
        win32::FillRect(reinterpret_cast<HDC>(wParam), &rc, app.lpui->hbrButtonFace);
        return 1;
    case win32::WM_CTLCOLORMSGBOX:
    case win32::WM_CTLCOLOREDIT:
    case win32::WM_CTLCOLORLISTBOX:
    case win32::WM_CTLCOLORBTN:
    case win32::WM_CTLCOLORDLG:
    case win32::WM_CTLCOLORSCROLLBAR:
    case win32::WM_CTLCOLORSTATIC:
        if (reinterpret_cast<HWND>(lParam) != ControlIO().pfnGetDlgItem(hwnd, IDC_RELATIONS_PLAYER_LIST)) {
            win32::SetBkColor(reinterpret_cast<HDC>(wParam), app.lpui->crButtonFace);
            return reinterpret_cast<INT_PTR>(app.lpui->hbrButtonFace);
        }
        break;
    case win32::WM_COMMAND:
        if (LOWORD(wParam) == IDCANCEL) {
            ControlIO().pfnStickyDlgPos(hwnd, &app.lpui->ptStickyRelationsDlg, 0);
            i = controls::ListBox(hwnd, IDC_RELATIONS_PLAYER_LIST).Selection().value_or(-1);
            if (i >= app.state.idPlayer) {
                i++;
            }
            ControlIO().pfnEndDialog(hwnd, i + 3);
            return 1;
        }
        if (LOWORD(wParam) >= IDC_RELATIONS_NEUTRAL && LOWORD(wParam) <= IDC_RELATIONS_ENEMY) {
            i = controls::ListBox(hwnd, IDC_RELATIONS_PLAYER_LIST).Selection().value_or(-1);
            if (i >= app.state.idPlayer) {
                i++;
            }
            app.state.rgplr[app.state.idPlayer].rgmdRelation[i] = LOWORD(wParam) - 2004;
            app.lpui->fDirtyPlan = 1;
        } else if (LOWORD(wParam) == IDC_RELATIONS_PLAYER_LIST) {
            i = controls::ListBox(hwnd, IDC_RELATIONS_PLAYER_LIST).Selection().value_or(-1);
            if (i >= app.state.idPlayer) {
                i++;
            }
            SelectRelationRadio(hwnd, app.state.rgplr[app.state.idPlayer].rgmdRelation[i]);
        } else if (LOWORD(wParam) == IDC_HELP) {
            win32::WinHelpA(hwnd, app.lpui->szHelpFile, win32::HELP_CONTEXT, idhPlayerRelationsDialog);
            return 1;
        }
        break;
    case win32::WM_DESTROY:
        if (!app.lpui->fDirtyPlan)
            break;
        mdSBase = static_cast<ScanView>(app.lpui->grbitScan & grbitScanViewMask);
        LogChangeRelations(app);
        ControlIO().pfnInvalidateRect(app.lpui->hwndScanner, nullptr, 1);
        break;
    }
    return 0;
}

INT_PTR  NewPlanNameDlg(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    APPSESSION &app = AppCompatCallbackContext();

    RECT rc;

    switch (message) {
    case win32::WM_INITDIALOG:
        ControlIO().pfnSetWindowPos(hwnd, nullptr, app.lpui->ptStickyBattlePlansDlg.x + 70, app.lpui->ptStickyBattlePlansDlg.y + 70, 0, 0, win32::SWP_NOSIZE | win32::SWP_NOZORDER | win32::SWP_NOACTIVATE);
        controls::TextEdit(hwnd, IDC_EDIT1).LimitBytes(0x1f);
        controls::TextEdit(hwnd, IDC_EDIT1).SetText(app.lpui->btlplan.szName);
        {
            const controls::Label label(hwnd, -1);
            const controls::TextEdit edit(hwnd, IDC_EDIT1);
            const auto rcEdit = edit.Bounds();
            const auto rcButton = controls::Button(hwnd, IDOK).Bounds();
            const auto dy = rcEdit.bottom - rcEdit.top;
            const auto dxButton = rcButton.right - rcButton.left;
            const auto dyButton = rcButton.bottom - rcButton.top;
            auto field = std::make_shared<controls::GridLayout>(
                std::vector<controls::GridTrack>{{dy, 0}},
                std::vector<controls::GridTrack>{{0, 0}, {0, 1}},
                std::vector<controls::GridCell>{{label.Item(), 0, 0}, {{edit, {rcEdit.right - rcEdit.left, dy}, {}}, 0, 1}}, 6);
            auto buttons = std::make_shared<controls::StackLayout>(controls::Axis::horizontal,
                std::vector<controls::LayoutItem>{{controls::Button(hwnd, IDOK), {dxButton, dyButton}, {}},
                    {controls::Button(hwnd, IDCANCEL), {dxButton, dyButton}, {}},
                    {controls::Button(hwnd, IDC_HELP), {dxButton, dyButton}, {}}}, 12);
            controls::Panel(hwnd).SetLayout(std::make_shared<controls::StackLayout>(controls::Axis::vertical,
                std::vector<controls::LayoutItem>{{{}, {}, {}, field}, {{}, {}, {}, buttons}},
                std::max(4, rcButton.top - rcEdit.bottom), controls::Insets{12, rcEdit.top, 12, 8}));
        }
        return 1;
    case win32::WM_ERASEBKGND:
        ControlIO().pfnGetClientRect(hwnd, &rc);
        win32::FillRect(reinterpret_cast<HDC>(wParam), &rc, app.lpui->hbrButtonFace);
        return 1;
    case win32::WM_CTLCOLORMSGBOX:
    case win32::WM_CTLCOLOREDIT:
    case win32::WM_CTLCOLORLISTBOX:
    case win32::WM_CTLCOLORBTN:
    case win32::WM_CTLCOLORDLG:
    case win32::WM_CTLCOLORSCROLLBAR:
    case win32::WM_CTLCOLORSTATIC:
        if (message == win32::WM_CTLCOLORSTATIC) {
            win32::SetBkColor(reinterpret_cast<HDC>(wParam), app.lpui->crButtonFace);
            return reinterpret_cast<INT_PTR>(app.lpui->hbrButtonFace);
        }
        break;
    case win32::WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDOK:
        case IDCANCEL:
            if (LOWORD(wParam) == IDOK) {
                controls::TextEdit(hwnd, IDC_EDIT1).CopyText(std::span{app.lpui->btlplan.szName});
                app.lpui->fDirtyPlan = 1;
            }
            ControlIO().pfnEndDialog(hwnd, LOWORD(wParam) == IDOK);
            return 1;
        case IDC_HELP:
            win32::WinHelpA(hwnd, app.lpui->szHelpFile, win32::HELP_CONTEXT, idhBattlePlansDialog);
            return 1;
        }
        break;
    }
    return 0;
}

INT_PTR  BattlePlansDlg(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    APPSESSION &app = AppCompatCallbackContext();

    std::int16_t idc;
    std::int16_t i;
    std::int16_t fRet;
    RECT    rc;
    std::int16_t cLen;

    switch (message) {
    case win32::WM_INITDIALOG:
        ControlIO().pfnStickyDlgPos(hwnd, &app.lpui->ptStickyBattlePlansDlg, 1);
        app.lpui->iPlanSelDlg = 0;
        if (app.state.sel.grobj == grobjFleet) {
            app.lpui->iPlanSelDlg = app.state.sel.fl.iplan;
        }
        app.lpui->btlplan = app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg];
        for (i = 0; i < app.state.rgcbtlplan[app.state.idPlayer]; i++) {
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Add(app.state.rglpbtlplan[app.state.idPlayer][i].szName);
        }
        controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Select(app.lpui->iPlanSelDlg);
        controls::ControlRef(hwnd, IDC_RENAME).Enable(app.lpui->iPlanSelDlg > 0);
        controls::ControlRef(hwnd, IDC_DELETE).Enable(app.lpui->iPlanSelDlg > 0);
        for (i = idsDisengage; i <= idsMaximizeDamage; i++) {
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_TACTIC).Add(TextIO().pfnCompressed(app, static_cast<StringId>(i)).data());
        }
        controls::ComboBox(hwnd, IDC_BATTLE_PLAN_TACTIC).Select(app.lpui->btlplan.mdTactic);
        for (i = idsNoneDisengage; i <= idsFreighters; i++) {
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_PRIMARY_TARGET).Add(TextIO().pfnCompressed(app, static_cast<StringId>(i)).data());
        }
        controls::ComboBox(hwnd, IDC_BATTLE_PLAN_PRIMARY_TARGET).Select(app.lpui->btlplan.mdTarget1);
        if (!app.state.game.fSinglePlr) {
            for (i = idsNobody; i <= idsEveryone; i++) {
                controls::ComboBox(hwnd, IDC_BATTLE_PLAN_ATTACK_WHO).Add(TextIO().pfnCompressed(app, static_cast<StringId>(i)).data());
            }
            for (i = 0; i < app.state.game.cPlayer; i++) {
                if (i != app.state.idPlayer) {
                    controls::ComboBox(hwnd, IDC_BATTLE_PLAN_ATTACK_WHO).Add(TextIO().pfnPlayerName(app, i, 0, 1, 0, 0, nullptr).data());
                }
            }
            i = app.lpui->btlplan.iplrAttack;
            if (i >= app.state.idPlayer + 4) {
                i--;
            }
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_ATTACK_WHO).Select(i);
        } else {
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_ATTACK_WHO).Add(TextIO().pfnCompressed(app, idsEveryone).data());
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_ATTACK_WHO).Select(0);
            controls::ControlRef(hwnd, IDC_BATTLE_PLAN_ATTACK_WHO).Enable(0);
        }
        for (i = idsNoneDisengage; i <= idsFreighters; i++) {
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SECONDARY_TARGET).Add(TextIO().pfnCompressed(app, static_cast<StringId>(i)).data());
        }
        controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SECONDARY_TARGET).Select(app.lpui->btlplan.mdTarget2);
        controls::CheckBox(hwnd, IDC_BATTLE_PLAN_DUMP_CARGO).Check(app.lpui->btlplan.fDumpCargo);
        app.lpui->fDirtyPlan = 0;
        if (app.state.gd.fTutorial) {
            PresentationIO().pfnTutor(app);
        }
        return 1;
    case win32::WM_CTLCOLORMSGBOX:
    case win32::WM_CTLCOLOREDIT:
    case win32::WM_CTLCOLORLISTBOX:
    case win32::WM_CTLCOLORBTN:
    case win32::WM_CTLCOLORDLG:
    case win32::WM_CTLCOLORSCROLLBAR:
    case win32::WM_CTLCOLORSTATIC:
        for (idc = 1053; idc <= 1058 && reinterpret_cast<HWND>(lParam) != ControlIO().pfnGetDlgItem(hwnd, idc); idc++) {
        }
        if (idc >= 1053 || message == win32::WM_CTLCOLORSTATIC) {
            win32::SetBkColor(reinterpret_cast<HDC>(wParam), app.lpui->crButtonFace);
            return reinterpret_cast<INT_PTR>(app.lpui->hbrButtonFace);
        }
        break;
    case win32::WM_ERASEBKGND:
        ControlIO().pfnGetClientRect(hwnd, &rc);
        win32::FillRect(reinterpret_cast<HDC>(wParam), &rc, app.lpui->hbrButtonFace);
        return 1;
    case win32::WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDOK:
        case IDCANCEL:
            if (app.lpui->fDirtyPlan) {
                app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg] = app.lpui->btlplan;
                LogChangeBtlplan(app, &app.lpui->btlplan);
            }
            ControlIO().pfnStickyDlgPos(hwnd, &app.lpui->ptStickyBattlePlansDlg, 0);
            ControlIO().pfnEndDialog(hwnd, app.lpui->iPlanSelDlg);
            if (app.state.sel.grobj == grobjFleet) {
                FillBattleDD(app, app.state.sel.fl.iplan + 1);
            }
            app.lpui->iPlanSelDlg = -1;
            return 1;
        case IDC_BATTLE_PLAN_DUMP_CARGO:
            app.lpui->btlplan.fDumpCargo = controls::CheckBox(hwnd, IDC_BATTLE_PLAN_DUMP_CARGO).FChecked();
            app.lpui->fDirtyPlan = 1;
            break;
        case IDC_DELETE:
            if (app.lpui->fDirtyPlan) {
                app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg] = app.lpui->btlplan;
                LogChangeBtlplan(app, &app.lpui->btlplan);
                app.lpui->fDirtyPlan = 0;
            }
            app.lpui->btlplan.fDelete = 1;
            app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg] = app.lpui->btlplan;
            app.lpui->btlplan.iplan = app.lpui->iPlanSelDlg;
            if (FDeleteBattlePlan(app, app.lpui->iPlanSelDlg, 1)) {
                LogChangeBtlplan(app, &app.lpui->btlplan);
                controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Select(app.lpui->iPlanSelDlg - 1);
                controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Clear();
                for (i = 0; i < app.state.rgcbtlplan[app.state.idPlayer]; i++) {
                    controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Add(app.state.rglpbtlplan[app.state.idPlayer][i].szName);
                }
                controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Select(app.lpui->iPlanSelDlg - 1);
                goto LSelectName;
            }
            app.lpui->btlplan.fDelete = 0;
            app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg] = app.lpui->btlplan;
            break;
        case IDC_BATTLE_PLAN_PRIMARY_TARGET:
            i = controls::ComboBox(hwnd, LOWORD(wParam)).Selection().value_or(-1);
            app.lpui->btlplan.mdTarget1 = i;
            app.lpui->fDirtyPlan = 1;
            break;
        case IDC_BATTLE_PLAN_SECONDARY_TARGET:
            i = controls::ComboBox(hwnd, LOWORD(wParam)).Selection().value_or(-1);
            app.lpui->btlplan.mdTarget2 = i;
            app.lpui->fDirtyPlan = 1;
            break;
        case IDC_BATTLE_PLAN_ATTACK_WHO:
            i = controls::ComboBox(hwnd, LOWORD(wParam)).Selection().value_or(-1);
            if (app.state.game.fSinglePlr) {
                i = 3;
            } else if (i >= app.state.idPlayer + 4) {
                i++;
            }
            app.lpui->btlplan.iplrAttack = i;
            app.lpui->fDirtyPlan = 1;
            break;
        case IDC_BATTLE_PLAN_TACTIC:
            i = controls::ComboBox(hwnd, LOWORD(wParam)).Selection().value_or(-1);
            app.lpui->btlplan.mdTactic = i;
            app.lpui->fDirtyPlan = 1;
            break;
        case IDC_RENAME:
        LRename:
            ControlIO().pfnStickyDlgPos(hwnd, &app.lpui->ptStickyBattlePlansDlg, 0);
            fRet = ControlIO().pfnDialogBox(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_RENAME), app.lpui->hwndFrame, NewPlanNameDlg, 0);
            ControlIO().pfnSetFocus(hwnd);
            if (fRet) {
                app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg] = app.lpui->btlplan;
                controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Clear();
                for (i = 0; i < app.state.rgcbtlplan[app.state.idPlayer]; i++) {
                    controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Add(app.state.rglpbtlplan[app.state.idPlayer][i].szName);
                }
                controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Select(app.lpui->iPlanSelDlg);
            }
            controls::ControlRef(hwnd, IDC_RENAME).Enable(app.lpui->iPlanSelDlg > 0);
            controls::ControlRef(hwnd, IDC_DELETE).Enable(app.lpui->iPlanSelDlg > 0);
            break;
        case IDC_BATTLE_PLAN_COPY:
            if (app.state.rgcbtlplan[app.state.idPlayer] == 15) {
                return 0;
            }
            if (app.lpui->fDirtyPlan) {
                app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg] = app.lpui->btlplan;
                LogChangeBtlplan(app, &app.lpui->btlplan);
                app.lpui->fDirtyPlan = 0;
            }
            app.lpui->iPlanSelDlg = app.state.rgcbtlplan[app.state.idPlayer]++;
            cLen = static_cast<std::int16_t>(std::find(std::begin(app.lpui->btlplan.szName), std::end(app.lpui->btlplan.szName), '\0') - std::begin(app.lpui->btlplan.szName));
            if (cLen >= 3 && cLen <= 27) {
                if (app.lpui->btlplan.szName[cLen - 1] != ')' || std::isdigit(app.lpui->btlplan.szName[cLen - 2]) == 0 || app.lpui->btlplan.szName[cLen - 3] != '(') {
                    CchCopyUtf8(std::span{app.lpui->btlplan.szName}.subspan(static_cast<std::size_t>(cLen)), " (2)");
                } else if (app.lpui->btlplan.szName[cLen - 2] == '9') {
                    app.lpui->btlplan.szName[cLen - 2] = '0';
                } else {
                    app.lpui->btlplan.szName[cLen - 2] = app.lpui->btlplan.szName[cLen - 2] + 1;
                }
            }
            app.lpui->btlplan.iplan = app.lpui->iPlanSelDlg;
            app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg] = app.lpui->btlplan;
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_TACTIC).Select(app.lpui->btlplan.mdTactic);
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Clear();
            for (i = 0; i < app.state.rgcbtlplan[app.state.idPlayer]; i++) {
                controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Add(app.state.rglpbtlplan[app.state.idPlayer][i].szName);
            }
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Select(app.lpui->iPlanSelDlg);
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_PRIMARY_TARGET).Select(app.lpui->btlplan.mdTarget1);
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SECONDARY_TARGET).Select(app.lpui->btlplan.mdTarget2);
            controls::CheckBox(hwnd, IDC_BATTLE_PLAN_DUMP_CARGO).Check(app.lpui->btlplan.fDumpCargo);
            i = app.lpui->btlplan.iplrAttack;
            if (i >= app.state.idPlayer + 4) {
                i--;
            }
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_ATTACK_WHO).Select(i);
            app.lpui->fDirtyPlan = 1;
            wParam = IDC_BATTLE_PLAN_PRIMARY_TARGET;
            controls::ControlRef(hwnd, IDC_RENAME).Enable(1);
            goto LRename;
        case IDC_BATTLE_PLAN_SELECT:
        LSelectName:
            i = controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SELECT).Selection().value_or(-1);
            if (i == app.lpui->iPlanSelDlg)
                break;
            if (app.lpui->fDirtyPlan) {
                app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg] = app.lpui->btlplan;
                LogChangeBtlplan(app, &app.lpui->btlplan);
                app.lpui->fDirtyPlan = 0;
            }
            app.lpui->iPlanSelDlg = i;
            app.lpui->btlplan = app.state.rglpbtlplan[app.state.idPlayer][app.lpui->iPlanSelDlg];
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_PRIMARY_TARGET).Select(app.lpui->btlplan.mdTarget1);
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_SECONDARY_TARGET).Select(app.lpui->btlplan.mdTarget2);
            controls::CheckBox(hwnd, IDC_BATTLE_PLAN_DUMP_CARGO).Check(app.lpui->btlplan.fDumpCargo);
            wParam = IDC_BATTLE_PLAN_PRIMARY_TARGET;
            controls::ControlRef(hwnd, IDC_RENAME).Enable(app.lpui->iPlanSelDlg > 0);
            controls::ControlRef(hwnd, IDC_DELETE).Enable(app.lpui->iPlanSelDlg > 0);
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_TACTIC).Select(app.lpui->btlplan.mdTactic);
            i = app.lpui->btlplan.iplrAttack;
            if (i >= app.state.idPlayer + 4) {
                i--;
            }
            controls::ComboBox(hwnd, IDC_BATTLE_PLAN_ATTACK_WHO).Select(i);
            break;
        case IDC_HELP:
            win32::WinHelpA(hwnd, app.lpui->szHelpFile, win32::HELP_CONTEXT, idhBattlePlansDialog);
            return 1;
        }
        break;
    }
    return 0;
}
