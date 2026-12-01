#ifndef STARS_FILESYSTEM_H
#define STARS_FILESYSTEM_H
#include "fileio.h"
#ifndef STARS_MODULE_INTERFACE
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#endif
// Paths are strict UTF-8. Create/Remove return true only when they make a change.
// Returned paths use '/' separators on every platform.
// TempDir creates a unique directory atomically. Remove never removes recursively.
std::optional<std::string> SzFilesystemTempDir();
bool FFilesystemCreateDirectory(std::string_view szPath);
std::optional<std::string> SzFilesystemCanonicalPath(std::string_view szPath);
bool FFilesystemRemove(std::string_view szPath);
// Remove a private staging directory and all of its descendants.
void RemoveFilesystemTempTree(std::string_view szPath) noexcept;

// Unlike MakeDir, reservation fails if the directory already exists.
int CreateNativeDir(std::string_view pszDir);
std::optional<std::int64_t> FNativeFileSize(std::string_view pszFile);
bool FNativeDirectoryExists(std::string_view pszDir);
// Inspect the final component without following links or Windows reparse points.
struct NATIVEPATHINFO { bool fDirectory, fLink; };
std::optional<NATIVEPATHINFO> FNativePathInfo(std::string_view psz);
int     RemoveNativeFile(std::string_view psz);
int     RemoveNativePath(std::string_view psz);
int     ReplaceNativeFile(std::string_view pszOld, std::string_view pszNew);
int     RenameNativeFile(std::string_view pszOld, std::string_view pszNew);
NATIVEFILE *PfOpenNativeFile(std::string_view psz, NATIVEFILEMODE mode);

// Preferred separator for joining paths and accepted separators for splitting them.
#ifdef _WIN32
inline constexpr char chDirSep = '\\';
inline constexpr char szDirSep[] = "\\";
inline constexpr char szDirSeps[] = "/\\";
#else
inline constexpr char chDirSep = '/';
inline constexpr char szDirSep[] = "/";
inline constexpr char szDirSeps[] = "/";
#endif


using FNativePathEntryProc = std::function<bool(std::string_view)>;
// Names are borrowed for each synchronous callback. False stops enumeration
// successfully; IO/UTF-8 errors return false with errno. Callback exceptions
// propagate after the directory owner closes. Enumeration order is unchanged.
bool FEnumerateNativeDirectory(std::string_view pszDir, const FNativePathEntryProc &pfnEntry);

#endif
