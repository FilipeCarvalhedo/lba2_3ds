#include "BRIDGE.H"

#include <3ds.h>
#ifdef LBA2_3DS_PERF_DIAGNOSTICS
#include <stdio.h>
#endif
#include <stdlib.h>

enum { THREEDS_SCREEN_WIDTH = 400, THREEDS_SCREEN_HEIGHT = 240 };

static uint32_t *s_argb;
static size_t s_argb_capacity;
static uint8_t s_bgr[THREEDS_SCREEN_WIDTH * THREEDS_SCREEN_HEIGHT * 3];

#ifdef LBA2_3DS_PERF_DIAGNOSTICS
static u64 s_last_present;
static u64 s_frame_ticks;
static u64 s_convert_ticks;
static u64 s_copy_ticks;
static u64 s_wait_ticks;
static unsigned s_frames;
static unsigned s_intervals;

static unsigned long AverageUs(u64 ticks, unsigned count) {
    return count ? (unsigned long)((ticks * 1000000ULL) / SYSCLOCK_ARM11 / count) : 0;
}

static void RecordTiming(u64 begin, u64 converted, u64 copied, u64 finished,
                         uint32_t width, uint32_t height) {
    if (s_last_present) {
        s_frame_ticks += begin - s_last_present;
        ++s_intervals;
    }
    s_last_present = begin;
    s_convert_ticks += converted - begin;
    s_copy_ticks += copied - converted;
    s_wait_ticks += finished - copied;
    if (++s_frames < 300)
        return;
#ifdef LBA2_3DS_SPEEDUP
    const char *path = "sdmc:/3ds/lba2cc/user/perf-fast.txt";
#else
    const char *path = "sdmc:/3ds/lba2cc/user/perf-standard.txt";
#endif
    FILE *file = fopen(path, "a");
    if (file) {
        fprintf(file, "time_ms=%llu frames=%u intervals=%u render=%lux%lu frame_us=%lu convert_us=%lu copy_us=%lu swap_wait_us=%lu\n",
                (unsigned long long)osGetTime(), s_frames, s_intervals,
                (unsigned long)width, (unsigned long)height,
                AverageUs(s_frame_ticks, s_intervals), AverageUs(s_convert_ticks, s_frames),
                AverageUs(s_copy_ticks, s_frames), AverageUs(s_wait_ticks, s_frames));
        fclose(file);
    }
    s_frame_ticks = s_convert_ticks = s_copy_ticks = s_wait_ticks = 0;
    s_frames = s_intervals = 0;
}
#endif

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
#ifdef LBA2_3DS_PERF_DIAGNOSTICS
    const u64 begin = svcGetSystemTick();
    u64 converted, copied;
#endif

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
#ifdef LBA2_3DS_PERF_DIAGNOSTICS
    converted = svcGetSystemTick();
#endif

    framebuffer = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &width, &height);
    if (!framebuffer || width != THREEDS_SCREEN_HEIGHT || height != THREEDS_SCREEN_WIDTH)
        return false;

    if (!ThreeDS_CopyToPortraitFramebuffer(s_bgr, THREEDS_SCREEN_WIDTH * 3, framebuffer,
                                            width, height))
        return false;
#ifdef LBA2_3DS_PERF_DIAGNOSTICS
    copied = svcGetSystemTick();
#endif
    gfxFlushBuffers();
    gfxScreenSwapBuffers(GFX_TOP, false);
    gspWaitForVBlank();
#ifdef LBA2_3DS_PERF_DIAGNOSTICS
    RecordTiming(begin, converted, copied, svcGetSystemTick(), frame->width, frame->height);
#endif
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