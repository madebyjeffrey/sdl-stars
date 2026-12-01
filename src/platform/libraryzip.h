#ifndef STARS_LIBRARYZIP_H
#define STARS_LIBRARYZIP_H

#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#include <string_view>
#endif

enum { ZIP_IMPORT_INVALID = 0, ZIP_IMPORT_OK = 1, ZIP_IMPORT_UNSUPPORTED_NAME = 2 };

// Paths are UTF-8. Extraction requires a caller-owned staging directory; on
// failure, the caller removes any files already extracted there.
std::int16_t FUnzipLibraryArchive(std::string_view pszArchive, std::string_view pszDirectory);
std::int16_t FZipLibraryDirectory(std::string_view pszDirectory, std::string_view pszArchive);

#endif
