// newinc/test/test_main.cpp
// Minimal host test runner. Each test module exposes void testXxx(void) and is
// listed in main() via RUN(). Exit code = number of failed checks.
#include <stdio.h>
#include "test_main.h"

int testFails = 0;

void testParams(void);
void testParamsFull(void);
void testProto(void);
void testRingbuf(void);
void testTelemetry(void);
void testEvents(void);

int main(void) {
    RUN(testRingbuf);
    RUN(testParams);
    RUN(testParamsFull);
    RUN(testProto);
    RUN(testTelemetry);
    RUN(testEvents);
    printf(testFails ? "\nFAIL: %d check(s)\n" : "\nALL PASS\n", testFails);
    return testFails;
}
