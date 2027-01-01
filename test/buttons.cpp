#include "button.h"

constexpr bool exercise(unsigned t) {
    Button b;
    b.update(true,t);
    b.update(false,t+10);
    b.update(true,t+20);
    if (b.update(true,t+45) != Event::none) return false;
    if (b.update(true,t+55) != Event::press) return false;
    if (b.update(true,t+2054) != Event::none) return false;
    if (b.update(true,t+2055) != Event::hold) return false;
    if (b.update(true,t+4000) != Event::none) return false;
    b.update(false,t+4100);
    b.update(false,t+4140);
    b.update(true,t+4200);
    return b.update(true,t+4240)==Event::press && b.presses==2 && b.holds==1;
}
static_assert(exercise(0), "debounce and hold once");
static_assert(exercise(0xfffffff0u), "millis wrap");
