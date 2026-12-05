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
    
    auto gl = GJBaseGameLayer::get();
    if (gl && obj) {
        // Pass 0 or player's unique ID instead of position
        obj->triggerObject(gl, 0, nullptr);
    }
}

void activatingPortal(GJBaseGameLayer *pl, PlayerObject *player, EffectGameObject *obj) {
    if (!pl || !player || !obj) return;
    
    auto playLayer = static_cast<PlayLayer*>(pl);
    if (playLayer && obj) {
        // Pass 0 or appropriate unique ID
        obj->triggerObject(playLayer, 0, nullptr);
    }
}

} // namespace phys
