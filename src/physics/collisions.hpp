#pragma once

#include <Geode/Geode.hpp>
#include <vector>

namespace phys {

void startDashing(PlayerObject *player, DashRingObject *ring);
void stopDashing(PlayerObject *player);
void ringJump(PlayerObject *player, RingObject *ring);
void flipGravity(PlayerObject *player, bool gravity);
void teleportPlayer(GJBaseGameLayer *pl, TeleportPortalObject *obj, PlayerObject *player);
void bumpPlayer(PlayerObject *player, float force, int objectType, bool playEffect, GameObject *object);
void propellPlayer(PlayerObject *player, float force, bool dontPlayEffect, int objectType);
void activatingPortal(GJBaseGameLayer *pl, PlayerObject *player, EffectGameObject *obj);
void togglePlayerScale(PlayerObject *player, bool smallSize);
void toggleFlyMode(PlayerObject *player, bool isFly);
void triggerObject(EffectGameObject *object, GJBaseGameLayer *pl, PlayerObject *player);
void activateForTrajectory(EffectGameObject *obj, PlayerObject *player);
void checkSpawnObjects(GJBaseGameLayer *pl, PlayerObject *player);

void collisionCheckObjects(GJBaseGameLayer *pl, PlayerObject *player,
                           std::vector<GameObject *> *objects, int objectCount,
                           float dt, bool enableSolids = true);

} // namespace phys
