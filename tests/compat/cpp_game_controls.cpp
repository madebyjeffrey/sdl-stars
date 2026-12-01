#include <cstdio>
#include <cstdlib>
#include <SDL3/SDL.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
import stars.ui;
import stars.controls;
#include "stars_test.h"

namespace {
void Check(bool f, const char *psz) { if (!f) throw std::runtime_error(psz); }
}

int main() {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    WNDCLASSA wc{};
    HWND hwnd, hwndName;
    try {
        Check(FStarsTestInit(app), "Initialize UI");
        app.lpui->crButtonFace = win32::GetSysColor(win32::COLOR_BTNFACE);
        app.lpui->hbrButtonFace = win32::CreateSolidBrush(app.lpui->crButtonFace);
        Check(app.lpui->hbrButtonFace != nullptr, "Dialog background brush");
        Check(FStarsTestDir("cpp-game-controls", szDir, sizeof(szDir)), "Fixture directory");
        Check(FStarsTestNewGame(app, szDir, 12345, nullptr, 0), "Create game");
        Check(FStarsTestLoadPlayer(app, 0), "Load player");
        wc.hInstance = app.lpui->hInst; wc.lpfnWndProc = BrowserWndProc; wc.lpszClassName = app.lpui->szBrowser;
        Check(win32::RegisterClassA(&wc) != 0, "Register browser");
        hwnd = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_BROWSER), nullptr, BrowserDlg, 0);
        Check(hwnd && app.lpui->hwndBrowserChild, "Create browser and custom child");
        controls::ControlRef browser(app.lpui->hwndBrowserChild);
        Check(StarsCompatControlBinding(browser.Hwnd()) != nullptr, "Browser uses C++ host");
        browser.Invalidate(); ui::UpdateWindow(browser.Hwnd());
        Check(!FStarsErrorPending() && !win32::GetUpdateRect(browser.Hwnd(), nullptr, 0), "Browser paints and validates");
        ui::SendMessage(hwnd, win32::WM_COMMAND, IDC_NEXT, 0);
        browser.Invalidate(); ui::UpdateWindow(browser.Hwnd());
        Check(!FStarsErrorPending(), "Browser redraws another component");
        ui::SendMessage(hwnd, win32::WM_COMMAND, IDCANCEL, 0);
        Check(!browser.FAlive() && !app.lpui->hwndBrowser, "Browser closes through original command");

        {
            const auto relations = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_RELATIONS), nullptr, RelationsDlg, 0);
            Check(relations != nullptr && win32::GetDlgItem(relations, 0x7f01), "Relations owns typed group frame");
            const controls::GroupBox group(relations, 0x7f01);
            Check(group.Text() == "Relation", "Relation group title");
            ui::DestroyWindow(relations);
        }

        app.lpui->btlplan = app.state.rglpbtlplan[app.state.idPlayer][0];
        hwndName = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_RENAME), nullptr, NewPlanNameDlg, 0);
        Check(hwndName != nullptr, "Create migrated name dialog");
        controls::TextEdit name(hwndName, IDC_EDIT1);
        name.SetText("Étoile");
        {
            RECT rc{};
            win32::GetClientRect(hwndName, &rc);
            const auto before = name.Bounds();
            controls::ControlRef(hwndName).Arrange({0, 0, 480, 190});
            Check(name.Bounds().right > before.right, "Name form reflows on resize");
            name.Focus();
            const auto nested = controls::Panel::Create(hwndName, 500, {0, 100, 160, 140});
            const auto child = ui::CreateWindowEx(0, "EDIT", "", win32::WS_CHILD | win32::WS_VISIBLE | win32::WS_TABSTOP,
                0, 0, 120, 20, nested.Hwnd(), reinterpret_cast<HMENU>(501), nullptr, nullptr);
            Check(child != nullptr, "Nested dialog edit");
            for (int i = 0; i < 4; ++i) {
                win32::MSG msg{}; msg.hwnd = win32::GetFocus(); msg.message = win32::WM_KEYDOWN; msg.wParam = win32::VK_TAB;
                Check(win32::IsDialogMessageA(hwndName, &msg), "Dialog handles Tab");
            }
            Check(win32::GetFocus() == child, "Dialog Tab reaches nested panel child");
            ui::DestroyWindow(nested.Hwnd());
            if (const auto path = std::getenv("STARS_CONTROLS_CAPTURE")) {
                Check(FCompatPaintTree(hwndName, true), "Paint name dialog capture");
                Check(FCompatPresent(hwndName), "Composite name dialog capture");
                Check(SDL_SaveBMP(hwndName->lpComposite.get(), path), "Save name dialog capture");
            }
        }
        ui::SendMessage(hwndName, win32::WM_COMMAND, IDOK, 0);
        Check(std::string(app.lpui->btlplan.szName) == "Étoile" && app.lpui->fDirtyPlan, "Name commits UTF-8");
        if (win32::IsWindow(hwndName)) ui::DestroyWindow(hwndName);
        Check(!name.FAlive(), "Name reference expires");
        win32::DeleteObject(app.lpui->hbrButtonFace); app.lpui->hbrButtonFace = nullptr;
        StarsCompatShutdown();
        std::puts("Migrated technology browser paints, changes component and closes; name dialog commits UTF-8");
        return 0;
    } catch (const std::exception &error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
