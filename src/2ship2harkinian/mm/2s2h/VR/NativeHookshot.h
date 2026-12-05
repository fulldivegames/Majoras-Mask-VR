#pragma once

// Include after global.h. Native travel owns the body action and hook actor
// until landing; replacing equipment mid-pull strands the flying action.
#ifdef __cplusplus
extern "C" {
#endif
void Player_Action_HookshotFly(Player* player, PlayState* play);

static inline int MMVR_HookshotPullActive(const Player* player) {
    return player && ((player->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT) ||
                      player->actionFunc == Player_Action_HookshotFly ||
                      (player->heldItemAction == PLAYER_IA_HOOKSHOT && player->actor.parent &&
                       player->actor.parent->id == ACTOR_ARMS_HOOK));
}
#ifdef __cplusplus
}
#endif
