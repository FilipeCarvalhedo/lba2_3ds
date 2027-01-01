#include "BOTTOM.H"
#include "BOTTOM_ICONS.H"
#include "BOTTOM_ITEM_ICONS.H"

#include <stddef.h>
#include <stdio.h>

static void Pixel(uint8_t *buffer, int x, int y, uint32_t color) {
    if (x < 0 || y < 0 || x >= 320 || y >= 240)
        return;
    size_t offset = ((size_t)x * 240 + (239 - (size_t)y)) * 3;
    buffer[offset] = (uint8_t)color;
    buffer[offset + 1] = (uint8_t)(color >> 8);
    buffer[offset + 2] = (uint8_t)(color >> 16);
}

static void Rect(uint8_t *buffer, int x, int y, int width, int height, uint32_t color) {
    for (int col = x; col < x + width; ++col)
        for (int row = y; row < y + height; ++row)
            Pixel(buffer, col, row, color);
}

static void Frame(uint8_t *buffer, int x, int y, int width, int height,
                  uint32_t color) {
    Rect(buffer, x, y, width, 1, color);
    Rect(buffer, x, y + height - 1, width, 1, color);
    Rect(buffer, x, y, 1, height, color);
    Rect(buffer, x + width - 1, y, 1, height, color);
}

static void Line(uint8_t *buffer, int x0, int y0, int x1, int y1,
                 uint32_t color) {
    int dx = x1 - x0;
    int dy = y1 - y0;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (;;) {
        Pixel(buffer, x0, y0, color);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}

static void Circle(uint8_t *buffer, int cx, int cy, int radius,
                   uint32_t color) {
    for (int y = -radius; y <= radius; ++y) {
        for (int x = -radius; x <= radius; ++x) {
            if (x * x + y * y <= radius * radius)
                Pixel(buffer, cx + x, cy + y, color);
        }
    }
}

static void RoundedRect(uint8_t *buffer, int x, int y, int width, int height,
                        int radius, uint32_t color) {
    if (width <= radius * 2 || height <= radius * 2) {
        Rect(buffer, x, y, width, height, color);
        return;
    }
    Rect(buffer, x + radius, y, width - radius * 2, height, color);
    Rect(buffer, x, y + radius, radius, height - radius * 2, color);
    Rect(buffer, x + width - radius, y + radius, radius, height - radius * 2, color);
    for (int cy = -radius; cy <= 0; ++cy) {
        for (int cx = -radius; cx <= 0; ++cx) {
            if (cx * cx + cy * cy <= radius * radius) {
                Pixel(buffer, x + radius + cx, y + radius + cy, color);
                Pixel(buffer, x + width - radius - cx - 1, y + radius + cy, color);
                Pixel(buffer, x + radius + cx, y + height - radius - cy - 1, color);
                Pixel(buffer, x + width - radius - cx - 1, y + height - radius - cy - 1, color);
            }
        }
    }
}

static void Text(uint8_t *buffer, const uint8_t *font, int x, int y, const char *text, uint32_t color) {
    if (!font)
        return;
    while (*text) {
        const uint8_t *glyph = font + (unsigned char)*text * 8;
        for (int row = 0; row < 8; ++row)
            for (int col = 0; col < 8; ++col)
                if (glyph[row] & (0x80 >> col))
                    Pixel(buffer, x + col, y + row, color);
        x += 8;
        ++text;
    }
}

static const char *Translate(const ThreeDSBottomState *state, const char *text) {
    const char *translated = state->translate
        ? state->translate(text, state->language)
        : NULL;
    return translated ? translated : text;
}

static void BlitModeIcon(uint8_t *buffer, int cx, int cy, unsigned mode) {
    if (mode >= 4)
        return;
    int left = cx - 18;
    int top = cy - 17;
    for (int y = 0; y < 34; ++y) {
        for (int x = 0; x < 36; ++x) {
            uint32_t source = ThreeDSBottomModeIcons[mode][y][x];
            uint32_t alpha = source >> 24;
            int px = left + x;
            int py = top + y;
            if (alpha == 0 || px < 0 || py < 0 || px >= 320 || py >= 240)
                continue;
            if (alpha == 255) {
                Pixel(buffer, px, py, source & 0x00ffffff);
                continue;
            }
            size_t offset = ((size_t)px * 240 + (239 - (size_t)py)) * 3;
            uint32_t destination = buffer[offset] |
                                   ((uint32_t)buffer[offset + 1] << 8) |
                                   ((uint32_t)buffer[offset + 2] << 16);
            uint32_t result = 0;
            for (int shift = 0; shift <= 16; shift += 8) {
                uint32_t src = (source >> shift) & 255;
                uint32_t dst = (destination >> shift) & 255;
                uint32_t blended = (src * alpha + dst * (255 - alpha) + 127) / 255;
                result |= blended << shift;
            }
            Pixel(buffer, px, py, result);
        }
    }
}

static void DrawHeartIcon(uint8_t *buffer, int cx, int cy, uint32_t color) {
    Circle(buffer, cx - 3, cy - 2, 3, color);
    Circle(buffer, cx + 3, cy - 2, 3, color);
    for (int row = 0; row < 6; ++row) {
        int half_width = 6 - row;
        Rect(buffer, cx - half_width, cy + row, half_width * 2 + 1, 1, color);
    }
}

static void DrawCloverIcon(uint8_t *buffer, int cx, int cy, uint32_t color) {
    Circle(buffer, cx, cy - 3, 3, color);
    Circle(buffer, cx - 3, cy, 3, color);
    Circle(buffer, cx + 3, cy, 3, color);
    Circle(buffer, cx, cy + 3, 3, color);
    Line(buffer, cx, cy + 2, cx + 3, cy + 7, 0x4c8f69);
}

static void DrawMagicIcon(uint8_t *buffer, int cx, int cy, uint32_t color) {
    static const int widths[9] = {2, 4, 6, 8, 10, 8, 6, 4, 2};
    for (int row = 0; row < 9; ++row)
        Rect(buffer, cx - widths[row] / 2, cy - 5 + row, widths[row], 1, color);
    Pixel(buffer, cx - 1, cy - 2, 0xc3eef4);
}

static void DrawKeyIcon(uint8_t *buffer, int cx, int cy, uint32_t color) {
    Circle(buffer, cx - 3, cy - 1, 4, color);
    Circle(buffer, cx - 3, cy - 1, 1, 0x10191c);
    Rect(buffer, cx, cy - 2, 8, 3, color);
    Rect(buffer, cx + 4, cy, 2, 3, color);
    Rect(buffer, cx + 7, cy, 2, 2, color);
}

static void DrawStatusBar(uint8_t *buffer, int x, int y, uint8_t value,
                          uint8_t maximum, uint32_t color) {
    const int width = 30;
    const int height = 6;
    Rect(buffer, x, y, width, height, 0x10191c);
    int fill = maximum ? ((int)value * (width - 2)) / maximum : 0;
    if (fill > width - 2)
        fill = width - 2;
    if (fill > 0)
        Rect(buffer, x + 1, y + 1, fill, height - 2, color);
    Frame(buffer, x, y, width, height, 0x91aaa5);
}

static void DrawStatusHud(uint8_t *buffer, const uint8_t *font,
                          const ThreeDSBottomState *state) {
    const int life_x = 194;
    const int clover_x = 230;
    const int magic_x = 266;
    const int key_x = 302;
    DrawHeartIcon(buffer, life_x, 11, 0xe66a55);
    DrawStatusBar(buffer, life_x - 15, 25, state->life_points,
                  state->life_max, 0xe66a55);
    DrawCloverIcon(buffer, clover_x, 10, 0x65b78a);
    char count[12];
    sprintf(count, "%u/%u", (unsigned)state->clover_count,
            (unsigned)state->clover_total);
    int width = 0;
    for (const char *p = count; *p; ++p)
        width += 8;
    Text(buffer, font, clover_x - width / 2, 21, count, 0xdbe7df);
    DrawMagicIcon(buffer, magic_x, 11, 0x75b9d8);
    DrawStatusBar(buffer, magic_x - 15, 25, state->magic_points,
                  state->magic_max, 0x75b9d8);
    DrawKeyIcon(buffer, key_x - 2, 10, 0xe4c66f);
    sprintf(count, "%u", (unsigned)state->key_count);
    Text(buffer, font, key_x - 4, 21, count, 0xdbe7df);
}

static void DrawPersonMapMarker(uint8_t *buffer, int cx, int cy) {
    Circle(buffer, cx, cy - 2, 2, 0x30251d);
    Circle(buffer, cx, cy - 2, 1, 0xf0c181);
    RoundedRect(buffer, cx - 3, cy, 7, 5, 1, 0x5685cb);
    Line(buffer, cx - 1, cy + 4, cx - 3, cy + 7, 0x253143);
    Line(buffer, cx + 1, cy + 4, cx + 3, cy + 7, 0x253143);
}

static void DrawDoorMapMarker(uint8_t *buffer, int cx, int cy) {
    RoundedRect(buffer, cx - 3, cy - 5, 7, 10, 1, 0xd78a56);
    Frame(buffer, cx - 3, cy - 5, 7, 10, 0x392e25);
    Pixel(buffer, cx + 1, cy, 0xf0bb73);
}

static void DrawStairMapMarker(uint8_t *buffer, int cx, int cy) {
    Rect(buffer, cx - 4, cy + 2, 8, 2, 0x84c4cc);
    Rect(buffer, cx - 2, cy, 6, 2, 0x84c4cc);
    Rect(buffer, cx, cy - 2, 4, 2, 0x84c4cc);
    Line(buffer, cx - 4, cy + 4, cx + 4, cy + 4, 0x18343a);
}

static void TinyText(uint8_t *buffer, const uint8_t *font, int x, int y,
                     const char *text, uint32_t color) {
    if (!font)
        return;
    while (*text) {
        const uint8_t *glyph = font + (unsigned char)*text * 8;
        for (int row = 0; row < 6; ++row) {
            int source_row = row * 8 / 6;
            for (int col = 0; col < 5; ++col) {
                int source_col = col * 8 / 5;
                if (glyph[source_row] & (0x80 >> source_col))
                    Pixel(buffer, x + col, y + row, color);
            }
        }
        x += 5;
        ++text;
    }
}

static void DrawMapLegend(uint8_t *buffer, const uint8_t *font,
                          const ThreeDSBottomState *state) {
    RoundedRect(buffer, 197, 43, 20, 20, 5, 0x26373a);
    Frame(buffer, 198, 44, 18, 18, 0x78a89d);
    Text(buffer, font, 203, 47, "N", 0xfff3b7);
    Line(buffer, 207, 60, 207, 53, 0xf5c758);

    const int icon_x = 188;
    const int text_x = 196;
    const int row_y[] = {70, 82, 94, 106, 118, 130};
    Rect(buffer, icon_x - 3, row_y[0], 7, 7, 0x71866a);
    TinyText(buffer, font, text_x, row_y[0], Translate(state, "Floor"), 0xd6dfd8);
    Rect(buffer, icon_x - 3, row_y[1], 7, 7, 0x4b6670);
    TinyText(buffer, font, text_x, row_y[1], Translate(state, "Wall"), 0xd6dfd8);
    Circle(buffer, icon_x, row_y[2] + 3, 3, 0xf5c758);
    TinyText(buffer, font, text_x, row_y[2], Translate(state, "You"), 0xd6dfd8);
    DrawPersonMapMarker(buffer, icon_x, row_y[3] + 3);
    TinyText(buffer, font, text_x, row_y[3], Translate(state, "Person"), 0xd6dfd8);
    DrawDoorMapMarker(buffer, icon_x, row_y[4] + 3);
    TinyText(buffer, font, text_x, row_y[4], Translate(state, "Door"), 0xd6dfd8);
    DrawStairMapMarker(buffer, icon_x, row_y[5] + 3);
    TinyText(buffer, font, text_x, row_y[5], Translate(state, "Stairs"), 0xd6dfd8);
}

static const char *const itemNames[40] = {
    "Holomap", "Magic Ball", "Darts", "Sendell Ball", "Tunic", "Pearl",
    "Key", "Steering Wheel", "Money", "Pistol", "Sabre", "Glove", "Protopack",
    "Ticket", "Penguin", "Gazogem", "Medal", "Acid", "Song", "Ring",
    "Umbrella", "Gem", "Shell", "Blowpipe", "Vision", "Pie", "Radio",
    "Flower", "Slate", "Translator", "Diploma", "Key 1", "Key 2", "Key 3",
    "Key 4", "Queen's Key", "Pickaxe", "Key", "Ticket", "Protection"
};

static void DrawItemIcon(uint8_t *buffer, int cx, int cy, uint8_t item,
                         uint8_t variant, bool selected) {
    if (item < 40) {
        int icon = ThreeDSBottomItemSlots[item];
        if (item == 1 && variant > 0)
            icon = variant == 1 ? 35 : 36;
        if (icon >= 0) {
            int left = cx - 9;
            int top = cy - 9;
            for (int y = 0; y < 18; ++y) {
                for (int x = 0; x < 18; ++x) {
                    uint32_t pixel = ThreeDSBottomItemIcons[icon][y][x];
                    if (pixel >> 24)
                        Pixel(buffer, left + x, top + y, pixel & 0x00ffffff);
                }
            }
            return;
        }
    }
    uint32_t base = selected ? 0xffc86b : 0x82cbc1;
    uint32_t gold = 0xf5c758;
    uint32_t ink = 0x102027;
    switch (item) {
    case 0:
        Circle(buffer, cx, cy, 8, 0x426b72);
        Circle(buffer, cx, cy, 5, base);
        Line(buffer, cx - 8, cy, cx + 8, cy, ink);
        Line(buffer, cx, cy - 8, cx, cy + 8, ink);
        break;
    case 1:
        Circle(buffer, cx, cy, 8, 0x3155a2);
        Circle(buffer, cx - 2, cy - 3, 3, 0x91c5ff);
        Line(buffer, cx - 6, cy + 5, cx + 5, cy - 6, base);
        break;
    case 2:
        Line(buffer, cx - 7, cy + 6, cx + 7, cy - 7, 0xdce8d4);
        Line(buffer, cx - 8, cy + 3, cx - 3, cy + 7, gold);
        break;
    case 3:
        Circle(buffer, cx, cy, 8, 0x3b7fa2);
        Circle(buffer, cx, cy, 4, gold);
        break;
    case 4:
        Rect(buffer, cx - 7, cy - 6, 14, 13, 0x5e43a0);
        Frame(buffer, cx - 7, cy - 6, 14, 13, base);
        Line(buffer, cx, cy - 6, cx, cy + 7, gold);
        break;
    case 5:
    case 16:
    case 21:
        Circle(buffer, cx, cy, 8, gold);
        Circle(buffer, cx - 2, cy - 2, 3, 0xffefad);
        break;
    case 6:
    case 31:
    case 32:
    case 33:
    case 34:
    case 35:
        Circle(buffer, cx - 4, cy - 3, 5, gold);
        Circle(buffer, cx - 4, cy - 3, 2, ink);
        Line(buffer, cx + 1, cy + 2, cx + 8, cy + 9, gold);
        Line(buffer, cx + 4, cy + 5, cx + 7, cy + 2, gold);
        break;
    case 7:
        Circle(buffer, cx, cy, 8, 0x26373a);
        Frame(buffer, cx - 6, cy - 6, 12, 12, base);
        Line(buffer, cx - 6, cy, cx + 6, cy, gold);
        break;
    case 8:
        Circle(buffer, cx - 5, cy, 5, gold);
        Circle(buffer, cx + 5, cy, 5, gold);
        break;
    case 9:
        Rect(buffer, cx - 8, cy - 3, 11, 6, 0x66747a);
        Rect(buffer, cx + 3, cy - 1, 7, 3, 0x66747a);
        Rect(buffer, cx - 6, cy - 6, 5, 3, base);
        break;
    case 10:
        Line(buffer, cx - 8, cy + 7, cx + 8, cy - 8, 0xdce8d4);
        Line(buffer, cx - 5, cy + 8, cx - 8, cy + 4, base);
        break;
    case 11:
        Rect(buffer, cx - 7, cy - 5, 14, 11, 0x6aa0a1);
        Frame(buffer, cx - 7, cy - 5, 14, 11, base);
        Rect(buffer, cx - 4, cy - 2, 8, 5, 0x4a6f72);
        break;
    case 12:
        Rect(buffer, cx - 7, cy - 7, 14, 14, 0x4a6f72);
        Rect(buffer, cx - 3, cy - 3, 6, 6, gold);
        break;
    case 13:
    case 37:
    case 38:
        Rect(buffer, cx - 7, cy - 8, 14, 16, 0xf0e6b6);
        Frame(buffer, cx - 7, cy - 8, 14, 16, gold);
        Line(buffer, cx - 4, cy - 3, cx + 4, cy - 3, 0x6d6a55);
        Line(buffer, cx - 4, cy + 2, cx + 4, cy + 2, 0x6d6a55);
        break;
    case 14:
        Rect(buffer, cx - 6, cy - 2, 12, 9, 0x20272a);
        Circle(buffer, cx - 5, cy - 4, 3, 0xf5c758);
        Circle(buffer, cx + 5, cy - 4, 3, 0xf5c758);
        Line(buffer, cx, cy + 7, cx, cy + 9, gold);
        break;
    case 15:
        Circle(buffer, cx, cy, 8, 0x62a765);
        Rect(buffer, cx - 2, cy - 8, 4, 16, 0xcde9b5);
        break;
    case 17:
        Circle(buffer, cx, cy, 8, 0x4d9b53);
        Rect(buffer, cx - 2, cy - 6, 4, 12, base);
        break;
    case 18:
        Line(buffer, cx - 7, cy + 6, cx - 2, cy - 6, gold);
        Line(buffer, cx - 2, cy - 6, cx + 7, cy + 5, gold);
        Circle(buffer, cx, cy + 2, 3, 0xe06a9a);
        break;
    case 19:
        Circle(buffer, cx, cy, 8, gold);
        Circle(buffer, cx, cy, 4, 0x9b5bd1);
        break;
    case 20:
        Line(buffer, cx - 8, cy + 7, cx - 8, cy - 3, 0x6c91a6);
        Line(buffer, cx - 8, cy - 3, cx + 8, cy - 3, 0x6c91a6);
        Rect(buffer, cx - 2, cy - 7, 4, 4, 0x829dab);
        break;
    case 22:
        Circle(buffer, cx - 5, cy + 2, 6, 0xf0e6b6);
        Circle(buffer, cx + 5, cy + 2, 6, 0xf0e6b6);
        Line(buffer, cx, cy - 7, cx, cy + 7, base);
        break;
    case 23:
        Line(buffer, cx - 8, cy + 7, cx + 7, cy - 8, 0x7e9f78);
        Rect(buffer, cx + 4, cy - 8, 5, 4, gold);
        break;
    case 24:
        Circle(buffer, cx, cy, 8, 0x4f7fba);
        Rect(buffer, cx - 1, cy - 7, 2, 14, 0xcde9ff);
        Line(buffer, cx - 7, cy, cx + 7, cy, 0xcde9ff);
        break;
    case 25:
        Circle(buffer, cx, cy + 2, 8, gold);
        Rect(buffer, cx - 6, cy - 5, 12, 5, 0xe8d49a);
        break;
    case 26:
        Rect(buffer, cx - 8, cy - 5, 16, 10, 0x52636c);
        Circle(buffer, cx - 4, cy - 7, 3, 0xb5c5c6);
        Circle(buffer, cx + 4, cy - 7, 3, 0xb5c5c6);
        break;
    case 27:
        Circle(buffer, cx, cy + 3, 7, 0xe3a8c3);
        Line(buffer, cx, cy - 4, cx, cy - 9, 0x7da75d);
        break;
    case 28:
        Rect(buffer, cx - 8, cy - 7, 16, 14, 0x3a6b70);
        Frame(buffer, cx - 8, cy - 7, 16, 14, gold);
        break;
    case 29:
        Circle(buffer, cx - 5, cy + 1, 4, gold);
        Circle(buffer, cx + 5, cy + 1, 4, gold);
        Line(buffer, cx - 5, cy - 6, cx - 5, cy - 10, base);
        Line(buffer, cx + 5, cy - 6, cx + 5, cy - 10, base);
        break;
    case 30:
        Rect(buffer, cx - 8, cy - 6, 16, 12, 0x9a7347);
        Frame(buffer, cx - 8, cy - 6, 16, 12, gold);
        break;
    case 36:
        Line(buffer, cx - 7, cy + 7, cx + 7, cy - 7, gold);
        Line(buffer, cx - 7, cy + 3, cx - 3, cy + 7, gold);
        Line(buffer, cx + 3, cy - 7, cx + 7, cy - 3, gold);
        break;
    case 39:
        Circle(buffer, cx, cy, 8, 0x8d4ba7);
        Rect(buffer, cx - 2, cy - 7, 4, 14, gold);
        break;
    default:
        Circle(buffer, cx, cy, 8, 0x52636c);
        Line(buffer, cx - 5, cy - 5, cx + 5, cy + 5, gold);
        Line(buffer, cx + 5, cy - 5, cx - 5, cy + 5, gold);
        break;
    }
}

void ThreeDS_BottomRender(uint8_t *buffer, const uint8_t *font,
                          const ThreeDSBottomState *state, bool inventory, int selected) {
    if (!buffer || !state)
        return;

    Rect(buffer, 0, 0, 320, 240, 0x10181c);
    for (int y = 0; y < 240; y += 4)
        Rect(buffer, 0, y, 320, 1, (y & 8) ? 0x111d21 : 0x0d1518);

    RoundedRect(buffer, 4, 3, 312, 29, 6, 0x0a1114);
    RoundedRect(buffer, 6, 5, 84, 25, 5,
                inventory ? 0x26373a : 0x247a72);
    RoundedRect(buffer, 92, 5, 84, 25, 5,
                inventory ? 0x247a72 : 0x26373a);
    Text(buffer, font, 32, 14, Translate(state, "Map"), 0xf4f1dc);
    Text(buffer, font, 94, 14, Translate(state, "Inventory"), 0xf4f1dc);
    Rect(buffer, 176, 6, 1, 23, 0x587a77);
    DrawStatusHud(buffer, font, state);

    for (int mode = 0; mode < 4; ++mode) {
        bool active = state->available && state->mode == mode;
        int y = 36 + mode * 50;
        RoundedRect(buffer, 242, y + 2, 74, 44, 7,
                    active ? 0xc96d37 : 0x26373a);
        Frame(buffer, 243, y + 3, 72, 42,
              active ? 0xffd18a : 0x536768);
        BlitModeIcon(buffer, 279, y + 24, (unsigned)mode);
    }

    if (!state->available) {
        RoundedRect(buffer, 14, 78, 216, 70, 9, 0x1b292d);
        Frame(buffer, 15, 79, 214, 68, 0x536768);
        return;
    }

    if (!inventory) {
        RoundedRect(buffer, 7, 37, 228, 198, 9, 0x091014);
        Frame(buffer, 8, 38, 226, 196, 0x78a89d);

        const int map_x = 14;
        const int map_y = 43;
        const int map_width = 166;
        const int map_height = 152;
        RoundedRect(buffer, map_x - 3, map_y - 3, 172, 158, 5, 0x1b292d);
        Frame(buffer, map_x - 3, map_y - 3, 172, 158, 0x9abeb2);
        for (int z = 0; z < 64; ++z) {
            for (int x = 0; x < 64; ++x) {
                uint8_t cell = state->terrain[z * 64 + x];
                uint32_t color = cell == 0 ? 0x26373a :
                                 cell == 1 ? 0x71866a : 0x4b6670;
                int left = map_x + x * map_width / 64;
                int right = map_x + (x + 1) * map_width / 64;
                int top = map_y + (63 - z) * map_height / 64;
                int bottom = map_y + (64 - z) * map_height / 64;
                Rect(buffer, left, top, right - left, bottom - top, color);
                if (((x & 7) == 0 || (z & 7) == 0) && cell != 0)
                    Pixel(buffer, left, top, 0x91a38f);
                uint8_t markers = state->map_markers[z * 64 + x];
                int marker_x = map_x + (2 * x + 1) * map_width / 128;
                int marker_y = map_y + (2 * (63 - z) + 1) * map_height / 128;
                if (markers & THREEDS_MAP_PERSON)
                    DrawPersonMapMarker(buffer, marker_x, marker_y);
                if (markers & THREEDS_MAP_DOOR)
                    DrawDoorMapMarker(buffer, marker_x, marker_y);
                if (markers & THREEDS_MAP_STAIR)
                    DrawStairMapMarker(buffer, marker_x, marker_y);
            }
        }

        if (state->hero_x >= 0 && state->hero_x < 64 &&
            state->hero_z >= 0 && state->hero_z < 64) {
            int hx = map_x + (2 * state->hero_x + 1) * map_width / 128;
            int hy = map_y + (2 * (63 - state->hero_z) + 1) * map_height / 128;
            Circle(buffer, hx, hy, 6, 0x73441f);
            Circle(buffer, hx, hy, 4, 0xf5c758);

            int dx = 0, dy = -9;
            int dir = ((state->hero_beta & 4095) + 256) / 512;
            switch (dir & 7) {
            case 0: dx = 0; dy = -9; break;
            case 1: dx = 6; dy = -6; break;
            case 2: dx = 9; dy = 0; break;
            case 3: dx = 6; dy = 6; break;
            case 4: dx = 0; dy = 9; break;
            case 5: dx = -6; dy = 6; break;
            case 6: dx = -9; dy = 0; break;
            default: dx = -6; dy = -6; break;
            }
            Line(buffer, hx, hy, hx + dx, hy + dy, 0xffefb1);
        }

        DrawMapLegend(buffer, font, state);

        char coords[12];
        if (state->hero_x >= 0) {
            sprintf(coords, "%02d:%02d", state->hero_x, state->hero_z);
            Text(buffer, font, 184, 213, coords, 0xdce5df);
        }
        return;
    }

    RoundedRect(buffer, 7, 37, 228, 168, 9, 0x172329);
    Frame(buffer, 8, 38, 226, 166, 0x78a89d);
    for (int slot = 0; slot < 35; ++slot) {
        int x = 10 + (slot % 7) * 31;
        int y = 42 + (slot / 7) * 31;
        bool is_selected = slot == selected;
        uint8_t item = state->items[slot];
        RoundedRect(buffer, x, y, 27, 27, 5,
                    is_selected ? 0xb95e32 :
                    item == 255 ? 0x202e32 : 0x304348);
        Frame(buffer, x + 1, y + 1, 25, 25,
              is_selected ? 0xffe0a0 :
              item == 255 ? 0x40575a : 0x66827e);
        if (item < 40)
            DrawItemIcon(buffer, x + 13, y + 13, item,
                         state->item_variants[slot], is_selected);
    }

    RoundedRect(buffer, 7, 207, 228, 28, 7, 0x0d171b);
    Frame(buffer, 8, 208, 226, 26, 0x78a89d);
    if (selected >= 0 && selected < 35 && state->items[selected] < 40) {
        uint8_t item = state->items[selected];
        RoundedRect(buffer, 12, 211, 20, 20, 5, 0x304348);
        DrawItemIcon(buffer, 22, 221, item, state->item_variants[selected], true);
        Text(buffer, font, 41, 217, Translate(state, itemNames[item]), 0xfff3d1);
    } else {
        Text(buffer, font, 41, 217, Translate(state, "Select an item"), 0x91a8a2);
    }
}