#include "BOTTOM.H"

#include <stddef.h>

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

void ThreeDS_BottomRender(uint8_t *buffer, const uint8_t *font,
                          const ThreeDSBottomState *state, bool inventory, int selected) {
    if (!buffer || !state)
        return;
    Rect(buffer, 0, 0, 320, 240, 0x141d23);
    Rect(buffer, 0, 0, 120, 32, inventory ? 0x25363b : 0x267c70);
    Rect(buffer, 120, 0, 120, 32, inventory ? 0x267c70 : 0x25363b);
    Text(buffer, font, 38, 12, "MAPA", 0xe9f2eb);
    Text(buffer, font, 140, 12, "INVENTARIO", 0xe9f2eb);
    const char *const modes[] = {"NORMAL", "CORRER", "AGRESSIVO", "DISCRETO"};
    for (int mode = 0; mode < 4; ++mode) {
        Rect(buffer, 242, mode * 60 + 2, 76, 56,
             state->available && state->mode == mode ? 0xc36a31 : 0x304348);
        Text(buffer, font, 246, mode * 60 + 25, modes[mode], 0xf6f5eb);
    }
    if (!state->available) {
        Text(buffer, font, 44, 125, "SEM PARTIDA", 0x9caeaa);
        return;
    }
    if (!inventory) {
        for (int z = 0; z < 64; ++z) {
            for (int x = 0; x < 64; ++x) {
                uint8_t cell = state->terrain[z * 64 + x];
                uint32_t color = cell == 0 ? 0x26373a : cell == 1 ? 0x738b67 : 0x495963;
                Rect(buffer, 24 + x * 3, 37 + (63 - z) * 3, 3, 3, color);
            }
        }
        if (state->hero_x >= 0 && state->hero_x < 64 && state->hero_z >= 0 && state->hero_z < 64) {
            int x = 24 + state->hero_x * 3;
            int y = 37 + (63 - state->hero_z) * 3;
            Rect(buffer, x - 2, y - 2, 7, 7, 0xf5c758);
        }
        return;
    }
    for (int slot = 0; slot < 35; ++slot) {
        int x = 4 + (slot % 7) * 33;
        int y = 36 + (slot / 7) * 32;
        uint8_t item = state->items[slot];
        Rect(buffer, x, y, 30, 29, slot == selected ? 0xc36a31 : 0x304348);
        if (item < 40) {
            char label[4] = {itemNames[item][0], itemNames[item][1], itemNames[item][2], 0};
            Text(buffer, font, x + 3, y + 10, label, 0xf6f5eb);
        }
    }
    if (selected >= 0 && selected < 35 && state->items[selected] < 40)
        Text(buffer, font, 5, 216, itemNames[state->items[selected]], 0xf6f5eb);
}