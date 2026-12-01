#include <array>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
import stars.filesystem;
#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif
#define CHECK(f)                                                                                                                                               \
    do {                                                                                                                                                       \
        if (!(f)) {                                                                                                                                            \
            std::fprintf(stderr, "line %d: %s\n", __LINE__, #f);                                                                                               \
            return 1;                                                                                                                                          \
        }                                                                                                                                                      \
    } while (0)
static bool Write(const std::string &path, const char *text) {
    NATIVEFILEOWNER file(PfNativeOpen(path, NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
    return file && IPutNativeString(text, file.get()) == 0;
}
static std::string Read(const std::string &path) {
    NATIVEFILEOWNER file(PfNativeOpen(path, NATIVEFILEMODE::read), ICloseNativeFile);
    return file ? SzGetNativeLine(file.get()).value_or("") : "";
}
int main() {
    const auto dir = SzFilesystemTempDir();
    CHECK(dir);
    const std::string base = *dir + "/game", old = *dir + "/backup/game.m1";
    CHECK(FEnsureNativeDirectory(*dir + "/backup"));
    CHECK(Write(base + ".hst", "old host") && Write(base + ".m1", "old turn") && Write(old, "older turn"));
    CHECK(Write(*dir + "/backup/other.m1", "other family"));
    {
        NATIVEFAMILY writer(base, true);
        CHECK(writer);
        bool        busy = false;
        std::thread contender([&] {
            NATIVEFAMILY reader(base);
            busy = !reader;
        });
        contender.join();
        CHECK(busy);
        CHECK(Write(base + ".hst", "partial host") && Write(base + ".m2", "new player") && Write(old, "changed backup"));
        CHECK(IUnlinkNativePath(base + ".m1") == 0);
    }
    CHECK(Read(base + ".hst") == "old host" && Read(base + ".m1") == "old turn" && Read(old) == "older turn");
    CHECK(!IGetNativeFileInfo(base + ".m2", NATIVELINKMODE::inspect));
    CHECK(Read(*dir + "/backup/other.m1") == "other family");
    {
        NATIVEFAMILY writer(base, true);
        CHECK(writer);
        {
            NATIVEFAMILY nested(base, true);
            CHECK(nested);
            CHECK(Write(base + ".hst", "nested failure"));
        }
        CHECK(!writer.Commit());
    }
    CHECK(Read(base + ".hst") == "old host");
    {
        NATIVEFAMILY reader(base);
        CHECK(reader);
        const auto blocked = PathFromUtf8(base + ".x1");
        CHECK(std::filesystem::create_directory(blocked));
        CHECK(!NATIVEFAMILY(base, true));
        CHECK(std::filesystem::remove(blocked));

        NATIVEFAMILY writer(base, true);
        CHECK(writer);
        CHECK(Write(base + ".hst", "committed host"));
        CHECK(writer.Commit());
    }
    CHECK(Read(base + ".hst") == "committed host");
    {
        NATIVEFAMILY writer(*dir + "/GAME", true);
        CHECK(writer);
        NATIVEFAMILY nested(base);
        CHECK(nested);
        CHECK(Write(base + ".hst", "case alias failure"));
    }
    CHECK(Read(base + ".hst") == "committed host");

#ifndef _WIN32
    const auto child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        NATIVEFAMILY writer(base, true);
        if (!writer || !Write(base + ".hst", "crashed host") || !Write(old, "crashed backup"))
            _exit(2);
        _exit(0); // Deliberately bypass destructors, as a terminated host would.
    }
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(Read(base + ".hst") == "crashed host");
    {
        NATIVEFAMILY recovered(base);
        CHECK(recovered);
        CHECK(Read(base + ".hst") == "committed host" && Read(old) == "older turn");
    }
#endif
    std::filesystem::remove_all(PathFromUtf8(*dir));
    std::puts("Family rollback, backup isolation, nested failure, commit, locking and interrupted-process recovery passed");
    return 0;
}
