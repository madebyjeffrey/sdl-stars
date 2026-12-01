#include <SDL3/SDL.h>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
import stars.foundation;
#include <algorithm>
/* Fixed pointers and movable heap handles stay distinct from immutable resources. */
import stars.win32;
#include <cstdlib>
#include <cstring>

struct COMPATMEMORY {
    HANDLE h;
    BYTE *rgb;
    std::size_t cb;
    UINT cLocks;
    BOOL fMoveable;
    struct COMPATMEMORY *lpNext;
};

static COMPATMEMORY *lpMemory;
static NATIVEFLAGLOCK fMemoryLock;
static UINT_PTR idMemory = 1;
static void FreeMemoryBlock(COMPATMEMORY *lp) noexcept {
    std::free(lp->rgb);
    std::free(lp);
}

// One chain owns every registered block; callers retain borrowed handle tokens.
class COMPATMEMORYOWNER {
    COMPATMEMORY *&first;
    NATIVEFLAGLOCK &lock;
public:
    COMPATMEMORYOWNER(COMPATMEMORY *&first, NATIVEFLAGLOCK &lock) noexcept : first(first), lock(lock) {}
    ~COMPATMEMORYOWNER() noexcept { Close(); }
    COMPATMEMORYOWNER(const COMPATMEMORYOWNER &) = delete;
    COMPATMEMORYOWNER &operator=(const COMPATMEMORYOWNER &) = delete;
    void Close() noexcept {
        std::unique_lock guard(lock);
        while (first) {
            auto *lp = first;
            first = lp->lpNext;
            NATIVEOWNER<COMPATMEMORY, FreeMemoryBlock> block(lp);
        }
    }
};
static COMPATMEMORYOWNER memory(lpMemory, fMemoryLock);

static COMPATMEMORY *LpMemory(HANDLE h) {
    COMPATMEMORY *lp;
    for (lp = lpMemory; lp; lp = lp->lpNext)
        if (lp->h == h)
            return lp;
    win32::SetLastError(win32::ERROR_INVALID_HANDLE);
    return nullptr;
}

HGLOBAL win32::GlobalAlloc(UINT flags, SIZE_T cb) {
    COMPATMEMORY *lp;
    NATIVEOWNER<COMPATMEMORY, FreeMemoryBlock> block;

    if (flags & ~(win32::GMEM_MOVEABLE | win32::GMEM_ZEROINIT | win32::GMEM_DISCARDABLE | win32::GMEM_NOCOMPACT | win32::GMEM_NODISCARD | win32::GMEM_SHARE)) {
        win32::SetLastError(win32::ERROR_INVALID_PARAMETER);
        return nullptr;
    }
    lp = static_cast<COMPATMEMORY *>((std::calloc(1, sizeof(*lp))));
    if (!lp) {
        win32::SetLastError(win32::ERROR_NOT_ENOUGH_MEMORY);
        return nullptr;
    }
    block.reset(lp);
    lp->fMoveable = (flags & win32::GMEM_MOVEABLE) != 0;
    lp->cb = cb;
    if (cb != 0 || !lp->fMoveable) {
        lp->rgb = static_cast<BYTE *>((flags & win32::GMEM_ZEROINIT ? std::calloc(1, cb ? cb : 1) : std::malloc(cb ? cb : 1)));
        if (!lp->rgb) {
            win32::SetLastError(win32::ERROR_NOT_ENOUGH_MEMORY);
            return nullptr;
        }
    }
    std::unique_lock lockMemory(fMemoryLock);
    // Movable handles are tagged IDs, never pointers into an allocation header.
    lp->h = lp->fMoveable ? reinterpret_cast<HANDLE>((idMemory++ * 16 + 3)) : static_cast<HANDLE>(lp->rgb);
    lp->lpNext = lpMemory;
    lpMemory = block.release();
    lockMemory.unlock();
    return lp->h;
}

HGLOBAL win32::GlobalFree(HGLOBAL h) {
    COMPATMEMORY **lplp, *lp;

    if (!h)
        return nullptr;
    std::unique_lock lockMemory(fMemoryLock);
    for (lplp = &lpMemory; *lplp; lplp = &(*lplp)->lpNext) {
        lp = *lplp;
        if (lp->h == h) {
            *lplp = lp->lpNext;
            FreeMemoryBlock(lp);
            lockMemory.unlock();
            return nullptr;
        }
    }
    lockMemory.unlock(); win32::SetLastError(win32::ERROR_INVALID_HANDLE);
    return h;
}

LPVOID win32::GlobalLock(HGLOBAL h) {
    COMPATMEMORY *lp;
    LPVOID lpv = nullptr;

    std::unique_lock lockMemory(fMemoryLock);
    lp = LpMemory(h);
    if (lp && lp->rgb) {
        if (lp->fMoveable && lp->cLocks < win32::GMEM_LOCKCOUNT)
            lp->cLocks++;
        lpv = lp->rgb;
    }
    if (lp && !lp->rgb)
        win32::SetLastError(win32::ERROR_DISCARDED);
    lockMemory.unlock();
    return lpv;
}

BOOL win32::GlobalUnlock(HGLOBAL h) {
    COMPATMEMORY *lp;
    BOOL fRet = 0;

    std::unique_lock lockMemory(fMemoryLock);
    lp = LpMemory(h);
    if (lp) {
        if (!lp->fMoveable) {
            fRet = 1;
        } else if (lp->cLocks != 0) {
            lp->cLocks--;
            fRet = lp->cLocks != 0;
            if (!fRet)
                win32::SetLastError(win32::NO_ERROR);
        } else {
            win32::SetLastError(win32::ERROR_NOT_LOCKED);
        }
    }
    lockMemory.unlock();
    return fRet;
}

SIZE_T win32::GlobalSize(HGLOBAL h) {
    COMPATMEMORY *lp;
    std::size_t cb = 0;

    std::unique_lock lockMemory(fMemoryLock); lp = LpMemory(h);
    if (lp) cb = lp->cb;
    lockMemory.unlock();
    return cb;
}

UINT win32::GlobalFlags(HGLOBAL h) {
    COMPATMEMORY *lp;
    UINT flags = win32::GMEM_INVALID_HANDLE;

    std::unique_lock lockMemory(fMemoryLock); lp = LpMemory(h);
    if (lp) flags = lp->cLocks | (lp->rgb ? 0 : win32::GMEM_DISCARDED);
    lockMemory.unlock();
    return flags;
}

HGLOBAL win32::GlobalHandle(LPCVOID lpv) {
    COMPATMEMORY *lp;
    HANDLE h = nullptr;

    std::unique_lock lockMemory(fMemoryLock);
    for (lp = lpMemory; lp; lp = lp->lpNext)
        if ((lpv && lp->rgb == lpv) || lp->h == lpv) { h = lp->h; break; }
    lockMemory.unlock();
    if (!h) win32::SetLastError(win32::ERROR_INVALID_HANDLE);
    return h;
}

HGLOBAL win32::GlobalReAlloc(HGLOBAL h, SIZE_T cb, UINT flags) {
    COMPATMEMORY *lp;
    BYTE *rgb;
    HANDLE hRet = nullptr;

    std::unique_lock lockMemory(fMemoryLock); lp = LpMemory(h);
    if (!lp) goto LReturn;
    if (flags & ~(win32::GMEM_MODIFY | win32::GMEM_MOVEABLE | win32::GMEM_ZEROINIT | win32::GMEM_DISCARDABLE | win32::GMEM_NOCOMPACT | win32::GMEM_NODISCARD | win32::GMEM_SHARE)) {
        win32::SetLastError(win32::ERROR_INVALID_PARAMETER); goto LReturn;
    }
    if (flags & win32::GMEM_MODIFY) {
        if (!lp->fMoveable && (flags & win32::GMEM_MOVEABLE)) {
            lp->fMoveable = 1;
            lp->h = reinterpret_cast<HANDLE>((idMemory++ * 16 + 3));
        }
        hRet = lp->h; goto LReturn;
    }
    if (cb == 0 && lp->fMoveable && (flags & win32::GMEM_MOVEABLE)) {
        if (lp->cLocks != 0) { win32::SetLastError(win32::ERROR_LOCKED); goto LReturn; }
        std::free(lp->rgb); lp->rgb = nullptr; lp->cb = 0;
        hRet = lp->h; goto LReturn;
    }
    // Locked or fixed blocks may resize in place without invalidating live pointers.
    if ((!lp->fMoveable || lp->cLocks != 0) && !(flags & win32::GMEM_MOVEABLE)) {
        if (cb <= lp->cb) { lp->cb = cb; hRet = lp->h; }
        else win32::SetLastError(win32::ERROR_NOT_ENOUGH_MEMORY);
        goto LReturn;
    }
    rgb = static_cast<BYTE *>((std::realloc(lp->rgb, cb ? cb : 1)));
    if (!rgb) { win32::SetLastError(win32::ERROR_NOT_ENOUGH_MEMORY); goto LReturn; }
    if ((flags & win32::GMEM_ZEROINIT) && cb > lp->cb)
        std::fill_n(rgb + lp->cb, cb - lp->cb, 0);
    lp->rgb = rgb; lp->cb = cb;
    if (!lp->fMoveable) lp->h = rgb;
    hRet = lp->h;
LReturn:
    lockMemory.unlock();
    return hRet;
}

HLOCAL win32::LocalAlloc(UINT flags, SIZE_T cb) { return win32::GlobalAlloc(flags, cb); }
HLOCAL win32::LocalFree(HLOCAL h) { return win32::GlobalFree(h); }
LPVOID win32::LocalLock(HLOCAL h) { return win32::GlobalLock(h); }
BOOL win32::LocalUnlock(HLOCAL h) { return win32::GlobalUnlock(h); }
SIZE_T win32::LocalSize(HLOCAL h) { return win32::GlobalSize(h); }
UINT win32::LocalFlags(HLOCAL h) { return win32::GlobalFlags(h); }
HLOCAL win32::LocalReAlloc(HLOCAL h, SIZE_T cb, UINT flags) { return win32::GlobalReAlloc(h, cb, flags); }
HLOCAL win32::LocalHandle(LPCVOID lpv) { return win32::GlobalHandle(lpv); }

void CompatShutdownMemory(void) { memory.Close(); }

#ifdef STARS_TEST_MEMORY_OBSERVE
std::size_t CCompatMemoryBlocks() {
    std::size_t c = 0;
    std::unique_lock lockMemory(fMemoryLock);
    for (COMPATMEMORY *lp = lpMemory; lp; lp = lp->lpNext) c++;
    return c;
}
#endif
