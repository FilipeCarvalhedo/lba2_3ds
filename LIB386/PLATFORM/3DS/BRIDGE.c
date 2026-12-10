#include "BRIDGE.H"

#include <3ds.h>
#include <stdlib.h>

enum { THREEDS_SCREEN_WIDTH = 400, THREEDS_SCREEN_HEIGHT = 240 };

static uint32_t *s_argb;
static size_t s_argb_capacity;
static uint8_t s_bgr[THREEDS_SCREEN_WIDTH * THREEDS_SCREEN_HEIGHT * 3];

void ThreeDS_Init(void) { gfxInitDefault(); }

void ThreeDS_Shutdown(void) {
    free(s_argb);
    s_argb = NULL;
    s_argb_capacity = 0;
    gfxExit();
}

bool ThreeDS_Present(const PlatformFrame *frame) {
    u16 width, height;
    u8 *framebuffer;
    size_t required;

    if (!frame || !frame->width || !frame->height ||
        (size_t)frame->width > SIZE_MAX / sizeof(uint32_t) / frame->height)
        return false;
    required = (size_t)frame->width * frame->height * sizeof(uint32_t);
    if (required > s_argb_capacity) {
        uint32_t *pixels = (uint32_t *)malloc(required);
        if (!pixels)
            return false;
        free(s_argb);
        s_argb = pixels;
        s_argb_capacity = required;
    }

    if (!ThreeDS_ConvertFrame(frame, s_argb, frame->width * sizeof(uint32_t), s_bgr,
                              THREEDS_SCREEN_WIDTH * 3, THREEDS_SCREEN_WIDTH,
                              THREEDS_SCREEN_HEIGHT))
        return false;

    framebuffer = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &width, &height);
    if (!framebuffer || width != THREEDS_SCREEN_HEIGHT || height != THREEDS_SCREEN_WIDTH)
        return false;

    if (!ThreeDS_CopyToPortraitFramebuffer(s_bgr, THREEDS_SCREEN_WIDTH * 3, framebuffer,
                                            width, height))
        return false;
    gfxFlushBuffers();
    gfxScreenSwapBuffers(GFX_TOP, false);
    gspWaitForVBlank();
    return true;
}

bool ThreeDS_Poll(ThreeDSInput *input) {
    if (!input || !aptMainLoop())
        return false;

    hidScanInput();
    const uint32_t keys = hidKeysHeld();
    circlePosition circle;
    hidCircleRead(&circle);
    input->buttons = 0;
    if (keys & KEY_A) input->buttons |= THREEDS_A;
    if (keys & KEY_B) input->buttons |= THREEDS_B;
    if (keys & KEY_X) input->buttons |= THREEDS_X;
    if (keys & KEY_Y) input->buttons |= THREEDS_Y;
    if (keys & KEY_L) input->buttons |= THREEDS_L;
    if (keys & KEY_R) input->buttons |= THREEDS_R;
    if (keys & KEY_ZL) input->buttons |= THREEDS_ZL;
    if (keys & KEY_ZR) input->buttons |= THREEDS_ZR;
    if (keys & KEY_START) input->buttons |= THREEDS_START;
    if (keys & KEY_SELECT) input->buttons |= THREEDS_SELECT;
    if (keys & KEY_DUP) input->buttons |= THREEDS_UP;
    if (keys & KEY_DDOWN) input->buttons |= THREEDS_DOWN;
    if (keys & KEY_DLEFT) input->buttons |= THREEDS_LEFT;
    if (keys & KEY_DRIGHT) input->buttons |= THREEDS_RIGHT;
    input->circle_x = circle.dx;
    input->circle_y = circle.dy;
    return true;
}