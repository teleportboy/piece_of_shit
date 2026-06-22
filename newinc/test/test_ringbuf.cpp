// newinc/test/test_ringbuf.cpp
#include "test_main.h"
#include "ringbuf.h"

void testRingbuf(void) {
    Rb rb; rbInit(&rb);
    CHECK(rbEmpty(&rb));
    CHECK(rbPush(&rb, 'A'));
    CHECK(rbPush(&rb, 'B'));
    CHECK(!rbEmpty(&rb));
    uint8_t c = 0;
    CHECK(rbPop(&rb, &c)); CHECK_EQ(c, 'A');
    CHECK(rbPop(&rb, &c)); CHECK_EQ(c, 'B');
    CHECK(rbEmpty(&rb));
    CHECK(!rbPop(&rb, &c));               // empty pop fails
    for (int i = 0; i < RB_SIZE - 1; i++) CHECK(rbPush(&rb, (uint8_t)i));
    CHECK(!rbPush(&rb, 0xFF));             // full push fails (one slot reserved)
}
