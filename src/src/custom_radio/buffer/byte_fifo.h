#pragma once
// BAYCKRC-FLRC-DATALINK 静态字节 FIFO（纯软件模块，无硬件依赖）
// 1024 字节环形缓冲，静态分配，禁止动态内存

#include <stdint.h>

#define BFR_FIFO_SIZE 1024

typedef struct
{
    uint8_t  buf[BFR_FIFO_SIZE];
    uint16_t head;    // 读索引
    uint16_t count;   // 当前字节数
} ByteFifo;

#ifdef __cplusplus
extern "C" {
#endif

void     bfifoInit(ByteFifo *f);
uint16_t bfifoCount(const ByteFifo *f);
uint16_t bfifoSpace(const ByteFifo *f);
int      bfifoPush(ByteFifo *f, uint8_t b);                    // 1=成功 0=满
uint16_t bfifoPushN(ByteFifo *f, const uint8_t *p, uint16_t n); // 返回实际写入数
int      bfifoPop(ByteFifo *f, uint8_t *out);                  // 1=成功 0=空
uint16_t bfifoPopN(ByteFifo *f, uint8_t *out, uint16_t n);      // 返回实际读出数
void     bfifoClear(ByteFifo *f);

#ifdef __cplusplus
}
#endif
