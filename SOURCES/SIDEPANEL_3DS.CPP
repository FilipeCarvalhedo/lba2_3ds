#include "C_EXTERN.H"
#include "GRILLE.H"
#include "INPUT_BINDINGS.H"
#include "TOUCH_INPUT.H"
#include "BOTTOM.H"
#include "OPTIONS/OPTIONS_LANG.H"
#include <PLATFORM/INPUT.H>

#include <string.h>

extern S16 *MapSommetY;

static const char *TranslatePanelText(const char *text, int32_t language) {
    return Lang_Label(text, language);
}

static void SetMapMarker(ThreeDSBottomState *state, S32 x, S32 z, uint8_t marker) {
    if (x < 0 || z < 0 || x >= 64 || z >= 64)
        return;
    state->map_markers[z * 64 + x] |= marker;
}

static void ReadPanelState(ThreeDSBottomState *state) {
    memset(state, 0, sizeof(*state));
    memset(state->items, 255, sizeof(state->items));
    state->language = Language;
    state->translate = TranslatePanelText;
    if (!TouchInput_IsGameplay() ||
        NumCube < 0 || NewCube != -1 || !BufCube)
        return;
    state->available = true;
    state->mode = Comportement;
    state->hero_x = ListObjet[NUM_PERSO].Obj.X < 0 ? -1 : ListObjet[NUM_PERSO].Obj.X / SIZE_BRICK_XZ;
    state->hero_z = ListObjet[NUM_PERSO].Obj.Z < 0 ? -1 : ListObjet[NUM_PERSO].Obj.Z / SIZE_BRICK_XZ;
    state->hero_beta = ListObjet[NUM_PERSO].Obj.Beta;
    S16 life = ListObjet[NUM_PERSO].LifePoint;
    if (life < 0) life = 0;
    if (life > MAX_LIFE_POINTS) life = MAX_LIFE_POINTS;
    state->life_points = (uint8_t)life;
    state->life_max = MAX_LIFE_POINTS;
    state->magic_points = MagicPoint;
    state->magic_max = (uint8_t)(MagicLevel * 20);
    S16 clovers = ListVarGame[FLAG_CLOVER];
    if (clovers < 0) clovers = 0;
    if (clovers > NbCloverBox) clovers = NbCloverBox;
    state->clover_count = (uint8_t)clovers;
    state->clover_total = (uint8_t)NbCloverBox;
    state->key_count = NbLittleKeys;
    if (CubeMode == CUBE_EXTERIEUR && MapSommetY) {
        for (int z = 0; z < 64; ++z)
            for (int x = 0; x < 64; ++x)
                state->terrain[z * 64 + x] = MapSommetY[z * 65 + x] > 0 ? 1 : 0;
    } else if (CubeMode == CUBE_INTERIEUR) {
        int level = ListObjet[NUM_PERSO].Obj.Y / SIZE_BRICK_Y;
        if (level < 0) level = 0;
        if (level >= SIZE_CUBE_Y) level = SIZE_CUBE_Y - 1;
        for (int z = 0; z < 64; ++z) {
            for (int x = 0; x < 64; ++x) {
                unsigned offset = (unsigned)(z * 3200 + x * 50 + level * 2);
                state->terrain[z * 64 + x] = (BufCube[offset] || BufCube[offset + 1]) ? 2 : 1;
            }
        }
    }
    enum { SCENE_ZONE_LADDER = 6 };
    for (S32 zone = 0; zone < NbZones; ++zone) {
        const T_ZONE *entry = &ListZone[zone];
        if (entry->Type != SCENE_ZONE_LADDER)
            continue;
        S32 world_x = entry->X0 + (entry->X1 - entry->X0) / 2;
        S32 world_z = entry->Z0 + (entry->Z1 - entry->Z0) / 2;
        SetMapMarker(state, world_x / SIZE_BRICK_XZ,
                     world_z / SIZE_BRICK_XZ, THREEDS_MAP_STAIR);
    }
    for (S32 object = 1; object < NbObjets && object < MAX_OBJETS; ++object) {
        const T_OBJET *entry = &ListObjet[object];
        S32 x = entry->Obj.X / SIZE_BRICK_XZ;
        S32 z = entry->Obj.Z / SIZE_BRICK_XZ;
        if (entry->Obj.X < 0 || entry->Obj.Z < 0 || x >= 64 || z >= 64)
            continue;
        if ((entry->Flags & (SPRITE_3D | SPRITE_CLIP)) ==
            (SPRITE_3D | SPRITE_CLIP)) {
            SetMapMarker(state, x, z, THREEDS_MAP_DOOR);
            continue;
        }
        if (!entry->PtrLife || entry->LifePoint <= 0)
            continue;
        switch (entry->Move) {
        case MOVE_FOLLOW:
        case MOVE_TRACK:
        case MOVE_FOLLOW_2:
        case MOVE_TRACK_ATTACK:
        case MOVE_PINGOUIN:
            SetMapMarker(state, x, z, THREEDS_MAP_PERSON);
            break;
        default:
            break;
        }
    }
    for (int item = 0; item < MAX_INVENTORY; ++item) {
        int slot = TabInv[item].Box;
        if (ListVarGame[item] > 0 && slot >= 0 && slot < MAX_BOX_INVENTORY) {
            state->items[slot] = (uint8_t)item;
            S16 variant = TabInv[item].IdObj3D;
            if (variant < 0) variant = 0;
            if (variant > 255) variant = 255;
            state->item_variants[slot] = (uint8_t)variant;
        }
    }
}

static uint32_t GetModeKey(unsigned mode) {
    if (mode >= 4 || !TouchInput_IsGameplay() || NewCube != -1)
        return 0;
    U32 first = DefKeys[14 + mode].Key1;
    U32 second = DefKeys[14 + mode].Key2;
    if (first > 0 && first < PLATFORM_SCANCODE_COUNT)
        return first;
    if (second > 0 && second < PLATFORM_SCANCODE_COUNT)
        return second;
    return 0;
}

static void QueuePanelItem(int slot) { TouchInput_QueueInventorySlot((S32)slot); }

void ThreeDS_RegisterGamePanel(void) {
    ThreeDS_SetBottomProviders(ReadPanelState, GetModeKey, QueuePanelItem);
}