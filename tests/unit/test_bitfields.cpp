#include <cstddef>
#include <array>
#include <span>
#include <cstdint>
#include <cstdio>
#include <vector>
#include <type_traits>
#include "acutest.h"
import stars.core;

// Frozen widths define valid domains. Retained storage bitfields also preserve
// truncation; migrated runtime fields use Boolean and ordinary integer semantics.
template<class T> inline constexpr bool fRuntimeFields = false;
#define RUNTIME_FIELDS(type) template<> inline constexpr bool fRuntimeFields<type> = true;
#include "runtime_field_types.inc"
#undef RUNTIME_FIELDS
template<class T> struct BITFIELDCONTRACT {
    const char *pszName;
    int cBits;
    bool fSigned;
    std::int64_t (*pfnRead)(const T &);
    std::int64_t (*pfnApply)(T &, int, std::int64_t);
};

static std::int64_t Normalize(std::int64_t value, int cBits, bool fSigned) {
    const std::int64_t cValues = std::int64_t{1} << cBits;
    const std::int64_t low = static_cast<std::uint64_t>(value) & (cValues - 1);
    return fSigned && low >= cValues / 2 ? low - cValues : low;
}

template<class T, std::size_t cFields>
static bool FCheckFields(const char *pszType, const BITFIELDCONTRACT<T> (&rgField)[cFields]) {
    T record{};
    std::int64_t rgExpected[cFields]{};
    std::int64_t expected, actual, result, operand;
    for (const auto &field : rgField) {
        if (field.pfnRead(record) != 0) {
            std::fprintf(stderr, "%s.%s is nonzero after value initialization\n", pszType, field.pszName);
            return false;
        }
    }
    for (std::size_t iField = 0; iField < cFields; ++iField) {
        const auto &field = rgField[iField];
        const std::int64_t cValues = std::int64_t{1} << field.cBits;
        // Every representable bit pattern, including the signed half, plus
        // overflow/underflow, sign transitions and source-integer boundaries.
        std::vector<std::int64_t> rgInput;
        for (std::int64_t value = 0; value < cValues; ++value)
            rgInput.push_back(value);
        for (std::int64_t value : {-cValues - 1, -cValues, -cValues + 1,
                                  -cValues / 2 - 1, -cValues / 2, std::int64_t{-1},
                                  cValues, cValues + 1, 2 * cValues - 1,
                                  std::int64_t{0x55555555}, std::int64_t{0xaaaaaaaa},
                                  std::int64_t{0xffffffff}, std::int64_t{-2147483648}})
            rgInput.push_back(value);
        // Exercise neighbours set as well as clear, without inspecting padding,
        // pointers, allocation headers or compiler-dependent storage units.
        for (std::size_t i = 0; i < cFields; ++i) {
            rgExpected[i] = Normalize(i % 3 == 0 ? 0 : (i % 3 == 1 ? -1 : 0x5555), rgField[i].cBits, rgField[i].fSigned);
            rgField[i].pfnApply(record, 0, rgExpected[i]);
        }
        for (const auto value : rgInput) {
            expected = Normalize(value, field.cBits, field.fSigned);
            result = field.pfnApply(record, 0, value);
            actual = field.pfnRead(record);
            if (actual != expected || result != expected) {
                std::fprintf(stderr, "%s.%s assignment input=%lld: value=%lld result=%lld expected=%lld\n",
                    pszType, field.pszName, static_cast<long long>(value), static_cast<long long>(actual),
                    static_cast<long long>(result), static_cast<long long>(expected));
                return false;
            }
            rgExpected[iField] = expected;
            for (std::size_t i = 0; i < cFields; ++i) {
                if (rgField[i].pfnRead(record) != rgExpected[i]) {
                    std::fprintf(stderr, "%s.%s assignment changed neighbour %s\n", pszType, field.pszName, rgField[i].pszName);
                    return false;
                }
            }
            // Compound arithmetic, bit toggles, and prefix/postfix operations
            // must retain truncation at each write, not just when saving.
            for (int op = 1; op <= 8; ++op) {
                operand = op == 3 ? cValues - 1 : 1;
                const auto before = expected;
                expected = Normalize(op == 3 ? (expected ^ operand) :
                    expected + (op == 2 || op == 5 || op == 7 ? -1 : 1), field.cBits, field.fSigned);
                result = field.pfnApply(record, op, operand);
                actual = field.pfnRead(record);
                if (actual != expected || result != (op == 6 || op == 7 ? before : expected)) {
                    std::fprintf(stderr, "%s.%s operation=%d input=%lld: value=%lld result=%lld expected=%lld\n",
                        pszType, field.pszName, op, static_cast<long long>(value), static_cast<long long>(actual),
                        static_cast<long long>(result), static_cast<long long>(expected));
                    return false;
                }
                rgExpected[iField] = expected;
                for (std::size_t i = 0; i < cFields; ++i) {
                    if (rgField[i].pfnRead(record) != rgExpected[i]) {
                        std::fprintf(stderr, "%s.%s operation=%d changed neighbour %s (input=%lld)\n",
                            pszType, field.pszName, op, rgField[i].pszName, static_cast<long long>(value));
                        return false;
                    }
                }
            }
        }
        // Copies must remain independent after a field is changed.
        T copy = record;
        rgField[iField].pfnApply(copy, 0, ~rgExpected[iField]);
        for (std::size_t i = 0; i < cFields; ++i) {
            if (rgField[i].pfnRead(record) != rgExpected[i] ||
                rgField[i].pfnRead(copy) != (i == iField ? Normalize(~rgExpected[i], field.cBits, field.fSigned) : rgExpected[i])) {
                std::fprintf(stderr, "%s.%s copy mutation changed %s unexpectedly\n", pszType, field.pszName, rgField[i].pszName);
                return false;
            }
        }
    }
    return true;
}

template<class T, std::size_t cFields>
static bool FCheckRuntimeFields(const char *pszType, const BITFIELDCONTRACT<T> (&rgField)[cFields]) {
    T record{};
    std::int64_t rgExpected[cFields]{};
    for (std::size_t iField = 0; iField < cFields; ++iField) {
        const auto &field = rgField[iField];
        const std::int64_t cValues = std::int64_t{1} << field.cBits;
        for (std::int64_t value = 0; value < cValues; ++value) {
            if (field.pfnApply(record, 0, value) != value || !record.FValidFields()) {
                std::fprintf(stderr, "%s.%s rejects valid value %lld\n", pszType, field.pszName, static_cast<long long>(value));
                return false;
            }
            rgExpected[iField] = value;
            for (std::size_t i = 0; i < cFields; ++i)
                if (rgField[i].pfnRead(record) != rgExpected[i]) return false;
        }
        if (field.cBits == 1) {
            for (const auto value : {-2, -1, 0, 1, 2}) {
                if (field.pfnApply(record, 0, value) != (value != 0) || !record.FValidFields()) return false;
            }
        } else if (field.cBits != 8 && field.cBits != 16) {
            // A value exceeding the former bit width remains visible and is
            // rejected by validation; it must not silently turn into zero.
            if (field.pfnApply(record, 0, cValues) != cValues || record.FValidFields()) {
                std::fprintf(stderr, "%s.%s failed upper-bound validation\n", pszType, field.pszName);
                return false;
            }
        }
        field.pfnApply(record, 0, cValues - 1);
        rgExpected[iField] = cValues - 1;
        T copy = record;
        field.pfnApply(copy, 0, 0);
        for (std::size_t i = 0; i < cFields; ++i) {
            if (rgField[i].pfnRead(record) != rgExpected[i] ||
                rgField[i].pfnRead(copy) != (i == iField ? 0 : rgExpected[i])) return false;
        }
    }
    return record.FValidFields();
}

template<class T, std::size_t cFields>
static bool FCheckContract(const char *pszType, const BITFIELDCONTRACT<T> (&rgField)[cFields]) {
    if constexpr (fRuntimeFields<T>) return FCheckRuntimeFields(pszType, rgField);
    else return FCheckFields(pszType, rgField);
}

// This is the access seam to adapt when a field becomes an accessor or a value
// object. Keep the frozen widths and expectations in bitfield_contract.inc.
#define BF_BEGIN(type) static void Test##type() { using T = type; const char *pszType = #type; const BITFIELDCONTRACT<T> rgField[] = {
#define BF_FIELD(name, bits, isSigned, type) \
    {#name, bits, isSigned, [](const T &record) -> std::int64_t { return record.name; }, \
        []<class R>(R &record, int op, std::int64_t value) -> std::int64_t { \
            if constexpr (fRuntimeFields<R>) { \
                using Field = decltype(record.name); \
                static_assert(std::is_same_v<Field, std::conditional_t<bits == 1, bool, \
                    std::conditional_t<(bits <= 8), std::uint8_t, std::uint16_t>>>); \
            } \
            if constexpr (std::is_same_v<decltype(record.name), bool>) { \
                return record.name = (value != 0); \
            } else switch (op) { \
            case 0: return record.name = static_cast<type>(value); \
            case 1: return record.name += static_cast<int>(value); \
            case 2: return record.name -= static_cast<int>(value); \
            case 3: return record.name ^= static_cast<int>(value); \
            case 4: return ++record.name; \
            case 5: return --record.name; \
            case 6: return record.name++; \
            case 7: return record.name--; \
            default: return record.name = record.name + 1; \
            } \
        }},
#define BF_END() }; TEST_CHECK(FCheckContract(pszType, rgField)); }
#include "bitfield_contract.inc"
#undef BF_BEGIN
#undef BF_FIELD
#undef BF_END

static void TestInvalidFieldsDoNotPublish() {
    std::array<std::byte, 256> rgb;
    PROD prod{};
    PROD rgprod[2]{};
    GAME game{};
    PLAYER plr{};
    SHDEF shdef{};
    SCOREX sx{};
    TOK tok{};
    BTLPLAN plan{};
    std::size_t ibName = 123;
    rgb.fill(std::byte{0xa5});
    const auto rgbBefore = rgb;
    prod.cItem = 1024;
    TEST_CHECK(!FEncodeProd(prod, rgb));
    rgprod[1].pct = 128;
    TEST_CHECK(!FEncodeProdQueue(rgprod, rgb));
    game.wGen = 8;
    TEST_CHECK(!FEncodeGame(game, rgb));
    plr.cFleet = 4096;
    TEST_CHECK(!FEncodePlayer(plr, rgb));
    shdef.ishdef = 32;
    TEST_CHECK(!FEncodeShDefFixed(shdef, rgb, ibName) && ibName == 123);
    sx.iPlayer = 32;
    TEST_CHECK(!FEncodeScoreX(sx, rgb));
    tok.spd = 16;
    TEST_CHECK(!FEncodeTok(tok, rgb));
    plan.iplrAttack = 32;
    TEST_CHECK(!FEncodeBattlePlanPrefix(plan, rgb));
    TEST_CHECK(rgb == rgbBefore);
}

#define BF_BEGIN(type) {#type, Test##type},
#define BF_FIELD(name, bits, isSigned, type)
#define BF_END()
TEST_LIST = {
    {"invalid runtime fields leave encoded output untouched", TestInvalidFieldsDoNotPublish},
#include "bitfield_contract.inc"
    {nullptr, nullptr}
};
#undef BF_BEGIN
#undef BF_FIELD
#undef BF_END
