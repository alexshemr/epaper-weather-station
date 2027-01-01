#pragma once

enum class Event { none, press, hold };

struct Button {
    unsigned presses=0, holds=0;
    unsigned changed=0, started=0;
    bool raw=false, down=false, held=false;

    constexpr Event update(bool active, unsigned now) {
        if (raw != active) {
            raw = active;
            changed = now;
        }
        if (raw != down && now - changed >= 30) {
            down = raw;
            if (down) {
                started = now;
                held = false;
                ++presses;
                return Event::press;
            }
        }
        if (down && raw && !held && now - started >= 2000) {
            held = true;
            ++holds;
            return Event::hold;
        }
        return Event::none;
    }
};
