#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>
import stars.filesystem;
#include <atomic>
import stars.encoding;

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <locale>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <system_error>
#include <utility>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

static bool FPath(std::string_view szPath) {
    if (!FUtf8Valid(szPath)) { errno = EILSEQ; return false; }
    return true;
}
static void SetError(const std::error_code &ec) {
    errno = ec.default_error_condition().value();
    if (errno == 0) errno = EIO;
}
static int CloseDescriptor(int fd) noexcept {
#ifdef _WIN32
    return _close(fd);
#else
    return close(fd);
#endif
}

struct NATIVEFILE {
    std::fstream stm;
    fs::path pth;
    int fd = -1;
    unsigned grfAccess = 0;
    bool fEof = false, fError = false, fDelete = false, fAppend = false;
    std::int64_t ib = 0;
    int mdLast = 0;
    std::uint64_t cErrors = 0;

    ~NATIVEFILE() noexcept {
        try { Close(); } catch (...) {}
    }
    int Fail(int err) noexcept { errno = err; fError = true; ++cErrors; return -1; }
    int Flush() {
        if (fd >= 0) return 0;
        if (!stm.is_open()) return Fail(EBADF);
        if (!(grfAccess & 2)) return 0;
        stm.clear(); stm.flush();
        return stm ? 0 : Fail(errno ? errno : EIO);
    }
    int Close() {
        int ret = 0;
        if (fd >= 0) { int fdClose = fd; fd = -1; ret = CloseDescriptor(fdClose); }
        if (stm.is_open()) {
            if (Flush() != 0) ret = -1;
            stm.clear(); stm.close();
            if (stm.fail()) ret = -1;
        }
        if (fDelete) { std::error_code ec; fs::remove(pth, ec); fDelete = false; }
        return ret;
    }
    bool Position(int md) {
        stm.clear();
        if (mdLast != 0 && mdLast != md) {
            if (md == 1) stm.seekg(ib); else stm.seekp(ib);
            if (!stm) { Fail(errno ? errno : EIO); return false; }
        }
        mdLast = md;
        return true;
    }
    std::int64_t Read(std::span<std::byte> rgb) {
        const std::size_t cb = rgb.size();
        std::int64_t got;
        std::uint64_t errorsBefore = cErrors;
        if (!(grfAccess & 1)) return Fail(EBADF);
        if (cb > static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max())) return Fail(EINVAL);
        if (fd >= 0) {
#ifdef _WIN32
            got = _read(fd, rgb.data(), static_cast<unsigned>((std::min)(cb, static_cast<std::size_t>(std::numeric_limits<int>::max()))));
#else
            got = read(fd, rgb.data(), cb);
#endif
            if (got < 0) return Fail(errno);
        } else {
            if (!Position(1)) return -1;
            errno = 0;
            stm.read(reinterpret_cast<char *>(rgb.data()), static_cast<std::streamsize>(cb));
            got = stm.gcount();
            if (stm.bad() || (static_cast<std::uint64_t>(got) < cb && errno != 0)) {
                Fail(errno ? errno : EIO); if (got == 0) return -1;
            }
        }
        ib += got;
        if (cErrors == errorsBefore && (fd >= 0 ? got == 0 && cb != 0 : stm.eof())) fEof = true;
        return got;
    }
    std::int64_t Write(std::span<const std::byte> rgb) {
        const std::size_t cb = rgb.size();
        std::int64_t put;
        if (!(grfAccess & 2)) return Fail(EBADF);
        if (cb > static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max())) return Fail(EINVAL);
        if (fd >= 0) {
#ifdef _WIN32
            put = _write(fd, rgb.data(), static_cast<unsigned>((std::min)(cb, static_cast<std::size_t>(std::numeric_limits<int>::max()))));
#else
            put = write(fd, rgb.data(), cb);
#endif
            if (put < 0) return Fail(errno);
        } else {
            if (!Position(2)) return -1;
            errno = 0;
            put = stm.rdbuf()->sputn(reinterpret_cast<const char *>(rgb.data()), static_cast<std::streamsize>(cb));
            if (static_cast<std::uint64_t>(put) < cb) Fail(errno ? errno : EIO);
        }
        ib += put;
        if (fAppend) ib = static_cast<std::int64_t>(stm.tellp());
        return put;
    }
    std::int64_t Seek(std::int64_t off, NATIVESEEKORIGIN origin) {
        std::int64_t pos;
        if (origin != NATIVESEEKORIGIN::begin && origin != NATIVESEEKORIGIN::current && origin != NATIVESEEKORIGIN::end) return Fail(EINVAL);
        if (fd >= 0) {
#ifdef _WIN32
            pos = _lseeki64(fd, off, static_cast<int>(origin));
#else
            pos = lseek(fd, off, static_cast<int>(origin));
#endif
            if (pos < 0) return Fail(errno);
        } else {
            auto dir = origin == NATIVESEEKORIGIN::begin ? std::ios::beg : origin == NATIVESEEKORIGIN::current ? std::ios::cur : std::ios::end;
            if (origin == NATIVESEEKORIGIN::current) {
                if ((off > 0 && ib > std::numeric_limits<std::int64_t>::max() - off) || (off < 0 && ib < std::numeric_limits<std::int64_t>::min() - off)) return Fail(EOVERFLOW);
                off += ib; dir = std::ios::beg;
            }
            stm.clear();
            if (grfAccess & 1) { stm.seekg(off, dir); pos = static_cast<std::int64_t>(stm.tellg()); }
            else { stm.seekp(off, dir); pos = static_cast<std::int64_t>(stm.tellp()); }
            if (!stm || pos < 0) return Fail(errno ? errno : EINVAL);
        }
        ib = pos; mdLast = 0; fEof = false;
        return pos;
    }
    std::int64_t Size() {
        if (fd >= 0) {
#ifdef _WIN32
            return _filelengthi64(fd);
#else
            struct stat st;
            return fstat(fd, &st) == 0 ? static_cast<std::int64_t>(st.st_size) : -1;
#endif
        }
        std::int64_t saved = ib;
        bool eofSaved = fEof;
        if (Flush() != 0) return -1;
        std::int64_t cb = Seek(0, NATIVESEEKORIGIN::end);
        if (cb < 0 || Seek(saved, NATIVESEEKORIGIN::begin) < 0) return -1;
        fEof = eofSaved;
        return cb;
    }
};

// All allocation/encoding/library failures are translated before the C boundary.
template <class R, class Fn> static R FileCall(NATIVEFILE *pf, R failure, Fn fn) noexcept {
    try { return fn(); }
    catch (const std::bad_alloc &) { errno = ENOMEM; }
    catch (const std::range_error &) { errno = EILSEQ; }
    catch (const fs::filesystem_error &err) { SetError(err.code()); }
    catch (...) { errno = EIO; }
    if (pf) pf->Fail(errno);
    return std::move(failure);
}

NATIVEFILE *PfNativeOpenFlags(std::string_view szPath, NATIVEFILEOPENOPTIONS nfo) {
    const unsigned access = static_cast<unsigned>(nfo.mdAccess);
    const unsigned share = static_cast<unsigned>(nfo.mdShare);
    const bool create = nfo.fCreate, truncate = nfo.fTruncate, exclusive = nfo.fExclusive;
    bool native = nfo.fNative;
    if (!FPath(szPath)) return nullptr;
    if (access == 0 || access > 3) { errno = EINVAL; return nullptr; }
    return FileCall<NATIVEFILE *>(nullptr, nullptr, [&]() -> NATIVEFILE * {
        auto pf = std::make_unique<NATIVEFILE>();
        pf->pth = PathFromUtf8(szPath); pf->grfAccess = access;
#ifdef _WIN32
        native = native || (share & 0x70) != 0;
#endif
        // C++20 streams have no exclusive-create mode, live descriptor identity, sharing
        // flags, write-only nontruncating mode or handle-based fsync/truncation.
        native = native || exclusive || (access == 2 && !truncate) || (create && !truncate) || (truncate && !create);
        if (native) {
#ifdef _WIN32
            int flags = access == 1 ? _O_RDONLY : access == 2 ? _O_WRONLY : _O_RDWR;
            flags |= _O_BINARY | _O_NOINHERIT;
            if (create) flags |= _O_CREAT;
            if (truncate) flags |= _O_TRUNC;
            if (exclusive) flags |= _O_EXCL;
            int sharing = (share & 0x70) == 0x10 ? _SH_DENYRW : (share & 0x70) == 0x20 ? _SH_DENYWR :
                          (share & 0x70) == 0x30 ? _SH_DENYRD : _SH_DENYNO;
            int err = _wsopen_s(&pf->fd, pf->pth.c_str(), flags, sharing, _S_IREAD | _S_IWRITE);
            if (err != 0) { errno = err; return nullptr; }
#else
            static_cast<void>(share);
            int flags = access == 1 ? O_RDONLY : access == 2 ? O_WRONLY : O_RDWR;
            flags |= O_CLOEXEC;
            if (create) flags |= O_CREAT;
            if (truncate) flags |= O_TRUNC;
            if (exclusive) flags |= O_EXCL;
            pf->fd = open(pf->pth.c_str(), flags, 0666);
            if (pf->fd < 0) return nullptr;
#endif
        } else {
            auto md = std::ios::binary;
            if (access & 1) md |= std::ios::in;
            if (access & 2) md |= std::ios::out;
            if (truncate) md |= std::ios::trunc;
            pf->stm.imbue(std::locale::classic());
            errno = 0;
            pf->stm.open(pf->pth, md);
            if (!pf->stm.is_open()) { if (errno == 0) errno = EIO; return nullptr; }
        }
        return pf.release();
    });
}
NATIVEFILE *PfNativeOpen(std::string_view szPath, NATIVEFILEMODE mode) {
    NATIVEFILEOPENOPTIONS nfo;
    bool fAppend = false;
    unsigned access;

    switch (mode) {
    case NATIVEFILEMODE::read:
        break;
    case NATIVEFILEMODE::readWrite:
        nfo.mdAccess = NATIVEFILEACCESS::readWrite;
        break;
    case NATIVEFILEMODE::writeTruncate:
    case NATIVEFILEMODE::readWriteTruncate:
    case NATIVEFILEMODE::writeExclusive:
    case NATIVEFILEMODE::readWriteExclusive:
        nfo.mdAccess = mode == NATIVEFILEMODE::readWriteTruncate || mode == NATIVEFILEMODE::readWriteExclusive ?
            NATIVEFILEACCESS::readWrite : NATIVEFILEACCESS::write;
        nfo.fCreate = nfo.fTruncate = true;
        nfo.fExclusive = mode == NATIVEFILEMODE::writeExclusive || mode == NATIVEFILEMODE::readWriteExclusive;
        break;
    case NATIVEFILEMODE::writeAppend:
    case NATIVEFILEMODE::readWriteAppend:
        nfo.mdAccess = mode == NATIVEFILEMODE::readWriteAppend ? NATIVEFILEACCESS::readWrite : NATIVEFILEACCESS::write;
        fAppend = true;
        break;
    default:
        errno = EINVAL;
        return nullptr;
    }
    if (fAppend) {
        access = static_cast<unsigned>(nfo.mdAccess);
        if (!FPath(szPath)) return nullptr;
        return FileCall<NATIVEFILE *>(nullptr, nullptr, [&]() -> NATIVEFILE * {
            auto pf = std::make_unique<NATIVEFILE>();
            pf->pth = PathFromUtf8(szPath); pf->grfAccess = access; pf->fAppend = true;
            auto md = std::ios::binary | std::ios::out | std::ios::app;
            if (access & 1) md |= std::ios::in;
            pf->stm.imbue(std::locale::classic());
            errno = 0; pf->stm.open(pf->pth, md);
            if (!pf->stm.is_open()) { if (!errno) errno = EIO; return nullptr; }
            if (pf->Seek(0, NATIVESEEKORIGIN::end) < 0) return nullptr;
            return pf.release();
        });
    }
    return PfNativeOpenFlags(szPath, nfo);
}
int ICloseNativeFile(NATIVEFILE *pf) {
    if (!pf) { errno = EBADF; return -1; }
    int ret = FileCall(pf, -1, [&] { return pf->Close(); });
    delete pf;
    return ret;
}
std::optional<std::size_t> CbReadNativeFile(NATIVEFILE *pf, std::span<std::byte> rgb) {
    if (!pf) { errno = EBADF; return std::nullopt; }
    return FileCall<std::optional<std::size_t>>(pf, std::nullopt, [&]() -> std::optional<std::size_t> {
        const auto cb = pf->Read(rgb);
        if (cb < 0) return std::nullopt;
        return static_cast<std::size_t>(cb);
    });
}
std::optional<std::size_t> CbWriteNativeFile(NATIVEFILE *pf, std::span<const std::byte> rgb) {
    if (!pf) { errno = EBADF; return std::nullopt; }
    return FileCall<std::optional<std::size_t>>(pf, std::nullopt, [&]() -> std::optional<std::size_t> {
        const auto cb = pf->Write(rgb);
        if (cb < 0) return std::nullopt;
        return static_cast<std::size_t>(cb);
    });
}

std::size_t CbReadNativeStream(std::span<std::byte> rgb, NATIVEFILE *pf) {
    if (!pf || rgb.empty()) return 0;
    if (pf->fEof) return 0;
    std::size_t total = 0, requested = rgb.size();
    while (total < requested && !pf->fEof) {
        std::uint64_t errorsBefore = pf->cErrors;
        const auto got = CbReadNativeFile(pf, rgb.subspan(total));
        if (!got || *got == 0) break;
        total += *got;
        if (pf->cErrors != errorsBefore) break;
    }
    return total;
}
std::size_t CbWriteNativeStream(std::span<const std::byte> rgb, NATIVEFILE *pf) {
    if (!pf || rgb.empty()) return 0;
    std::size_t total = 0, requested = rgb.size();
    while (total < requested) {
        std::uint64_t errorsBefore = pf->cErrors;
        const auto put = CbWriteNativeFile(pf, rgb.subspan(total));
        if (!put || *put == 0) break;
        total += *put;
        if (pf->cErrors != errorsBefore) break;
    }
    return total;
}
std::int64_t LSeekNativeFile(NATIVEFILE *pf, std::int64_t ib, NATIVESEEKORIGIN origin) {
    if (!pf) { errno = EBADF; return -1; }
    return FileCall<std::int64_t>(pf, -1, [&] { return pf->Seek(ib, origin); });
}
std::optional<std::int64_t> LNativePosition(NATIVEFILE *pf) {
    if (!pf) { errno = EBADF; return std::nullopt; }
    return pf->ib;
}
std::optional<std::int64_t> CbNativeFile(NATIVEFILE *pf) {
    if (!pf) { errno = EBADF; return std::nullopt; }
    const std::int64_t cb = FileCall<std::int64_t>(pf, -1, [&] { return pf->Size(); });
    if (cb < 0) return std::nullopt;
    return cb;
}
int ITruncateNativeFile(NATIVEFILE *pf, std::int64_t cb) {
    if (!pf || !(pf->grfAccess & 2) || cb < 0) { errno = EBADF; return -1; }
    // This operation must address the open file, even if its pathname changed.
    if (pf->fd < 0) return pf->Fail(ENOTSUP);
#ifdef _WIN32
    int err = _chsize_s(pf->fd, cb);
    if (err != 0) { errno = err; return pf->Fail(err); }
    return 0;
#else
    return ftruncate(pf->fd, cb);
#endif
}
int IFlushNativeFile(NATIVEFILE *pf) {
    if (!pf) { errno = EBADF; return -1; }
    return FileCall(pf, -1, [&] { return pf->Flush(); });
}
int ISyncNativeFile(NATIVEFILE *pf) {
    if (!pf || pf->fd < 0) { errno = ENOTSUP; return -1; }
    if (IFlushNativeFile(pf) != 0) return -1;
#ifdef _WIN32
    return _commit(pf->fd);
#else
    return fsync(pf->fd);
#endif
}
bool FNativeStreamError(NATIVEFILE *pf) { return !pf || pf->fError; }
bool FNativeStreamEof(NATIVEFILE *pf) { return pf && pf->fEof; }
int ChGetNativeFile(NATIVEFILE *pf) { unsigned char ch; return CReadNative(std::span{&ch, 1}, pf) == 1 ? ch : EOF; }
int ChPutNativeFile(int ch, NATIVEFILE *pf) { unsigned char byte = static_cast<unsigned char>(ch); return CWriteNative(std::span{&byte, 1}, pf) == 1 ? byte : EOF; }
std::optional<std::size_t> CchGetNativeLine(std::span<char> sz, NATIVEFILE *pf) {
    std::size_t i = 0;
    int ch;
    if (sz.empty() || !pf) { errno = EINVAL; return std::nullopt; }
    while (i < sz.size() - 1 && (ch = ChGetNativeFile(pf)) != EOF) { sz[i++] = static_cast<char>(ch); if (ch == '\n') break; }
    sz[i] = 0;
    if (i != 0 || sz.size() == 1) return i;
    return std::nullopt;
}
std::optional<std::string> SzGetNativeLine(NATIVEFILE *pf) {
    if (!pf) { errno = EINVAL; return std::nullopt; }
    return FileCall<std::optional<std::string>>(pf, std::nullopt, [&]() -> std::optional<std::string> {
        int ch;
        std::string sz;
        while ((ch = ChGetNativeFile(pf)) != EOF) {
            sz.push_back(static_cast<char>(ch));
            if (ch == '\n') break;
        }
        if (sz.empty()) return std::nullopt;
        return sz;
    });
}
int IPutNativeString(std::string_view sz, NATIVEFILE *pf) {
    const std::size_t cb = sz.size();
    return CWriteNative(std::as_bytes(std::span{sz.data(), cb}), pf) == cb ? 0 : EOF;
}
int CchNativePrintfFields(NATIVEFILE *pf, std::string_view fmt, std::span<const NATIVEFORMATARG> args) {
    char small[2048];
    int cb = CchFormatNative(small, fmt, args);
    int ret = -1;
    if (cb >= 0 && static_cast<std::size_t>(cb) < sizeof(small)) ret = CWriteNative(std::span{small}.first(static_cast<std::size_t>(cb)), pf) == static_cast<std::size_t>(cb) ? cb : -1;
    else if (cb >= 0) {
        ret = FileCall(pf, -1, [&] {
            std::vector<char> rgb(static_cast<std::size_t>(cb) + 1);
            if (CchFormatNative(rgb, fmt, args) < 0) return -1;
            return CWriteNative(std::span{rgb}.first(static_cast<std::size_t>(cb)), pf) == static_cast<std::size_t>(cb) ? cb : -1;
        });
    }
    return ret;
}
int CNativeScanFields(NATIVEFILE *pf, std::string_view fmt, std::span<const NATIVEINTEGERFIELD> rgFields) {
    int count = 0, ch;
    bool wide;
    char token[64];
    std::size_t n, iFmt = 0;
    const std::size_t iEnd = fmt.find('\0') == std::string_view::npos ? fmt.size() : fmt.find('\0');
    const char *pszBegin, *pszEnd;
    long long value;
    std::from_chars_result result;

    while (iFmt < iEnd) {
        if (std::isspace(static_cast<unsigned char>(fmt[iFmt]))) {
            while (iFmt < iEnd && std::isspace(static_cast<unsigned char>(fmt[iFmt]))) ++iFmt;
            while ((ch = ChGetNativeFile(pf)) != EOF && std::isspace(static_cast<unsigned char>(ch))) {}
            if (ch != EOF) LSeekNativeFile(pf, -1, NATIVESEEKORIGIN::current);
            continue;
        }
        if (fmt.substr(iFmt, 4) == "%lld") { wide = true; iFmt += 4; }
        else if (fmt.substr(iFmt, 2) == "%d") { wide = false; iFmt += 2; }
        else { errno = EINVAL; break; }
        if (static_cast<std::size_t>(count) == rgFields.size() ||
            (wide ? !std::holds_alternative<long long *>(rgFields[count]) : !std::holds_alternative<int *>(rgFields[count])) ||
            !std::visit([](auto lpValue) -> bool { return lpValue; }, rgFields[count])) {
            errno = EINVAL;
            break;
        }
        while ((ch = ChGetNativeFile(pf)) != EOF && std::isspace(static_cast<unsigned char>(ch))) {}
        if (ch == EOF) break;
        n = 0;
        if (ch == '+' || ch == '-') { token[n++] = static_cast<char>(ch); ch = ChGetNativeFile(pf); }
        while (ch >= '0' && ch <= '9') {
            if (n + 1 >= sizeof(token)) { pf->Fail(ERANGE); break; }
            token[n++] = static_cast<char>(ch); ch = ChGetNativeFile(pf);
        }
        if (ch != EOF) LSeekNativeFile(pf, -1, NATIVESEEKORIGIN::current);
        token[n] = 0;
        pszBegin = token;
        pszEnd = token + n;
        if (pszBegin < pszEnd && *pszBegin == '+') ++pszBegin;
        errno = 0;
        result = std::from_chars(pszBegin, pszEnd, value);
        if (result.ec == std::errc::result_out_of_range) errno = ERANGE;
        if (pszBegin == pszEnd || result.ec != std::errc{} || result.ptr != pszEnd || (!wide && (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()))) break;
        if (wide) *std::get<long long *>(rgFields[count]) = value;
        else *std::get<int *>(rgFields[count]) = static_cast<int>(value);
        ++count;
    }
    return count == 0 && pf && pf->fEof ? EOF : count;
}

std::optional<NATIVEFILEINFO> IGetNativeFileInfo(std::string_view szPath, NATIVELINKMODE mode) {
    if (!FPath(szPath)) return std::nullopt;
    return FileCall<std::optional<NATIVEFILEINFO>>(nullptr, std::nullopt, [&]() -> std::optional<NATIVEFILEINFO> {
        const bool follow = mode == NATIVELINKMODE::follow;
        std::error_code ec;
        fs::path pth = PathFromUtf8(szPath);
        auto status = follow ? fs::status(pth, ec) : fs::symlink_status(pth, ec);
        if (ec || !fs::exists(status)) { if (ec) SetError(ec); else errno = ENOENT; return std::nullopt; }
        NATIVEFILEINFO result = {};
        result.fDirectory = fs::is_directory(status); result.fRegular = fs::is_regular_file(status);
        result.fLink = fs::is_symlink(status);
        result.grfMode = static_cast<unsigned>(status.permissions()) & 0777;
#ifdef _WIN32
        // Junctions and other reparse points are also unsafe to traverse during
        // library deletion; std::filesystem's symlink classification is narrower.
        DWORD attr = GetFileAttributesW(pth.c_str());
        if (!follow && attr != INVALID_FILE_ATTRIBUTES) {
            result.fLink = (attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
            result.fDirectory = (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
        }
#endif
        if (result.fRegular) {
            std::uintmax_t cb = fs::file_size(pth, ec);
            if (ec || cb > std::numeric_limits<std::int64_t>::max()) { if (ec) SetError(ec); else errno = EOVERFLOW; return std::nullopt; }
            result.cb = static_cast<std::int64_t>(cb);
        }
        return result;
    });
}
int IAccessNativePath(std::string_view szPath, int md) {
    if (!FPath(szPath)) return -1;
    return FileCall(nullptr, -1, [&] {
#ifdef _WIN32
        return _waccess(PathFromUtf8(szPath).c_str(), md);
#else
        return access(PathFromUtf8(szPath).c_str(), md);
#endif
    });
}
int ICreateNativeDirectory(std::string_view szPath, unsigned md) {
    if (!FPath(szPath)) return -1;
    return FileCall(nullptr, -1, [&] {
#ifdef _WIN32
        static_cast<void>(md);
#else
        // Private profile directories must have their mode at creation, with
        // umask applied; a later permissions() call creates an exposure window.
        if (md != 0777) return mkdir(PathFromUtf8(szPath).c_str(), static_cast<mode_t>(md));
#endif
        std::error_code ec;
        if (fs::create_directory(PathFromUtf8(szPath), ec)) return 0;
        if (ec) SetError(ec); else errno = EEXIST;
        return -1;
    });
}
bool FEnsureNativeDirectory(std::string_view szPath) {
    if (!FPath(szPath)) return false;
    return FileCall(nullptr, false, [&] {
        std::error_code ec; fs::path pth = PathFromUtf8(szPath);
        fs::create_directories(pth, ec);
        if (ec) { SetError(ec); return false; }
        return fs::is_directory(pth, ec) && !ec;
    });
}
int IRemoveNativePath(std::string_view szPath, bool fDirectory) {
    if (!FPath(szPath)) return -1;
    return FileCall(nullptr, -1, [&] {
#ifdef _WIN32
        if (!fDirectory) {
            if (DeleteFileW(PathFromUtf8(szPath).c_str())) return 0;
            errno = GetLastError() == ERROR_FILE_NOT_FOUND ? ENOENT : EACCES;
            return -1;
        }
#else
        static_cast<void>(fDirectory);
#endif
        std::error_code ec;
        if (fs::remove(PathFromUtf8(szPath), ec)) return 0;
        if (ec) SetError(ec); else errno = ENOENT;
        return -1;
    });
}
int IRenameNativePath(std::string_view szOldPath, std::string_view szNewPath, bool fReplace, bool fSync) {
    if (!FPath(szOldPath) || !FPath(szNewPath)) return -1;
    return FileCall(nullptr, -1, [&] {
#ifdef _WIN32
        DWORD flags = (fReplace ? MOVEFILE_REPLACE_EXISTING : 0) | (fSync ? MOVEFILE_WRITE_THROUGH : 0);
        if (MoveFileExW(PathFromUtf8(szOldPath).c_str(), PathFromUtf8(szNewPath).c_str(), flags)) return 0;
        DWORD error = GetLastError();
        errno = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? ENOENT :
                error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS ? EEXIST : EACCES;
        return -1;
#else
        static_cast<void>(fReplace);
        std::error_code ec; fs::rename(PathFromUtf8(szOldPath), PathFromUtf8(szNewPath), ec);
        if (ec) { SetError(ec); return -1; }
        if (fSync) {
            const auto oldParent = PathFromUtf8(szOldPath).parent_path(), newParent = PathFromUtf8(szNewPath).parent_path();
            if (ISyncNativeDirectory(SzFromUtf8(newParent.u8string())) != 0) return -1;
            if (oldParent != newParent && ISyncNativeDirectory(SzFromUtf8(oldParent.u8string())) != 0) return -1;
        }
        return 0;
#endif
    });
}
static std::optional<std::string> SzNativePath(const fs::path &pth) {
    std::string text = SzFromUtf8(pth.generic_u8string());
    if (!FUtf8Valid(text)) { errno = EILSEQ; return std::nullopt; }
    return text;
}
std::optional<std::string> SzCanonicalNativePath(std::string_view szPath) {
    if (!FPath(szPath)) return std::nullopt;
    return FileCall<std::optional<std::string>>(nullptr, std::nullopt, [&]() -> std::optional<std::string> {
        std::error_code ec; fs::path pth = PathFromUtf8(szPath);
#ifdef _WIN32
        // The old SDK bridge used GetFullPathName plus existence, without
        // resolving reparse points or changing the user's path identity.
        pth = fs::absolute(pth, ec).lexically_normal();
        if (!ec && !fs::exists(pth, ec)) { errno = ENOENT; return std::nullopt; }
#else
        pth = fs::canonical(pth, ec);
#endif
        if (ec) { SetError(ec); return std::nullopt; }
        return SzNativePath(pth);
    });
}
std::optional<std::string> SzNativeCwd() {
    return FileCall<std::optional<std::string>>(nullptr, std::nullopt, [&]() -> std::optional<std::string> {
        std::error_code ec; auto pth = fs::current_path(ec);
        if (ec) { SetError(ec); return std::nullopt; }
        return SzNativePath(pth);
    });
}
static std::optional<std::size_t> CchCopyNativePath(std::optional<std::string> text, std::span<char> out) {
    if (!text) return std::nullopt;
    if (text->size() >= out.size()) { errno = ERANGE; return std::nullopt; }
    std::copy(text->begin(), text->end(), out.begin());
    out[text->size()] = '\0';
    return text->size();
}
std::optional<std::size_t> CchCanonicalNativePath(std::string_view szPath, std::span<char> out) {
    return CchCopyNativePath(SzCanonicalNativePath(szPath), out);
}
std::optional<std::size_t> CchNativeCwd(std::span<char> out) {
    return CchCopyNativePath(SzNativeCwd(), out);
}
int IChangeNativeCwd(std::string_view szPath) {
    if (!FPath(szPath)) return -1;
    return FileCall(nullptr, -1, [&] {
        std::error_code ec; fs::current_path(PathFromUtf8(szPath), ec);
        if (ec) { SetError(ec); return -1; }
        return 0;
    });
}
struct NATIVEDIR {
    fs::directory_iterator iter;
    bool fFirst = true;
};
NATIVEDIROWNER PdirNativeOpen(std::string_view szPath) {
    if (!FPath(szPath)) return {nullptr, ICloseNativeDir};
    return FileCall<NATIVEDIROWNER>(nullptr, {nullptr, ICloseNativeDir}, [&]() -> NATIVEDIROWNER {
        auto dir = std::make_unique<NATIVEDIR>(); std::error_code ec;
        dir->iter = fs::directory_iterator(PathFromUtf8(szPath), ec);
        if (ec) { SetError(ec); return {nullptr, ICloseNativeDir}; }
        return {dir.release(), ICloseNativeDir};
    });
}
std::optional<std::string> SzNativeReadDir(NATIVEDIR *dir) {
    if (!dir) { errno = EBADF; return std::nullopt; }
    return FileCall<std::optional<std::string>>(nullptr, std::nullopt, [&]() -> std::optional<std::string> {
        std::error_code ec;
        if (dir->iter == fs::directory_iterator()) { errno = 0; return std::nullopt; }
        if (!dir->fFirst) dir->iter.increment(ec);
        dir->fFirst = false;
        if (ec) { SetError(ec); return std::nullopt; }
        if (dir->iter == fs::directory_iterator()) { errno = 0; return std::nullopt; }
        std::string szEntry = SzFromUtf8(dir->iter->path().filename().u8string());
        errno = 0; return szEntry;
    });
}
int ICloseNativeDir(NATIVEDIR *dir) { delete dir; return 0; }

static std::optional<NATIVEFILEIDENTITY> NfiNativeFileIdentity(NATIVEFILE *pf, std::string_view szPath) {
    if (!pf && !FPath(szPath)) return std::nullopt;
    return FileCall<std::optional<NATIVEFILEIDENTITY>>(pf, std::nullopt, [&]() -> std::optional<NATIVEFILEIDENTITY> {
#ifdef _WIN32
        HANDLE h = pf && pf->fd >= 0 ? reinterpret_cast<HANDLE>(_get_osfhandle(pf->fd)) : INVALID_HANDLE_VALUE;
        if (!pf) h = CreateFileW(PathFromUtf8(szPath).c_str(), FILE_READ_ATTRIBUTES,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        BY_HANDLE_FILE_INFORMATION info;
        bool ok = h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &info);
        if (!pf && h != INVALID_HANDLE_VALUE) CloseHandle(h);
        if (!ok) { errno = EACCES; return std::nullopt; }
        return NATIVEFILEIDENTITY{info.dwVolumeSerialNumber, (static_cast<std::uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow};
#else
        struct stat st;
        const fs::path path = PathFromUtf8(szPath);
        int ret = pf ? pf->fd >= 0 ? fstat(pf->fd, &st) : -1 : stat(path.c_str(), &st);
        if (ret != 0) return std::nullopt;
        return NATIVEFILEIDENTITY{static_cast<std::uint64_t>(st.st_dev), static_cast<std::uint64_t>(st.st_ino)};
#endif
    });
}
std::optional<NATIVEFILEIDENTITY> FNativeFileIdentity(NATIVEFILE *pf) {
    if (!pf) { errno = EINVAL; return std::nullopt; }
    return NfiNativeFileIdentity(pf, {});
}
std::optional<NATIVEFILEIDENTITY> FNativeFileIdentity(std::string_view szPath) {
    return NfiNativeFileIdentity(nullptr, szPath);
}
int ICopyNativePermissions(NATIVEFILE *pf, std::string_view szPath) {
    if (!pf || !FPath(szPath)) return -1;
#ifdef _WIN32
    return 0;
#else
    struct stat st;
    const fs::path path = PathFromUtf8(szPath);
    if (stat(path.c_str(), &st) != 0) return 0;
    return pf->fd < 0 ? pf->Fail(ENOTSUP) : fchmod(pf->fd, st.st_mode & 0777);
#endif
}
NATIVEFILETEMPRESULT NftNativeCreateTemp(std::string_view szTemplate) {
    NATIVEFILETEMPRESULT nft;
    std::size_t n = szTemplate.size();
    if (!FUtf8Valid(szTemplate)) { errno = EILSEQ; return nft; }
    if (n < 6 || szTemplate.substr(n - 6) != "XXXXXX") { errno = EINVAL; return nft; }
    FileCall(nullptr, false, [&] {
        nft.szPath.assign(szTemplate);
        auto pf = std::make_unique<NATIVEFILE>(); pf->grfAccess = 3;
#ifdef _WIN32
        static const char alphabet[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
        for (int attempt = 0; attempt < 128; ++attempt) {
            unsigned char bytes[6];
            if (BCryptGenRandom(nullptr, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) { errno = EIO; return false; }
            for (int i = 0; i < 6; ++i) nft.szPath[n - 6 + i] = alphabet[bytes[i] % 62];
            pf->pth = PathFromUtf8(nft.szPath);
            int err = _wsopen_s(&pf->fd, pf->pth.c_str(), _O_CREAT | _O_EXCL | _O_RDWR | _O_NOINHERIT | _O_BINARY,
                               _SH_DENYRW, _S_IREAD | _S_IWRITE);
            if (err == 0) { nft.lpfile.reset(pf.release()); return true; }
            errno = err; if (err != EEXIST) return false;
        }
        errno = EEXIST; return false;
#else
        // mkstemp's descriptor and 0600 mode are kept as one owned resource.
        // Allocate all C++ state before claiming the file, including its path.
        pf->pth = PathFromUtf8(nft.szPath);
        pf->fd = mkstemp(nft.szPath.data());
        if (pf->fd < 0) return false;
        try { pf->pth = PathFromUtf8(nft.szPath); }
        catch (...) { unlink(nft.szPath.c_str()); throw; }
        nft.lpfile.reset(pf.release());
        return true;
#endif
    });
    return nft;
}
NATIVEFILEOWNER NfoNativeExistingLock(std::string_view szPath) {
    NATIVEFILEOWNER file(PfNativeOpenFlags(szPath, {.mdAccess = NATIVEFILEACCESS::read,
        .mdShare = NATIVEFILESHARE::exclusive, .fNative = true}), ICloseNativeFile);
#ifndef _WIN32
    if (file && flock(file->fd, LOCK_SH | LOCK_NB) != 0) file.reset();
#endif
    return file;
}
NATIVEFILEOWNER NfoNativeTemporary(void) {
    return FileCall(nullptr, NATIVEFILEOWNER{nullptr, ICloseNativeFile}, [&]() -> NATIVEFILEOWNER {
        std::string name = SzFromUtf8((fs::temp_directory_path() / "stars-file-XXXXXX").u8string());
        auto nft = NftNativeCreateTemp(name);
        if (nft.lpfile) {
#ifdef _WIN32
            nft.lpfile->fDelete = true;
#else
            if (unlink(nft.szPath.c_str()) != 0) { nft.lpfile.reset(); return NATIVEFILEOWNER{nullptr, ICloseNativeFile}; }
#endif
        }
        return std::move(nft.lpfile);
    });
}

void NATIVEFILEDELETE::operator()(NATIVEFILE *pf) const noexcept { delete pf; }
NATIVEFILESESSION::NATIVEFILESESSION() noexcept = default;
NATIVEFILESESSION::~NATIVEFILESESSION() noexcept { Close(); }
void NATIVEFILESESSION::Close() noexcept {
    try {
        std::lock_guard<std::mutex> guard(lock);
        for (auto &pf : rg) pf.reset();
    } catch (...) {
        // The member owners remain live if the platform lock itself fails.
    }
}
static std::atomic<NATIVEFILESESSION *> sessionActive{nullptr};
NATIVEFILESESSION *PBindNativeFileSession(NATIVEFILESESSION *session) noexcept {
    return sessionActive.exchange(session);
}
static NATIVEFILESESSION &Files() {
    if (auto *session = sessionActive.load()) return *session;
    static NATIVEFILESESSION files;
    return files;
}
NATIVEFILE *LegacyFile(std::int16_t hf) {
    if (hf < 0 || !Files().rg[static_cast<unsigned>(hf)]) { errno = EBADF; return nullptr; }
    return Files().rg[static_cast<unsigned>(hf)].get();
}
NATIVEFILEOPENRESULT HfNativeOpenLegacy(std::string_view szPath, NATIVEFILEOPENOPTIONS nfo) {
    return FileCall<NATIVEFILEOPENRESULT>(nullptr, {}, [&]() -> NATIVEFILEOPENRESULT {
    std::unique_ptr<NATIVEFILE> pf(PfNativeOpenFlags(szPath, nfo));
    if (!pf) return {-1, errno == ENOENT};
    std::lock_guard<std::mutex> guard(Files().lock);
    for (int i = 3; i <= std::numeric_limits<std::int16_t>::max(); ++i) if (!Files().rg[i]) { Files().rg[i].reset(pf.release()); return {static_cast<std::int16_t>(i), false}; }
    errno = EMFILE; return {};
    });
}

NATIVEFILEOWNER NfoTakeNativeLegacy(std::int16_t hf) {
    std::lock_guard<std::mutex> guard(Files().lock);
    if (hf < 0) return {nullptr, ICloseNativeFile};
    return {Files().rg[static_cast<unsigned>(hf)].release(), ICloseNativeFile};
}

std::int16_t HfNativeTemporaryLegacy() {
    return FileCall<std::int16_t>(nullptr, -1, [&]() -> std::int16_t {
        auto file = NfoNativeTemporary();
        if (!file) return -1;
        std::lock_guard<std::mutex> guard(Files().lock);
        for (int i = 3; i <= std::numeric_limits<std::int16_t>::max(); ++i) {
            if (!Files().rg[i]) { Files().rg[i].reset(file.release()); return static_cast<std::int16_t>(i); }
        }
        errno = EMFILE; return -1;
    });
}

std::optional<std::size_t> CbNativeReadLegacy(std::int16_t hf, std::span<std::byte> rgb) {
    return FileCall<std::optional<std::size_t>>(nullptr, std::nullopt, [&]() -> std::optional<std::size_t> {
    std::lock_guard<std::mutex> guard(Files().lock);
    return CbReadNativeFile(LegacyFile(hf), rgb);
    });
}
std::optional<std::size_t> CbNativeWriteLegacy(std::int16_t hf, std::span<const std::byte> rgb) {
    return FileCall<std::optional<std::size_t>>(nullptr, std::nullopt, [&]() -> std::optional<std::size_t> {
    std::lock_guard<std::mutex> guard(Files().lock); NATIVEFILE *pf = LegacyFile(hf);
#ifdef _WIN32
    if (rgb.empty()) {
        const auto ib = LNativePosition(pf);
        if (!ib || ITruncateNativeFile(pf, *ib) < 0) return std::nullopt;
        return 0;
    }
#endif
    const auto put = CbWriteNativeFile(pf, rgb);
    // Token writes report disk errors before the void CloseFile interface.
    if (put && IFlushNativeFile(pf) != 0) return std::nullopt;
    return put;
    });
}

std::int32_t LNativeSeekLegacy(std::int16_t hf, std::int32_t ib, NATIVESEEKORIGIN origin) {
    return FileCall<std::int32_t>(nullptr, -1, [&]() -> std::int32_t {
    std::lock_guard<std::mutex> guard(Files().lock);
    std::int64_t pos = LSeekNativeFile(LegacyFile(hf), ib, origin == NATIVESEEKORIGIN::begin ? NATIVESEEKORIGIN::begin : origin == NATIVESEEKORIGIN::current ? NATIVESEEKORIGIN::current : NATIVESEEKORIGIN::end);
#ifdef _WIN32
    if (pos > std::numeric_limits<std::int32_t>::max()) return -1;
#endif
    return static_cast<std::int32_t>(pos);
    });
}
std::optional<std::int64_t> CbNativeSizeLegacy(std::int16_t hf) {
    return FileCall<std::optional<std::int64_t>>(nullptr, std::nullopt, [&]() -> std::optional<std::int64_t> {
        std::lock_guard<std::mutex> guard(Files().lock);
        return CbNativeFile(LegacyFile(hf));
    });
}
void CloseNativeLegacy(std::int16_t hf) {
    FileCall(nullptr, -1, [&] {
    std::lock_guard<std::mutex> guard(Files().lock);
    if (LegacyFile(hf)) Files().rg[static_cast<unsigned>(hf)].reset();
        return 0;
    });
}

std::optional<NATIVEFILEINFO> IGetNativeOpenInfo(NATIVEFILE *pf) {
    NATIVEFILEINFO info;
    if (!pf || pf->fd < 0) { errno = EBADF; return std::nullopt; }
#ifdef _WIN32
    struct _stat64 st;
    if (_fstat64(pf->fd, &st) != 0) return std::nullopt;
    info.fRegular = (st.st_mode & _S_IFMT) == _S_IFREG;
    info.fDirectory = (st.st_mode & _S_IFMT) == _S_IFDIR;
#else
    struct stat st;
    if (fstat(pf->fd, &st) != 0) return std::nullopt;
    info.fRegular = S_ISREG(st.st_mode);
    info.fDirectory = S_ISDIR(st.st_mode);
#endif
    info.cb = st.st_size; info.grfMode = st.st_mode & 0777; info.fLink = false;
    return info;
}
int IUnlinkNativePath(std::string_view szPath) {
    if (!FPath(szPath)) return -1;
    return FileCall(nullptr, -1, [&] {
#ifdef _WIN32
        return _wunlink(PathFromUtf8(szPath).c_str());
#else
        return unlink(PathFromUtf8(szPath).c_str());
#endif
    });
}

NATIVEFILEOWNER NfoNativeLock(std::string_view szPath) {
    NATIVEFILEOWNER file(PfNativeOpenFlags(szPath, {.mdAccess = NATIVEFILEACCESS::readWrite,
                         .mdShare = NATIVEFILESHARE::exclusive, .fCreate = true, .fNative = true}), ICloseNativeFile);
#ifndef _WIN32
    if (file && flock(file->fd, LOCK_EX | LOCK_NB) != 0) file.reset();
#endif
    return file;
}
int ISyncNativeDirectory(std::string_view szPath) {
    if (!FPath(szPath)) return -1;
#ifdef _WIN32
    // Windows publication uses MoveFileEx(MOVEFILE_WRITE_THROUGH).
    return 0;
#else
    return FileCall(nullptr, -1, [&] {
        const auto path = PathFromUtf8(szPath.empty() ? "." : szPath);
        const int fd = open(path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (fd < 0) return -1;
        const int result = fsync(fd);
        const int error = errno;
        close(fd); errno = error; return result;
    });
#endif
}
