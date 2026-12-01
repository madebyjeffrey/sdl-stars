#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>
import stars.core;

static bool FReadSaveText(APPSESSION &app, std::span<const std::byte> rgb, NATIVEBYTEREADER &input, SAVETEXT &name) {
    char sz[32];
    const auto cb = FReadUserString(app, rgb.subspan(input.CbRead()), sz);
    if (!cb) return false;
    name.fPacked = rgb[input.CbRead()] != std::byte{0};
    name.sz = sz;
    return input.FSkip(*cb);
}

static bool FWriteSaveText(APPSESSION &app, NATIVEBYTEWRITER &output, const SAVETEXT &name) {
    std::byte rgb[31];
    if (name.sz.size() > 31 || name.sz.find('\0') != std::string::npos || !FUtf8Valid(name.sz)) return false;
    if (name.fPacked) {
        const auto cb = FCompressUserString(app, name.sz, rgb);
        return cb && *cb != 0 && output.FWriteU8(static_cast<std::uint8_t>(*cb)) && output.FWriteBytes(std::span(rgb).first(*cb));
    }
    return output.FWriteU8(0) && output.FWriteBytes(std::as_bytes(std::span(name.sz.data(), name.sz.size()))) && output.FWriteU8(0);
}

static bool FReadSaveMinerals(NATIVEBYTEREADER &input, SAVEMINERALS &minerals, std::size_t c) {
    std::uint8_t b;
    std::uint16_t w;
    for (std::size_t i = 0; i < c; i++) {
        switch ((minerals.grWidth >> (2 * i)) & 3) {
        case 0: break;
        case 1: if (!input.FReadU8(b)) return false; minerals.rgwt[i] = b; break;
        case 2: if (!input.FReadU16Le(w)) return false; minerals.rgwt[i] = w; break;
        case 3: if (!input.FReadI32Le(minerals.rgwt[i])) return false; break;
        }
    }
    return true;
}

static bool FWriteSaveMinerals(NATIVEBYTEWRITER &output, const SAVEMINERALS &minerals, std::size_t c) {
    for (std::size_t i = 0; i < c; i++) {
        switch ((minerals.grWidth >> (2 * i)) & 3) {
        case 0: if (minerals.rgwt[i] != 0) return false; break;
        case 1:
            if (minerals.rgwt[i] < 0 || minerals.rgwt[i] > 255 || !output.FWriteU8(static_cast<std::uint8_t>(minerals.rgwt[i]))) return false;
            break;
        case 2:
            if (minerals.rgwt[i] < 0 || minerals.rgwt[i] > 65535 || !output.FWriteU16Le(static_cast<std::uint16_t>(minerals.rgwt[i]))) return false;
            break;
        case 3: if (!output.FWriteI32Le(minerals.rgwt[i])) return false; break;
        }
    }
    return true;
}

static std::optional<SAVEPLANET> ReadSavePlanet(RecordType rt, std::span<const std::byte> rgb) {
    SAVEPLANET pl;
    SAVEPLANETENV env;
    SAVEMINERALS minerals;
    std::uint8_t b;
    std::uint16_t w;
    std::uint32_t dw;
    std::int16_t turn;
    NATIVEBYTEREADER input(rgb);
    if (!FDecodePlanetPrefix(rgb, pl.prefix) || !input.FSkip(cbWirePlanet)) return std::nullopt;
    if (pl.prefix.det > detMinimal) {
        if (!input.FReadU8(env.grLevel)) return std::nullopt;
        for (std::size_t i = 0; i < 3; i++) {
            if ((env.grLevel >> (2 * i)) & 3) {
                if (!input.FReadU8(env.rgpctMinLevel[i])) return std::nullopt;
            }
        }
        if (!input.FReadBytes(std::as_writable_bytes(std::span(env.rgMinConc))) ||
            !input.FReadBytes(std::as_writable_bytes(std::span(env.rgEnvVar)))) return std::nullopt;
        if (pl.prefix.fIncEVO) {
            env.rgEnvVarOrig.emplace();
            if (!input.FReadBytes(std::as_writable_bytes(std::span(*env.rgEnvVarOrig)))) return std::nullopt;
        }
        if (pl.prefix.iPlayer != iplrNone) {
            if (!input.FReadU16Le(w)) return std::nullopt;
            env.wGuesses = w;
        }
        pl.environment = env;
        if (pl.prefix.det > detSome && pl.prefix.fIncSurfMin) {
            if (!input.FReadU8(b)) return std::nullopt;
            minerals.grWidth = b;
            if (!FReadSaveMinerals(input, minerals, 4)) return std::nullopt;
            pl.minerals = minerals;
        }
    }
    if (rt == rtPlanetB) {
        if (pl.prefix.fStarbase) {
            if (!input.FReadU8(b)) return std::nullopt;
            pl.isb = b;
        }
        if (input.CbRemaining() == 2) {
            input.FReadI16Le(turn);
            pl.turn = turn;
        }
    } else {
        if (pl.prefix.fIncImp) {
            pl.rgImprovements.emplace();
            if (!input.FReadBytes(std::as_writable_bytes(std::span(*pl.rgImprovements)))) return std::nullopt;
        }
        if (pl.prefix.iPlayer != iplrNone) {
            if (pl.prefix.fStarbase) {
                if (!input.FReadU32Le(dw)) return std::nullopt;
                pl.lStarbase = dw;
            }
            if (pl.prefix.fRouting) {
                if (!input.FReadU16Le(w)) return std::nullopt;
                pl.wRouting = w;
            }
        }
    }
    if (input.CbRemaining() != 0) return std::nullopt;
    return pl;
}

static std::optional<SAVEFLEET> ReadSaveFleet(std::span<const std::byte> rgb) {
    SAVEFLEET fl;
    SAVEMINERALS minerals;
    SAVEFLEETDETAIL detail;
    SAVEFLEETOBSERVATION observation;
    std::uint8_t b;
    NATIVEBYTEREADER input(rgb);
    if (!input.FReadI16Le(fl.id) || !input.FReadI16Le(fl.iPlayer) || !input.FReadU16Le(fl.wFlags) ||
        !input.FReadI16Le(fl.idPlanet) || !input.FReadI16Le(fl.pt.x) || !input.FReadI16Le(fl.pt.y) || !input.FReadU16Le(fl.grShips)) return std::nullopt;
    for (std::size_t i = 0; i < 16; i++) {
        if (fl.grShips & (1u << i)) {
            if (fl.wFlags & (1u << 11)) {
                if (!input.FReadU8(b)) return std::nullopt;
                fl.rgcsh[i] = b;
            } else if (!input.FReadI16Le(fl.rgcsh[i])) return std::nullopt;
        }
    }
    if ((fl.wFlags & 255) >= detMore) {
        if (!input.FReadU16Le(minerals.grWidth) || !FReadSaveMinerals(input, minerals, 5)) return std::nullopt;
        fl.cargo = minerals;
    }
    if ((fl.wFlags & 255) < detAll) {
        if (!input.FReadI32Le(observation.dirLong) || !input.FReadI32Le(observation.wtFleet)) return std::nullopt;
        fl.detail = observation;
    } else {
        if (!input.FReadU16Le(detail.grDamage)) return std::nullopt;
        for (std::size_t i = 0; i < 16; i++) {
            if ((detail.grDamage & (1u << i)) && !input.FReadU16Le(detail.rgDamage[i])) return std::nullopt;
        }
        if (!input.FReadU8(detail.iplan) || !input.FReadU8(detail.cord)) return std::nullopt;
        fl.detail = detail;
    }
    if (input.CbRemaining() != 0) return std::nullopt;
    return fl;
}

static std::optional<SAVEBODY> DecodeSaveBody(APPSESSION &app, RecordType rt, std::span<const std::byte> rgb) {
    NATIVEBYTEREADER input(rgb);
    std::uint8_t b;
    std::uint16_t w;
    std::int32_t l;
    switch (static_cast<std::uint16_t>(rt)) {
    case rtBOF: {
        RTBOF header{};
        if (rgb.size() == cbWireBof && FDecodeBof(rgb, header)) return header;
        break;
    }
    case rtPlr: {
        SAVEPLAYER player;
        PLAYER plr{};
        if (!FDecodePlayer(rgb, plr, cbWirePlayerPartial)) break;
        player.iPlayer = plr.iPlayer; player.cShDef = plr.cShDef; player.cPlanet = plr.cPlanet;
        player.cFleet = plr.cFleet; player.cshdefSB = plr.cshdefSB; player.wMdPlr = plr.wMdPlr();
        if (plr.det == detAll) {
            if (!FDecodePlayer(rgb, plr, cbWirePlayerPrefix) || !input.FSkip(cbWirePlayerPrefix) || !input.FReadU8(b)) break;
            // Preserve precisely the relation bytes, including historical counts.
            player.rgmdRelation.resize(b);
            if (!input.FReadBytes(std::as_writable_bytes(std::span(player.rgmdRelation)))) break;
            player.plrDetail = plr;
        } else if (!input.FSkip(cbWirePlayerPartial)) break;
        if (!FReadSaveText(app, rgb, input, player.name) || !FReadSaveText(app, rgb, input, player.names) || input.CbRemaining() != 0) break;
        return player;
    }
    case rtShDef: {
        SAVEDESIGN design;
        SAVEDESIGNDETAIL detail;
        HS hs{};
        std::uint16_t dp;
        if (!input.FReadU16Le(design.wFlags) || !input.FReadU8(design.ihuldef) || !input.FReadU8(design.ibmp) || !input.FReadU16Le(dp)) break;
        if ((design.wFlags & 255) == detAll) {
            detail.dp = dp;
            if (!input.FReadU8(b) || b > 16 || !input.FReadU16Le(detail.turn) || !input.FReadU32Le(detail.cBuilt) || !input.FReadU32Le(detail.cExist)) break;
            for (std::size_t i = 0; i < b; i++) {
                if (!FDecodeHs(rgb.subspan(input.CbRead()), hs) || !input.FSkip(cbWireHs)) return std::nullopt;
                detail.rghs.push_back(hs);
            }
            design.detail = detail;
        } else design.wtEmpty = dp;
        if (!FReadSaveText(app, rgb, input, design.name) || input.CbRemaining() != 0) break;
        return design;
    }
    case rtPlanet: case rtPlanetB: {
        const auto pl = ReadSavePlanet(rt, rgb);
        if (pl) return *pl;
        break;
    }
    case rtFleetA: case rtFleetB: {
        const auto fl = ReadSaveFleet(rgb);
        if (fl) return *fl;
        break;
    }
    case rtProdQ: {
        SAVEQUEUE queue;
        if (rgb.size() % cbWireProd != 0) break;
        queue.rgprod.resize(rgb.size() / cbWireProd);
        for (std::size_t i = 0; i < queue.rgprod.size(); i++) FDecodeProd(rgb.subspan(i * cbWireProd), queue.rgprod[i]);
        return queue;
    }
    case rtOrderA: case rtOrderB: {
        SAVEWAYPOINT waypoint;
        if (rt == rtOrderA && rgb.size() == cbWireOrder && FDecodeOrder(rgb, waypoint.ord)) return waypoint;
        if (rt == rtOrderB && rgb.size() == cbWireOrderHeader && FDecodeOrderHeader(rgb, waypoint.ord)) return waypoint;
        break;
    }
    case rtBtlPlan: {
        SAVEBATTLEPLAN plan;
        if (rgb.size() < 2) break;
        // The existing codec reads four bytes, including the target word absent
        // in a deletion record. Supply only an explicitly zeroed local tail.
        std::array<std::byte, cbWireBattlePlan> prefix{};
        std::copy_n(rgb.begin(), std::min(rgb.size(), prefix.size()), prefix.begin());
        FDecodeBattlePlanPrefix(prefix, plan.plan);
        if (plan.plan.fDelete) { if (rgb.size() == 2) return plan; break; }
        if (!input.FSkip(4)) break;
        plan.name.emplace();
        if (FReadSaveText(app, rgb, input, *plan.name) && input.CbRemaining() == 0) return plan;
        break;
    }
    case rtString: {
        SAVETEXT name;
        if (FReadSaveText(app, rgb, input, name) && input.CbRemaining() == 0) return name;
        break;
    }
    case rtScore: { SCOREX sx{}; if (rgb.size() == cbWireScoreX && FDecodeScoreX(rgb, sx)) return sx; break; }
    case rtThing: {
        THING th{};
        if (rgb.size() == cbWireThing && FDecodeThing(rgb, th)) return th;
        if (rgb.size() == 2 && input.FReadU16Le(w)) return SAVEWORD{w};
        break;
    }
    case rtHistHdr: { RTHISTHDR header{}; if (rgb.size() == cbWireHistHdr && FDecodeRtHistHdr(rgb, header)) return header; break; }
    case static_cast<RecordType>(9): { RTLOGHDR header{}; if (rgb.size() == cbWireLogHdr && FDecodeLogHdr(rgb, header)) return header; break; }
    case rtEOF:
        if (rgb.empty()) return SAVEEMPTY{};
        if (rgb.size() == 2 && input.FReadU16Le(w)) return SAVEWORD{w};
        break;
    case rtLogResearch:
        if (rgb.size() == 2 && input.FReadU16Le(w)) return SAVEWORD{w};
        break;
    case rtChgPassword:
        if (rgb.size() == 4 && input.FReadI32Le(l)) return SAVEDWORD{l};
        break;
    default: break;
    }
    return std::nullopt;
}

std::optional<std::vector<std::byte>> EncodeBinarySaveRecord(APPSESSION &app, const SAVERECORD &record) {
    if (const auto *extended = std::get_if<SAVEEXTENDED>(&record.body)) return EncodeSaveFields(app, record.rt, extended->fields);
    std::array<std::byte, 1024> rgb{}, fixed{};
    NATIVEBYTEWRITER output(rgb);
    bool f = true;
    const RecordType rt = record.rt;
    if (static_cast<std::uint16_t>(rt) > 63) return std::nullopt;
    const auto append = [&](std::size_t cb, bool fEncoded) { return fEncoded && output.FWriteBytes(std::span(fixed).first(cb)); };
    if (const auto *p = std::get_if<SAVELEGACY285>(&record.body)) {
        f = output.FWriteBytes(p->rgb);
    } else if (const auto *p = std::get_if<RTBOF>(&record.body)) {
        f = rt == rtBOF && append(cbWireBof, FEncodeBof(*p, fixed));
    } else if (const auto *p = std::get_if<SAVEPLAYER>(&record.body)) {
        PLAYER plr = p->plrDetail.value_or(PLAYER{});
        plr.iPlayer = p->iPlayer; plr.cShDef = p->cShDef; plr.cPlanet = p->cPlanet;
        plr.cFleet = p->cFleet; plr.cshdefSB = p->cshdefSB; plr.SetWMdPlr(p->wMdPlr);
        if (rt != rtPlr || p->cFleet > 4095 || p->cshdefSB > 15 || p->plrDetail.has_value() != (plr.det == detAll) || p->rgmdRelation.size() > 255) return std::nullopt;
        f = append(p->plrDetail ? cbWirePlayerPrefix : cbWirePlayerPartial, FEncodePlayer(plr, fixed));
        if (p->plrDetail) f = f && output.FWriteU8(static_cast<std::uint8_t>(p->rgmdRelation.size())) && output.FWriteBytes(std::as_bytes(std::span(p->rgmdRelation)));
        else if (!p->rgmdRelation.empty()) return std::nullopt;
        f = f && FWriteSaveText(app, output, p->name) && FWriteSaveText(app, output, p->names);
    } else if (const auto *p = std::get_if<SAVEDESIGN>(&record.body)) {
        if (rt != rtShDef || p->detail.has_value() != ((p->wFlags & 255) == detAll) || p->wtEmpty.has_value() == p->detail.has_value()) return std::nullopt;
        f = output.FWriteU16Le(p->wFlags) && output.FWriteU8(p->ihuldef) && output.FWriteU8(p->ibmp);
        if (p->detail) {
            const auto &d = *p->detail;
            if (d.rghs.size() > 16) return std::nullopt;
            f = f && output.FWriteU16Le(d.dp) && output.FWriteU8(static_cast<std::uint8_t>(d.rghs.size())) &&
                output.FWriteU16Le(d.turn) && output.FWriteU32Le(d.cBuilt) && output.FWriteU32Le(d.cExist);
            for (const auto &hs : d.rghs) f = f && append(cbWireHs, FEncodeHs(hs, fixed));
        } else f = f && output.FWriteU16Le(*p->wtEmpty);
        f = f && FWriteSaveText(app, output, p->name);
    } else if (const auto *p = std::get_if<SAVEPLANET>(&record.body)) {
        if ((rt != rtPlanet && rt != rtPlanetB) || p->environment.has_value() != (p->prefix.det > detMinimal)) return std::nullopt;
        f = append(cbWirePlanet, FEncodePlanetPrefix(p->prefix, fixed));
        if (p->environment) {
            const auto &e = *p->environment;
            if (e.rgEnvVarOrig.has_value() != bool(p->prefix.fIncEVO) || e.wGuesses.has_value() != (p->prefix.iPlayer != iplrNone)) return std::nullopt;
            f = f && output.FWriteU8(e.grLevel);
            for (std::size_t i = 0; i < 3; i++) {
                if ((e.grLevel >> (2 * i)) & 3) f = f && output.FWriteU8(e.rgpctMinLevel[i]);
                else if (e.rgpctMinLevel[i] != 0) return std::nullopt;
            }
            f = f && output.FWriteBytes(std::as_bytes(std::span(e.rgMinConc))) && output.FWriteBytes(std::as_bytes(std::span(e.rgEnvVar)));
            if (e.rgEnvVarOrig) f = f && output.FWriteBytes(std::as_bytes(std::span(*e.rgEnvVarOrig)));
            if (e.wGuesses) f = f && output.FWriteU16Le(*e.wGuesses);
        }
        if (p->minerals.has_value() != (p->prefix.det > detSome && p->prefix.fIncSurfMin)) return std::nullopt;
        if (p->minerals) {
            if (p->minerals->grWidth > 255) return std::nullopt;
            f = f && output.FWriteU8(static_cast<std::uint8_t>(p->minerals->grWidth)) && FWriteSaveMinerals(output, *p->minerals, 4);
        }
        if (rt == rtPlanetB) {
            if (p->isb.has_value() != bool(p->prefix.fStarbase) || p->rgImprovements || p->lStarbase || p->wRouting) return std::nullopt;
            if (p->isb) f = f && output.FWriteU8(*p->isb);
            if (p->turn) f = f && output.FWriteI16Le(*p->turn);
        } else {
            if (p->isb || p->turn || p->rgImprovements.has_value() != bool(p->prefix.fIncImp) ||
                p->lStarbase.has_value() != (p->prefix.iPlayer != iplrNone && p->prefix.fStarbase) ||
                p->wRouting.has_value() != (p->prefix.iPlayer != iplrNone && p->prefix.fRouting)) return std::nullopt;
            if (p->rgImprovements) f = f && output.FWriteBytes(std::as_bytes(std::span(*p->rgImprovements)));
            if (p->lStarbase) f = f && output.FWriteU32Le(*p->lStarbase);
            if (p->wRouting) f = f && output.FWriteU16Le(*p->wRouting);
        }
    } else if (const auto *p = std::get_if<SAVEFLEET>(&record.body)) {
        if ((rt != rtFleetA && rt != rtFleetB) || p->cargo.has_value() != ((p->wFlags & 255) >= detMore)) return std::nullopt;
        f = output.FWriteI16Le(p->id) && output.FWriteI16Le(p->iPlayer) && output.FWriteU16Le(p->wFlags) &&
            output.FWriteI16Le(p->idPlanet) && output.FWriteI16Le(p->pt.x) && output.FWriteI16Le(p->pt.y) && output.FWriteU16Le(p->grShips);
        for (std::size_t i = 0; i < 16; i++) {
            if (p->grShips & (1u << i)) {
                if (p->wFlags & (1u << 11)) {
                    if (p->rgcsh[i] < 0 || p->rgcsh[i] > 255) return std::nullopt;
                    f = f && output.FWriteU8(static_cast<std::uint8_t>(p->rgcsh[i]));
                } else f = f && output.FWriteI16Le(p->rgcsh[i]);
            } else if (p->rgcsh[i] != 0) return std::nullopt;
        }
        if (p->cargo) f = f && output.FWriteU16Le(p->cargo->grWidth) && FWriteSaveMinerals(output, *p->cargo, 5);
        if (const auto *d = std::get_if<SAVEFLEETDETAIL>(&p->detail)) {
            if ((p->wFlags & 255) < detAll || rt != rtFleetA) return std::nullopt;
            f = f && output.FWriteU16Le(d->grDamage);
            for (std::size_t i = 0; i < 16; i++) {
                if (d->grDamage & (1u << i)) f = f && output.FWriteU16Le(d->rgDamage[i]);
                else if (d->rgDamage[i] != 0) return std::nullopt;
            }
            f = f && output.FWriteU8(d->iplan) && output.FWriteU8(d->cord);
        } else {
            if ((p->wFlags & 255) >= detAll) return std::nullopt;
            const auto &observation = std::get<SAVEFLEETOBSERVATION>(p->detail);
            f = f && output.FWriteI32Le(observation.dirLong) && output.FWriteI32Le(observation.wtFleet);
        }
    } else if (const auto *p = std::get_if<SAVEQUEUE>(&record.body)) {
        if (rt != rtProdQ || p->rgprod.size() > fixed.size() / cbWireProd) return std::nullopt;
        f = append(p->rgprod.size() * cbWireProd, FEncodeProdQueue(p->rgprod, fixed));
    } else if (const auto *p = std::get_if<SAVEWAYPOINT>(&record.body)) {
        if (rt == rtOrderA) f = append(cbWireOrder, FEncodeOrder(p->ord, fixed));
        else if (rt == rtOrderB) f = append(cbWireOrderHeader, FEncodeOrderHeader(p->ord, fixed));
        else return std::nullopt;
    } else if (const auto *p = std::get_if<SAVEBATTLEPLAN>(&record.body)) {
        if (rt != rtBtlPlan || p->name.has_value() == bool(p->plan.fDelete)) return std::nullopt;
        f = append(p->plan.fDelete ? 2 : cbWireBattlePlan, FEncodeBattlePlanPrefix(p->plan, fixed));
        if (p->name) f = f && FWriteSaveText(app, output, *p->name);
    } else if (const auto *p = std::get_if<SAVETEXT>(&record.body)) {
        f = rt == rtString && FWriteSaveText(app, output, *p);
    } else if (const auto *p = std::get_if<SCOREX>(&record.body)) {
        f = rt == rtScore && append(cbWireScoreX, FEncodeScoreX(*p, fixed));
    } else if (const auto *p = std::get_if<THING>(&record.body)) {
        f = rt == rtThing && append(cbWireThing, FEncodeThing(*p, fixed));
    } else if (const auto *p = std::get_if<RTHISTHDR>(&record.body)) {
        f = rt == rtHistHdr && append(cbWireHistHdr, FEncodeRtHistHdr(*p, fixed));
    } else if (const auto *p = std::get_if<RTLOGHDR>(&record.body)) {
        f = rt == 9 && append(cbWireLogHdr, FEncodeLogHdr(*p, fixed));
    } else if (const auto *p = std::get_if<SAVEWORD>(&record.body)) {
        f = (rt == rtEOF || rt == rtThing || rt == rtLogResearch) && output.FWriteU16Le(p->w);
    } else if (const auto *p = std::get_if<SAVEDWORD>(&record.body)) {
        f = rt == rtChgPassword && output.FWriteI32Le(p->l);
    } else f = rt == rtEOF;
    if (!f) return std::nullopt;
    return std::vector<std::byte>(rgb.begin(), rgb.begin() + output.CbWritten());
}

SAVERECORD CaptureSaveRecord(APPSESSION &app, RecordType rt, std::span<const std::byte> rgb) {
    if (rgb.size() > 1024 || static_cast<std::uint16_t>(rt) > 63) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    SAVERECORD record{rt, SAVELEGACY285{{rgb.begin(), rgb.end()}}};
    const auto body = DecodeSaveBody(app, rt, rgb);
    if (body) {
        SAVERECORD typed{rt, *body};
        const auto encoded = EncodeBinarySaveRecord(app, typed);
        // Preserve noncanonical producer images as explicit compatibility data,
        // never silently normalize bytes or discard an unmodeled tail.
        if (encoded && std::equal(encoded->begin(), encoded->end(), rgb.begin(), rgb.end())) return typed;
    }
    const auto fields = DecodeSaveFields(app, rt, rgb);
    if (fields) {
        const auto encoded = EncodeSaveFields(app, rt, *fields);
        if (encoded && std::equal(encoded->begin(), encoded->end(), rgb.begin(), rgb.end())) return {rt, SAVEEXTENDED{*fields, {}}};
    }
    return record;
}

void NormalizeSaveDocument(APPSESSION &app, SAVEDOCUMENT &document, std::optional<std::int16_t> idAi) {
    for (auto &segment : document.rgSegments) {
        auto owner = idAi;
        for (const auto &record : segment.rgRecords) {
            if (const auto *plr = std::get_if<SAVEPLAYER>(&record.body); plr && plr->iPlayer == segment.header.iPlayer)
                owner = static_cast<std::int16_t>((plr->wMdPlr >> 13) & 7);
        }
        if (!owner && app.state.game.lid == segment.header.lidGame && segment.header.iPlayer >= 0 && segment.header.iPlayer < app.state.game.cPlayer)
            owner = static_cast<std::int16_t>(app.state.rgplr[segment.header.iPlayer].idAi);
        for (std::size_t i = 0; i < segment.rgRecords.size(); i++) {
            const auto rt = segment.rgRecords[i].rt;
            if (rt != rtBtlData && rt != rtAiData) continue;
            if (const auto *ext = std::get_if<SAVEEXTENDED>(&segment.rgRecords[i].body); ext && !ext->rgcbParts.empty()) continue;
            std::vector<std::byte> rgb;
            std::vector<std::uint16_t> parts;
            std::size_t j = i;
            do {
                const auto encoded = EncodeBinarySaveRecord(app, segment.rgRecords[j]);
                if (!encoded || encoded->size() > 1023) break;
                rgb.insert(rgb.end(), encoded->begin(), encoded->end()); parts.push_back(static_cast<std::uint16_t>(encoded->size()));
                j++;
            } while (j < segment.rgRecords.size() && segment.rgRecords[j].rt == (rt == rtBtlData ? rtContinue : rtAiData));
            const auto fields = DecodeSaveFields(app, rt, rgb, owner);
            if (!fields || parts.empty()) continue;
            const auto encoded = EncodeSaveFields(app, rt, *fields);
            if (!encoded || *encoded != rgb) continue;
            segment.rgRecords[i].body = SAVEEXTENDED{*fields, std::move(parts)};
            segment.rgRecords.erase(segment.rgRecords.begin() + i + 1, segment.rgRecords.begin() + j);
        }
    }
}

namespace {
thread_local SAVEDOCUMENT *lpCapture;
thread_local APPSESSION *lpCaptureApp;
void CaptureDocumentRecord(APPSESSION &app, RecordType rt, std::span<const std::byte> rgb) {
    if (&app != lpCaptureApp) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    SAVERECORD record = CaptureSaveRecord(app, rt, rgb);
    if (rt == rtBOF) {
        const auto *header = std::get_if<RTBOF>(&record.body);
        if (!header || (!lpCapture->rgSegments.empty() &&
            (lpCapture->rgSegments.back().rgRecords.empty() || lpCapture->rgSegments.back().rgRecords.back().rt != rtEOF)))
            StarsThrowError(starsErrorFile, idsErrorWritingFile);
        lpCapture->rgSegments.push_back({*header, {}, {}});
    } else {
        if (lpCapture->rgSegments.empty() || (!lpCapture->rgSegments.back().rgRecords.empty() && lpCapture->rgSegments.back().rgRecords.back().rt == rtEOF))
            StarsThrowError(starsErrorFile, idsErrorWritingFile);
        lpCapture->rgSegments.back().rgRecords.push_back(std::move(record));
    }
}
class SAVECAPTUREGUARD {
    SAVEDOCUMENT *lpPrev;
    APPSESSION *lpPrevApp;
public:
    SAVECAPTUREGUARD(APPSESSION &app, SAVEDOCUMENT &document) : lpPrev(lpCapture), lpPrevApp(lpCaptureApp) { lpCapture = &document; lpCaptureApp = &app; }
    ~SAVECAPTUREGUARD() { lpCapture = lpPrev; lpCaptureApp = lpPrevApp; }
};
}

static bool FSaveDocumentEnvelope(const SAVEDOCUMENT &document) {
    if (document.rgSegments.empty()) return false;
    const auto &first = document.rgSegments.front().header;
    for (const auto &segment : document.rgSegments) {
        const auto &h = segment.header;
        if (std::memcmp(h.rgid, "J3J3", 4) != 0 || h.verMajor != 2 || h.verMinor != 85 || h.dt > dtRace ||
            h.lidGame != first.lidGame || h.dt != first.dt || h.iPlayer != first.iPlayer ||
            segment.rgRecords.empty() || segment.rgRecords.back().rt != rtEOF) return false;
        for (std::size_t i = 0; i < segment.rgRecords.size(); i++) {
            if (segment.rgRecords[i].rt == rtBOF || (segment.rgRecords[i].rt == rtEOF && i + 1 != segment.rgRecords.size())) return false;
        }
    }
    return document.rgSegments.size() == 1 || (first.dt == dtTurn && first.fMulti);
}

SAVEDOCUMENT CaptureSaveDocument(APPSESSION &app, const std::function<void()> &pfnProduce) {
    SAVEDOCUMENT document;
    RECORDIO io = RecordIO();
    io.pfnWriteRt = CaptureDocumentRecord;
    SAVECAPTUREGUARD capture(app, document);
    RECORDIOSCOPE records(io);
    pfnProduce();
    if (!FSaveDocumentEnvelope(document)) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    NormalizeSaveDocument(app, document);
    return document;
}

bool FValidateSaveDocument(APPSESSION &app, const SAVEDOCUMENT &document) {
    if (!FSaveDocumentEnvelope(document)) return false;
    for (const auto &segment : document.rgSegments) {
        if (segment.header.dt != dtXY && !segment.rgStars.empty()) return false;
        std::size_t cGame = 0;
        for (const auto &record : segment.rgRecords) {
            const auto rgb = EncodeBinarySaveRecord(app, record);
            // The legacy scratch buffer holds 1024 bytes; the ten-bit length
            // field can represent only 1023. A complete document must frame.
            if (!rgb) return false;
            if (record.rt == rtGame) {
                GAME game{};
                if (segment.header.dt != dtXY || !FDecodeGame(*rgb, game) || game.cPlanMax < 0 ||
                    game.cPlanMax > 999 || segment.rgStars.size() != static_cast<std::size_t>(game.cPlanMax)) return false;
                cGame++;
            }
            const auto *extended = std::get_if<SAVEEXTENDED>(&record.body);
            if (extended && !extended->rgcbParts.empty()) {
                if (record.rt != rtBtlData && record.rt != rtAiData) return false;
                if (extended->rgcbParts.front() < (record.rt == rtBtlData ? 14 : 2)) return false;
                std::size_t cb = 0;
                for (auto part : extended->rgcbParts) { if (part == 0 || part > 1023) return false; cb += part; }
                if (cb != rgb->size()) return false;
            } else if (rgb->size() > 1023) return false;
        }
        if (segment.header.dt == dtXY && cGame != 1) return false;
    }
    return true;
}

void WriteBinarySaveDocument(APPSESSION &app, const SAVEDOCUMENT &document) {
    // Validate all mutable values before publishing any bytes.
    if (!FValidateSaveDocument(app, document)) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    for (const auto &segment : document.rgSegments) {
        WriteBinarySaveRecord(app, {rtBOF, segment.header});
        for (const auto &record : segment.rgRecords) {
            WriteBinarySaveRecord(app, record);
            if (record.rt == rtGame) for (const auto &star : segment.rgStars) {
                std::byte rgb[cbWireStarpack];
                FEncodeStarpack(star, rgb); RgToStream(app, rgb);
            }
        }
    }
}

bool FWriteBinarySaveDocument(APPSESSION &app, std::string_view szPath, const SAVEDOCUMENT &document) {
    if (app.state.hf != -1 || app.state.saveStream || !FValidateSaveDocument(app, document)) return false;
    const bool fCodec = app.state.fSaveCodec;
    app.state.fSaveCodec = true;
    NATIVECLEANUPSCOPE restore([&]() noexcept { app.state.fSaveCodec = fCodec; });
    StarsRecoveryScope recovery;
    try {
        StreamOpen(app, szPath, mdCreate);
        StarsFileGuard close(app.state.hf);
        WriteBinarySaveDocument(app, document);
        return true;
    } catch (const StarsError &) {
        return false;
    }
}

std::optional<SAVEDOCUMENT> ReadBinarySaveDocument(APPSESSION &app, std::string_view szPath) {
    if (app.state.hf != -1 || app.state.saveStream) return std::nullopt;
    const bool fCodec = app.state.fSaveCodec;
    app.state.fSaveCodec = true;
    NATIVECLEANUPSCOPE restore([&]() noexcept { app.state.fSaveCodec = fCodec; });
    StarsRecoveryScope recovery;
    try {
        StreamOpen(app, szPath, mdRead);
        StarsFileGuard close(app.state.hf);
        return ReadOpenBinarySaveDocument(app);
    } catch (const StarsError &) {
        return std::nullopt;
    }
}

std::optional<SAVEDOCUMENT> ReadOpenBinarySaveDocument(APPSESSION &app) {
    StarsRecoveryScope recovery;
    try {
        if (LSeekFile(app.state.hf, 0, NATIVESEEKORIGIN::begin) != 0) return std::nullopt;
        const auto cbFile = CbFileSize(app.state.hf);
        if (!cbFile || *cbFile < cbWireBof + cbWireHdr) return std::nullopt;
        return CaptureSaveDocument(app, [&] {
            std::int64_t cbRead = 0;
            while (cbRead < *cbFile) {
                if (*cbFile - cbRead < cbWireHdr) StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
                ReadRt(app);
                cbRead += cbWireHdr + app.state.hdrCur.cb;
                if (cbRead > *cbFile) StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
                CaptureDocumentRecord(app, static_cast<RecordType>(app.state.hdrCur.rt),
                    std::as_bytes(std::span(app.state.rgbCur)).first(app.state.hdrCur.cb));
                if (app.state.hdrCur.rt == rtGame && lpCapture->rgSegments.back().header.dt == dtXY) {
                    GAME game{};
                    if (!FDecodeGame(std::as_bytes(std::span(app.state.rgbCur)).first(app.state.hdrCur.cb), game) || game.cPlanMax < 0 || game.cPlanMax > 999)
                        StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
                    for (int i = 0; i < game.cPlanMax; i++) {
                        std::byte rgb[cbWireStarpack]; STARPACK star{};
                        RgFromStream(app, rgb); FDecodeStarpack(rgb, star);
                        lpCapture->rgSegments.back().rgStars.push_back(star); cbRead += cbWireStarpack;
                    }
                }
            }
        });
    } catch (const StarsError &) { return std::nullopt; }
}
