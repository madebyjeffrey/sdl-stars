#ifndef STARS_LIBRARYFILEIO_H
#define STARS_LIBRARYFILEIO_H
#include "filesystem.h"

struct LIBRARYFILEIO {
    decltype(&PfOpenNativeFile)   pfnOpen = PfOpenNativeFile;
    decltype(&CbReadNativeStream)        pfnRead = CbReadNativeStream;
    decltype(&CbWriteNativeStream)       pfnWrite = CbWriteNativeStream;
    decltype(&FNativeStreamError) pfnError = FNativeStreamError;
    decltype(&ICloseNativeFile)   pfnClose = ICloseNativeFile;
};
const LIBRARYFILEIO &LibraryFileIO() noexcept;
class LIBRARYFILEIOSCOPE {
    LIBRARYFILEIO        io;
    const LIBRARYFILEIO *lpPrev;

  public:
    explicit LIBRARYFILEIOSCOPE(const LIBRARYFILEIO &io) noexcept;
    ~LIBRARYFILEIOSCOPE() noexcept;
    LIBRARYFILEIOSCOPE(const LIBRARYFILEIOSCOPE &) = delete;
    LIBRARYFILEIOSCOPE &operator=(const LIBRARYFILEIOSCOPE &) = delete;
};
#endif
