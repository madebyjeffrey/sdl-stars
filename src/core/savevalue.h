#ifndef STARS_SAVEVALUE_H
#define STARS_SAVEVALUE_H
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>
#endif

// Format-neutral owned field values. Record schemas supply the field names,
// integer domains and relationships; unknown fields are never silently dropped.
struct SAVEVALUE {
    using ARRAY = std::vector<SAVEVALUE>;
    using OBJECT = std::map<std::string, SAVEVALUE, std::less<>>;
    std::variant<std::nullptr_t, bool, std::int64_t, std::string, ARRAY, OBJECT> value = nullptr;
    SAVEVALUE() = default;
    SAVEVALUE(std::int64_t n) : value(n) {}
    SAVEVALUE(bool f) : value(f) {}
    SAVEVALUE(std::string sz) : value(std::move(sz)) {}
    SAVEVALUE(const char *psz) : value(std::string(psz)) {}
    static SAVEVALUE Array() {
        SAVEVALUE v;
        v.value = ARRAY{};
        return v;
    }
    static SAVEVALUE Object() {
        SAVEVALUE v;
        v.value = OBJECT{};
        return v;
    }
    SAVEVALUE       &operator[](std::string_view sz) { return std::get<OBJECT>(value)[std::string(sz)]; }
    const SAVEVALUE &At(std::string_view sz) const {
        const auto &obj = std::get<OBJECT>(value);
        const auto  it = obj.find(sz);
        if (it == obj.end())
            throw std::invalid_argument("missing field: " + std::string(sz));
        return it->second;
    }
    std::int64_t       Number() const { return std::get<std::int64_t>(value); }
    const std::string &String() const { return std::get<std::string>(value); }
    bool               operator==(const SAVEVALUE &) const = default;
};
// Shared text codec; callers own their document schema and validation.
std::optional<SAVEVALUE> SaveValueFromJson(std::string_view sz, std::string *pszError = nullptr);
std::optional<std::string> JsonFromSaveValue(const SAVEVALUE &value, std::string *pszError = nullptr);
// RFC 8949, self-described CBOR, using the same bounded integer-only value model.
std::optional<SAVEVALUE> SaveValueFromCbor(std::string_view rgb, std::string *pszError = nullptr);
std::optional<std::string> CborFromSaveValue(const SAVEVALUE &value, std::string *pszError = nullptr);
#endif
