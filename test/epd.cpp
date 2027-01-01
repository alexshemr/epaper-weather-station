#include "epd_result.h"

static_assert(classifyBusy(true, 0) == BusyResult::stuck, "BUSY high after reset");
static_assert(classifyBusy(true, 10000) == BusyResult::stuck, "timeout");
static_assert(classifyBusy(false, 0) == BusyResult::missing, "no busy pulse");
static_assert(classifyBusy(false, 2200) == BusyResult::complete, "observed completion");
