// swopts.c -- see swopts.h.
#include "swopts.h"

#define COPY0 0x00                      // the blocks with the switches' copy
#define COPY1 0x90
#define DATA  6                         // its nibbles before the checksum's two

// the game's checksum of a block's six nibbles ($C2C3)
static uint8_t sum(const uint8_t *b) {
    unsigned s = 0, c = 1;
    for (int i = 0; i < DATA; i++) {
        s += (b[i] & 0x0Fu) + c;
        c = s >> 8;
        s &= 0xFF;
    }
    return (uint8_t)(s + c);
}

static bool good(const uint8_t *b) {
    return sum(b) == (uint8_t)((b[DATA] & 0x0F) << 4 | (b[DATA + 1] & 0x0F));
}

bool swopts_get(const uint8_t nv[256], uint8_t *dsw0, uint8_t *dsw1) {
    const uint8_t *b = good(nv + COPY1) ? nv + COPY1 : good(nv + COPY0) ? nv + COPY0 : 0;
    if (!b) return false;
    *dsw1 = (uint8_t)((b[0] & 0x0F) << 4 | (b[1] & 0x0F));
    *dsw0 = (uint8_t)((b[2] & 0x0F) << 4 | (b[3] & 0x0F));
    return true;
}

bool swopts_put(uint8_t nv[256], uint8_t dsw0, uint8_t dsw1) {
    uint8_t b[DATA + 2] = {(uint8_t)(dsw1 >> 4), (uint8_t)(dsw1 & 0x0F), (uint8_t)(dsw0 >> 4), (uint8_t)(dsw0 & 0x0F), 0, 0};
    const uint8_t s = sum(b);
    b[DATA] = (uint8_t)(s >> 4);
    b[DATA + 1] = (uint8_t)(s & 0x0F);
    bool changed = false;
    for (int i = 0; i < DATA + 2; i++) {
        changed |= nv[COPY0 + i] != b[i] || nv[COPY1 + i] != b[i];
        nv[COPY0 + i] = nv[COPY1 + i] = b[i];
    }
    return changed;
}
