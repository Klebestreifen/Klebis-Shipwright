#pragma once

#include "soh/cvar_prefixes.h"

namespace Autosave {
inline constexpr char ENABLED_CVAR[] = CVAR_ENHANCEMENT("Autosave");
inline constexpr char INTERVAL_CVAR[] = CVAR_ENHANCEMENT("AutosaveIntervalMinutes");
inline constexpr int MIN_INTERVAL_MINUTES = 1;
inline constexpr int DEFAULT_INTERVAL_MINUTES = 3;
inline constexpr int MAX_INTERVAL_MINUTES = 30;
} // namespace Autosave
