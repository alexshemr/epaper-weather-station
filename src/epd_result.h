#pragma once

enum class BusyResult { stuck, missing, complete };

constexpr BusyResult classifyBusy(bool high, unsigned polls) {
    return high ? BusyResult::stuck : (polls ? BusyResult::complete : BusyResult::missing);
}
