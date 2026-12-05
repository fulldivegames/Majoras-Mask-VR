#pragma once
extern "C" {
#include "global.h"
void MMVR_PlayerEquipSword(PlayState*, Player*, ItemId);
}

// Weapon-comparison fixtures own the requested upgrade before exercising
// production equip behavior. Shared by the menu and debug-room test units.
static inline void NativeEquipTestSword(PlayState* play, Player* player, ItemId item) {
    if (player->transformation == PLAYER_FORM_HUMAN && item >= ITEM_SWORD_KOKIRI && item <= ITEM_SWORD_GILDED) {
        SET_EQUIP_VALUE(EQUIP_TYPE_SWORD, item - ITEM_SWORD_KOKIRI + EQUIP_VALUE_SWORD_KOKIRI);
        BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_B) = item;
    }
    MMVR_PlayerEquipSword(play, player, item);
}
