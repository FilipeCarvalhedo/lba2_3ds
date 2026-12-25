#include "C_EXTERN.H"
#include "GRILLE.H"
#include "INPUT_BINDINGS.H"
#include "TOUCH_INPUT.H"
#include "BOTTOM.H"
#include <PLATFORM/INPUT.H>

#include <string.h>

extern S16 *MapSommetY;

static void ReadPanelState(ThreeDSBottomState *state) {
    memset(state, 0, sizeof(*state));
    memset(state->items, 255, sizeof(state->items));
    if (!TouchInput_IsGameplay() ||
        NumCube < 0 || NewCube != -1 || !BufCube)
        return;
    state->available = true;
    state->mode = Comportement;
    state->hero_x = ListObjet[NUM_PERSO].Obj.X < 0 ? -1 : ListObjet[NUM_PERSO].Obj.X / SIZE_BRICK_XZ;
    state->hero_z = ListObjet[NUM_PERSO].Obj.Z < 0 ? -1 : ListObjet[NUM_PERSO].Obj.Z / SIZE_BRICK_XZ;
    state->hero_beta = ListObjet[NUM_PERSO].Obj.Beta;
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
    for (int item = 0; item < MAX_INVENTORY; ++item) {
        int slot = TabInv[item].Box;
        if (ListVarGame[item] > 0 && slot >= 0 && slot < MAX_BOX_INVENTORY)
            state->items[slot] = (uint8_t)item;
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