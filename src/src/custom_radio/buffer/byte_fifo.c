// BAYCKRC-FLRC-DATALINK 静态字节 FIFO 实现（纯 C，无硬件依赖）

#include "byte_fifo.h"

#define BFR_FIFO_MASK (BFR_FIFO_SIZE - 1)  // 1024 为 2 的幂

void bfifoInit(ByteFifo *f)
{
    f->head = 0;
    f->count = 0;
}

uint16_t bfifoCount(const ByteFifo *f)
{
    return f->count;
}

uint16_t bfifoSpace(const ByteFifo *f)
{
    return (uint16_t)(BFR_FIFO_SIZE - f->count);
}

int bfifoPush(ByteFifo *f, uint8_t b)
{
    if (f->count >= BFR_FIFO_SIZE)
        return 0;
    uint16_t idx = (uint16_t)((f->head + f->count) & BFR_FIFO_MASK);
    f->buf[idx] = b;
    f->count++;
    return 1;
}

uint16_t bfifoPushN(ByteFifo *f, const uint8_t *p, uint16_t n)
{
    uint16_t pushed = 0;
    while (pushed < n && bfifoPush(f, p[pushed]))
        pushed++;
    return pushed;
}

int bfifoPop(ByteFifo *f, uint8_t *out)
{
    if (f->count == 0)
        return 0;
    *out = f->buf[f->head];
    f->head = (uint16_t)((f->head + 1) & BFR_FIFO_MASK);
    f->count--;
    return 1;
}

uint16_t bfifoPopN(ByteFifo *f, uint8_t *out, uint16_t n)
{
    uint16_t popped = 0;
    while (popped < n && bfifoPop(f, &out[popped]))
        popped++;
    return popped;
}

void bfifoClear(ByteFifo *f)
{
    f->head = 0;
    f->count = 0;
}
