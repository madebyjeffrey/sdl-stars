/* Check the native backing before the first popup renderer exists. */
#import <AppKit/AppKit.h>
#include <stdio.h>

int FTestCocoaPopupBackground(void *lpWindow) {
    NSWindow *window = (__bridge NSWindow *)lpWindow;

    if (window.isVisible || window.isOpaque || window.backgroundColor.alphaComponent != 0)
        fprintf(stderr, "Native popup before paint: visible=%d opaque=%d alpha=%.2f\n",
                window.isVisible, window.isOpaque, window.backgroundColor.alphaComponent);
    return !window.isVisible && !window.isOpaque && window.backgroundColor.alphaComponent == 0;
}

int FTestCocoaModalLevel(void *lpWindow) {
    NSWindow *window = (__bridge NSWindow *)lpWindow;

    if (!window) return 0;
    if (window.level != NSNormalWindowLevel)
        fprintf(stderr, "Designer modal window level: %ld (expected normal %ld)\n",
                static_cast<long>(window.level), static_cast<long>(NSNormalWindowLevel));
    return window.level == NSNormalWindowLevel;
}
