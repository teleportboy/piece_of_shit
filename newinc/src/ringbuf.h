// newinc/src/ringbuf.h
// Header-only single-producer/single-consumer byte ring buffer. The UART0 RX ISR
// is the producer; the main loop is the consumer. Size is a power of two; head
// and tail are free-running indices masked on use, so one slot is never wasted
// for the full/empty distinction beyond the SPSC invariant.
#pragma once
#include <stdint.h>

#define RB_SIZE 128
#define RB_MASK (RB_SIZE - 1)

typedef struct {
    volatile uint16_t head;   // write index (producer)
    volatile uint16_t tail;   // read index  (consumer)
    uint8_t buf[RB_SIZE];
} Rb;

static inline void rbInit(Rb *rb) { rb->head = 0; rb->tail = 0; }
static inline bool rbEmpty(const Rb *rb) { return rb->head == rb->tail; }

static inline bool rbPush(Rb *rb, uint8_t v) {
    uint16_t next = (uint16_t)((rb->head + 1) & RB_MASK);
    if (next == rb->tail) return false;        // full
    rb->buf[rb->head & RB_MASK] = v;
    rb->head = next;
    return true;
}

static inline bool rbPop(Rb *rb, uint8_t *out) {
    if (rb->head == rb->tail) return false;    // empty
    *out = rb->buf[rb->tail & RB_MASK];
    rb->tail = (uint16_t)((rb->tail + 1) & RB_MASK);
    return true;
}
