#ifndef STARS_LIBRARY_STORAGE_H
#define STARS_LIBRARY_STORAGE_H

#include "filesystem.h"

// Metadata stays outside game records. Callers supply validated library names
// and serialize writes in a directory; publication uses its fixed .library.tmp.
std::int16_t FWriteLibraryMetadataValues(std::string_view pszDir, std::string_view pszName, int iplr,
                                       long long lPlayed, std::string_view pszExchangeName);
// Reads schema 1 or 2. Outputs are usable only on success; failure may alter them.
std::int16_t FReadLibraryMetadata(std::string_view pszDirectory, std::span<char> pszName,
                                int &iplr, long long &lPlayed, std::span<char> pszExchangeName);

// Takes ownership of both open streams and closes both even on copy failure.
std::int16_t FCopyNativeFileContents(NATIVEFILE *pfSource, NATIVEFILE *pfTarget);
// Truncating copy; failed copies attempt to remove the destination.
std::int16_t FCopyNativeFile(std::string_view szSource, std::string_view szTarget);
// Refuses an existing destination; preserves the open failure's errno.
std::int16_t FCopyNativeFileExclusive(std::string_view szSource, std::string_view szTarget);

// Removes a managed tree, including its root. Final-component links are removed
// without traversing their targets. Failure can leave a partially removed tree.
std::int16_t RemoveLibraryGameTree(std::string_view pszDirectory);

// Import cleanup accepts a trusted enumerated entry name under a staging root.
// Shallow cleanup attempts one child level and reports only path-format failure;
// removal/enumeration errors retain their existing best-effort semantics.
bool RemoveImportFile(std::string_view pszRoot, std::string_view pszFile);
// Recursive staging cleanup inspects links before descent. A false callback
// stops enumeration; the enumerator itself treats that stop as successful.
bool RemoveImportTreeEntry(std::string_view pszRoot, std::string_view pszFile);

#endif
