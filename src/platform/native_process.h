#ifndef STARS_NATIVE_PROCESS_H
#define STARS_NATIVE_PROCESS_H
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#endif

#ifdef _WIN32
#ifndef STARS_MODULE_INTERFACE
#include <optional>
#include <string>
#include <vector>
#endif
[[nodiscard]] std::optional<std::vector<std::string>> RgNativeArguments();
#endif

// Milliseconds used for retries and file salts, with the platform tick behavior.
std::uint32_t DwTickCount();
#endif
