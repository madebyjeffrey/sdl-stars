#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
import stars.filesystem;

namespace fs = std::filesystem;
namespace {
std::string Text(const fs::path &path) { return SzFromUtf8(path.generic_u8string()); }
void        Require(bool f) {
    if (!f)
        throw std::runtime_error("game family transaction failed");
}
std::string Fold(std::string sz) {
    for (auto &ch : sz)
        if (ch >= 'A' && ch <= 'Z')
            ch += 'a' - 'A';
    return sz;
}
fs::path NativeFamilyDirectory(fs::path path) {
#ifdef _WIN32
    // Journal names include the stem twice and can exceed the legacy path limit.
    const auto szPath = path.make_preferred().native();
    if (!szPath.starts_with(LR"(\\?\)")) {
        path = szPath.starts_with(LR"(\\)")
            ? LR"(\\?\UNC\)" + szPath.substr(2)
            : LR"(\\?\)" + szPath;
    }
#endif
    return path;
}
std::optional<NATIVEFILEINFO> InspectFamilyPath(const fs::path &path) {
    const auto info = IGetNativeFileInfo(SzFromUtf8(path.u8string()), NATIVELINKMODE::inspect);
    Require(info ? !info->fLink : errno == ENOENT);
    return info;
}
bool Extension(std::string sz) {
    sz = Fold(std::move(sz));
    if (sz == ".xy" || sz == ".hst")
        return true;
    if (sz.size() < 3 || sz.size() > 4 || sz[0] != '.' || (sz[1] != 'm' && sz[1] != 'x' && sz[1] != 'h'))
        return false;
    if (sz[2] < '1' || sz[2] > '9')
        return false;
    if (sz.size() == 3)
        return true;
    return sz[2] == '1' && sz[3] >= '0' && sz[3] <= '6';
}
bool Backup(std::string_view sz) {
    if (!sz.starts_with("backup"))
        return false;
    sz.remove_prefix(6);
    if (sz.starts_with('.'))
        sz.remove_prefix(1);
    return sz.size() <= 3 && std::all_of(sz.begin(), sz.end(), [](char c) { return c >= '0' && c <= '9'; });
}
std::set<fs::path> Members(const fs::path &root, const fs::path &stem) {
    std::set<fs::path> result;
    auto               scan = [&](const fs::path &dir) {
        for (const auto &entry : fs::directory_iterator(dir)) {
            if (Fold(Text(entry.path().stem())) != Fold(Text(stem)) || !Extension(Text(entry.path().extension())))
                continue;
            Require(entry.symlink_status().type() == fs::file_type::regular);
            result.insert(entry.path().lexically_relative(root));
        }
    };
    scan(root);
    for (const auto &entry : fs::directory_iterator(root)) {
        if (!Backup(Text(entry.path().filename())))
            continue;
        Require(!entry.is_symlink());
        if (entry.is_directory())
            scan(entry.path());
    }
    return result;
}
void Sync(const fs::path &path) { Require(ISyncNativeDirectory(Text(path)) == 0); }
void Copy(const fs::path &source, const fs::path &target) {
    fs::create_directories(target.parent_path());
    NATIVEFILEOWNER input(PfNativeOpen(Text(source), NATIVEFILEMODE::read), ICloseNativeFile);
    auto            output = NftNativeCreateTemp(Text(target) + ".XXXXXX");
    Require(input && output.lpfile);
    try {
        std::array<std::byte, 65536> rgb;
        for (;;) {
            const auto cb = CbReadNativeFile(input.get(), rgb);
            Require(cb.has_value());
            if (*cb == 0)
                break;
            Require(CbWriteNativeFile(output.lpfile.get(), std::span(rgb).first(*cb)) == cb);
        }
        Require(ICopyNativePermissions(output.lpfile.get(), Text(source)) == 0);
        Require(ISyncNativeFile(output.lpfile.get()) == 0);
        output.lpfile.reset();
        Require(IRenameNativePath(output.szPath, Text(target), true, true) == 0);
    } catch (...) {
        output.lpfile.reset();
        IRemoveNativePath(output.szPath, false);
        throw;
    }
}
void Marker(const fs::path &path) {
    auto file = NftNativeCreateTemp(Text(path) + ".XXXXXX");
    Require(bool(file.lpfile));
    bool ok = IPutNativeString("sdl-stars-family-1\n", file.lpfile.get()) == 0 && ISyncNativeFile(file.lpfile.get()) == 0;
    file.lpfile.reset();
    if (ok)
        ok = IRenameNativePath(file.szPath, Text(path), true, true) == 0;
    if (!ok)
        IRemoveNativePath(file.szPath, false);
    Require(ok);
}
thread_local std::map<std::string, std::weak_ptr<NATIVEFAMILYSTATE>> families;
} // namespace
struct NATIVEFAMILYSTATE {
    fs::path        base, parent, journal;
    NATIVEFILEOWNER lock{nullptr, ICloseNativeFile};
    bool            fActive = false, fFailed = false;
    void            Cleanup() {
        fs::remove_all(journal);
        Sync(journal.parent_path());
    }
    void Recover() {
        if (!fs::exists(journal))
            return;
        Require(!fs::is_symlink(journal));
        if (fs::exists(journal / "ready") && !fs::exists(journal / "committed")) {
            const auto old = journal / "old";
            Require(fs::is_directory(old) && !fs::is_symlink(old));
            const auto saved = Members(old, base.filename()), current = Members(parent, base.filename());
            for (const auto &path : saved)
                Copy(old / path, parent / path);
            for (const auto &path : current)
                if (!saved.contains(path)) {
                    // A case-only rename can name the restored file on macOS or
                    // Windows. Never unlink that restored directory entry.
                    bool fRestored = false;
                    for (const auto &previous : saved) {
                        std::error_code ec;
                        if (fs::equivalent(parent / path, parent / previous, ec) && !ec) {
                            fRestored = true;
                            break;
                        }
                    }
                    if (!fRestored) {
                        fs::remove(parent / path);
                        Sync((parent / path).parent_path());
                    }
                }
            Require(IRenameNativePath(Text(journal / "ready"), Text(journal / "committed"), true, true) == 0);
        }
        Cleanup();
    }
    void Begin() {
        Require(fs::create_directory(journal));
        Require(fs::create_directory(journal / "old"));
        for (const auto &path : Members(parent, base.filename()))
            Copy(parent / path, journal / "old" / path);
        Sync(journal / "old");
        Sync(journal);
        Sync(journal.parent_path());
        Sync(journal.parent_path().parent_path());
        Sync(parent);
        Marker(journal / "ready");
        fActive = true;
        fFailed = false;
    }
    bool Finish() {
        if (fFailed)
            return false;
        for (const auto &path : Members(parent, base.filename())) {
            NATIVEFILEOWNER file(PfNativeOpenFlags(Text(parent / path), {.fNative = true}), ICloseNativeFile);
            Require(file && ISyncNativeFile(file.get()) == 0);
            Sync((parent / path).parent_path());
        }
        Sync(parent);
        Require(IRenameNativePath(Text(journal / "ready"), Text(journal / "committed"), true, true) == 0);
        fActive = false;
        // Cleanup is retryable; the durable commit marker is authoritative.
        try {
            Cleanup();
        } catch (...) {
        }
        return true;
    }
};
NATIVEFAMILY::NATIVEFAMILY(std::string_view szBase, bool fWrite) noexcept : fWriter(fWrite) {
    try {
        Require(!szBase.empty() && FUtf8Valid(szBase));
        const auto path = PathFromUtf8(szBase);
        const auto parent = fs::canonical(path.has_parent_path() ? path.parent_path() : fs::path("."));
        const auto base = parent / PathFromUtf8(Fold(Text(path.filename())));
        const auto key = Text(base);
        lpState = families[key].lock();
        if (!lpState) {
            auto state = std::make_shared<NATIVEFAMILYSTATE>();
            state->base = base;
            state->parent = parent;
            const auto control = parent / "save-transactions" / base.filename();
            Require(base.filename() != "." && base.filename() != "..");
            fs::create_directories(control);
            Require(!fs::is_symlink(control) && !fs::is_symlink(control.parent_path()));
            state->journal = control / "transaction";
            state->lock = NfoNativeLock(Text(control / "lock"));
            Require(bool(state->lock));
            state->Recover();
            lpState = std::move(state);
            families[key] = lpState;
        }
        // A reader may retain the lock after a writer fails. Recover the
        // journal before reusing the family, once the failed writer has left.
        if (!lpState->fActive && lpState->fFailed) {
            lpState->Recover();
            lpState->fFailed = false;
        }
        if (fWrite && !lpState->fActive) {
            lpState->Begin();
            fOwner = true;
        }
    } catch (...) {
        if (lpState)
            lpState->fFailed = true;
        lpState.reset();
    }
}
NATIVEFAMILY::~NATIVEFAMILY() {
    if (!lpState || !fWriter || fComplete)
        return;
    lpState->fFailed = true;
    if (fOwner) {
        try {
            lpState->Recover();
        } catch (...) {
        } // Leave journal for the next opener if rollback itself fails.
        lpState->fActive = false;
    }
}
bool NATIVEFAMILY::Commit() noexcept {
    if (!lpState || !fWriter || fComplete)
        return false;
    try {
        if (lpState->fFailed || (fOwner && !lpState->Finish()))
            return false;
        fComplete = true;
        return true;
    } catch (...) {
        return false;
    }
}
std::optional<std::string> SzNativeFamilyBase(std::string_view szPath) {
    const auto path = PathFromUtf8(szPath);
    if (!Extension(Text(path.extension())))
        return std::nullopt;
    auto base = path;
    base.replace_extension();
    return Text(base);
}

bool FDiscardNativeNewGame(std::string_view szDirectory, std::string_view szName) noexcept {
    try {
        const auto directory = NativeFamilyDirectory(fs::absolute(PathFromUtf8(szDirectory)));
        const auto infoDirectory = InspectFamilyPath(directory);
        Require(infoDirectory && infoDirectory->fDirectory && !InspectFamilyPath(directory / ".library"));
        const auto controls = directory / "save-transactions";
        const auto stem = PathFromUtf8(Fold(std::string(szName)));
        Require(!stem.empty() && stem == stem.filename() && stem != "." && stem != "..");
        const auto control = controls / stem;
        const auto journal = control / "transaction";
        const auto lockPath = control / "lock";
        NATIVEFILEOWNER lock(nullptr, ICloseNativeFile);

        const auto infoControls = InspectFamilyPath(controls);
        if (infoControls) {
            Require(infoControls->fDirectory);
            for (const auto &entry : fs::directory_iterator(controls)) {
                const auto info = InspectFamilyPath(entry.path());
                Require(info && info->fDirectory && fs::equivalent(entry.path(), control));
            }
        }
        const auto infoControl = InspectFamilyPath(control);
        if (infoControl) {
            Require(infoControl->fDirectory);
            const auto infoLock = InspectFamilyPath(lockPath);
            Require(!infoLock || infoLock->fRegular);
            lock = NfoNativeLock(SzFromUtf8(lockPath.u8string()));
            Require(bool(lock));
            for (const auto &entry : fs::directory_iterator(control))
                Require(entry.path() == journal || entry.path() == lockPath);
        }
        const auto infoJournal = InspectFamilyPath(journal);
        if (infoJournal) {
            Require(lock && infoJournal->fDirectory);
            // A first write has no prior members to restore. Preserve
            // a journal with saved files, receipts or unknown entries.
            for (const auto &entry : fs::directory_iterator(journal)) {
                const auto szEntry = Text(entry.path().filename());
                const auto info = InspectFamilyPath(entry.path());
                Require(info.has_value());
                if (szEntry == "old" || szEntry == "original") {
                    Require(info->fDirectory && fs::is_empty(entry.path()));
                } else {
                    Require((szEntry == "ready" || szEntry == "committed" || szEntry.starts_with("ready.")) &&
                            info->fRegular);
                }
            }
        }
        // Only the wizard's reserved directory is eligible. A failed writer
        // may have left an empty directory at a game-file destination.
        for (const auto &entry : fs::directory_iterator(directory))
            if (entry.path() != controls) fs::remove(entry.path());
        if (infoJournal) fs::remove_all(journal);
#ifdef _WIN32
        // Windows requires the handle closed before deleting the lock entry.
        lock.reset();
#endif
        if (infoControl) {
            fs::remove(lockPath);
            fs::remove(control);
        }
        fs::remove(controls);
        return fs::remove(directory);
    } catch (...) {
        return false;
    }
}

bool FCopyNativeFileDurable(std::string_view szSource, std::string_view szTarget) noexcept {
    try {
        Copy(PathFromUtf8(szSource), PathFromUtf8(szTarget));
        return true;
    } catch (...) {
        return false;
    }
}
