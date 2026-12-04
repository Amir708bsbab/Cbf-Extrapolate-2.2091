#include "bot/bot.hpp"
#include "physics/collisions.hpp"
#include "physics/gjbasegamelayer.hpp"
#include "physics/player.hpp"
#include "timestamp.hpp"
#include "trajectory/trajectory.hpp"

#include <Geode/Geode.hpp>
#include <vector>
#include <unordered_map>
#include <Geode/binding/DashRingObject.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>
#include <Geode/binding/PauseLayer.hpp>
#include <Geode/modify/EnhancedGameObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJGroundLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/RingObject.hpp>

using namespace geode::prelude;

static bool g_softToggle = false;
static bool g_extrapolating = false;
static bool g_cbfSoftToggle = false;

$on_mod(Loaded) {
    g_softToggle = Mod::get()->getSettingValue<bool>("soft-toggle");
    listenForSettingChanges<bool>("soft-toggle",
     { g_softToggle = value; });

    if (auto m = Loader::get()->getLoadedMod("syzzi.click_between_frames")) {
        g_cbfSoftToggle = m->getSettingValue<bool>("soft-toggle");
        listenForSettingChanges<bool>(
            "soft-toggle",  { g_cbfSoftToggle = value; }, m);
    }
}

static void extrapolatePushButton(PlayerObject *player, PlayerButton button) {
    player->pushButton(button);
}

static void extrapolateReleaseButton(PlayerObject *player,
                                     PlayerButton button) {
    player->releaseButton(button);
}

struct PlayerState {
    CCPoint lastPos = {0, 0};
    CCPoint lastVel = {0, 0};
    CCPoint prevVel = {0, 0};
    float lastRot = 0;
    double lastTime = 0;
    double prevTime = 0;
    float lastDt = 0;
    int lastSteps = 0;
    int steps = 0;
    double prog = 0;
    double tickTime = 0;
    bool isDead = false;
};

static void syncFakePlayer(PlayerObject *fake, PlayerObject *real) {
    if (!fake || !real)
        return;

    fake->copyAttributes(real);
    fake->setPosition(real->getPosition());
    fake->setRotation(real->getRotation());
    fake->m_position = real->m_position;
    fake->m_positionX = real->m_positionX;
    fake->m_positionY = real->m_positionY;
    fake->m_unmodifiedPositionX = real->m_unmodifiedPositionX;
    fake->m_unmodifiedPositionY = real->m_unmodifiedPositionY;
    fake->m_lastPosition = real->m_lastPosition;
    fake->m_lastPortalPos = real->m_lastPortalPos;
    fake->m_yVelocity = real->m_yVelocity;
    fake->m_platformerXVelocity = real->m_platformerXVelocity;
    fake->m_xVelocityRelated = real->m_xVelocityRelated;
    fake->m_xVelocityRelated2 = real->m_xVelocityRelated2;
    fake->m_gravity = real->m_gravity;
    fake->m_gravityMod = real->m_gravityMod;
    fake->m_speedMultiplier = real->m_speedMultiplier;
    fake->m_playerSpeed = real->m_playerSpeed;
    fake->m_vehicleSize = real->m_vehicleSize;
    fake->m_isUpsideDown = real->m_isUpsideDown;
    fake->setFlipY(real->isFlipY());
    fake->setFlipX(real->isFlipX());
    fake->m_isOnGround = real->m_isOnGround;
    fake->m_isOnGround2 = real->m_isOnGround2;
    fake->m_isOnGround3 = real->m_isOnGround3;
    fake->m_isOnGround4 = real->m_isOnGround4;
    fake->m_isOnSlope = real->m_isOnSlope;
    fake->m_wasOnSlope = real->m_wasOnSlope;
    fake->m_slopeRotation = real->m_slopeRotation;
    fake->m_slopeAngle = real->m_slopeAngle;
    fake->m_slopeAngleRadians = real->m_slopeAngleRadians;
    fake->m_currentSlope = real->m_currentSlope;
    fake->m_currentPotentialSlope = real->m_currentPotentialSlope;
    fake->m_lastGroundObject = real->m_lastGroundObject;
    fake->m_preLastGroundObject = real->m_preLastGroundObject;
    fake->m_maybeLastGroundObject = real->m_maybeLastGroundObject;
    fake->m_collidingWithSlopeId = real->m_collidingWithSlopeId;
    fake->m_slopeFlipGravityRelated = real->m_slopeFlipGravityRelated;
    fake->m_potentialSlopeMap = real->m_potentialSlopeMap;
    fake->m_collidedObject = real->m_collidedObject;
    fake->m_collidingWithLeft = real->m_collidingWithLeft;
    fake->m_collidingWithRight = real->m_collidingWithRight;
    fake->m_isCollidingWithSlope = real->m_isCollidingWithSlope;
    fake->m_maybeIsColliding = real->m_maybeIsColliding;
    fake->m_maybeTouchedBreakableBlock = real->m_maybeTouchedBreakableBlock;
    fake->m_touchedPad = real->m_touchedPad;
    fake->m_isGoingLeft = real->m_isGoingLeft;
    fake->m_isSideways = real->m_isSideways;
    fake->m_lastCollisionBottom = real->m_lastCollisionBottom;
    fake->m_lastCollisionTop = real->m_lastCollisionTop;
    fake->m_lastCollisionLeft = real->m_lastCollisionLeft;
    fake->m_lastCollisionRight = real->m_lastCollisionRight;
    fake->m_collidedTopMinY = real->m_collidedTopMinY;
    fake->m_collidedBottomMaxY = real->m_collidedBottomMaxY;
    fake->m_collidedLeftMaxX = real->m_collidedLeftMaxX;
    fake->m_collidedRightMinX = real->m_collidedRightMinX;
    fake->m_touchedRings = real->m_touchedRings;
    
    if (fake->m_touchingRings && real->m_touchingRings) {
        fake->m_touchingRings->removeAllObjects();
        for (unsigned int i = 0; i < real->m_touchingRings->count(); i++) {
            fake->m_touchingRings->addObject(real->m_touchingRings->objectAtIndex(i));
        }
    }
    
    fake->m_touchedRing = real->m_touchedRing;
    fake->m_touchedCustomRing = real->m_touchedCustomRing;
    fake->m_touchedGravityPortal = real->m_touchedGravityPortal;
    // GD 2.2091 removed m_ringRelatedSet
    // fake->m_ringRelatedSet = real->m_ringRelatedSet;
    fake->m_lastActivatedPortal = real->m_lastActivatedPortal;

    if (fake->m_collisionLogTop)
        fake->m_collisionLogTop->removeAllObjects();
    if (fake->m_collisionLogBottom)
        fake->m_collisionLogBottom->removeAllObjects();
    if (fake->m_collisionLogLeft)
        fake->m_collisionLogLeft->removeAllObjects();
    if (fake->m_collisionLogRight)
        fake->m_collisionLogRight->removeAllObjects();

    fake->m_holdingLeft = real->m_holdingLeft;
    fake->m_holdingRight = real->m_holdingRight;
    fake->m_holdingButtons = real->m_holdingButtons;
    fake->m_jumpBuffered = real->m_jumpBuffered;
    fake->m_wasJumpBuffered = real->m_wasJumpBuffered;
    fake->m_hasEverJumped = real->m_hasEverJumped;
    fake->m_isDashing = real->m_isDashing;
    fake->m_isDead = real->m_isDead;
    fake->m_inputsLocked = real->m_inputsLocked;
    fake->m_totalTime = real->m_totalTime;
    
    // GD 2.2091 removed m_jumpPadRelated
    // fake->m_jumpPadRelated = real->m_jumpPadRelated;
    
    fake->m_isShip = real->m_isShip;
    fake->m_isBird = real->m_isBird;
    fake->m_isBall = real->m_isBall;
    fake->m_isDart = real->m_isDart;
    fake->m_isSwing = real->m_isSwing;
    fake->m_isSpider = real->m_isSpider;
    fake->m_isRobot = real->m_isRobot;
    fake->m_isPlatformer = real->m_isPlatformer;
    fake->m_fixGravityBug = real->m_fixGravityBug;
    fake->m_unkA99 = real->m_unkA99;
    fake->m_gravity = real->m_gravity;
    fake->m_gravityMod = real->m_gravityMod;
    fake->m_yStart = real->m_yStart;
    fake->m_playerSpeed = real->m_playerSpeed;
    fake->m_speedMultiplier = real->m_speedMultiplier;
    fake->m_isAccelerating = real->m_isAccelerating;
    fake->m_affectedByForces = real->m_affectedByForces;
    fake->m_isLocked = real->m_isLocked;
    fake->m_padRingRelated = real->m_padRingRelated;
    fake->m_ringJumpRelated = real->m_ringJumpRelated;
    fake->m_stateRingJump = real->m_stateRingJump;
    fake->m_stateRingJump2 = real->m_stateRingJump2;
    fake->m_stateJumpBuffered = real->m_stateJumpBuffered;
    fake->m_stateNoAutoJump = real->m_stateNoAutoJump;
    fake->m_stateDartSlide = real->m_stateDartSlide;
    fake->m_stateHitHead = real->m_stateHitHead;
    fake->m_stateFlipGravity = real->m_stateFlipGravity;
    fake->m_stateScale = real->m_stateScale;
    fake->m_stateForce = real->m_stateForce;
    fake->m_stateForceVector = real->m_stateForceVector;
    fake->m_jumpRelatedAC2 = real->m_jumpRelatedAC2;
    fake->m_leftPressedFirst = real->m_leftPressedFirst;
    fake->m_platformerMovingLeft = real->m_platformerMovingLeft;
    fake->m_platformerMovingRight = real->m_platformerMovingRight;
    fake->m_maybeSlidingTime = real->m_maybeSlidingTime;
    fake->m_maybeSlidingStartTime = real->m_maybeSlidingStartTime;
    fake->m_unk669 = real->m_unk669;
    fake->m_currentPotentialSlope = real->m_currentPotentialSlope;
    fake->m_currentSlope = real->m_currentSlope;
    fake->m_unkAngle1 = real->m_unkAngle1;
    fake->m_wasTeleported = real->m_wasTeleported;
    fake->m_collidedTopMinY = real->m_collidedTopMinY;
    fake->m_collidedBottomMaxY = real->m_collidedBottomMaxY;
    fake->m_collidedLeftMaxX = real->m_collidedLeftMaxX;
    fake->m_collidedRightMinX = real->m_collidedRightMinX;
    fake->m_wasOnSlope = real->m_wasOnSlope;
    fake->m_isOnSlope = real->m_isOnSlope;
    fake->m_isOnGround2 = real->m_isOnGround2;
    fake->m_isOnGround4 = real->m_isOnGround4;
    fake->m_maybeIsBoosted = real->m_maybeIsBoosted;
    fake->m_isOutOfBounds = real->m_isOutOfBounds;
    fake->m_lastFlipTime = real->m_lastFlipTime;
    fake->m_dashRing = real->m_dashRing;
    fake->m_dashStartTime = real->m_dashStartTime;
    fake->m_dashX = real->m_dashX;
    fake->m_dashY = real->m_dashY;
    fake->m_dashAngle = real->m_dashAngle;
    fake->m_lastGroundedPos = real->m_lastGroundedPos;
    fake->m_lastLandTime = real->m_lastLandTime;
    fake->m_isRotating = real->m_isRotating;
    fake->m_isBallRotating = real->m_isBallRotating;
    fake->m_isBallRotating2 = real->m_isBallRotating2;
    fake->m_rotationSpeed = real->m_rotationSpeed;
    fake->m_gameModeChangedTime = real->m_gameModeChangedTime;
    fake->m_shouldTryPlacingCheckpoint = real->m_shouldTryPlacingCheckpoint;
    fake->m_spriteWidthScale = real->m_spriteWidthScale;
    fake->m_spriteHeightScale = real->m_spriteHeightScale;
    fake->m_unk584 = real->m_unk584;
    fake->m_yVelocityRelated3 = real->m_yVelocityRelated3;
}

class $modify(MyBGL, GJBaseGameLayer) {
    struct Fields {
        PlayerState p1;
        PlayerState p2;
        PlayerObject *m_fakePlayer1 = nullptr;
        PlayerObject *m_fakePlayer2 = nullptr;
        double m_teleportYOffset = 0.0;
        bool m_enableSolidCollisions = true;
    };

    static void onModify(auto &self) {
        (void)self.setHookPriority("GJBaseGameLayer::update", Priority::VeryEarly);
        (void)self.setHookPriority("GJBaseGameLayer::visit", Priority::VeryLate);
        (void)self.setHookPriority("GJBaseGameLayer::flipGravity",
                                   Priority::VeryEarly);
        (void)self.setHookPriority("GJBaseGameLayer::collisionCheckObjects",
                                   Priority::VeryEarly);
        (void)self.setHookPriority("GJBaseGameLayer::teleportPlayer",
                                   Priority::VeryEarly);
        (void)self.setHookPriority("GJBaseGameLayer::toggleFlipped",
                                   Priority::VeryEarly);
    }

    void flipGravity(PlayerObject *player, bool gravity, bool unk) {
        if (g_softToggle) {
            GJBaseGameLayer::flipGravity(player, gravity, unk);
            return;
        }
        if (isFakePlayer(player)) {
            phys::flipGravity(player, gravity);
        } else {
            GJBaseGameLayer::flipGravity(player, gravity, unk);
        }
    }

    void teleportPlayer(TeleportPortalObject *obj, PlayerObject *player) {
        if (g_softToggle) {
            GJBaseGameLayer::teleportPlayer(obj, player);
            return;
        }
        if (isFakePlayer(player)) {
            double yBefore = player->getPositionY();
            phys::teleportPlayer(this, obj, player);
            double yAfter = player->getPositionY();
            m_fields->m_teleportYOffset += (yAfter - yBefore);
        } else {
            GJBaseGameLayer::teleportPlayer(obj, player);
        }
    }

    void collisionCheckObjects(PlayerObject *player,
                               std::vector<GameObject *> *objects, int length,
                               float dt) override {
        if (g_softToggle) {
            GJBaseGameLayer::collisionCheckObjects(player, objects, length, dt);
            return;
        }
        if (isFakePlayer(player)) {
            phys::collisionCheckObjects(this, player, objects, length, dt,
                                        m_fields->m_enableSolidCollisions);
        } else {
            GJBaseGameLayer::collisionCheckObjects(player, objects, length, dt);
        }
    }

    void toggleFlipped(bool flip, bool noEffects) {
        if (g_softToggle) {
            GJBaseGameLayer::toggleFlipped(flip, noEffects);
            return;
        }
        if (g_extrapolating) {
            return;
        }
        GJBaseGameLayer::toggleFlipped(flip, noEffects);
    }

    void update(float dt) override {
        auto playLayer = geode::cast::typeinfo_cast<PlayLayer *>(this);
        bool isPlatformer = (m_player1 && m_player1->m_isPlatformer) ||
                            (m_player2 && m_player2->m_isPlatformer);

        if (g_softToggle || !playLayer || isPlatformer) {
            GJBaseGameLayer::update(dt);
            return;
        }

        m_fields->p1.steps = 0;
        m_fields->p2.steps = 0;
        GJBaseGameLayer::update(dt);

        for (int i = 0; i < 2; ++i) {
            auto &state = (i == 0) ? m_fields->p1 : m_fields->p2;
            auto player = (i == 0) ? m_player1 : m_player2;
            if (player) {
                if (state.steps > 0) {
                    state.tickTime = state.lastDt;
                    state.lastSteps = state.steps;
                } else {
                    state.lastSteps = 0;
                }
            }
        }
    }

    PlayerObject *createFakePlayer(bool isPlayer2) {
        auto player = PlayerObject::create(1, 1, this, this, true);
        if (player) {
            player->retain();
            player->setVisible(false);
            player->m_isSecondPlayer = isPlayer2;
            player->m_playEffects = false;
            this->addChild(player);
        }
        return player;
    }

    void cleanUpFakePlayer(PlayerObject *player) {
        if (!player) return;
        player->removeFromParentAndCleanup(true);
        player->release();
    }

    void visit() override {
        auto playLayer = geode::cast::typeinfo_cast<PlayLayer *>(this);
        if (!playLayer) {
            GJBaseGameLayer::visit();
            return;
        }

        bool isPlatformer = (m_player1 && m_player1->m_isPlatformer) ||
                            (m_player2 && m_player2->m_isPlatformer);
        bool paused = playLayer->getChildByType<PauseLayer>(0) != nullptr ||
                      CCDirector::sharedDirector()
                          ->getRunningScene()
                          ->getChildByType<PauseLayer>(0) != nullptr;
        bool flipping = playLayer->isFlipping();

        if (g_softToggle || paused || isPlatformer || flipping) {
            GJBaseGameLayer::visit();
            return;
        }

        GJGameState origGameState = m_gameState;
        auto origTweenActions = m_gameState.m_tweenActions;
        auto origCameraOffset = m_gameState.m_cameraOffset;
        auto origCameraZoom = m_gameState.m_cameraZoom;
        auto origCameraAngle = m_gameState.m_cameraAngle;
        auto origCameraPosition = m_gameState.m_cameraPosition;
        bool origResetActiveObjects = m_resetActiveObjects;
        bool hasCBF = !g_cbfSoftToggle || m_clickBetweenSteps;
        bool origPlayerDied = m_playerDied;
        bool hasP1 = m_player1 != nullptr;
        bool hasP2 = m_player2 != nullptr;

        if (m_objectLayer) {
            if (hasP1) {
                if (!m_fields->m_fakePlayer1 ||
                    m_fields->m_fakePlayer1->getParent() != this) {
                    cleanUpFakePlayer(m_fields->m_fakePlayer1);
                    m_fields->m_fakePlayer1 = createFakePlayer(false);
                }
                Bot::get()->trajectory().m_fakePlayer1 = m_fields->m_fakePlayer1;
                Bot::get()->trajectory().unsafeInner()->m_fakePlayer1 =
                    m_fields->m_fakePlayer1;
            }
            if (hasP2) {
                if (!m_fields->m_fakePlayer2 ||
                    m_fields->m_fakePlayer2->getParent() != this) {
                    cleanUpFakePlayer(m_fields->m_fakePlayer2);
                    m_fields->m_fakePlayer2 = createFakePlayer(true);
                }
                Bot::get()->trajectory().m_fakePlayer2 = m_fields->m_fakePlayer2;
                Bot::get()->trajectory().unsafeInner()->m_fakePlayer2 =
                    m_fields->m_fakePlayer2;
            }
        }

        Bot::get()->trajectory().deactivateAllRemembered();

        CCPoint origP1 = {0, 0};
        CCPoint origP1Rob = {0, 0};
        bool simulatedP1 = false;
        CCPoint origP2 = {0, 0};
        CCPoint origP2Rob = {0, 0};
        bool simulatedP2 = false;
        CCPoint origObj = {0, 0};
        CCPoint camOff = {0, 0};
        bool hasObj = m_objectLayer != nullptr;
        float origObjScaleX = m_objectLayer ? m_objectLayer->getScaleX() : 1.f;
        float origObjScaleY = m_objectLayer ? m_objectLayer->getScaleY() : 1.f;
        float origP1ScaleX = m_player1 ? m_player1->getScaleX() : 1.f;
        float origP1ScaleY = m_player1 ? m_player1->getScaleY() : 1.f;
        float origP2ScaleX = m_player2 ? m_player2->getScaleX() : 1.f;
        float origP2ScaleY = m_player2 ? m_player2->getScaleY() : 1.f;
        float origGroundScaleX = m_groundLayer ? m_groundLayer->getScaleX() : 1.f;
        float origGroundScaleY = m_groundLayer ? m_groundLayer->getScaleY() : 1.f;
        float origGround2ScaleX =
            m_groundLayer2 ? m_groundLayer2->getScaleX() : 1.f;
        float origGround2ScaleY =
            m_groundLayer2 ? m_groundLayer2->getScaleY() : 1.f;
        float origGroundX = m_groundLayer ? m_groundLayer->getPositionX() : 0.f;
        float origGroundY = m_groundLayer ? m_groundLayer->getPositionY() : 0.f;
        float origGround2X = m_groundLayer2 ? m_groundLayer2->getPositionX() : 0.f;
        float origGround2Y = m_groundLayer2 ? m_groundLayer2->getPositionY() : 0.f;

        struct GroundState {
            float scalex, scaley, rot;
            CCPoint pos;
        };
        
        auto saveGroundState = [](GJGroundLayer *layer) -> GroundState {
            if (!layer) return {1.f, 1.f, 0.f, {0, 0}};
            return {layer->getScaleX(), layer->getScaleY(), layer->getRotation(), layer->getPosition()};
        };
        
        auto restoreGroundState = [](GJGroundLayer *layer, GroundState state) {
            if (!layer) return;
            layer->setScaleX(state.scalex);
            layer->setScaleY(state.scaley);
            layer->setRotation(state.rot);
            layer->setPosition(state.pos);
        };

        struct SavedNodeState {
            CCPoint pos;
            float scalex, scaley, rot;
            bool visible;
        };

        auto saveNodePositionsRecursive = [](CCNode *node, std::vector<SavedNodeState> &states) {
            if (!node) return;
            states.push_back({node->getPosition(), node->getScaleX(), node->getScaleY(), node->getRotation(), node->isVisible()});
            for (auto child : CCArrayExt<CCNode *>(node->getChildren())) {
                saveNodePositionsRecursive(child, states);
            }
        };

        auto restoreNodePositions = [](const std::vector<SavedNodeState> &states, CCNode *node) {
            if (!node || states.empty()) return;
            size_t idx = 0;
            std::function<void(CCNode *)> restore = [&](CCNode *n) {
                if (!n || idx >= states.size()) return;
                auto &s = states[idx++];
                n->setPosition(s.pos);
                n->setScaleX(s.scalex);
                n->setScaleY(s.scaley);
                n->setRotation(s.rot);
                n->setVisible(s.visible);
                for (auto child : CCArrayExt<CCNode *>(n->getChildren())) {
                    restore(child);
                }
            };
            restore(node);
        };

        GroundState groundState1 = saveGroundState(m_groundLayer);
        GroundState groundState2 = saveGroundState(m_groundLayer2);
        std::vector<SavedNodeState> savedGroundChildren1;
        std::vector<SavedNodeState> savedGroundChildren2;
        std::vector<SavedNodeState> savedMiddleground;
        saveNodePositionsRecursive(m_groundLayer, savedGroundChildren1);
        saveNodePositionsRecursive(m_groundLayer2, savedGroundChildren2);
        saveNodePositionsRecursive(m_middleground, savedMiddleground);

        float origObjRot = m_objectLayer ? m_objectLayer->getRotation() : 0.f;
        float origGroundRot = m_groundLayer ? m_groundLayer->getRotation() : 0.f;
        float origGround2Rot = m_groundLayer2 ? m_groundLayer2->getRotation() : 0.f;

        if (hasObj) {
            origObj = m_objectLayer->getPosition();
        }

        float origInShaderObjScaleX =
            m_inShaderObjectLayer ? m_inShaderObjectLayer->getScaleX() : 1.f;
        float origInShaderObjScaleY =
            m_inShaderObjectLayer ? m_inShaderObjectLayer->getScaleY() : 1.f;
        float origInShaderObjRot =
            m_inShaderObjectLayer ? m_inShaderObjectLayer->getRotation() : 0.f;
        CCPoint origInShaderObjPos = m_inShaderObjectLayer
                                         ? m_inShaderObjectLayer->getPosition()
                                         : CCPoint{0, 0};

        float origAboveShaderObjScaleX =
            m_aboveShaderObjectLayer ? m_aboveShaderObjectLayer->getScaleX() : 1.f;
        float origAboveShaderObjScaleY =
            m_aboveShaderObjectLayer ? m_aboveShaderObjectLayer->getScaleY() : 1.f;
        float origAboveShaderObjRot = m_aboveShaderObjectLayer
                                          ? m_aboveShaderObjectLayer->getRotation()
                                          : 0.f;
        CCPoint origAboveShaderObjPos =
            m_aboveShaderObjectLayer ? m_aboveShaderObjectLayer->getPosition()
                                     : CCPoint{0, 0};

        CCPoint origBgPos = {0, 0};
        float origBgScaleX = 1.0f;
        float origBgScaleY = 1.0f;
        float origBgRot = 0.0f;
        bool hasBg = m_background != nullptr;
        if (hasBg) {
            origBgPos = m_background->getPosition();
            origBgScaleX = m_background->getScaleX();
            origBgScaleY = m_background->getScaleY();
            origBgRot = m_background->getRotation();
        }

        float xSign = (hasObj && m_objectLayer->getScaleX() < 0) ? -1 : 1;
        bool dead = m_playerDied;

        auto extrapolatePlayer =
            [&](PlayerObject *player, PlayerState &state,
                const std::vector<PlayerButtonCommand> &pendingClicks,
                double tCurrentClamped, double timeScale) {
                double dtSeconds = tCurrentClamped - state.lastTime;
                if (dtSeconds < 0.0)
                    dtSeconds = 0.0;

                std::vector<PlayerButtonCommand> sortedClicks = pendingClicks;
                if (g_cbfSoftToggle && m_clickBetweenSteps) {
                    double stepDuration = (0.25 / 60.0) / timeScale;
                    for (auto &cmd : sortedClicks) {
                        double elapsed = cmd.m_timestamp - state.lastTime;
                        if (elapsed < 0.0)
                            elapsed = 0.0;
                        int stepIndex = static_cast<int>(elapsed / stepDuration);
                        cmd.m_timestamp =
                            state.lastTime + (stepIndex + 0.5) * stepDuration;
                    }
                }

                std::sort(
                    sortedClicks.begin(), sortedClicks.end(),
                     {
                        return a.m_timestamp < b.m_timestamp;
                    });

                g_extrapolating = true;
                double currentTime = state.lastTime;
                double targetTime = state.lastTime + dtSeconds;
                state.isDead = false;

                auto updatePlayerSubstepped = [&](double dtFrames) {
                    double remaining = dtFrames;
                    double stepSize = 0.25;
                    while (remaining > 0.0) {
                        double currentStep = std::min(remaining, stepSize);
                        float delta = static_cast<float>(currentStep);

                        m_fields->m_enableSolidCollisions = true;
                        player->m_playEffects = false;

                        if (player->m_collisionLogTop)
                            player->m_collisionLogTop->removeAllObjects();
                        if (player->m_collisionLogBottom)
                            player->m_collisionLogBottom->removeAllObjects();
                        if (player->m_collisionLogLeft)
                            player->m_collisionLogLeft->removeAllObjects();
                        if (player->m_collisionLogRight)
                            player->m_collisionLogRight->removeAllObjects();

                        int origNoAutoJump = player->m_stateNoAutoJump;
                        int origDartSlide = player->m_stateDartSlide;
                        int origHitHead = player->m_stateHitHead;
                        int origFlipGravity = player->m_stateFlipGravity;

                        player->update(delta);

                        player->m_stateNoAutoJump = origNoAutoJump;
                        player->m_stateDartSlide = origDartSlide;
                        player->m_stateHitHead = origHitHead;
                        player->m_stateFlipGravity = origFlipGravity;

                        float yBefore = player->getPositionY();
                        double yVelBefore = player->m_yVelocity;
                        m_fields->m_teleportYOffset = 0.0;

                        this->checkCollisions(player, delta, true);
                        phys::checkSpawnObjects(this, player);

                        if (!player->m_isOnSlope && player->m_stateDartSlide <= 0) {
                            float yAfter = player->getPositionY();
                            float pushOutY = yAfter - yBefore - m_fields->m_teleportYOffset;
                            if (player->m_lastCollisionLeft > 0 ||
                                player->m_lastCollisionRight > 0) {
                                if (pushOutY > 0.01f && yVelBefore > 0.05) {
                                    float targetY = yBefore + m_fields->m_teleportYOffset;
                                    player->setPositionY(targetY);
                                    player->m_position.y = targetY;
                                    player->m_yVelocity = yVelBefore;
                                } else if (pushOutY < -0.01f && yVelBefore < -0.05) {
                                    float targetY = yBefore + m_fields->m_teleportYOffset;
                                    player->setPositionY(targetY);
                                    player->m_position.y = targetY;
                                    player->m_yVelocity = yVelBefore;
                                }
                            }
                        }

                        player->m_isDead = false;
                        remaining -= currentStep;
                    }
                    m_fields->m_enableSolidCollisions = true;
                };

                for (const auto &cmd : sortedClicks) {
                    if (cmd.m_timestamp > currentTime && cmd.m_timestamp < targetTime) {
                        double dt = (cmd.m_timestamp - currentTime) * timeScale;
                        double dtFrames = dt * 60.0;
                        updatePlayerSubstepped(dtFrames);
                        currentTime = cmd.m_timestamp;
                        if (cmd.m_isPush) {
                            extrapolatePushButton(player, cmd.m_button);
                        } else {
                            extrapolateReleaseButton(player, cmd.m_button);
                        }
                    }
                }

                if (targetTime > currentTime) {
                    double dt = (targetTime - currentTime) * timeScale;
                    double dtFrames = dt * 60.0;
                    updatePlayerSubstepped(dtFrames);
                }

                player->m_isDead = false;
                g_extrapolating = false;
            };

        if (hasP1 && m_fields->m_fakePlayer1) {
            auto &state = m_fields->p1;
            if (state.lastTime != 0 && !dead) {
                double tCurrent = getCurrentTimestamp();
                double timeScale = m_gameState.m_timeWarp;
                if (state.prevTime > 0.0001 && state.lastTime > state.prevTime &&
                    state.lastDt > 0.0001f) {
                    double diff = state.lastTime - state.prevTime;
                    if (diff > 0.001) {
                        timeScale = (state.lastDt / 60.0f) / diff;
                    }
                }
                if (!std::isfinite(timeScale) || timeScale <= 0.0) {
                    timeScale = 1.0;
                }

                double dtSeconds = tCurrent - state.lastTime;
                if (dtSeconds < 0.0) {
                    dtSeconds = 0.0;
                }
                double maxDtSeconds = (0.25 / 60.0) / timeScale;
                if (dtSeconds > maxDtSeconds) {
                    dtSeconds = maxDtSeconds;
                }
                double tCurrentClamped = state.lastTime + dtSeconds;

                if (dtSeconds >= 0.0 && dtSeconds < 2.0) {
                    std::vector<PlayerButtonCommand> pendingClicks;
                    if (hasCBF) {
                        bool isTwoPlayer =
                            m_levelSettings && m_levelSettings->m_twoPlayerMode;
                        for (const auto &cmd : m_queuedButtons) {
                            bool isTarget = !cmd.m_isPlayer2 || !isTwoPlayer;
                            if (isTarget && cmd.m_timestamp > state.lastTime &&
                                cmd.m_timestamp <= tCurrentClamped) {
                                pendingClicks.push_back(cmd);
                            }
                        }
                    }

                    syncFakePlayer(m_fields->m_fakePlayer1, m_player1);
                    origP1 = m_player1->getPosition();
                    origP1Rob = m_player1->m_position;
                    simulatedP1 = true;
                    extrapolatePlayer(m_fields->m_fakePlayer1, state, pendingClicks,
                                      tCurrentClamped, timeScale);

                    auto fakePos = m_fields->m_fakePlayer1->getPosition();
                    auto fakeRobPos = m_fields->m_fakePlayer1->m_position;
                    if (m_player1->m_stateDartSlide > 0 && !m_player1->m_isOnSlope) {
                        fakePos.y = origP1.y;
                        fakeRobPos.y = origP1Rob.y;
                    }
                    m_player1->CCNode::setPosition(fakePos);
                    m_player1->m_position = fakeRobPos;
                }
            }
        }

        if (hasP2 && m_fields->m_fakePlayer2 && m_gameState.m_isDualMode) {
            auto &state = m_fields->p2;
            if (state.lastTime != 0 && !dead) {
                double tCurrent = getCurrentTimestamp();
                double timeScale = m_gameState.m_timeWarp;
                if (state.prevTime > 0.0001 && state.lastTime > state.prevTime &&
                    state.lastDt > 0.0001f) {
                    double diff = state.lastTime - state.prevTime;
                    if (diff > 0.001) {
                        timeScale = (state.lastDt / 60.0f) / diff;
                    }
                }
                if (!std::isfinite(timeScale) || timeScale <= 0.0) {
                    timeScale = 1.0;
                }

                double dtSeconds = tCurrent - state.lastTime;
                if (dtSeconds < 0.0) {
                    dtSeconds = 0.0;
                }
                double maxDtSeconds = (0.25 / 60.0) / timeScale;
                if (dtSeconds > maxDtSeconds) {
                    dtSeconds = maxDtSeconds;
                }
                double tCurrentClamped = state.lastTime + dtSeconds;

                if (dtSeconds >= 0.0 && dtSeconds < 2.0) {
                    std::vector<PlayerButtonCommand> pendingClicks;
                    if (hasCBF) {
                        bool isTwoPlayer =
                            m_levelSettings && m_levelSettings->m_twoPlayerMode;
                        for (const auto &cmd : m_queuedButtons) {
                            bool isTarget = cmd.m_isPlayer2 || !isTwoPlayer;
                            if (isTarget && cmd.m_timestamp > state.lastTime &&
                                cmd.m_timestamp <= tCurrentClamped) {
                                pendingClicks.push_back(cmd);
                            }
                        }
                    }

                    syncFakePlayer(m_fields->m_fakePlayer2, m_player2);
                    origP2 = m_player2->getPosition();
                    origP2Rob = m_player2->m_position;
                    simulatedP2 = true;
                    extrapolatePlayer(m_fields->m_fakePlayer2, state, pendingClicks,
                                      tCurrentClamped, timeScale);

                    auto fakePos = m_fields->m_fakePlayer2->getPosition();
                    auto fakeRobPos = m_fields->m_fakePlayer2->m_position;
                    if (m_player2->m_stateDartSlide > 0 && !m_player2->m_isOnSlope) {
                        fakePos.y = origP2.y;
                        fakeRobPos.y = origP2Rob.y;
                    }
                    m_player2->CCNode::setPosition(fakePos);
                    m_player2->m_position = fakeRobPos;
                }
            }
        }

        bool cameraExtrapolated = false;
        
        struct CameraState {
            CCPoint offset, position;
            float zoom, angle;
        };
        
        auto saveCameraState = [&]() -> CameraState {
            return {m_gameState.m_cameraOffset, m_gameState.m_cameraPosition, 
                    m_gameState.m_cameraZoom, m_gameState.m_cameraAngle};
        };
        
        auto restoreCameraState = [&](const CameraState &state) {
            m_gameState.m_cameraOffset = state.offset;
            m_gameState.m_cameraPosition = state.position;
            m_gameState.m_cameraZoom = state.zoom;
            m_gameState.m_cameraAngle = state.angle;
        };

        CameraState camState;
        if (hasObj && !dead && hasP1 && m_fields->p1.lastTime != 0) {
            double tCurrent = getCurrentTimestamp();
            double timeScale = m_gameState.m_timeWarp;
            if (m_fields->p1.prevTime > 0.0001 &&
                m_fields->p1.lastTime > m_fields->p1.prevTime &&
                m_fields->p1.lastDt > 0.0001f) {
                double diff = m_fields->p1.lastTime - m_fields->p1.prevTime;
                if (diff > 0.001) {
                    timeScale = (m_fields->p1.lastDt / 60.0f) / diff;
                }
            }
            if (!std::isfinite(timeScale) || timeScale <= 0.0) {
                timeScale = 1.0;
            }

            double dtSeconds = tCurrent - m_fields->p1.lastTime;
            if (dtSeconds < 0.0) {
                dtSeconds = 0.0;
            }
            double maxDtSeconds = (0.25 / 60.0) / timeScale;
            if (dtSeconds > maxDtSeconds) {
                dtSeconds = maxDtSeconds;
            }

            if (dtSeconds >= 0.0 && dtSeconds < 2.0) {
                camState = saveCameraState();
                cameraExtrapolated = true;
                double warpedDt = dtSeconds * timeScale;
                float dtFloat = static_cast<float>(warpedDt);
                
                std::unordered_map<int, GJValueTween> filteredTweens;
                for (const auto &[actionID, tween] : m_gameState.m_tweenActions) {
                    if (actionID == 1 || actionID == 2 || actionID == 7 ||
                        (actionID >= 10 && actionID <= 19) || actionID == 21 ||
                        actionID == 22) {
                        filteredTweens[actionID] = tween;
                    }
                }
                m_gameState.m_tweenActions = filteredTweens;
                m_gameState.updateTweenActions(dtFloat);
                g_extrapolating = true;
                this->updateCamera(dtFloat);
                g_extrapolating = false;
            }
        }

        GJBaseGameLayer::visit();

        if (cameraExtrapolated) {
            restoreCameraState(camState);
            m_gameState = origGameState;
            if (hasObj) {
                m_objectLayer->setPosition(origObj);
                m_objectLayer->setScaleX(origObjScaleX);
                m_objectLayer->setScaleY(origObjScaleY);
                m_objectLayer->setRotation(origObjRot);
            }
            restoreGroundState(m_groundLayer, groundState1);
            restoreGroundState(m_groundLayer2, groundState2);
            restoreNodePositions(savedGroundChildren1, m_groundLayer);
            restoreNodePositions(savedGroundChildren2, m_groundLayer2);
            restoreNodePositions(savedMiddleground, m_middleground);
            if (hasBg) {
                m_background->setPosition(origBgPos);
                m_background->setScaleX(origBgScaleX);
                m_background->setScaleY(origBgScaleY);
                m_background->setRotation(origBgRot);
            }
            if (m_inShaderObjectLayer) {
                m_inShaderObjectLayer->setPosition(origInShaderObjPos);
                m_inShaderObjectLayer->setScaleX(origInShaderObjScaleX);
                m_inShaderObjectLayer->setScaleY(origInShaderObjScaleY);
                m_inShaderObjectLayer->setRotation(origInShaderObjRot);
            }
            if (m_aboveShaderObjectLayer) {
                m_aboveShaderObjectLayer->setPosition(origAboveShaderObjPos);
                m_aboveShaderObjectLayer->setScaleX(origAboveShaderObjScaleX);
                m_aboveShaderObjectLayer->setScaleY(origAboveShaderObjScaleY);
                m_aboveShaderObjectLayer->setRotation(origAboveShaderObjRot);
            }
        }

        if (hasP1 && simulatedP1) {
            m_player1->CCNode::setPosition(origP1);
            m_player1->m_position = origP1Rob;
        }
        if (hasP2 && simulatedP2) {
            m_player2->CCNode::setPosition(origP2);
            m_player2->m_position = origP2Rob;
        }

        m_playerDied = origPlayerDied;
        m_gameState.m_tweenActions = origTweenActions;
        m_resetActiveObjects = origResetActiveObjects;
        if (!cameraExtrapolated) {
            m_gameState.m_cameraOffset = origCameraOffset;
            m_gameState.m_cameraZoom = origCameraZoom;
            m_gameState.m_cameraAngle = origCameraAngle;
            m_gameState.m_cameraPosition = origCameraPosition;
        }

        m_fields->p1.steps = 0;
        m_fields->p2.steps = 0;
    }
};

static bool isFakePlayer(PlayerObject *player) {
    return Bot::get()->trajectory().isFakePlayer(player);
}

class $modify(MyPlayer, PlayerObject) {
    static void onModify(auto &self) {
        (void)self.setHookPriority("PlayerObject::update", Priority::VeryEarly);
        (void)self.setHookPriorityPre("PlayerObject::playDeathEffect",
                                      Priority::First - 100);
        (void)self.setHookPriority("PlayerObject::ringJump", Priority::VeryEarly);
        (void)self.setHookPriority("PlayerObject::bumpPlayer", Priority::VeryEarly);
        (void)self.setHookPriority("PlayerObject::propellPlayer",
                                   Priority::VeryEarly);
        (void)self.setHookPriority("PlayerObject::startDashing",
                                   Priority::VeryEarly);
        (void)self.setHookPriority("PlayerObject::spiderTestJumpInternal",
                                   Priority::VeryEarly);
#ifdef GEODE_IS_WINDOWS
        (void)self.setHookPriority("PlayerObject::stopDashing",
                                   Priority::VeryEarly);
#endif
    }

    void ringJump(RingObject *ring, bool unk) {
        if (g_softToggle) {
            PlayerObject::ringJump(ring, unk);
            return;
        }
        if (isFakePlayer(this)) {
            phys::ringJump(this, ring);
        } else {
            PlayerObject::ringJump(ring, unk);
        }
    }

    void bumpPlayer(float force, int objectType, bool playEffect,
                    GameObject *object) {
        if (g_softToggle) {
            PlayerObject::bumpPlayer(force, objectType, playEffect, object);
            return;
        }
        if (isFakePlayer(this)) {
            phys::bumpPlayer(this, force, objectType, playEffect, object);
        } else {
            PlayerObject::bumpPlayer(force, objectType, playEffect, object);
        }
    }

    void propellPlayer(float force, bool dontPlayEffect, int objectType) {
        if (g_softToggle) {
            PlayerObject::propellPlayer(force, dontPlayEffect, objectType);
            return;
        }
        if (isFakePlayer(this)) {
            phys::propellPlayer(this, force, dontPlayEffect, objectType);
        } else {
            PlayerObject::propellPlayer(force, dontPlayEffect, objectType);
        }
    }

    void startDashing(DashRingObject *obj) {
        if (g_softToggle) {
            PlayerObject::startDashing(obj);
            return;
        }
        if (isFakePlayer(this)) {
            phys::startDashing(this, obj);
        } else {
            PlayerObject::startDashing(obj);
        }
    }

#ifdef GEODE_IS_WINDOWS
    void stopDashing() {
        if (g_softToggle) {
            PlayerObject::stopDashing();
            return;
        }
        if (isFakePlayer(this)) {
            phys::stopDashing(this);
        } else {
            PlayerObject::stopDashing();
        }
    }
#endif

    void playDeathEffect() {
        if (g_softToggle) {
            PlayerObject::playDeathEffect();
            return;
        }
        if (g_extrapolating || isFakePlayer(this)) {
            return;
        }
        PlayerObject::playDeathEffect();
    }

    void update(float dt) override {
        if (g_softToggle || m_isPlatformer) {
            PlayerObject::update(dt);
            return;
        }

        auto gameLayer = this->m_gameLayer;
        MyBGL *myGL = nullptr;
        if (gameLayer && geode::cast::typeinfo_cast<PlayLayer *>(gameLayer)) {
            myGL = static_cast<MyBGL *>(gameLayer);
        }

        if (isFakePlayer(this)) {
            PlayerObject::update(dt);
            this->m_isDead = false;
            return;
        }

        PlayerState *state = nullptr;
        if (myGL) {
            bool isP1 = (this == gameLayer->m_player1);
            state = &(isP1 ? myGL->m_fields->p1 : myGL->m_fields->p2);
        }

        CCPoint posBefore = this->getPosition();
        float rotBefore = this->getRotation();
        CCPoint velBefore = CCPoint(static_cast<float>(this->getCurrentXVelocity()),
                                    static_cast<float>(this->m_yVelocity));

        if (state) {
            if (state->steps == 0) {
                state->prevTime = state->lastTime;
                state->lastPos = posBefore;
                state->prevVel = velBefore;
                state->lastRot = rotBefore;
                state->lastDt = 0;
            }
        }

        PlayerObject::update(dt);

        if (state) {
            state->lastTime = getCurrentTimestamp();
            state->lastVel = CCPoint(static_cast<float>(this->getCurrentXVelocity()),
                                     static_cast<float>(this->m_yVelocity));
            state->lastDt += dt;
            state->steps++;
        }
    }

    void spiderTestJumpInternal(bool dynamic) {
        if (g_softToggle) {
            PlayerObject::spiderTestJumpInternal(dynamic);
            return;
        }
        if (isFakePlayer(this)) {
            double yBefore = this->getPositionY();
            PlayerObject::spiderTestJumpInternal(dynamic);
            double yAfter = this->getPositionY();
            auto gameLayer = this->m_gameLayer;
            MyBGL *myGL = nullptr;
            if (gameLayer && geode::cast::typeinfo_cast<PlayLayer *>(gameLayer)) {
                myGL = static_cast<MyBGL *>(gameLayer);
            }
            if (myGL) {
                myGL->m_fields->m_teleportYOffset += (yAfter - yBefore);
            }
        } else {
            PlayerObject::spiderTestJumpInternal(dynamic);
        }
    }
};

class $modify(MyPlayLayer, PlayLayer) {
    static void onModify(auto &self) {
        (void)self.setHookPriority("PlayLayer::init", Priority::VeryEarly);
        (void)self.setHookPriorityPre("PlayLayer::destroyPlayer",
                                      Priority::First - 100);
        (void)self.setHookPriority("PlayLayer::resetLevel", Priority::VeryEarly);
        (void)self.setHookPriority("PlayLayer::resetLevelFromStart",
                                   Priority::VeryEarly);
        (void)self.setHookPriority("PlayLayer::delayedResetLevel",
                                   Priority::VeryEarly);
        (void)self.setHookPriority("PlayLayer::fullReset", Priority::VeryEarly);
    }

    bool init(GJGameLevel *level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects))
            return false;
        return true;
    }

    void resetExtrapolation() {
        auto myGL = static_cast<MyBGL *>(static_cast<GJBaseGameLayer *>(this));
        if (myGL) {
            myGL->m_fields->p1 = PlayerState();
            myGL->m_fields->p2 = PlayerState();
        }
    }

    void destroyPlayer(PlayerObject *player, GameObject *object) override {
        if (g_softToggle) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }
        auto myGL = static_cast<MyBGL *>(static_cast<GJBaseGameLayer *>(this));
        if (myGL) {
            if (player == myGL->m_fields->m_fakePlayer1) {
                return;
            }
            if (player == myGL->m_fields->m_fakePlayer2) {
                return;
            }
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void resetLevel() override {
        PlayLayer::resetLevel();
        if (!g_softToggle) {
            resetExtrapolation();
        }
    }

    void loadFromCheckpoint(CheckpointObject *object) {
        PlayLayer::loadFromCheckpoint(object);
        if (!g_softToggle) {
            resetExtrapolation();
        }
    }

    void resetLevelFromStart() {
        PlayLayer::resetLevelFromStart();
        if (!g_softToggle) {
            resetExtrapolation();
        }
    }

    void delayedResetLevel() {
        PlayLayer::delayedResetLevel();
        if (!g_softToggle) {
            resetExtrapolation();
        }
    }

    void fullReset() {
        PlayLayer::fullReset();
        if (!g_softToggle) {
            resetExtrapolation();
        }
    }
};

class $modify(MyRingObject, RingObject) {
    void spawnCircle() {
        if (g_softToggle) {
            RingObject::spawnCircle();
            return;
        }
        if (g_extrapolating) {
            return;
        }
        RingObject::spawnCircle();
    }
};

class $modify(MyEnhancedGameObject, EnhancedGameObject) {
    void activatedByPlayer(PlayerObject *player) {
        if (g_softToggle) {
            EnhancedGameObject::activatedByPlayer(player);
            return;
        }
        if (isFakePlayer(player)) {
            phys::activateForTrajectory(reinterpret_cast<EffectGameObject *>(this),
                                        player);
        } else {
            EnhancedGameObject::activatedByPlayer(player);
        }
    }
};

class $modify(MyGJGroundLayer, GJGroundLayer) {
    void fadeInGround(float duration) {
        if (g_extrapolating) {
            return;
        }
        GJGroundLayer::fadeInGround(duration);
    }
    void fadeOutGround(float duration) {
        if (g_extrapolating) {
            return;
        }
        GJGroundLayer::fadeOutGround(duration);
    }
}; 
