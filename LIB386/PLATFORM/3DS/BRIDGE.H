#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <PLATFORM/PLATFORM.H>

#ifdef __cplusplus
extern "C" {
#endif

enum ThreeDSButton {
    THREEDS_A = 1 << 0,
    THREEDS_B = 1 << 1,
    THREEDS_X = 1 << 2,
    THREEDS_Y = 1 << 3,
    THREEDS_L = 1 << 4,
    THREEDS_R = 1 << 5,
    THREEDS_ZL = 1 << 6,
    THREEDS_ZR = 1 << 7,
    THREEDS_START = 1 << 8,
    THREEDS_SELECT = 1 << 9,
    THREEDS_UP = 1 << 10,
    THREEDS_DOWN = 1 << 11,
    THREEDS_LEFT = 1 << 12,
    THREEDS_RIGHT = 1 << 13
};

typedef struct ThreeDSInput {
    uint32_t buttons;
    int16_t circle_x;
    int16_t circle_y;
    uint32_t virtual_key;
} ThreeDSInput;

void ThreeDS_Init(void);
void ThreeDS_Shutdown(void);
bool ThreeDS_Poll(ThreeDSInput *input);
bool ThreeDS_Present(const PlatformFrame *frame);
bool ThreeDS_ConvertFrameToPortraitFramebuffer(const PlatformFrame *frame, uint32_t *argb,
                                                uint32_t argb_pitch, uint8_t *framebuffer,
                                                uint16_t framebuffer_width,
                                                uint16_t framebuffer_height);
bool ThreeDS_CopyToPortraitFramebuffer(const uint8_t *bgr, uint32_t bgr_pitch,
                                       uint8_t *framebuffer, uint16_t framebuffer_width,
                                       uint16_t framebuffer_height);
bool ThreeDS_ConvertFrame(const PlatformFrame *frame, uint32_t *argb, uint32_t argb_pitch,
                          uint8_t *bgr, uint32_t bgr_pitch, uint32_t output_width,
                          uint32_t output_height);

#ifdef __cplusplus
}
#endif