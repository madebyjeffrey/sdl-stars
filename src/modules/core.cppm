module;
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <limits>
#include <memory>
#include <map>
#include <stdexcept>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
#include "../../src/platform/ownership.h"
#include "../../src/platform/byteview.h"
#include "../../src/platform/value.h"
#include "../../src/platform/wire.h"
#include "../../src/platform/locking.h"
#include "../../src/platform/nativeobject.h"
#include "../../src/platform/native.h"
#include "../../src/platform/file_guard.h"

export module stars.core;
export import stars.foundation;
export import stars.native;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../src/core/common.h"
#include "../../src/core/appstate.h"
#include "../../src/core/ai.h"
#include "../../src/core/ai2.h"
#include "../../src/core/ai3.h"
#include "../../src/core/ai4.h"
#include "../../src/core/aicodec.h"
#include "../../src/core/aiutil.h"
#include "../../src/core/aiviews.h"
#include "../../src/core/alert_io.h"
#include "../../src/core/battle.h"
#include "../../src/core/battlecodec.h"
#include "../../src/core/battleviews.h"
#include "../../src/core/build.h"
#include "../../src/core/capacity_io.h"
#include "../../src/core/colony_io.h"
#include "../../src/core/create.h"
#include "../../src/core/enums.h"
#include "../../src/core/file.h"
#include "../../src/core/fleet_query_io.h"
#include "../../src/core/globals.h"
#include "../../src/core/heap_io.h"
#include "../../src/core/host_profile.h"
#include "../../src/core/liststorage.h"
#include "../../src/core/log.h"
#include "../../src/core/logcodec.h"
#include "../../src/core/logviews.h"
#include "../../src/core/memory.h"
#include "../../src/core/messagecodec.h"
#include "../../src/core/messageviews.h"
#include "../../src/core/mine.h"
#include "../../src/core/msg.h"
#include "../../src/core/part_query_io.h"
#include "../../src/core/parts.h"
#include "../../src/core/partviews.h"
#include "../../src/core/planet.h"
#include "../../src/core/planet_query_io.h"
#include "../../src/core/player_choice_io.h"
#include "../../src/core/presentation_io.h"
#include "../../src/core/produce.h"
#include "../../src/core/production_io.h"
#include "../../src/core/race.h"
#include "../../src/core/race_query_io.h"
#include "../../src/core/random_io.h"
#include "../../src/core/record_io.h"
#include "../../src/core/recordcodec.h"
#include "../../src/core/report.h"
#include "../../src/core/research.h"
#include "../../src/core/research_io.h"
#include "../../src/core/save.h"
#include "../../src/core/savedocument.h"
#include "../../src/core/saveformat.h"
#include "../../src/core/ship.h"
#include "../../src/core/ship2.h"
#include "../../src/core/streamcodec.h"
#include "../../src/core/streamviews.h"
#include "../../src/core/strings.h"
#include "../../src/core/structs.h"
#include "../../src/core/taskviews.h"
#include "../../src/core/text_io.h"
#include "../../src/core/thing.h"
#include "../../src/core/thingviews.h"
#include "../../src/core/turn.h"
#include "../../src/core/turn2.h"
#include "../../src/core/turn3.h"
#include "../../src/core/turn_io.h"
#include "../../src/core/ui.h"
#include "../../src/core/util.h"
#include "../../src/core/utilgen.h"
}

extern "C++" {
#include "../../src/core/partviews_impl.h"
}
