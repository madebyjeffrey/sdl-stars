#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
import stars.core;

namespace {
constexpr std::size_t cbMax = 64 * 1024 * 1024, cMax = 2000000;
void                  Require(bool f) {
    if (!f)
        throw std::invalid_argument("invalid or unsupported CBOR save value");
}
class CBORREADER {
    std::string_view rgb;
    std::size_t      ib = 3, cValues = 0;
    unsigned         Byte() {
        Require(ib < rgb.size());
        return static_cast<unsigned char>(rgb[ib++]);
    }
    std::uint64_t Argument(unsigned n) {
        if (n < 24)
            return n;
        Require(n <= 27);
        std::uint64_t value = 0;
        for (unsigned i = 0; i < (1u << (n - 24)); i++)
            value = (value << 8) | Byte();
        return value;
    }
    SAVEVALUE Value(unsigned depth) {
        Require(depth <= 64 && ++cValues <= cMax);
        const auto head = Byte(), major = head >> 5, info = head & 31;
        if (major == 7) {
            if (info == 20 || info == 21)
                return SAVEVALUE(info == 21);
            Require(info == 22);
            return {};
        }
        const auto n = Argument(info);
        if (major <= 1) {
            Require(n <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()));
            return SAVEVALUE(major == 0 ? static_cast<std::int64_t>(n) : -1 - static_cast<std::int64_t>(n));
        }
        if (major == 3) {
            Require(n <= rgb.size() - ib);
            std::string sz(rgb.substr(ib, static_cast<std::size_t>(n)));
            ib += n;
            Require(FUtf8Valid(sz));
            return SAVEVALUE(std::move(sz));
        }
        Require((major == 4 || major == 5) && n <= cMax - cValues);
        auto v = major == 4 ? SAVEVALUE::Array() : SAVEVALUE::Object();
        for (std::uint64_t i = 0; i < n; i++) {
            if (major == 4)
                std::get<SAVEVALUE::ARRAY>(v.value).push_back(Value(depth + 1));
            else {
                auto key = Value(depth + 1);
                Require(std::holds_alternative<std::string>(key.value));
                auto item = Value(depth + 1);
                Require(std::get<SAVEVALUE::OBJECT>(v.value).emplace(key.String(), std::move(item)).second);
            }
        }
        return v;
    }

  public:
    explicit CBORREADER(std::string_view bytes) : rgb(bytes) {}
    SAVEVALUE Read() {
        Require(rgb.size() <= cbMax && rgb.starts_with("\xd9\xd9\xf7"));
        auto v = Value(0);
        Require(ib == rgb.size());
        return v;
    }
};
class CBORWRITER {
    std::string rgb = "\xd9\xd9\xf7";
    std::size_t cValues = 0;
    void        Byte(unsigned n) {
        Require(rgb.size() < cbMax);
        rgb += static_cast<char>(n);
    }
    void Head(unsigned major, std::uint64_t n) {
        unsigned cb = n <= 255 ? 1 : n <= 65535 ? 2 : n <= 0xffffffffULL ? 4 : 8;
        if (n < 24) {
            Byte((major << 5) | static_cast<unsigned>(n));
            return;
        }
        Byte((major << 5) | (cb == 1 ? 24 : cb == 2 ? 25 : cb == 4 ? 26 : 27));
        for (unsigned i = cb; i != 0; i--)
            Byte(static_cast<unsigned>((n >> ((i - 1) * 8)) & 255));
    }
    void Value(const SAVEVALUE &v, unsigned depth) {
        Require(depth <= 64 && ++cValues <= cMax);
        if (std::holds_alternative<std::nullptr_t>(v.value))
            Byte(246);
        else if (const auto *p = std::get_if<bool>(&v.value))
            Byte(*p ? 245 : 244);
        else if (const auto *p = std::get_if<std::int64_t>(&v.value))
            Head(*p < 0 ? 1 : 0, *p < 0 ? static_cast<std::uint64_t>(-(*p + 1)) : static_cast<std::uint64_t>(*p));
        else if (const auto *p = std::get_if<std::string>(&v.value)) {
            Require(FUtf8Valid(*p) && p->size() <= cbMax - rgb.size());
            Head(3, p->size());
            Require(p->size() <= cbMax - rgb.size());
            rgb += *p;
        } else if (const auto *p = std::get_if<SAVEVALUE::ARRAY>(&v.value)) {
            Head(4, p->size());
            for (const auto &item : *p)
                Value(item, depth + 1);
        } else {
            const auto &obj = std::get<SAVEVALUE::OBJECT>(v.value);
            Head(5, obj.size());
            for (const auto &[key, item] : obj) {
                Value(SAVEVALUE(key), depth + 1);
                Value(item, depth + 1);
            }
        }
    }

  public:
    std::string Write(const SAVEVALUE &v) {
        Value(v, 0);
        return std::move(rgb);
    }
};
} // namespace
std::optional<SAVEVALUE> SaveValueFromCbor(std::string_view rgb, std::string *pszError) {
    if (pszError)
        pszError->clear();
    try {
        return CBORREADER(rgb).Read();
    } catch (const std::exception &e) {
        if (pszError)
            *pszError = e.what();
        return std::nullopt;
    }
}
std::optional<std::string> CborFromSaveValue(const SAVEVALUE &v, std::string *pszError) {
    if (pszError)
        pszError->clear();
    try {
        return CBORWRITER().Write(v);
    } catch (const std::exception &e) {
        if (pszError)
            *pszError = e.what();
        return std::nullopt;
    }
}
