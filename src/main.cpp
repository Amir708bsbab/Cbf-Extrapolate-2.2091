#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <vector>
#include <unordered_map>
#include <algorithm>

using namespace geode::prelude;

// Global variables
bool g_softToggle = false;
bool g_cbfSoftToggle = false;

// Helper function - defined BEFORE $modify classes
bool isFakePlayer(PlayerObject* player) {
    if (!player) return false;
    // Add your actual fake player detection logic here
    return false;
}

void syncFakePlayer(PlayerObject* fake, PlayerObject* real) {
    if (!fake || !real) return;
    
    // ONLY copy members that ACTUALLY EXIST in GD 2.2091 PlayerObject bindings
    fake->m_position = real->m_position;
    fake->m_scaleX = real->m_scaleX;
    fake->m_scaleY = real->m_scaleY;
    fake->m_isOnGround = real->m_isOnGround;
    fake->m_isRobot = real->m_isRobot;
    fake->m_isSpider = real->m_isSpider;
    fake->m_isBall = real->m_isBall;
    fake->m_isBird = real->m_isBird;
    fake->m_isDart = real->m_isDart;
    fake->m_isSwing = real->m_isSwing;
    fake->m_isUpsideDown = real->m_isUpsideDown;
    fake->m_gravityMod = real->m_gravityMod;
    fake->m_hasGlow = real->m_hasGlow;
    fake->m_yVelocity = real->m_yVelocity;
    fake->m_groundYVelocity = real->m_groundYVelocity;
    fake->m_isGoingLeft = real->m_isGoingLeft;
    
    // Removed all m_unkXXX members as they don't exist in 2.2091 bindings
}

class $modify(MyBGL, GJBaseGameLayer) {
    bool init() override {
        if (!GJBaseGameLayer::init()) return false;
        
        listenForSettingChanges<bool>("soft-toggle", [](bool value) { 
            g_softToggle = value; 
        });

        if (auto m = Loader::get()->getLoadedMod("syzzi.click_between_frames")) {
            g_cbfSoftToggle = m->getSettingValue<bool>("soft-toggle");
            listenForSettingChanges<bool>(
                "soft-toggle", 
                [m](bool value) { 
                    g_cbfSoftToggle = value; 
                }, 
                m
            );
        }
        
        return true;
    }
    
    void update(float dt) override {
        GJBaseGameLayer::update(dt);
        
        if (isFakePlayer(m_player1)) {
            // Handle fake player 1
        }
        if (isFakePlayer(m_player2)) {
            // Handle fake player 2  
        }
    }
};

class $modify(MyPL, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) override {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        return true;
    }
    
    void resetLevel() override {
        PlayLayer::resetLevel();
        
        if (isFakePlayer(m_player1)) {
            // Reset fake player 1
        }
        if (isFakePlayer(m_player2)) {
            // Reset fake player 2
        }
    }
};

void saveNodePositionsRecursive(CCNode* node, std::unordered_map<CCNode*, CCPoint>& states) {
    if (!node) return;
    
    states[node] = node->getPosition();
    
    if (auto children = node->getChildren()) {
        for (auto child : CCArrayExt<CCNode*>(children)) {
            saveNodePositionsRecursive(child, states);
        }
    }
}

struct TimestampComparator {
    bool operator()(const auto& a, const auto& b) const {
        return a.m_timestamp < b.m_timestamp;
    }
};

$on_mod(Loaded) {
    log::info("CBF Extrapolate loaded successfully!");
}
