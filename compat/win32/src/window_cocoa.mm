#import <AppKit/AppKit.h>
#include <SDL3/SDL.h>
#include <new>

struct COMPATCOCOAMODALSESSION {
    NSModalSession session;
    COMPATCOCOAMODALSESSION *lpsessionPrevious;
    NSWindow *lpWindow;
    NSInteger levelPrevious;
};
static COMPATCOCOAMODALSESSION *lpsessionModal;

void *PCompatBeginModalEventSession(SDL_Window *lpWindow) noexcept {
    NSWindow *lpNativeWindow;
    COMPATCOCOAMODALSESSION *lpsession;
    if (!SDL_IsMainThread() || !lpWindow) return nullptr;
    lpNativeWindow = (__bridge NSWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(lpWindow),
                                                                 SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    if (!lpNativeWindow) return nullptr;
    lpsession = new (std::nothrow) COMPATCOCOAMODALSESSION{};
    if (!lpsession) return nullptr;
    lpsession->lpWindow = lpNativeWindow;
    lpsession->levelPrevious = lpNativeWindow.level;
    lpsession->session = [NSApp beginModalSessionForWindow:lpNativeWindow];
    if (!lpsession->session) {
        delete lpsession;
        return nullptr;
    }
    // App-local modality must not turn an ordinary dialog into a floating
    // window above other applications, such as the screenshot preview.
    lpNativeWindow.level = lpsession->levelPrevious;
    lpsession->lpsessionPrevious = lpsessionModal;
    lpsessionModal = lpsession;
    return lpsession;
}

void CompatRunModalEventSession(void) noexcept {
    if (SDL_IsMainThread() && lpsessionModal) {
        static_cast<void>([NSApp runModalSession:lpsessionModal->session]);
        if (lpsessionModal) lpsessionModal->lpWindow.level = lpsessionModal->levelPrevious;
    }
}

void CompatEndModalEventSession(void *pSession) noexcept {
    COMPATCOCOAMODALSESSION *lpsession = static_cast<COMPATCOCOAMODALSESSION *>(pSession);
    if (!SDL_IsMainThread() || !lpsession) return;
    [NSApp endModalSession:lpsession->session];
    lpsession->lpWindow.level = lpsession->levelPrevious;
    lpsessionModal = lpsession->lpsessionPrevious;
    if (lpsessionModal) lpsessionModal->lpWindow.level = lpsessionModal->levelPrevious;
    delete lpsession;
}
