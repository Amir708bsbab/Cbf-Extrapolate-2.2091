#include "collisions.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <vector>
#include <unordered_map>

using namespace geode::prelude;

namespace phys {

void activateForTrajectory(EffectGameObject *obj, PlayerObject *player) {
    if (!obj || !player) return;
    
    // In GD 2.2091, activateObject is not a public method on PlayLayer
    // Use GJBaseGameLayer's internal activation or trigger manually
    auto gl = GJBaseGameLayer::get();
    if (gl && obj) {
        // Trigger the object's effect directly based on its type
        // This is safer than calling non-existent methods
        obj->triggerObject(gl, player->getPosition(), false);
    }
}

void activatingPortal(GJBaseGameLayer *pl, PlayerObject *player, EffectGameObject *obj) {
    if (!pl || !player || !obj) return;
    
    // Safely handle portal activation without calling non-existent methods
    auto playLayer = static_cast<PlayLayer*>(pl);
    if (playLayer && obj) {
        obj->triggerObject(playLayer, player->getPosition(), false);
    }
}

} // namespace phys
