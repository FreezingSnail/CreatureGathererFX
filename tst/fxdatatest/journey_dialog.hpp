#pragma once

// One fresh edge per queued page. Never send an extra A into the world
// if an earlier page unexpectedly closed the dialogue.
template<bool (*pressA)()>
__attribute__((noinline)) bool dismissJourneyPages(uint8_t remaining) {
    while (remaining) {
        if (dialogMenu.dialogCount != remaining || !pressA()) return false;
        --remaining;
    }
    return !dialogMenu.peek();
}
