#include <SDL3/SDL.h>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
/* Native Linux chooser: libdbus wire protocol, without a GTK/Qt dependency. */
import stars.win32;
import stars.native;
#include <dbus/dbus.h>
#include <algorithm>
#include <array>
#include <climits>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>

using namespace win32::files;

constexpr char PORTAL_SERVICE[] = "org.freedesktop.portal.Desktop";
constexpr char PORTAL_PATH[] = "/org/freedesktop/portal/desktop";
constexpr char PORTAL_CHOOSER[] = "org.freedesktop.portal.FileChooser";
constexpr char PORTAL_REQUEST[] = "org.freedesktop.portal.Request";

struct PORTALRESPONSES {
    DBusMessage *rgMessage[16];
    int cMessage;
    BOOL fOverflow;
};
static DBusHandlerResult SavePortalResponse(DBusConnection *lpBus, DBusMessage *lpMessage, void *lpv) {
    PORTALRESPONSES *lp = static_cast<PORTALRESPONSES *>(lpv);
    static_cast<void>(lpBus);
    if (!dbus_message_is_signal(lpMessage, PORTAL_REQUEST, "Response")) return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    if (lp->cMessage < 16) lp->rgMessage[lp->cMessage++] = dbus_message_ref(lpMessage);
    else lp->fOverflow = 1;
    return DBUS_HANDLER_RESULT_HANDLED;
}
static bool FOption(DBusMessageIter *lpOptions, LPCSTR pszKey, LPCSTR pszType,
                    int type, const void *lpValue) {
    DBusMessageIter entry, value;
    return dbus_message_iter_open_container(lpOptions, DBUS_TYPE_DICT_ENTRY, nullptr, &entry) &&
           dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &pszKey) &&
           dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, pszType, &value) &&
           dbus_message_iter_append_basic(&value, type, lpValue) &&
           dbus_message_iter_close_container(&entry, &value) &&
           dbus_message_iter_close_container(lpOptions, &entry);
}
static bool FFolderOption(DBusMessageIter *lpOptions, std::string_view szFolder) {
    DBusMessageIter entry, value, bytes;
    const char *pszKey = "current_folder";
    const char *pszFolder = szFolder.data();
    int cb = static_cast<int>(szFolder.size()) + 1;
    return dbus_message_iter_open_container(lpOptions, DBUS_TYPE_DICT_ENTRY, nullptr, &entry) &&
           dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &pszKey) &&
           dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, "ay", &value) &&
           dbus_message_iter_open_container(&value, DBUS_TYPE_ARRAY, "y", &bytes) &&
           dbus_message_iter_append_fixed_array(&bytes, DBUS_TYPE_BYTE, &pszFolder, cb) &&
           dbus_message_iter_close_container(&value, &bytes) &&
           dbus_message_iter_close_container(&entry, &value) &&
           dbus_message_iter_close_container(lpOptions, &entry);
}
static bool FFilter(DBusMessageIter *lpIter, const FILESELECTIONFILTER &filterValue) {
    DBusMessageIter filter, patterns, item;
    std::string_view szSourcePattern, szPatternView;
    const char *pszName = filterValue.szName.c_str();
    char szPattern[16385];
    std::size_t c, ichPattern, ichEnd;
    dbus_uint32_t kind = 0;
    BOOL fOk = 0;
    szSourcePattern = filterValue.szPattern;
    if (!FUtf8Valid(pszName) || !FUtf8Valid(szSourcePattern)) return 0;
    if (!dbus_message_iter_open_container(lpIter, DBUS_TYPE_STRUCT, nullptr, &filter) ||
        !dbus_message_iter_append_basic(&filter, DBUS_TYPE_STRING, &pszName) ||
        !dbus_message_iter_open_container(&filter, DBUS_TYPE_ARRAY, "(us)", &patterns)) goto done;
    for (ichPattern = 0; ichPattern < szSourcePattern.size();) {
        ichEnd = szSourcePattern.find(';', ichPattern);
        szPatternView = szSourcePattern.substr(ichPattern, ichEnd == std::string_view::npos ? ichEnd : ichEnd - ichPattern);
        c = 0;
        if (szPatternView == "*.*") szPattern[c++] = '*';
        else for (char ch : szPatternView) {
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) {
                szPattern[c++] = '['; szPattern[c++] = static_cast<char>(SDL_tolower(static_cast<unsigned char>(ch)));
                szPattern[c++] = static_cast<char>(SDL_toupper(static_cast<unsigned char>(ch))); szPattern[c++] = ']';
            } else szPattern[c++] = ch;
        }
        szPattern[c] = 0;
        {
            const char *pszPattern = szPattern;
            if (!dbus_message_iter_open_container(&patterns, DBUS_TYPE_STRUCT, nullptr, &item) ||
                !dbus_message_iter_append_basic(&item, DBUS_TYPE_UINT32, &kind) ||
                !dbus_message_iter_append_basic(&item, DBUS_TYPE_STRING, &pszPattern) ||
                !dbus_message_iter_close_container(&patterns, &item)) goto done;
        }
        if (ichEnd == std::string_view::npos) break;
        ichPattern = ichEnd + 1;
    }
    fOk = dbus_message_iter_close_container(&filter, &patterns) && dbus_message_iter_close_container(lpIter, &filter);
done:
    return fOk;
}
static bool FFilterOptions(DBusMessageIter *lpOptions, const std::vector<FILESELECTIONFILTER> &rgFilters, std::size_t iFilter) {
    DBusMessageIter entry, value, filters;
    const char *pszKey = "filters";
    std::size_t i;
    if (rgFilters.empty()) return 1;
    if (!dbus_message_iter_open_container(lpOptions, DBUS_TYPE_DICT_ENTRY, nullptr, &entry) ||
        !dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &pszKey) ||
        !dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, "a(sa(us))", &value) ||
        !dbus_message_iter_open_container(&value, DBUS_TYPE_ARRAY, "(sa(us))", &filters)) return 0;
    for (i = 0; i < rgFilters.size(); i++) if (!FFilter(&filters, rgFilters[i])) return 0;
    if (!dbus_message_iter_close_container(&value, &filters) ||
        !dbus_message_iter_close_container(&entry, &value) ||
        !dbus_message_iter_close_container(lpOptions, &entry)) return 0;
    pszKey = "current_filter";
    return dbus_message_iter_open_container(lpOptions, DBUS_TYPE_DICT_ENTRY, nullptr, &entry) &&
           dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &pszKey) &&
           dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, "(sa(us))", &value) &&
           FFilter(&value, rgFilters[iFilter]) && dbus_message_iter_close_container(&entry, &value) &&
           dbus_message_iter_close_container(lpOptions, &entry);
}
static int IHex(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}
static bool FUriPath(std::string_view szUri, std::span<char> szPath) {
    std::size_t c = 0;
    int hi, lo;
    unsigned char ch;
    if (!szUri.starts_with("file://")) return false;
    szUri.remove_prefix(7);
    if (szUri.starts_with("localhost/")) szUri.remove_prefix(9);
    if (szUri.empty() || szUri.front() != '/') return false;
    while (!szUri.empty()) {
        if (szUri.front() == '?' || szUri.front() == '#') return false;
        ch = static_cast<unsigned char>(szUri.front());
        szUri.remove_prefix(1);
        if (ch == '%') {
            if (szUri.size() < 2 || (hi = IHex(szUri[0])) < 0 || (lo = IHex(szUri[1])) < 0) return false;
            ch = static_cast<unsigned char>((hi << 4) | lo); szUri.remove_prefix(2);
            if (ch == 0) return false;
        }
        if (c + 1 >= szPath.size()) return false;
        szPath[c++] = static_cast<char>(ch);
    }
    if (szPath.empty()) return false;
    szPath[c] = 0;
    return true;
}
enum class PORTALRESPONSEKIND { failed, cancelled, selected };
struct PORTALRESPONSERESULT {
    PORTALRESPONSEKIND kind;
    std::size_t iFilter;
};
static PORTALRESPONSERESULT IResponse(DBusMessage *lpMessage, const std::vector<FILESELECTIONFILTER> &filters,
                                      std::size_t iFilter, std::span<char> szPath) {
    DBusMessageIter args, results, entry, value, uris, filter;
    dbus_uint32_t response;
    const char *pszKey, *pszUri, *pszName, *pszLabel;
    std::size_t i;
    bool fUri = false;
    if (!dbus_message_has_signature(lpMessage, "ua{sv}")) return {PORTALRESPONSEKIND::failed, iFilter};
    dbus_message_iter_init(lpMessage, &args); dbus_message_iter_get_basic(&args, &response);
    if (response == 1) return {PORTALRESPONSEKIND::cancelled, iFilter};
    if (response != 0) return {PORTALRESPONSEKIND::failed, iFilter};
    dbus_message_iter_next(&args); dbus_message_iter_recurse(&args, &results);
    while (dbus_message_iter_get_arg_type(&results) == DBUS_TYPE_DICT_ENTRY) {
        dbus_message_iter_recurse(&results, &entry); dbus_message_iter_get_basic(&entry, &pszKey);
        dbus_message_iter_next(&entry); dbus_message_iter_recurse(&entry, &value);
        if (std::string_view{pszKey} == "uris") {
            if (fUri || dbus_message_iter_get_arg_type(&value) != DBUS_TYPE_ARRAY ||
                dbus_message_iter_get_element_type(&value) != DBUS_TYPE_STRING) return {PORTALRESPONSEKIND::failed, iFilter};
            dbus_message_iter_recurse(&value, &uris);
            if (dbus_message_iter_get_arg_type(&uris) != DBUS_TYPE_STRING) return {PORTALRESPONSEKIND::failed, iFilter};
            dbus_message_iter_get_basic(&uris, &pszUri);
            if (!FUriPath(pszUri, szPath) || dbus_message_iter_next(&uris)) return {PORTALRESPONSEKIND::failed, iFilter};
            fUri = true;
        } else if (std::string_view{pszKey} == "current_filter") {
            if (dbus_message_iter_get_arg_type(&value) != DBUS_TYPE_STRUCT) return {PORTALRESPONSEKIND::failed, iFilter};
            dbus_message_iter_recurse(&value, &filter);
            if (dbus_message_iter_get_arg_type(&filter) != DBUS_TYPE_STRING) return {PORTALRESPONSEKIND::failed, iFilter};
            dbus_message_iter_get_basic(&filter, &pszName);
            for (i = 0; i < filters.size(); i++) {
                pszLabel = filters[i].szName.c_str();
                if (!FUtf8Valid(pszLabel)) return {PORTALRESPONSEKIND::failed, iFilter};
                if (std::string_view{pszName} == pszLabel) { iFilter = i; break; }
            }
        }
        dbus_message_iter_next(&results);
    }
    return {fUri ? PORTALRESPONSEKIND::selected : PORTALRESPONSEKIND::failed, iFilter};
}
static bool FPumpChooser(HWND hwndOwner) {
    win32::MSG msg;
    while (win32::PeekMessageA(&msg, nullptr, 0, 0, win32::PM_REMOVE)) {
        if (msg.message == win32::WM_QUIT) { win32::PostQuitMessage(static_cast<int>(msg.wParam)); return 0; }
        win32::TranslateMessage(&msg); win32::DispatchMessageA(&msg);
        if (FStarsErrorPending()) return 0;
        if (hwndOwner && !win32::IsWindow(hwndOwner)) return 0;
    }
    return !FStarsErrorPending() && (!hwndOwner || win32::IsWindow(hwndOwner));
}
FILESELECTIONRESULT ICompatChooseFile(HWND hwndOwner, const FILESELECTIONREQUEST &request) {
    DBusConnection *lpBus = nullptr;
    DBusMessage *lpCall = nullptr, *lpReply = nullptr, *lpMessage, *lpClose;
    DBusPendingCall *lpPending = nullptr;
    DBusMessageIter args, options;
    DBusError error;
    dbus_bool_t fTrue = 1, fFalse = 0;
    const char *pszParent, *pszHandle = nullptr, *pszTitle = request.szTitle.c_str();
    const char *pszCurrentName = request.szInitialPath.c_str();
    char szParent[64] = "", szToken[64], szRequest[512], szSender[256];
    std::array<char, PATH_MAX> szPath{};
    NATIVEFILE *lpRandom;
    NATIVEOWNER<NATIVEFILE, ICloseNativeFile> randomOwner;
    unsigned char rgbToken[16];
    const char *pszUnique;
    std::string szWaylandParent, szRequestPath, szSenderName;
    Uint64 nsStart;
    int iResult = -1;
    std::size_t iFilter = request.iFilter;
    std::size_t cchUnique;
    int cch;
    PORTALRESPONSES responses = {};
    int i;
    BOOL fFilter = 0;
    PORTALRESPONSERESULT response;
    Uint64 msOwnerCheck = 0;
    SDL_PropertiesID props;
    Sint64 xid;

    dbus_error_init(&error);
    NATIVECLEANUPSCOPE portalOwner([&]() noexcept {
        if (lpBus && !szRequestPath.empty() && iResult != 1) {
            lpClose = dbus_message_new_method_call(PORTAL_SERVICE, szRequestPath.c_str(), PORTAL_REQUEST, "Close");
            if (lpClose) { dbus_message_set_no_reply(lpClose, 1); dbus_connection_send(lpBus, lpClose, nullptr); dbus_message_unref(lpClose); }
        }
        if (dbus_error_is_set(&error)) SDL_SetError("File chooser portal: %s", error.message);
        else if (iResult < 0) SDL_SetError("File chooser portal failed or returned an invalid result");
        dbus_error_free(&error);
        if (lpPending) { dbus_pending_call_cancel(lpPending); dbus_pending_call_unref(lpPending); }
        if (lpReply) dbus_message_unref(lpReply);
        if (lpCall) dbus_message_unref(lpCall);
        for (i = 0; i < responses.cMessage; i++) if (responses.rgMessage[i]) dbus_message_unref(responses.rgMessage[i]);
        if (fFilter) dbus_connection_remove_filter(lpBus, SavePortalResponse, &responses);
        if (lpBus) { dbus_connection_flush(lpBus); dbus_connection_close(lpBus); dbus_connection_unref(lpBus); }
    });
    lpBus = dbus_bus_get_private(DBUS_BUS_SESSION, &error);
    if (!lpBus) goto done;
    dbus_connection_set_exit_on_disconnect(lpBus, 0);
    fFilter = dbus_connection_add_filter(lpBus, SavePortalResponse, &responses, nullptr);
    if (!fFilter) goto done;
    dbus_bus_add_match(lpBus, "type='signal',sender='org.freedesktop.portal.Desktop',interface='org.freedesktop.portal.Request',member='Response'", &error);
    if (dbus_error_is_set(&error)) goto done;
    if (hwndOwner && hwndOwner->lpWindow.get()) {
        props = SDL_GetWindowProperties(hwndOwner->lpWindow.get());
        /* SDL exports xdg-foreign asynchronously. Copy the handle before the
           modal pump, which may destroy its window and property storage. */
        nsStart = CompatTimeIO().pfnGetTicks();
        while (std::string_view{CompatInputIO().pfnGetCurrentVideoDriver()} == "wayland" &&
               !SDL_GetStringProperty(props, SDL_PROP_WINDOW_WAYLAND_XDG_TOPLEVEL_EXPORT_HANDLE_STRING, nullptr) &&
               CompatTimeIO().pfnGetTicks() - nsStart < 1000) {
            if (!FPumpChooser(hwndOwner)) { iResult = 0; goto done; }
            SDL_Delay(1);
        }
        pszHandle = SDL_GetStringProperty(props, SDL_PROP_WINDOW_WAYLAND_XDG_TOPLEVEL_EXPORT_HANDLE_STRING, nullptr);
        if (pszHandle && *pszHandle) {
            try {
                szWaylandParent = "wayland:";
                szWaylandParent += pszHandle;
            } catch (const std::bad_alloc &) {
                goto done;
            } catch (const std::length_error &) {
                goto done;
            }
        }
        xid = SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
        if (xid != 0) {
            cch = CchSnprintf(std::span{szParent}, "x11:%llx", static_cast<unsigned long long>(xid));
            if (cch < 0 || static_cast<std::size_t>(cch) >= sizeof(szParent)) goto done;
        }
    }
    pszParent = !szWaylandParent.empty() ? szWaylandParent.c_str() : szParent;
    lpRandom = PfNativeOpen("/dev/urandom", NATIVEFILEMODE::read);
    randomOwner.reset(lpRandom);
    if (!lpRandom) goto done;
    if (CReadNative(std::span{rgbToken}, lpRandom) != sizeof(rgbToken)) { randomOwner.reset(); goto done; }
    randomOwner.reset();
    CchCopyUtf8(std::span{szToken}, "stars_");
    for (i = 0; i < 16; i++) {
        cch = CchSnprintf(std::span{szToken}.subspan(static_cast<std::size_t>(6 + i * 2), std::size_t{3}), "%02x", static_cast<unsigned int>(rgbToken[i]));
        if (cch != 2) goto done;
    }
    pszUnique = dbus_bus_get_unique_name(lpBus);
    if (!pszUnique) goto done;
    cchUnique = std::string_view{pszUnique}.size();
    if (cchUnique >= sizeof(szSender)) goto done;
    {
        const auto rgchSender = std::span{szSender}.first(cchUnique);
        std::copy_n(pszUnique + 1, rgchSender.size(), rgchSender.begin());
    }
    for (i = 0; szSender[i]; i++) if (szSender[i] == '.') szSender[i] = '_';
    cch = CchSnprintf(std::span{szRequest}, "%s/request/%s/%s", PORTAL_PATH, szSender, szToken);
    if (cch < 0 || static_cast<std::size_t>(cch) >= sizeof(szRequest)) goto done;
    try { szRequestPath = szRequest; }
    catch (const std::bad_alloc &) { goto done; }
    if (request.rgFilters.size() > cCompatFileFiltersMax) goto done;
    if (!dbus_validate_utf8(request.szInitialPath.c_str(), &error)) goto done;
    if (!FUtf8Valid(request.szTitle.c_str())) goto done;
    lpCall = dbus_message_new_method_call(PORTAL_SERVICE, PORTAL_PATH, PORTAL_CHOOSER,
                                         request.mode == FILESELECTIONMODE::save ? "SaveFile" : "OpenFile");
    if (!lpCall) goto done;
    dbus_message_iter_init_append(lpCall, &args);
    if (!dbus_message_iter_append_basic(&args, DBUS_TYPE_STRING, &pszParent) ||
        !dbus_message_iter_append_basic(&args, DBUS_TYPE_STRING, &pszTitle) ||
        !dbus_message_iter_open_container(&args, DBUS_TYPE_ARRAY, "{sv}", &options)) goto done;
    {
        const char *pszToken = szToken;
        if (!FOption(&options, "handle_token", "s", DBUS_TYPE_STRING, &pszToken) ||
            !FOption(&options, "modal", "b", DBUS_TYPE_BOOLEAN, &fTrue) ||
            (request.mode == FILESELECTIONMODE::open && !FOption(&options, "multiple", "b", DBUS_TYPE_BOOLEAN, &fFalse)) ||
            !FFolderOption(&options, request.szInitialDirectory) ||
            !FFilterOptions(&options, request.rgFilters, iFilter) ||
            (request.mode == FILESELECTIONMODE::save && !FOption(&options, "current_name", "s", DBUS_TYPE_STRING, &pszCurrentName)) ||
            !dbus_message_iter_close_container(&args, &options)) goto done;
    }
    if (!dbus_connection_send_with_reply(lpBus, lpCall, &lpPending, 10000) || !lpPending) goto done;
    nsStart = CompatTimeIO().pfnGetTicks();
    while (!dbus_pending_call_get_completed(lpPending)) {
        if (!FPumpChooser(hwndOwner)) { iResult = 0; goto done; }
        if (!dbus_connection_read_write_dispatch(lpBus, 10) || CompatTimeIO().pfnGetTicks() - nsStart > 11000) goto done;
    }
    lpReply = dbus_pending_call_steal_reply(lpPending);
    if (!lpReply || dbus_message_get_type(lpReply) == DBUS_MESSAGE_TYPE_ERROR ||
        !dbus_message_get_args(lpReply, &error, DBUS_TYPE_OBJECT_PATH, &pszHandle, DBUS_TYPE_INVALID)) goto done;
    if (!dbus_message_get_sender(lpReply)) goto done;
    szRequestPath.clear();
    try { szRequestPath = pszHandle; szSenderName = dbus_message_get_sender(lpReply); }
    catch (const std::bad_alloc &) { goto done; }
    for (;;) {
        if (!FPumpChooser(hwndOwner)) { iResult = 0; break; }
        if (!dbus_connection_read_write_dispatch(lpBus, 10) || responses.fOverflow) break;
        for (i = 0; i < responses.cMessage; i++) {
            lpMessage = responses.rgMessage[i];
            if (dbus_message_has_path(lpMessage, szRequestPath.c_str()) && dbus_message_has_sender(lpMessage, szSenderName.c_str())) {
                response = IResponse(lpMessage, request.rgFilters, iFilter, szPath);
                iResult = response.kind == PORTALRESPONSEKIND::selected ? 1 :
                    response.kind == PORTALRESPONSEKIND::cancelled ? 0 : -1;
                iFilter = response.iFilter;
                goto done;
            }
            dbus_message_unref(lpMessage); responses.rgMessage[i] = nullptr;
        }
        responses.cMessage = 0;
        if (CompatTimeIO().pfnGetTicks() - msOwnerCheck >= 1000) {
            msOwnerCheck = CompatTimeIO().pfnGetTicks();
            if (!dbus_bus_name_has_owner(lpBus, szSenderName.c_str(), &error)) break;
        }
    }
done:
    if (iResult == 0) return FILESELECTIONCANCELLED{};
    if (iResult < 0) return FILESELECTIONFAILURE{FILESELECTIONERROR::backendFailure};
    FILESELECTIONSELECTED selected;
    selected.szPath = szPath.data();
    if (!request.rgFilters.empty()) selected.iFilter = iFilter;
    return selected;
}
