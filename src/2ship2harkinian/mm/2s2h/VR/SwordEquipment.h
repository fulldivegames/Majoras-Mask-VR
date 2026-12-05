#pragma once

// Include after global.h. Owned equipment is authoritative for Human Link's
// normal sword; B can temporarily contain a form/minigame action instead.
static inline ItemId MMVR_EquippedHumanSword(void) {
    s32 sword = GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD);
    if (sword < EQUIP_VALUE_SWORD_KOKIRI || sword > EQUIP_VALUE_SWORD_GILDED) {
        return ITEM_NONE;
    }
    return (ItemId)(ITEM_SWORD_KOKIRI + sword - EQUIP_VALUE_SWORD_KOKIRI);
}
