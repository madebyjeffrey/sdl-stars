#ifndef STARS_HOST_PROFILE_H
#define STARS_HOST_PROFILE_H
#include "common.h"
#ifndef STARS_MODULE_INTERFACE
#include <span>
#include <string_view>
#endif
bool FIniValue(APPSESSION &app, std::string_view szText, StringId idsSection, StringId idsKey, std::span<char> szValue);
std::int32_t LIniInt(APPSESSION &app, std::string_view szText, StringId idsSection, StringId idsKey, std::int32_t lDefault);
#endif
