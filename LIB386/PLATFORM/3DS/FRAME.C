#include "BRIDGE.H"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static bool ConvertFrame(const PlatformFrame *frame, uint32_t *argb, uint32_t argb_pitch,
                         uint8_t *destination, uint32_t destination_pitch,
                         uint32_t output_width, uint32_t output_height,
                         uint32_t portrait_framebuffer_width) {
    uint32_t lut[256];
    uint32_t view_width, view_height, view_x, view_y;

    if (!frame || !frame->pixels || !frame->palette_rgb || !destination ||
        !frame->width || !frame->height || frame->pitch < frame->width ||
        frame->height > SIZE_MAX / frame->pitch || !output_width || !output_height)
        return false;

    if (portrait_framebuffer_width) {
        if (portrait_framebuffer_width != output_height ||
            (uint64_t)output_width * output_height > SIZE_MAX / 3)
            return false;
    } else if ((uint64_t)destination_pitch < (uint64_t)output_width * 3 ||
               (destination_pitch && output_height > SIZE_MAX / destination_pitch)) {
        return false;
    }

    if (frame->overlay) {
        if (!argb || (uint64_t)argb_pitch < (uint64_t)frame->width * sizeof(uint32_t) ||
            (argb_pitch && frame->height > SIZE_MAX / argb_pitch))
            return false;

        for (uint32_t i = 0; i < 256; ++i) {
            const uint8_t *rgb = frame->palette_rgb + i * 3;
            lut[i] = 0xFF000000 | ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | rgb[2];
        }

        for (uint32_t y = 0; y < frame->height; ++y) {
            const uint8_t *source = frame->pixels + (size_t)y * frame->pitch;
            uint32_t *destination = (uint32_t *)((uint8_t *)argb + (size_t)y * argb_pitch);
            for (uint32_t x = 0; x < frame->width; ++x)
                destination[x] = lut[source[x]];
        }
        frame->overlay(argb, argb_pitch, frame->width, frame->height, frame->palette_rgb);
    }

    if ((uint64_t)output_width * frame->height > (uint64_t)output_height * frame->width) {
        view_height = output_height;
        view_width = (uint32_t)((uint64_t)view_height * frame->width / frame->height);
    } else {
        view_width = output_width;
        view_height = (uint32_t)((uint64_t)view_width * frame->height / frame->width);
    }
    if (!view_width || !view_height)
        return false;
    view_x = (output_width - view_width) / 2;
    view_y = (output_height - view_height) / 2;
    const uint32_t source_step = frame->width / view_width;
    const uint32_t source_remainder = frame->width % view_width;
    if (portrait_framebuffer_width)
        memset(destination, 0, (size_t)output_width * output_height * 3);

    for (uint32_t y = 0; y < output_height; ++y) {
        uint8_t *row_destination = portrait_framebuffer_width
            ? NULL
            : destination + (size_t)y * destination_pitch;
        if (row_destination)
            memset(row_destination, 0, (size_t)output_width * 3);
        if (y < view_y || y >= view_y + view_height)
            continue;
        const uint32_t source_y = (uint32_t)((uint64_t)(y - view_y) * frame->height / view_height);
        const uint32_t *argb_source = frame->overlay
            ? (const uint32_t *)((const uint8_t *)argb + (size_t)source_y * argb_pitch)
            : NULL;
        const uint8_t *index_source = frame->overlay
            ? NULL
            : frame->pixels + (size_t)source_y * frame->pitch;
        uint32_t source_x = 0;
        uint32_t remainder = 0;
        for (uint32_t x = 0; x < view_width; ++x) {
            uint8_t *out;
            if (portrait_framebuffer_width) {
                const size_t pixel = (size_t)(view_x + x) * portrait_framebuffer_width +
                                     (portrait_framebuffer_width - 1 - y);
                out = destination + pixel * 3;
            } else {
                out = row_destination + (size_t)(view_x + x) * 3;
            }
            if (argb_source) {
                const uint32_t pixel = argb_source[source_x];
                out[0] = (uint8_t)pixel;
                out[1] = (uint8_t)(pixel >> 8);
                out[2] = (uint8_t)(pixel >> 16);
            } else {
                const uint8_t *rgb = frame->palette_rgb + index_source[source_x] * 3;
                out[0] = rgb[2];
                out[1] = rgb[1];
                out[2] = rgb[0];
            }
            source_x += source_step;
            remainder += source_remainder;
            if (remainder >= view_width) {
                remainder -= view_width;
                ++source_x;
            }
        }
    }
    return true;
}

bool ThreeDS_ConvertFrame(const PlatformFrame *frame, uint32_t *argb, uint32_t argb_pitch,
                          uint8_t *bgr, uint32_t bgr_pitch, uint32_t output_width,
                          uint32_t output_height) {
    return ConvertFrame(frame, argb, argb_pitch, bgr, bgr_pitch, output_width, output_height, 0);
}

bool ThreeDS_ConvertFrameToPortraitFramebuffer(const PlatformFrame *frame, uint32_t *argb,
                                                uint32_t argb_pitch, uint8_t *framebuffer,
                                                uint16_t framebuffer_width,
                                                uint16_t framebuffer_height) {
    if (framebuffer_width != 240 || framebuffer_height != 400)
        return false;
    return ConvertFrame(frame, argb, argb_pitch, framebuffer, 0, framebuffer_height,
                        framebuffer_width, framebuffer_width);
}

bool ThreeDS_CopyToPortraitFramebuffer(const uint8_t *bgr, uint32_t bgr_pitch,
                                       uint8_t *framebuffer, uint16_t framebuffer_width,
                                       uint16_t framebuffer_height) {
    if (!bgr || !framebuffer || framebuffer_width != 240 || framebuffer_height != 400 ||
        bgr_pitch < 400 * 3)
        return false;

    for (uint32_t y = 0; y < 240; ++y) {
        const uint8_t *source = bgr + (size_t)y * bgr_pitch;
        for (uint32_t x = 0; x < 400; ++x) {
            const size_t from = (size_t)x * 3;
            const size_t to = ((size_t)x * framebuffer_width + (framebuffer_width - 1 - y)) * 3;
            framebuffer[to] = source[from];
            framebuffer[to + 1] = source[from + 1];
            framebuffer[to + 2] = source[from + 2];
        }
    }
    return true;
}