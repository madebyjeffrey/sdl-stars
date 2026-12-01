#ifndef STARS_PREFERENCESUI_H
#define STARS_PREFERENCESUI_H

class APPSESSION;
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#include <string_view>
#endif
void ReadIniPresets(APPSESSION &app, std::string_view szIniFile);
void WriteIniPresets(APPSESSION &app, std::string_view szIniFile);
void ReadIniSelection(APPSESSION &app, std::string_view szSelection);
void ReadIniIdentity(APPSESSION &app, std::string_view szIdentity);
void ReadIniRecent(APPSESSION &app, std::string_view szSection, std::string_view szEntry, std::string_view szIniFile, std::string_view szRecentPath);
#endif
