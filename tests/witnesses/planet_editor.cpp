#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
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
#include <cassert>
import stars.core;
#ifdef STARS_UI_SDL
import stars.ui;
#endif
import stars.errors;
#include <cstdio>
#include <cstdlib>
static PLANET planets[4];
static struct {
    void  *p;
    size_t bytes;
    int    live;
} heap[32];
static int    heaps, allocations, reallocations, frees, checks, failAllocation, failCallback, mutateTutorial, tutorials;
static size_t requested, guardBytes;
static char   trace[256];
struct FIXTUREESCAPE {
    int stage;
};
static void event(const char *s) {
    assert(strlen(trace) + strlen(s) < sizeof(trace));
    strcat(trace, s);
}
static int slot(const void *p) {
    for (int i = heaps - 1; i >= 0; i--)
        if (heap[i].p == p && heap[i].live)
            return i;
    abort();
}
static void *TestLpAlloc(APPSESSION &, uint16_t cb, HeapType ht) {
    assert(ht == htOrd && cb >= 4);
    allocations++;
    requested = cb;
    event("A;");
    if (failAllocation)
        throw FIXTUREESCAPE{1};
    assert(heaps < 32);
    void *p = malloc(cb);
    assert(p);
    memset(p, 0xa5, cb);
    heap[heaps].p = p;
    heap[heaps].bytes = cb;
    heap[heaps++].live = 1;
    return p;
}
static void *TestLpReAlloc(APPSESSION &, void *p, uint16_t cb, HeapType ht) {
    assert(ht == htOrd && cb >= 4);
    reallocations++;
    requested = cb;
    event("R;");
    if (failAllocation)
        throw FIXTUREESCAPE{1};
    int i = slot(p);
    assert(heaps < 32);
    size_t old = heap[i].bytes;
    void  *q = realloc(p, cb);
    assert(q);
    heap[i].live = 0;
    if (cb > old)
        memset((char *)q + old, 0xa5, cb - old);
    heap[heaps].p = q;
    heap[heaps].bytes = cb;
    heap[heaps++].live = 1;
    return q;
}
static void TestFreeLp(APPSESSION &, void *p, HeapType ht) {
    assert(ht == htOrd);
    int i = slot(p);
    heap[i].live = 0;
    frees++;
    event("F;");
    free(p);
}
static void TestInvalidateReport(APPSESSION &, ReportType report, int16_t reason) {
    assert(report == rptPlanets && reason == 0);
    event("I;");
    if (failCallback == 1)
        throw FIXTUREESCAPE{4};
}
static void TestLogChangePlanet(APPSESSION &, PLANET *old, PLANET *next) {
    (void)next;
    event(old ? "Log;" : "Flush;");
    if (failCallback == 2)
        throw FIXTUREESCAPE{4};
}
static void TestAdvanceTutor(APPSESSION &app) {
    event("T;");
    tutorials++;
    if (failCallback == 3)
        throw FIXTUREESCAPE{4};
    if (mutateTutorial)
        app.state.sel.pl.id = 1;
}
static void TestFillSelProdLB(APPSESSION &) { event("Fill;"); }
static void TestRedrawPlanShip(APPSESSION &, TileBits tile) {
    assert(tile == tileProductionOrOrbit);
    event("Draw;");
}
static int within(const void *p, size_t n) {
    uintptr_t a = (uintptr_t)p;
    for (int i = 0; i < heaps; i++) {
        uintptr_t b = (uintptr_t)heap[i].p;
        if (heap[i].live && a >= b && a <= b + heap[i].bytes)
            return n <= b + heap[i].bytes - a;
    }
    return 0;
}
static int planetRange(APPSESSION &app, const void *p, size_t n) {
    uintptr_t a = (uintptr_t)p, b = (uintptr_t)planets, e = b + sizeof(planets);
    if (a >= b && a <= e)
        return n <= e - a;
    b = (uintptr_t)&app.state.sel.pl;
    e = b + sizeof(app.state.sel.pl);
    return a >= b && a <= e && n <= e - a;
}
static void TestcheckedMemcpy(std::span<std::byte> dst, std::span<const std::byte> src) {
    APPSESSION &app = AppCompatCallbackContext();

    assert(dst.size() == src.size());
    guardBytes = dst.size();
    if (!dst.empty() && reinterpret_cast<uintptr_t>(dst.data()) < reinterpret_cast<uintptr_t>(src.data()) + dst.size() &&
        reinterpret_cast<uintptr_t>(src.data()) < reinterpret_cast<uintptr_t>(dst.data()) + dst.size())
        throw FIXTUREESCAPE{2};
    if (!(within(dst.data(), dst.size()) || planetRange(app, dst.data(), dst.size())) ||
        !(within(src.data(), src.size()) || planetRange(app, src.data(), src.size())))
        throw FIXTUREESCAPE{3};
    std::memcpy(dst.data(), src.data(), dst.size());
}
#define CHECK(x)                                                                                                                                               \
    do {                                                                                                                                                       \
        checks++;                                                                                                                                              \
        if (!(x)) {                                                                                                                                            \
            fprintf(stderr, "witness %d failed: %s; trace=%s\n", checks, #x, trace);                                                                           \
            return 1;                                                                                                                                          \
        }                                                                                                                                                      \
    } while (0)
static uint16_t TestExtent(APPSESSION &, const void *lp) { return (uint16_t)heap[slot(lp)].bytes; }

static void reset(APPSESSION &app) {
    for (int i = 0; i < heaps; i++)
        if (heap[i].live)
            free(heap[i].p);
    heaps = allocations = reallocations = frees = failAllocation = failCallback = mutateTutorial = tutorials = 0;
    requested = guardBytes = 0;
    trace[0] = 0;
    memset(planets, 0, sizeof(planets));
    memset(&app.state.sel, 0, sizeof(app.state.sel));
    memset(&app.state.gd, 0, sizeof(app.state.gd));
    memset(&app.state.tutor, 0, sizeof(app.state.tutor));
    app.state.lpplProdGlob = NULL;
    app.state.cPlanet = app.state.game.cPlanMax = 2;
    app.state.idPlayer = app.state.fAi = 0;
    planets[0].id = 0;
    planets[1].id = 1;
    app.state.sel.pl.id = 0;
}
static PLPROD *queue(APPSESSION &app, unsigned capacity, unsigned count, uint32_t seed) {
    PLPROD *p = LpplAlloc<PLPROD>(app, sizeof(PROD), capacity, htOrd);
    p->iprodMac = count;
    for (unsigned i = 0; i < capacity; i++) {
        uint32_t w = seed + i;
        FDecodeProd(std::as_bytes(std::span(&w, 1)), p->rgprod()[i]);
    }
    return p;
}
static uint32_t word(PLPROD *p, unsigned i) {
    uint32_t w;
    assert(within(&p->rgprod()[i], sizeof(PROD)));
    assert(FEncodeProd(p->rgprod()[i], std::as_writable_bytes(std::span(&w, 1))));
    return w;
}
static void begin(void) {
    trace[0] = 0;
    allocations = reallocations = frees = 0;
    requested = 0;
}
static void prefix(PLANET *p, unsigned byte, int id) {
    memset(p, byte, offsetof(PLANET, lpplprod));
    // Pattern-filled native bool objects must still have valid representations.
    p->fInclude = (byte & 1) != 0;
    p->fStarbase = (byte & 1) != 0;
    p->fHomeworld = (byte & 1) != 0;
    p->fFirstYear = (byte & 1) != 0;
    p->unusedC = (byte & 1) != 0;
    p->fWasInhabited = (byte & 1) != 0;
    p->fArtifact = (byte & 1) != 0;
    p->fNoResearch = (byte & 1) != 0;
    p->fNoHeal = (byte & 1) != 0;
    p->unused3 = (byte & 1) != 0;

    p->id = id;
}
int main(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    HEAPIO heapIO;
    heapIO.pfnAllocate = TestLpAlloc;
    heapIO.pfnResize = TestLpReAlloc;
    heapIO.pfnFree = TestFreeLp;
    heapIO.pfnExtent = TestExtent;
    heapIO.pfnCopy = TestcheckedMemcpy;
    HEAPIOSCOPE    heapScope(heapIO);
    PRESENTATIONIO viewIO;
    viewIO.pfnInvalidateReport = TestInvalidateReport;
    viewIO.pfnLogPlanet = TestLogChangePlanet;
    viewIO.pfnTutor = TestAdvanceTutor;
    viewIO.pfnRedraw = TestRedrawPlanShip;
    PRESENTATIONIOSCOPE viewScope(viewIO);
    PRODUCTIONIO        productionIO;
    productionIO.pfnRefresh = TestFillSelProdLB;
    PRODUCTIONIOSCOPE productionScope(productionIO);
    app.state.lpPlanets = planets;
    static_assert(offsetof(PLANET, lpplprod) + sizeof(void *) == sizeof(PLANET), "native packed prefix");
    static_assert(sizeof(PLANET) == offsetof(PLANET, lpplprod) + sizeof(void *), "pointer after prefix");
    static_assert(cbWireProd == 4 && sizeof(PLPROD) == 4 && sizeof(PL) == 4, "queue widths");
    CHECK(CbHeapAlign(htOrd) == alignof(max_align_t) && CbHeapAlign(htBattle) == 2);
    for (unsigned count = 0; count <= 1; count++) {
        unsigned payload = CbHeapItem(app, 4 + sizeof(PROD) * count, htOrd) - 2;
        CHECK(payload >= 4 + sizeof(PROD) * count && (payload - 4) / sizeof(PROD) < 254);
    }
    for (unsigned n = 0; n < 256; n++)
        for (unsigned cap = 0; cap < 256; cap++)
            for (int write = 0; write < 2; write++) {
                reset(app);
                unsigned srcMax = n < 253 ? n + 2 : n;
                prefix(&planets[0], 0x11, 0);
                prefix(&app.state.sel.pl, 0x22, 0);
                app.state.sel.pl.lpplprod = queue(app, srcMax, n, 0xf1234000);
                planets[0].lpplprod = queue(app, cap, cap ? 1 : 0, 0xa1234000);
                PLANET *src = write ? &app.state.sel.pl : &planets[0], *dst = write ? &planets[0] : &app.state.sel.pl;
                if (!write) {
                    PLPROD *q = src->lpplprod;
                    src->lpplprod = dst->lpplprod;
                    dst->lpplprod = q;
                }
                unsigned want = write ? n + 2 : srcMax;
                PLPROD  *source = src->lpplprod;
                begin();
                int result = write ? FLookupPlanet(app, -1, dst == &app.state.sel.pl ? dst : src) : FDupPlanet(app, src, dst);
                CHECK(result == 1 && memcmp(src, dst, offsetof(PLANET, lpplprod)) == 0 && src->lpplprod == source && dst->lpplprod != source);
                CHECK(dst->lpplprod->iprodMac == n && dst->lpplprod->iprodMax == (cap < n ? want % 256 : cap));
                CHECK(reallocations == (cap < n) && allocations == 0 && frees == 0);
                CHECK(word(source, 0) == 0xf1234000u || n == 0); // physical source is nonempty except n=0/255 special cases
                for (unsigned i = 0; i < n; i++)
                    CHECK(word(dst->lpplprod, i) == 0xf1234000u + i);
                if (cap > n)
                    CHECK(word(dst->lpplprod, n) == 0xa1234000u + n);
                if (cap < n)
                    CHECK(requested == 4 + sizeof(PROD) * want);
                if (write)
                    CHECK(strcmp(trace, cap < n ? "I;Log;R;" : "I;Log;") == 0);
            }
    for (int write = 0; write < 2; write++)
        for (int hasSource = 0; hasSource < 2; hasSource++)
            for (int hasDest = 0; hasDest < 2; hasDest++) {
                reset(app);
                prefix(&planets[0], 0x11, 0);
                prefix(&app.state.sel.pl, 0x22, 0);
                PLANET *src = write ? &app.state.sel.pl : &planets[0], *dst = write ? &planets[0] : &app.state.sel.pl;
                src->lpplprod = hasSource ? queue(app, 5, 2, 17) : NULL;
                dst->lpplprod = hasDest ? queue(app, 3, 1, 81) : NULL;
                PLPROD *source = src->lpplprod;
                begin();
                CHECK((write ? FLookupPlanet(app, -1, src) : FDupPlanet(app, src, dst)) == 1);
                CHECK(memcmp(src, dst, offsetof(PLANET, lpplprod)) == 0 && src->lpplprod == source);
                CHECK(frees == (!hasSource && hasDest));
                CHECK(allocations == (hasSource && !hasDest));
                if (hasSource) {
                    CHECK(dst->lpplprod != source && dst->lpplprod->iprodMac == 2);
                    CHECK(dst->lpplprod->iprodMax == (hasDest ? 3 : write ? 2 : 5));
                } else
                    CHECK(dst->lpplprod == NULL);
            }
    reset(app);
    planets[0].lpplprod = queue(app, 4, 2, 33);
    app.state.sel.pl.lpplprod = planets[0].lpplprod;
    begin();
    CHECK(FLookupPlanet(app, -1, &app.state.sel.pl) == 1 && !allocations && !reallocations && !frees);
    reset(app);
    app.state.sel.pl.lpplprod = queue(app, 1, 1, 88);
    planets[0].lpplprod = queue(app, 2, 1, 17);
    PLANET borrowed = {};
    begin();
    CHECK(FLookupPlanet(app, 0, &borrowed) == 1 && borrowed.lpplprod == planets[0].lpplprod && !allocations && !frees);
    borrowed.lpplprod = app.state.sel.pl.lpplprod;
    planets[0].lpplprod = NULL; // ordinary read overwrites this pointer; it does not free it
    CHECK(FLookupPlanet(app, 0, &borrowed) == 1 && borrowed.lpplprod == NULL && !frees);
    reset(app);
    begin();
    CHECK(FLookupPlanet(app, 0, NULL) == 1 && !trace[0]);
    CHECK(FLookupPlanet(app, 9, NULL) == 0);
    app.state.cPlanet = 0;
    CHECK(FLookupPlanet(app, -1, NULL) == 0); // count guard precedes destination dereference
    app.state.cPlanet = 2;
    app.state.sel.pl.id = -1;
    CHECK(FLookupPlanet(app, -32768, &app.state.sel.pl) == 1 && strcmp(trace, "Flush;") == 0);
    app.state.sel.pl.id = 1;
    begin();
    CHECK(FLookupPlanet(app, -32768, &app.state.sel.pl) == 1 && strcmp(trace, "I;Log;") == 0);
    for (int write = 0; write < 2; write++)
        for (int grow = 0; grow < 2; grow++) {
            reset(app);
            prefix(&planets[0], 0x11, 0);
            prefix(&app.state.sel.pl, 0x22, 0);
            PLANET *src = write ? &app.state.sel.pl : &planets[0], *dst = write ? &planets[0] : &app.state.sel.pl;
            src->lpplprod = queue(app, 5, 3, 71);
            dst->lpplprod = grow ? queue(app, 1, 1, 81) : NULL;
            PLPROD       *before = dst->lpplprod;
            unsigned char previous[offsetof(PLANET, lpplprod)];
            memcpy(previous, dst, offsetof(PLANET, lpplprod));
            begin();
            failAllocation = 1;
            int escaped = 0;
            try {
                if (write)
                    FLookupPlanet(app, -1, src);
                else
                    FDupPlanet(app, src, dst);
                CHECK(0);
            } catch (const FIXTUREESCAPE &error) {
                escaped = error.stage;
            }
            CHECK(escaped == 1 && dst->lpplprod == before);
            CHECK(memcmp(dst, write ? previous : (void *)src, offsetof(PLANET, lpplprod)) == 0);
            CHECK(strcmp(trace, write ? (grow ? "I;Log;R;" : "I;Log;A;") : (grow ? "R;" : "A;")) == 0);
        }
    for (int stage = 1; stage <= 3; stage++) {
        reset(app);
        prefix(&planets[0], 0x11, 0);
        prefix(&app.state.sel.pl, 0x22, 0);
        app.state.gd.fTutorial = 1;
        failCallback = stage;
        begin();
        int escaped = 0;
        try {
            FLookupPlanet(app, -1, &app.state.sel.pl);
            CHECK(0);
        } catch (const FIXTUREESCAPE &error) {
            escaped = error.stage;
        }
        CHECK(escaped == 4);
        CHECK((memcmp(&planets[0], &app.state.sel.pl, offsetof(PLANET, lpplprod)) == 0) == (stage == 3));
    }
    reset(app);
    planets[0].lpplprod = queue(app, 0, 0, 1);
    app.state.sel.pl.lpplprod = NULL;
    CHECK(FLookupPlanet(app, 0, &app.state.sel.pl) == 1 && app.state.sel.pl.lpplprod && app.state.sel.pl.lpplprod != planets[0].lpplprod && app.state.sel.pl.lpplprod->iprodMac == 0);
    for (unsigned n = 254; n <= 255; n++) {
        reset(app);
        planets[0].lpplprod = queue(app, 1, 1, 1);
        app.state.sel.pl.lpplprod = queue(app, n, n, 77);
        begin();
        CHECK(FLookupPlanet(app, -1, &app.state.sel.pl) == 1 && planets[0].lpplprod->iprodMac == n);
        CHECK(planets[0].lpplprod->iprodMax == (n + 2) % 256 && requested == 4 + sizeof(PROD) * (n + 2));
        FreePl(app, app.state.sel.pl.lpplprod);
        app.state.sel.pl.lpplprod = NULL;
        begin();
        int trapped = 0;
        try {
            FLookupPlanet(app, 0, &app.state.sel.pl);
            CHECK(0);
        } catch (const FIXTUREESCAPE &error) {
            trapped = error.stage;
        }
        CHECK(trapped == 3 && requested == 4 + sizeof(PROD) * ((n + 2) % 256) && guardBytes == sizeof(PROD) * n);
    }
    reset(app);
    planets[0].lpplprod = queue(app, 256, 2, 1);
    begin();
    int escaped = 0;
    try {
        FDupPlanet(app, &planets[0], &app.state.sel.pl);
        CHECK(0);
    } catch (const FIXTUREESCAPE &error) {
        escaped = error.stage;
    }
    CHECK(escaped == 3 && requested == 4 && app.state.sel.pl.lpplprod && app.state.sel.pl.lpplprod->iprodMax == 0 && guardBytes == 2 * sizeof(PROD));
    reset(app);
    planets[0].lpplprod = queue(app, 2, 2, 1);
    app.state.sel.pl.lpplprod = planets[0].lpplprod;
    begin();
    escaped = 0;
    try {
        FDupPlanet(app, &planets[0], &app.state.sel.pl);
        CHECK(0);
    } catch (const FIXTUREESCAPE &error) {
        escaped = error.stage;
    }
    CHECK(escaped == 2 && guardBytes == 2 * sizeof(PROD));
    reset(app);
    begin();
    escaped = 0;
    try {
        FLookupPlanet(app, -1, &planets[0]);
        CHECK(0);
    } catch (const FIXTUREESCAPE &error) {
        escaped = error.stage;
    }
    CHECK(escaped == 2 && guardBytes == offsetof(PLANET, lpplprod));
    reset(app);
    planets[0].lpplprod = queue(app, 1, 1, 17);
    app.state.sel.pl.lpplprod = queue(app, 2, 1, 99);
    app.state.lpplProdGlob = queue(app, 2, 2, 51);
    app.state.sel.pl.fNoResearch = 1;
    begin();
    FinishProduction(app, 1);
    CHECK(!app.state.lpplProdGlob && app.state.sel.pl.fNoResearch && planets[0].fNoResearch);
    CHECK(planets[0].lpplprod != app.state.sel.pl.lpplprod && planets[0].lpplprod->iprodMac == 2 && app.state.sel.pl.lpplprod->iprodMac == 2);
    CHECK(word(planets[0].lpplprod, 1) == 52 && word(app.state.sel.pl.lpplprod, 1) == 52 && frees == 1);
    CHECK(strcmp(trace, "F;I;Log;R;Fill;Draw;") == 0);
    reset(app);
    app.state.gd.fTutorial = 1;
    mutateTutorial = 1;
    app.state.lpplProdGlob = queue(app, 1, 1, 53);
    begin();
    FinishProduction(app, 1);
    CHECK(app.state.sel.pl.id == 1 && planets[0].lpplprod && planets[0].lpplprod->iprodMac == 1 && !app.state.sel.pl.lpplprod);
    CHECK(tutorials == 2 && app.state.tutor.fProgress && strstr(trace, "Log;A;T;") != NULL);
    reset(app);
    for (int i = 0; i < heaps; i++)
        if (heap[i].live)
            free(heap[i].p);
    printf("Native heap alignment: %u; fresh 0/1-row payload bytes: %u/%u\n", (unsigned)CbHeapAlign(htOrd), (unsigned)CbHeapItem(app, 4, htOrd) - 2,
           (unsigned)CbHeapItem(app, 8, htOrd) - 2);
    printf("S06 planet copy / M09 completion linked witnesses: %d passed\n", checks);
    return 0;
}
