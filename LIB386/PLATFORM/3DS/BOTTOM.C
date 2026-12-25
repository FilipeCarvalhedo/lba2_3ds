#include "BOTTOM.H"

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

static void DrawBehaviorIcon(uint8_t *buffer, int cx, int cy, int mode,
                             uint32_t color) {
    switch (mode) {
    case 0:
        Circle(buffer, cx, cy - 7, 3, color);
        Line(buffer, cx, cy - 4, cx, cy + 5, color);
        Line(buffer, cx, cy + 1, cx - 5, cy - 2, color);
        Line(buffer, cx, cy + 1, cx + 5, cy - 2, color);
        Line(buffer, cx, cy + 5, cx - 4, cy + 10, color);
        Line(buffer, cx, cy + 5, cx + 4, cy + 10, color);
        break;
    case 1:
        Line(buffer, cx - 7, cy + 7, cx + 7, cy - 7, color);
        Line(buffer, cx - 7, cy + 3, cx - 3, cy + 7, color);
        Line(buffer, cx + 3, cy - 7, cx + 7, cy - 3, color);
        break;
    case 2:
        Line(buffer, cx - 7, cy + 8, cx + 7, cy - 8, color);
        Line(buffer, cx - 4, cy + 8, cx - 8, cy + 4, color);
        Line(buffer, cx + 4, cy - 8, cx + 8, cy - 4, color);
        break;
    default:
        Circle(buffer, cx, cy - 2, 6, color);
        Rect(buffer, cx - 1, cy - 7, 2, 14, 0x26373a);
        Line(buffer, cx - 8, cy + 5, cx + 8, cy + 5, color);
        break;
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

static const char *const itemNames[40] = {
    "HOLOMAPA", "BOLA MAGICA", "DARDOS", "BOLA SENDELL", "TUNICA", "PEROLA",
    "CHAVE", "VOLANTE", "DINHEIRO", "PISTOLA", "SABRE", "LUVA", "PROTOPACK",
    "BILHETE", "PINGUIM", "GAZOGEM", "MEDALHA", "ACIDO", "CANCAO", "ANEL",
    "GUARDA CHUVA", "GEMA", "CONCHA", "ZARABATANA", "VISAO", "TORTA", "RADIO",
    "FLOR", "LOUSA", "TRADUTOR", "DIPLOMA", "CHAVE 1", "CHAVE 2", "CHAVE 3",
    "CHAVE 4", "CHAVE RAINHA", "PICARETA", "CHAVE", "BILHETE", "PROTECAO"
};

static void DrawItemIcon(uint8_t *buffer, int cx, int cy, uint8_t item,
                         bool selected) {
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

    RoundedRect(buffer, 4, 3, 232, 29, 6, 0x0a1114);
    RoundedRect(buffer, 6, 5, 112, 25, 5,
                inventory ? 0x26373a : 0x247a72);
    RoundedRect(buffer, 122, 5, 112, 25, 5,
                inventory ? 0x247a72 : 0x26373a);
    Text(buffer, font, 43, 14, "MAPA", 0xf4f1dc);
    Text(buffer, font, 144, 14, "INVENTARIO", 0xf4f1dc);

    const char *const modes[] = {"NORMAL", "CORRER", "AGRES.", "DISCRET."};
    for (int mode = 0; mode < 4; ++mode) {
        bool active = state->available && state->mode == mode;
        int y = 36 + mode * 50;
        RoundedRect(buffer, 242, y + 2, 74, 44, 7,
                    active ? 0xc96d37 : 0x26373a);
        Frame(buffer, 243, y + 3, 72, 42,
              active ? 0xffd18a : 0x536768);
        DrawBehaviorIcon(buffer, 279, y + 14, mode,
                         active ? 0xffedbd : 0x91aaa6);
        int label_width = 0;
        for (const char *p = modes[mode]; *p; ++p)
            label_width += 8;
        Text(buffer, font, 279 - label_width / 2, y + 34, modes[mode],
             active ? 0xfff6dc : 0xdce5df);
    }

    if (!state->available) {
        RoundedRect(buffer, 14, 78, 216, 70, 9, 0x1b292d);
        Frame(buffer, 15, 79, 214, 68, 0x536768);
        Text(buffer, font, 73, 110, "SEM PARTIDA", 0x9bb0ab);
        return;
    }

    if (!inventory) {
        RoundedRect(buffer, 7, 37, 228, 198, 9, 0x091014);
        Frame(buffer, 8, 38, 226, 196, 0x78a89d);

        const int map_x = 14;
        const int map_y = 43;
        RoundedRect(buffer, map_x - 3, map_y - 3, 198, 198, 5, 0x1b292d);
        Frame(buffer, map_x - 3, map_y - 3, 198, 198, 0x9abeb2);
        for (int z = 0; z < 64; ++z) {
            for (int x = 0; x < 64; ++x) {
                uint8_t cell = state->terrain[z * 64 + x];
                uint32_t color = cell == 0 ? 0x26373a :
                                 cell == 1 ? 0x71866a : 0x4b6670;
                Rect(buffer, map_x + x * 3, map_y + (63 - z) * 3, 3, 3, color);
                if (((x & 7) == 0 || (z & 7) == 0) && cell != 0)
                    Pixel(buffer, map_x + x * 3, map_y + (63 - z) * 3, 0x91a38f);
            }
        }

        if (state->hero_x >= 0 && state->hero_x < 64 &&
            state->hero_z >= 0 && state->hero_z < 64) {
            int hx = map_x + state->hero_x * 3 + 1;
            int hy = map_y + (63 - state->hero_z) * 3 + 1;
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

        RoundedRect(buffer, 212, 43, 20, 20, 5, 0x26373a);
        Frame(buffer, 213, 44, 18, 18, 0x78a89d);
        Text(buffer, font, 218, 50, "N", 0xfff3b7);
        Line(buffer, 222, 61, 222, 53, 0xf5c758);

        RoundedRect(buffer, 212, 74, 20, 20, 5, 0x26373a);
        Rect(buffer, 217, 80, 9, 9, 0x71866a);
        RoundedRect(buffer, 212, 99, 20, 20, 5, 0x26373a);
        Rect(buffer, 217, 105, 9, 9, 0x4b6670);
        RoundedRect(buffer, 212, 124, 20, 20, 5, 0x26373a);
        Rect(buffer, 217, 130, 9, 9, 0xf5c758);

        char coords[12];
        if (state->hero_x >= 0) {
            sprintf(coords, "%02d:%02d", state->hero_x, state->hero_z);
            Text(buffer, font, 208, 213, coords, 0xdce5df);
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
            DrawItemIcon(buffer, x + 13, y + 13, item, is_selected);
    }

    RoundedRect(buffer, 7, 207, 228, 28, 7, 0x0d171b);
    Frame(buffer, 8, 208, 226, 26, 0x78a89d);
    if (selected >= 0 && selected < 35 && state->items[selected] < 40) {
        uint8_t item = state->items[selected];
        RoundedRect(buffer, 12, 211, 20, 20, 5, 0x304348);
        DrawItemIcon(buffer, 22, 221, item, true);
        Text(buffer, font, 41, 217, itemNames[item], 0xfff3d1);
    } else {
        Text(buffer, font, 41, 217, "SELECIONE UM ITEM", 0x91a8a2);
    }
}