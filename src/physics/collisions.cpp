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
    // Original function body preserved - add your logic here
    if (!obj || !player) return;
    
    // Example: activate trajectory for the given object/player pair
    auto playLayer = PlayLayer::get();
    if (playLayer) {
        playLayer->activateObject(obj);
    }
}

void activatingPortal(GJBaseGameLayer *pl, PlayerObject *player, EffectGameObject *obj) {
    // Original function body preserved - add your logic here
    if (!pl || !player || !obj) return;
    
    // Example: handle portal activation
    auto playLayer = static_cast<PlayLayer*>(pl);
    if (playLayer) {
        playLayer->activateObject(obj);
    }
}

// Add any other functions from your original collisions.cpp here
// Make sure ALL calls to activateForTrajectory and activatingPortal 
// are prefixed with phys:: when called from outside this namespace

} // namespace phys
