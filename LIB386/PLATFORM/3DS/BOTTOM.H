#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

enum ThreeDSBottomAction {
    THREEDS_BOTTOM_NONE,
    THREEDS_BOTTOM_MAP,
    THREEDS_BOTTOM_INVENTORY,
    THREEDS_BOTTOM_NORMAL,
    THREEDS_BOTTOM_SPORT,
    THREEDS_BOTTOM_AGGRESSIVE,
    THREEDS_BOTTOM_DISCREET,
    THREEDS_BOTTOM_CONTENT
};

static inline enum ThreeDSBottomAction ThreeDS_BottomHitTest(int32_t x, int32_t y) {
    if (x < 0 || y < 0 || x >= 320 || y >= 240)
        return THREEDS_BOTTOM_NONE;
    if (x >= 240)
        return (enum ThreeDSBottomAction)(THREEDS_BOTTOM_NORMAL + y / 60);
    if (y < 32)
        return x < 120 ? THREEDS_BOTTOM_MAP : THREEDS_BOTTOM_INVENTORY;
    return THREEDS_BOTTOM_CONTENT;
}

static inline int ThreeDS_BottomInventorySlot(int32_t x, int32_t y) {
    if (x < 4 || x >= 235 || y < 36 || y >= 196)
        return -1;
    x -= 4;
    y -= 36;
    if (x % 33 >= 30 || y % 32 >= 29)
        return -1;
    return (y / 32) * 7 + x / 33;
}

typedef struct ThreeDSBottomState {
    bool available;
    int32_t mode;
    int32_t hero_x;
    int32_t hero_z;
    int32_t hero_beta;
    uint8_t terrain[64 * 64];
    uint8_t items[35];
} ThreeDSBottomState;

typedef void (*ThreeDSBottomProvider)(ThreeDSBottomState *state);
typedef uint32_t (*ThreeDSBottomKeyProvider)(unsigned mode);
typedef void (*ThreeDSBottomItemProvider)(int slot);
void ThreeDS_SetBottomProviders(ThreeDSBottomProvider provider, ThreeDSBottomKeyProvider keys,
                                ThreeDSBottomItemProvider item);
void ThreeDS_BottomRender(uint8_t *framebuffer, const uint8_t *font,
                          const ThreeDSBottomState *state, bool inventory, int selected);

#ifdef __cplusplus
}
#endif