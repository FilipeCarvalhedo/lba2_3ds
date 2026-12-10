#include "../test_harness.h"
#include "BRIDGE.H"

#include <stdint.h>
#include <string.h>

static void set_rgb(uint8_t *palette, uint8_t index, uint8_t red, uint8_t green, uint8_t blue) {
    palette[index * 3] = red;
    palette[index * 3 + 1] = green;
    palette[index * 3 + 2] = blue;
}

static void test_letterbox_and_channel_order(void) {
    uint8_t indices[12] = {1, 1, 2, 2, 1, 1, 2, 2, 3, 3, 4, 4};
    uint8_t palette[256 * 3] = {};
    uint32_t argb[12];
    uint8_t output[8 * 3 * 3];
    set_rgb(palette, 1, 255, 0, 0);
    set_rgb(palette, 2, 0, 255, 0);
    set_rgb(palette, 3, 0, 0, 255);
    set_rgb(palette, 4, 255, 255, 255);
    const PlatformFrame frame = {indices, 4, 3, 4, palette, NULL};

    ASSERT_TRUE(ThreeDS_ConvertFrame(&frame, argb, 4 * sizeof(uint32_t), output, 8 * 3, 8, 3));
    for (uint32_t y = 0; y < 3; ++y) {
        ASSERT_EQ_INT(0, output[y * 8 * 3]);
        ASSERT_EQ_INT(0, output[y * 8 * 3 + 1]);
        ASSERT_EQ_INT(0, output[y * 8 * 3 + 2]);
        ASSERT_EQ_INT(0, output[y * 8 * 3 + 21]);
        ASSERT_EQ_INT(0, output[y * 8 * 3 + 22]);
        ASSERT_EQ_INT(0, output[y * 8 * 3 + 23]);
    }
    ASSERT_EQ_INT(0, output[2 * 3]);
    ASSERT_EQ_INT(0, output[2 * 3 + 1]);
    ASSERT_EQ_INT(255, output[2 * 3 + 2]);
    ASSERT_EQ_INT(0, output[4 * 3]);
    ASSERT_EQ_INT(255, output[4 * 3 + 1]);
    ASSERT_EQ_INT(0, output[4 * 3 + 2]);
}

static int overlay_calls;
static void overlay(uint32_t *pixels, uint32_t pitch, uint32_t width, uint32_t height,
                    const uint8_t *) {
    ++overlay_calls;
    ASSERT_EQ_UINT(2 * sizeof(uint32_t), pitch);
    ASSERT_EQ_UINT(2, width);
    ASSERT_EQ_UINT(1, height);
    pixels[0] = 0xFF112233;
}

static void test_overlay_is_applied_before_scaling(void) {
    uint8_t indices[2] = {0, 0};
    uint8_t palette[256 * 3] = {};
    uint32_t argb[2];
    uint8_t output[2 * 3 * 3];
    PlatformFrame frame = {indices, 2, 1, 2, palette, overlay};
    overlay_calls = 0;

    ASSERT_TRUE(ThreeDS_ConvertFrame(&frame, argb, sizeof(argb), output, 6, 2, 3));
    ASSERT_EQ_INT(1, overlay_calls);
    ASSERT_EQ_INT(0x33, output[6]);
    ASSERT_EQ_INT(0x22, output[7]);
    ASSERT_EQ_INT(0x11, output[8]);
}

static void test_rejects_insufficient_pitches(void) {
    uint8_t indices[4] = {};
    uint8_t palette[256 * 3] = {};
    uint32_t argb[4];
    uint8_t output[12];
    const PlatformFrame frame = {indices, 2, 2, 1, palette, NULL};

    ASSERT_TRUE(!ThreeDS_ConvertFrame(&frame, argb, sizeof(argb), output, 6, 2, 2));
}

static void test_scaling_matches_reference(void) {
    const uint32_t source_sizes[] = {1, 2, 5, 11, 23};
    const uint32_t output_sizes[] = {1, 3, 7, 16, 25};
    uint8_t indices[25 * 23];
    uint8_t palette[256 * 3];
    uint32_t argb[23 * 23];
    uint8_t output[(25 * 3 + 5) * 25];
    uint8_t expected[sizeof(output)];
    for (unsigned index = 0; index < sizeof(palette); ++index)
        palette[index] = (uint8_t)(index * 37 + 11);
    for (unsigned index = 0; index < sizeof(indices); ++index)
        indices[index] = (uint8_t)(index * 17 + 3);

    for (unsigned sw = 0; sw < 5; ++sw) {
        for (unsigned sh = 0; sh < 5; ++sh) {
            for (unsigned dw = 0; dw < 5; ++dw) {
                for (unsigned dh = 0; dh < 5; ++dh) {
                    const uint32_t width = source_sizes[sw], height = source_sizes[sh];
                    const uint32_t out_width = output_sizes[dw], out_height = output_sizes[dh];
                    const uint32_t pitch = out_width * 3 + 5;
                    uint32_t view_width, view_height;
                    if ((uint64_t)out_width * height > (uint64_t)out_height * width) {
                        view_height = out_height;
                        view_width = (uint32_t)((uint64_t)view_height * width / height);
                    } else {
                        view_width = out_width;
                        view_height = (uint32_t)((uint64_t)view_width * height / width);
                    }
                    const PlatformFrame frame = {indices, width, height, width + 2, palette, NULL};
                    memset(output, 0xA5, sizeof(output));
                    memset(expected, 0xA5, sizeof(expected));
                    if (!view_width || !view_height) {
                        ASSERT_TRUE(!ThreeDS_ConvertFrame(&frame, argb, width * sizeof(uint32_t),
                                                         output, pitch, out_width, out_height));
                        continue;
                    }
                    const uint32_t view_x = (out_width - view_width) / 2;
                    const uint32_t view_y = (out_height - view_height) / 2;
                    for (uint32_t y = 0; y < out_height; ++y) {
                        memset(expected + y * pitch, 0, out_width * 3);
                        if (y < view_y || y >= view_y + view_height)
                            continue;
                        const uint32_t source_y = (uint32_t)((uint64_t)(y - view_y) * height / view_height);
                        for (uint32_t x = 0; x < view_width; ++x) {
                            const uint32_t source_x = (uint32_t)((uint64_t)x * width / view_width);
                            const uint8_t *rgb = palette + indices[source_y * (width + 2) + source_x] * 3;
                            uint8_t *pixel = expected + y * pitch + (view_x + x) * 3;
                            pixel[0] = rgb[2];
                            pixel[1] = rgb[1];
                            pixel[2] = rgb[0];
                        }
                    }
                    ASSERT_TRUE(ThreeDS_ConvertFrame(&frame, argb, width * sizeof(uint32_t),
                                                    output, pitch, out_width, out_height));
                    ASSERT_MEM_EQ(expected, output, sizeof(output));
                }
            }
        }
    }
}

static void test_landscape_pixels_map_to_portrait_framebuffer(void) {
    uint8_t landscape[400 * 240 * 3];
    uint8_t portrait[240 * 400 * 3];
    for (uint32_t y = 0; y < 240; ++y) {
        for (uint32_t x = 0; x < 400; ++x) {
            const size_t offset = ((size_t)y * 400 + x) * 3;
            landscape[offset] = (uint8_t)x;
            landscape[offset + 1] = (uint8_t)y;
            landscape[offset + 2] = (uint8_t)(x + y);
        }
    }

    ASSERT_TRUE(ThreeDS_CopyToPortraitFramebuffer(landscape, 400 * 3, portrait, 240, 400));
    for (uint32_t y = 0; y < 240; ++y) {
        for (uint32_t x = 0; x < 400; ++x) {
            const size_t source = ((size_t)y * 400 + x) * 3;
            const size_t destination = ((size_t)x * 240 + (239 - y)) * 3;
            ASSERT_EQ_INT(landscape[source], portrait[destination]);
            ASSERT_EQ_INT(landscape[source + 1], portrait[destination + 1]);
            ASSERT_EQ_INT(landscape[source + 2], portrait[destination + 2]);
        }
    }
    ASSERT_TRUE(!ThreeDS_CopyToPortraitFramebuffer(landscape, 400 * 3, portrait, 400, 240));
}

int main(void) {
    RUN_TEST(test_letterbox_and_channel_order);
    RUN_TEST(test_overlay_is_applied_before_scaling);
    RUN_TEST(test_rejects_insufficient_pitches);
    RUN_TEST(test_scaling_matches_reference);
    RUN_TEST(test_landscape_pixels_map_to_portrait_framebuffer);
    TEST_SUMMARY();
    return test_failures != 0;
}