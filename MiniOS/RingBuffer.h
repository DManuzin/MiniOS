#ifndef _RINGBUFFER_H_
#define _RINGBUFFER_H_

#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#ifdef __cplusplus
	extern "C" {
#endif

typedef struct {
    uint8_t *start;
    uint8_t *end;
    volatile uint8_t *readptr;
    volatile uint8_t *writeptr;
    volatile uint8_t full;
    uint16_t entity_size;
} RingBuffer_t;

#define DATA_SIZE_ALLIGN(x)   ( (uint16_t)((x+3) & ~3ul) )

#define RingBuffer_alloc(capacity, entity_size)     \
  (    DATA_SIZE_ALLIGN(sizeof(RingBuffer_t))       \
    + (DATA_SIZE_ALLIGN(entity_size) * capacity)    \
  )

INLINE RingBuffer_t* RingBuffer_ctor(void* raw, const unsigned capacity, const unsigned entity_size)
{
    if (raw == NULL) {
        raw = malloc(RingBuffer_alloc(capacity, entity_size));
    }
    uint8_t* ptr = (uint8_t*)raw;

    RingBuffer_t* rb = (RingBuffer_t*)ptr;
    ptr += DATA_SIZE_ALLIGN(sizeof(RingBuffer_t));

    rb->full = 0;
    rb->entity_size = entity_size;
    rb->start = ptr;
    rb->readptr = ptr;
    rb->writeptr = ptr;

    ptr += capacity * DATA_SIZE_ALLIGN(entity_size);
    rb->end = ptr;

    return rb;
}

INLINE uint_fast8_t RingBuffer_is_full(const RingBuffer_t *rb) {
	return rb->full;
}

INLINE uint_fast8_t RingBuffer_is_empty(const RingBuffer_t *rb) {
	return (rb->full == 0 && rb->readptr == rb->writeptr) ? 1 : 0;
}

INLINE void RingBuffer_write(RingBuffer_t *rb, const void* entity)
{
    OS_ASSERT( ! RingBuffer_is_full(rb) );
    OS_ASSERT(rb->writeptr < rb->end);
    OS_ASSERT(rb->readptr < rb->end);

    uint8_t* ptr = (uint8_t*)rb->writeptr;
    memcpy( ptr, entity, DATA_SIZE_ALLIGN(rb->entity_size) );
    ptr += DATA_SIZE_ALLIGN(rb->entity_size);
    if (ptr == rb->end) {
    	ptr = rb->start;
    }
    rb->writeptr = ptr;

    if (rb->writeptr == rb->readptr) {
    	rb->full = 1;
    }
}

INLINE void RingBuffer_write_front(RingBuffer_t *rb, const void* entity)
{
    OS_ASSERT( ! RingBuffer_is_full(rb) );
    OS_ASSERT(rb->writeptr < rb->end);
    OS_ASSERT(rb->readptr < rb->end);

    uint32_t item_sz = rb->entity_size + 0x3;
    item_sz &= ~0x3ul;

	uint8_t* ptr = (uint8_t*)rb->readptr;
	if (ptr == rb->start) {
		ptr = rb->end;
	}
    ptr -= DATA_SIZE_ALLIGN(rb->entity_size);

    memcpy( ptr, entity, DATA_SIZE_ALLIGN(rb->entity_size) );
    rb->readptr = ptr;

    if (rb->writeptr == rb->readptr) {
    	rb->full = 1;
    }
}

INLINE void RingBuffer_read(RingBuffer_t *rb, void* entity)
{
    OS_ASSERT( ! RingBuffer_is_empty(rb) );
    OS_ASSERT(rb->writeptr < rb->end);
    OS_ASSERT(rb->readptr < rb->end);

    uint8_t* ptr = (uint8_t*)rb->readptr;
    memcpy(entity, ptr, rb->entity_size);

    ptr += DATA_SIZE_ALLIGN(rb->entity_size);
    if (ptr == rb->end) {
    	ptr = rb->start;
    }
    rb->readptr = ptr;
    rb->full = 0;
}


INLINE void RingBuffer_flush(RingBuffer_t *rb)
{
	rb->writeptr = rb->readptr;
	rb->full = 0;
}

#ifdef __cplusplus
	}
#endif

#endif //_RINGBUFFER_H_
