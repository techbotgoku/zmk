#pragma once
/* Keep artwork in flash only on its intended half. */
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include "lily58_left.h"
#else
#include "lily58_right.h"
#endif
