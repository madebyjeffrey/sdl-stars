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
#include "construction_fixture.h"
import stars.core;
#ifdef STARS_UI_SDL
import stars.ui;
#endif
import stars.errors;
#include <limits>
static int16_t s16(int n) { return (int16_t)(uint16_t)n; }
static int     damageExpected(int prior, int add, unsigned word, unsigned hp, unsigned *out) {
    int share = word % 128, damage = word / 128;
    if (!prior || !damage) {
        *out = 0;
        return 1;
    }
    int affected = s16(share * prior / 100);
    if (!affected)
        affected = 1;
    int64_t product = (int64_t)(hp * (unsigned)damage / 10) * affected;
    if (product < std::numeric_limits<std::int32_t>::min() || product > std::numeric_limits<std::int32_t>::max())
        return 0;
    int original = (int)(product / 50), total = s16(prior + add);
    if (!total)
        return 0;
    unsigned newShare = (unsigned)((affected * 100) / total) & 127;
    if (!newShare)
        newShare = 1;
    int next = s16((int)newShare * total / 100);
    if (!next)
        next = 1;
    int64_t scaled = (int64_t)original * 5;
    if (scaled < std::numeric_limits<std::int32_t>::min() || scaled > std::numeric_limits<std::int32_t>::max() || !hp)
        return 0;
    scaled = scaled / next * 100;
    if (scaled < std::numeric_limits<std::int32_t>::min() || scaled > std::numeric_limits<std::int32_t>::max())
        return 0;
    *out = newShare + 128 * ((unsigned)(scaled / (int)hp) & 511);
    return 1;
}
int main(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    CONSTRUCTIONFIXTURE fixture(app);
    static_assert(cbWireProd == 4 && sizeof(DV) == 2 && sizeof(THPACK) == 10 && sizeof(THING) == 18, "native object layout");
    reset(app);
    CHECK(!call(app, 0, 0, 1) && !call(app, 1, -1, 1) && !call(app, 1, 28, 1));
    for (int raw = -32768; raw <= 32767; raw++)
        for (unsigned which = 0; which < 6; which++) {
            reset(app);
            unsigned items[] = {0, 8, 1, 7, 2, 9};
            unsigned item = items[which];
            cap = (int16_t)raw;
            removed = 3;
            unsigned before = which < 2 ? 2 : which < 4 ? 1 : 3;
            planet.cMines = 2;
            planet.cFactories = 1;
            planet.cDefenses = 3;
            int allowed = std::clamp(raw, 0, 4095) - (int)before, n = 5 >= allowed ? allowed : 5;
            int accepted = n > 0;
            CHECK(call(app, 1, item, 5) == accepted);
            unsigned after = which < 2 ? planet.cMines : which < 4 ? planet.cFactories : planet.cDefenses;
            CHECK(after == (accepted ? (before + (unsigned)n) % 4096 : before));
            CHECK(messages == accepted);
            if (accepted) {
                MessageId id = which < 2 ? idmHaveBuiltMine : which < 4 ? idmHaveBuiltFactory : idmHaveBuiltDefenseOutpost;
                int       sum = s16(n + 3);
                CHECK(messageIds[0] == id + (sum > 1));
                CHECK(sum <= 1 || messageArgs[0][0] == sum);
            }
        }
    reset(app);
    planet.cMines = 4095;
    cap = -32768;
    CHECK(!call(app, 1, 0, 1) && planet.cMines == 4095 && !messages);
    reset(app);
    cap = 32767;
    removed = 32767;
    CHECK(call(app, 1, 0, 32767) && planet.cMines == 4095 && messageIds[0] == idmHaveBuiltMine);
    for (unsigned item = 0; item < 3; item++) {
        reset(app);
        unsigned ids[] = {3, 10, 11};
        PLANET   before = planet;
        CHECK(call(app, 1, ids[item], -1) == (ids[item] != 10));
        CHECK(memcmp(&before, &planet, sizeof(planet)) == 0 && !messages);
    }
    for (int choice = -3; choice <= 3; choice++)
        for (int start = -128; start <= 127; start++) {
            reset(app);
            terraformChoice = (int16_t)choice;
            for (int i = 0; i < 3; i++)
                planet.rgEnvVar[i] = (int8_t)start;
            CHECK(call(app, 1, 12, 1));
            CHECK(terraformCalls == 1 && messages == (choice != 0));
            for (int i = 0; i < 3; i++) {
                int expected = start;
                if (choice && i == abs(choice) - 1) {
                    expected += choice < 0 ? -1 : 1;
                    if (expected < 1)
                        expected = 1;
                    if (expected > 99)
                        expected = 99;
                }
                CHECK(planet.rgEnvVar[i] == expected);
            }
        }
    reset(app);
    terraformChoice = 0;
    CHECK(call(app, 1, 4, -1) && terraformCalls == 65535);
    reset(app);
    terraformChoice = 4;
    int escaped = 0;
    try {
        call(app, 1, 12, 1);
        CHECK(0);
    } catch (const CONSTRUCTIONESCAPE &) {
        escaped = 1;
    }
    CHECK(escaped == 1 && !messages);
    for (int ar = 0; ar < 2; ar++) {
        reset(app);
        app.state.rgplr[0].rgAttr[rsMajorAdv] = ar ? raMacintosh : raCheapCol;
        planet.cMines = 3;
        planet.cFactories = 4;
        planet.cDefenses = 5;
        planet.iScanner = 6;
        CHECK(call(app, 1, 13, 10) && randomCalls == 12 && messages == 3);
        CHECK(planet.cMines == (unsigned)(ar ? 3 : 0) && planet.iScanner == (unsigned)(ar ? 6 : 31));
        for (int i = 0; i < 3; i++) {
            CHECK(planet.rgwtMin[i] == 0 && resources[i] == 0);
            CHECK(planet.rgEnvVar[i] == randomValues[4 * i] + randomValues[4 * i + 1] + 1 && planet.rgEnvVarOrig[i] == planet.rgEnvVar[i]);
            CHECK(planet.rgMinConc[i] == randomValues[4 * i + 2] + randomValues[4 * i + 3] + 25);
            CHECK(randomBounds[4 * i] == 50 && randomBounds[4 * i + 1] == 50 && randomBounds[4 * i + 2] == 40 && randomBounds[4 * i + 3] == 40);
        }
        CHECK(resources[3] == 40 && (app.state.lRandSeed1 != 7 || app.state.lRandSeed2 != 11));
        CHECK(messageScanner[0] == 6 && messageScanner[1] == 6 && messageScanner[2] == 6);
    }
    for (unsigned part = 0; part < 256; part++) {
        reset(app);
        partIndex = (int16_t)part;
        planet.iScanner = 7;
        CHECK(call(app, 1, 27, 1));
        CHECK(planet.iScanner == part && app.state.idPlayer == -1 && messageArgs[0][2] == (int)part && messageScanner[0] == 7);
    }
    for (unsigned item = 18; item < 27; item++) {
        reset(app);
        CHECK(call(app, 1, item, 1) && planet.iScanner == item - 18 && app.state.idPlayer == 3);
    }
    const int16_t abilities[] = {-32768, -1, 0, 1, 3, 10, 16, 32767};
    const int16_t quantities[] = {-1, 1, 1000};
    const int     primaries[] = {0, 6, 7, 8};
    const int     packets[] = {6, 14, 15, 16, 17};
    for (unsigned t = 0; t < 4; t++)
        for (unsigned w = 0; w < 8; w++)
            for (int two = 0; two < 2; two++)
                for (int configured = 0; configured < 16; configured++)
                    for (int destination = 0; destination < 2; destination++)
                        for (unsigned b = 0; b < 3; b++)
                            for (unsigned item = 0; item < 5; item++) {
                                reset(app);
                                app.state.rgplr[0].rgAttr[rsMajorAdv] = (int8_t)primaries[t];
                                warpValues[0] = abilities[w];
                                twoValues[0] = (int16_t)two;
                                planet.iWarpFling = configured;
                                planet.idFling = destination ? 8 : 0;
                                int accepted = abilities[w] != 0 && destination;
                                CHECK(call(app, 1, packets[item], quantities[b]) == accepted);
                                if (!accepted) {
                                    CHECK(app.state.cThing == 0);
                                    continue;
                                }
                                int mixed = packets[item] == 6 || packets[item] == 17;
                                int size = mixed ? (primaries[t] == 6 ? 25 : 40) : (primaries[t] == 6 ? 70 : 100);
                                int quantity = size * quantities[b];
                                if (quantity > 32760)
                                    quantity = 32760;
                                quantity = s16(quantity);
                                int asked = configured + 4;
                                if (asked < 5 || asked > abilities[w] + 3)
                                    asked = s16(abilities[w] + two);
                                unsigned decay = (uint16_t)(asked <= abilities[w] + two ? 0 : asked - abilities[w] - two);
                                if (primaries[t] == 7 && s16((int)decay) < 3)
                                    decay = (uint16_t)(decay + 1);
                                CHECK(app.state.cThing == 1 && app.state.lpThings[0].thp().iWarp() == ((unsigned)s16(asked - 4) & 15) &&
                                      app.state.lpThings[0].thp().iDecayRate() == (decay & 3) && app.state.lpThings[0].thp().idPlanet() == 7);
                                unsigned weight = 0;
                                for (int i = 0; i < 3; i++) {
                                    int ore = mixed || i == packets[item] - 14 ? quantity : 0;
                                    CHECK(app.state.lpThings[0].thp().rgwtMin(i) == ore);
                                    weight = (weight + s16(ore + 9) / 10) & 16383;
                                }
                                CHECK(app.state.lpThings[0].thp().wtMax() == weight);
                            }
    // Packet quantity saturation and weight's signed-16 narrowing.
    reset(app);
    CHECK(call(app, 1, 17, 1000) && app.state.cThing == 1);
    CHECK(app.state.lpThings[0].thp().rgwtMin(0) == 32760 && app.state.lpThings[0].thp().wtMax() == 6556);
    reset(app);
    warpValues[0] = 0;
    CHECK(!call(app, 1, 6, 1) && messageIds[0] == idmMineralPacketFormedHasDisintegratedBecausePlanet);
    reset(app);
    planet.idFling = 0;
    CHECK(!call(app, 1, 6, 1) && messageIds[0] == idmMineralPacketFormedHasDisintegratedBecauseDidnt);
    reset(app);
    THING *p = LpthNew(app, 0, ithMineralPacket);
    p->pt().Set(app.state.rgptPlan[5]);
    p->thp().SetIWarp(6);
    p->thp().SetIdPlanet(7);
    p->thp().SetIDecayRate(0);
    p->thp().SetWtMax(1629);
    for (int i = 0; i < 3; i++)
        p->thp().SetRgwtMin(i, 32760);
    CHECK(call(app, 1, 17, 1) && app.state.cThing == 1);
    CHECK(p->thp().rgwtMin(0) == 32760 && p->thp().wtMax() == 6556 && messageIds[0] == idmHasProducedMineralPacketWhichHasCombined);
    p->thp().SetWtMax(1630);
    CHECK(call(app, 1, 17, 1) && app.state.cThing == 2);
    reset(app);
    app.state.cThing = app.state.cThingAlloc = 512;
    app.state.lpThings = static_cast<THING *>(LpAlloc(app, (uint16_t)(512 * sizeof(THING)), htThings));
    for (int i = 0; i < 512; i++) {
        app.state.lpThings[i].SetIth(ithMineralPacket);
        app.state.lpThings[i].SetIplr(0);
        app.state.lpThings[i].SetId(i);
        app.state.lpThings[i].pt().SetX(99);
    }
    CHECK(!call(app, 1, 17, 1) && app.state.cThing == 512 && messageIds[0] == idmCouldntLaunchNoPacketSlot);
    messages = 0;
    quote[0] = 2;
    planet.lpplprod = LpplAlloc<PLPROD>(app, sizeof(PROD), 1, htOrd);
    planet.lpplprod->iprodMac = 1;
    planet.lpplprod->rgprod()[0] = row(1, iobjPacketIron, grobjPlanet, 0);
    Produce(app);
    CHECK(!planet.lpplprod && app.state.cThing == 512 && messageIds[0] == idmCouldntLaunchNoPacketSlot);
    CHECK(planet.rgwtMin[0] == 10 && planet.rgwtMin[1] == 20 && planet.rgwtMin[2] == 30 && app.state.rgplr[0].lResLastYear == gross);
    // A canceled launch also rolls back alchemy proposed for that launch.
    messages = 0;
    quote[0] = 11;
    quote[3] = 0;
    planet.lpplprod = LpplAlloc<PLPROD>(app, sizeof(PROD), 2, htOrd);
    planet.lpplprod->iprodMac = 2;
    planet.lpplprod->rgprod()[0] = row(1, iobjAlchemy, grobjPlanet, 0);
    planet.lpplprod->rgprod()[1] = row(1, iobjPacketIron, grobjPlanet, 0);
    Produce(app);
    CHECK(!planet.lpplprod && messages == 2 && messageIds[0] == idmCouldntLaunchNoPacketSlot);
    CHECK(messageIds[1] == idmHasCompletedOrdersProductionQueueEmpty);
    CHECK(planet.rgwtMin[0] == 10 && planet.rgwtMin[1] == 20 && planet.rgwtMin[2] == 30 && app.state.rgplr[0].lResLastYear == gross);

    messages = 0;
    quote[0] = 6;
    quote[3] = 10;
    planet.lpplprod = LpplAlloc<PLPROD>(app, sizeof(PROD), 1, htOrd);
    planet.lpplprod->iprodMac = 1;
    planet.lpplprod->rgprod()[0] = row(2, iobjPacket, grobjPlanet, 0);
    Produce(app);
    CHECK(planet.lpplprod && planet.lpplprod->iprodMac == 1 && planet.lpplprod->rgprod()[0].cItem == 2);
    CHECK(app.state.cThing == 512 && messages == 1 && messageIds[0] == idmCouldntLaunchNoPacketSlot);
    CHECK(planet.rgwtMin[0] == 10 && app.state.rgplr[0].lResLastYear == gross);
    // Fleet limit uses first-order point, first null/greater owner and strict
    // 32766-built > prior count, independently of fleet point or dead flag.
    reset(app);
    planet.fStarbase = 1;
    app.state.rgplr[0].cFleet = 512;
    CHECK(!call(app, 2, 0, 1) && !newFleets && messageIds[0] == idmStarbaseBuiltNewShipSTypeLost);
    reset(app);
    planet.fStarbase = 1;
    app.state.rgplr[0].cFleet = 513;
    CHECK(call(app, 2, 0, 1) && newFleets == 1 && defaults == 1 && fleetBodies[3].rgwtMin[4] == 12345);
    reset(app);
    CHECK(!call(app, 2, 0, 1) && !canCalls && !messages);
    for (int base = 0; base < 2; base++)
        for (int isFree = 0; isFree < 2; isFree++)
            for (int available = 0; available < 2; available++) {
                reset(app);
                planet.fStarbase = 1;
                canBuild = available;
                if (base)
                    bases[0].fFree = isFree;
                else
                    ships[0].fFree = isFree;
                CHECK(call(app, 2, base ? 16 : 0, 1) == (!isFree && available));
                CHECK(canCalls == !isFree);
                if (isFree || !available)
                    CHECK(messages == !base);
            }
    const std::uint16_t rgwtDesign[] = {0, 1, 65535};
    const struct {
        std::uint16_t wtCatalog;
        std::int16_t wtMessage;
        MessageId idm;
    } rgcase[] = {{0, 0, idmHasBuiltNew}, {200, 200, idmHasBuiltNewShipsKtTotalHull}, {65535, -1, idmHasBuiltNewShipsAnySizeCan}};
    for (const auto &notice : rgcase) {
        for (const std::uint16_t wtDesign : rgwtDesign) {
            reset(app);
            bases[0].hul.wtCargoMax = wtDesign;
            catalogHull.hul.wtCargoMax = notice.wtCatalog;
            CHECK(call(app, 2, 16, 1));
            CHECK(messages == 1 && messageIds[0] == notice.idm && messageArgs[0][2] == notice.wtMessage && catalogCalls == 1);
        }
    }
    reset(app);
    planet.fStarbase = 1;
    app.state.rgplr[0].cFleet = 512;
    app.state.cFleet = 1;
    fleetSlots[0] = NULL;
    CHECK(!call(app, 2, 0, 1));
    reset(app);
    planet.fStarbase = 1;
    app.state.rgplr[0].cFleet = 512;
    app.state.cFleet = 2;
    fleetBodies[0].iPlayer = 1;
    fleetBodies[1].lpplord->rgord()[0].pt = app.state.rgptPlan[5];
    CHECK(!call(app, 2, 0, 1));
    reset(app);
    planet.fStarbase = 1;
    app.state.rgplr[0].cFleet = 512;
    app.state.cFleet = 1;
    fleetBodies[0].lpplord->rgord()[0].pt = app.state.rgptPlan[5];
    fleetBodies[0].rgcsh[0] = 32765;
    CHECK(!call(app, 2, 0, 1));
    fleetBodies[0].rgcsh[0] = 32764;
    fleetBodies[0].fDead = 1;
    CHECK(call(app, 2, 0, 1) && fleetBodies[0].rgcsh[0] == 32765);
    for (unsigned word = 0; word < 65536; word++) {
        reset(app);
        planet.fStarbase = 1;
        app.state.rgplr[0].cFleet = 512;
        app.state.cFleet = 1;
        fleetBodies[0].lpplord->rgord()[0].pt = app.state.rgptPlan[5];
        fleetBodies[0].rgcsh[0] = 10;
        fleetBodies[0].rgdv[0].dp = (uint16_t)word;
        ships[0].hul.dp = 100;
        unsigned expected;
        CHECK(damageExpected(10, 1, word, 100, &expected));
        CHECK(call(app, 2, 0, 1));
        CHECK(fleetBodies[0].rgdv[0].dp == expected && fleetBodies[0].rgcsh[0] == 11 && ships[0].cBuilt == 1 && ships[0].cExist == 1);
    }
    reset(app);
    fleetBodies[0].rgcsh[0] = 32767;
    ships[0].cBuilt = ships[0].cExist = std::numeric_limits<std::uint32_t>::max();
    CreateShip(app, 0, &fleetBodies[0], 0, 1);
    CHECK(fleetBodies[0].rgcsh[0] == -32768 && ships[0].cBuilt == 0 && ships[0].cExist == 0);
    // Actual base invalidators reset surviving base progress in both the
    // copied prefix and old physical source slot.
    reset(app);
    planet.fStarbase = 1;
    planet.isb = 0;
    bases[0].hul.ihuldef = static_cast<HulDef>(10);
    bases[1].hul.ihuldef = static_cast<HulDef>(5);
    bases[0].cExist = 1;
    planet.lpplprod = LpplAlloc<PLPROD>(app, sizeof(PROD), 3, htOrd);
    planet.lpplprod->iprodMac = 3;
    planet.lpplprod->rgprod()[0] = row(1, 0, 2, 50);
    planet.lpplprod->rgprod()[1] = row(1, 16, 2, 59);
    planet.lpplprod->rgprod()[2] = row(1, 14, 1, 0);
    app.state.sel.grobj = grobjPlanet;
    app.state.sel.pl.id = planet.id;
    warpValues[0] = warpValues[1] = 0;
    CHECK(call(app, 2, 17, 100) && shipKills == 1 && packetKills == 1 && lookups == 2 && fills == 2);
    CHECK(planet.isb == 1 && bases[0].cExist == 0 && bases[1].cExist == 1 && bases[1].cBuilt == 1 && !planet.idFling && !planet.iWarpFling);
    CHECK(planet.lpplprod->iprodMac == 1 && planet.lpplprod->rgprod()[0].iItem == 16 && !planet.lpplprod->rgprod()[0].pct);
    CHECK(!planet.lpplprod->rgprod()[1].pct && warpBase[0] == 0 && warpBase[1] == 1);
    reset(app);
    planet.fStarbase = 1;
    planet.isb = 0;
    bases[0].cExist = 0;
    bases[0].cBuilt = std::numeric_limits<std::uint32_t>::max();
    CHECK(call(app, 2, 16, 0));
    CHECK(bases[0].cExist == 0 && bases[0].cBuilt == 0);
    for (unsigned prior = 0; prior < 10; prior++)
        for (unsigned next = 0; next < 10; next++)
            for (int has = 0; has < 2; has++)
                for (int oldWarp = 0; oldWarp < 2; oldWarp++)
                    for (int newWarp = 0; newWarp < 2; newWarp++) {
                        reset(app);
                        planet.fStarbase = has;
                        planet.isb = prior;
                        planet.iWarpFling = 9;
                        for (unsigned i = 0; i < 10; i++) {
                            bases[i].cBuilt = i;
                            bases[i].cExist = 10 + i;
                        }
                        warpValues[0] = oldWarp ? 10 : 0;
                        warpValues[1] = newWarp ? 12 : 0;
                        twoValues[1] = 1;
                        CHECK(call(app, 2, 16 + (int)next, 9));
                        CHECK(warpCalls == (oldWarp ? 1 : 2) && planet.isb == next && planet.fStarbase);
                        CHECK(bases[next].cBuilt == next + 1 && bases[next].cExist == 10 + next + 1 - (unsigned)(has && prior == next));
                        CHECK(planet.iWarpFling == (unsigned)(oldWarp ? 9 : newWarp ? 9 : 0) && planet.idFling == (unsigned)(oldWarp || newWarp ? 8 : 0));
                    }
    // Real object failures after actual construction charges, not a supplied
    // FBuildObject result. No compatible fleet at the exact 512 limit.
    reset(app);
    planet.id = 0;
    app.state.rgptPlan[0] = POINT16{10, 20};
    app.state.game.cPlayer = 1;
    app.state.game.cPlanMax = 1;
    planet.fStarbase = 1;
    bases[0].hul.ihuldef = ihuldefOrbitalFort;
    app.state.rgplr[0].cFleet = 512;
    app.state.cFleet = 512;
    ships[0].cBuilt = ships[0].cExist = 512;
    for (int i = 0; i < 512; i++) {
        memset(&fleetBodies[i], 0, sizeof(FLEET));
        memset(orderStorage[i].data, 0, sizeof(orderStorage[i].data));
        fleetSlots[i] = &fleetBodies[i];
        fleetBodies[i].SetIfl(i);
        fleetBodies[i].iPlayer = 0;
        fleetBodies[i].SetIplr(0);
        fleetBodies[i].idPlanet = idPlanetDeepSpace;
        fleetBodies[i].rgcsh[0] = 1;
        fleetBodies[i].pt = POINT16{99, 99};
        fleetBodies[i].lpplord = LpStartPl<PLORD, ORDER>(std::as_writable_bytes(std::span{orderStorage[i].data, static_cast<std::size_t>(sizeof(orderStorage[i].data))}));
        fleetBodies[i].cord = 1;
        fleetBodies[i].lpplord->iordMac = 1;
        fleetBodies[i].lpplord->rgord()[0].pt = fleetBodies[i].pt;
    }
    planet.lpplprod = LpplAlloc<PLPROD>(app, sizeof(PROD), 1, htOrd);
    planet.lpplprod->iprodMac = 1;
    planet.lpplprod->rgprod()[0] = row(1, 0, 2, 0);
    Produce(app);
    CHECK(!planet.lpplprod && ships[0].cBuilt == 512 && ships[0].cExist == 512 && app.state.rgplr[0].lResLastYear == 90 && planet.rgwtMin[0] == 10 && !newFleets);
    reset(app);
    cap = 2;
    operableCap = 5;
    planet.lpplprod = LpplAlloc<PLPROD>(app, sizeof(PROD), 1, htOrd);
    planet.lpplprod->iprodMac = 1;
    planet.lpplprod->rgprod()[0] = row(5, 7, 1, 0);
    Produce(app);
    CHECK(planet.cFactories == 2 && app.state.rgplr[0].lResLastYear == 50 && !planet.lpplprod);
    // The next row must see the regenerated surface stock in this same turn.
    reset(app);
    quote[0] = 2;
    planet.lpplprod = LpplAlloc<PLPROD>(app, sizeof(PROD), 2, htOrd);
    planet.lpplprod->iprodMac = 2;
    planet.lpplprod->rgprod()[0] = row(1, iobjGenesis, grobjPlanet, 99);
    planet.lpplprod->rgprod()[1] = row(1, mdIdleDefense, grobjPlanet, 0);
    Produce(app);
    CHECK(randomCalls == 12 && planet.rgwtMin[0] == 0 && planet.rgwtMin[1] == 0 && planet.rgwtMin[2] == 0);
    CHECK(planet.cDefenses == 0 && planet.lpplprod && planet.lpplprod->iprodMac == 1);
    CHECK(planet.lpplprod->rgprod()[0].iItem == mdIdleDefense && planet.lpplprod->rgprod()[0].pct < 100);
    reset(app);
    printf("Construction effects linked fixtures: %d assertions passed\n", checks);
    return 0;
}
