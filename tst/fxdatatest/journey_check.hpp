#pragma once

// Resolve a failure against the suite header by line number. Keep descriptive
// labels in source instead of consuming AVR flash with one string per check.
__attribute__((noinline)) inline void journeyCheck(FxTest &test, bool ok, uint16_t line) {
    if (ok) {
        ++test.passCount;
    } else {
        ++test.failCount;
        Serial.print(F("FAIL line "));
        Serial.println(line);
    }
}
#define JOURNEY_CHECK(condition) journeyCheck(test, (condition), __LINE__)
