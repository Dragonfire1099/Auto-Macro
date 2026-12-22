
#include <Geode/Geode.hpp>

#include <cstddef>

#include "mod/gd_offsets.hpp"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif

namespace {
using namespace gdoff;
using cocos2d::CCPoint;

constexpr std::size_t kGameState = offsetof(GJBaseGameLayer, m_gameState);
#define STATE(m) (kGameState + offsetof(GJGameState, m))

static_assert(kLayerCollisionBlockSectionSizes
              == offsetof(GJBaseGameLayer, m_collisionBlockSectionSizes));
#if GEODE_COMP_GD_VERSION >= 22091

static_assert(kLayerUnkPoint17Y == STATE(m_staticCameraActive) + offsetof(CCPoint, y));

static_assert(kLayerGateMap == STATE(m_activatedObjectIDs));
static_assert(kLayerSectionSizeX == offsetof(GJBaseGameLayer, m_sectionXFactor));
static_assert(kLayerSectionSizeY == offsetof(GJBaseGameLayer, m_sectionYFactor));
static_assert(kLayerLevelEndAnimStarted == offsetof(GJBaseGameLayer, m_levelEndAnimationStarted));
#endif

static_assert(kPlayerTouchedRing + 1 == offsetof(PlayerObject, m_touchedCustomRing));
static_assert(kPlayerTouchedRing + 2 == offsetof(PlayerObject, m_touchedGravityPortal));
#if GEODE_COMP_GD_VERSION >= 22091
static_assert(kPlayerBallStake == offsetof(PlayerObject, m_isRotating));
#endif

#undef STATE

#if defined(GEODE_IS_WINDOWS) && GEODE_COMP_GD_VERSION >= 22091

static_assert(kStateMaxPortalY == 0x5bc && kPlayerDashY == 0x578 && kPlayerSlopeVelocity == 0x9bc && kPlayerWasOnSlope == 0x9b9);
static_assert(kPlayerIsShip == 0x9c1 && kPlayerIsBird == 0x9c2 && kPlayerIsBall == 0x9c3 && kPlayerIsDart == 0x9c4 && kPlayerIsSwing == 0x9cc);
static_assert(kPlayerIconSprite == 0x740 && kPlayerGameLayer == 0xc28 && kPlayerCanRunIntoBlocks == 0x7ed);
static_assert(kPlayerDashFireSprite == 0x668 && kPlayerIsBallRotating == 0x670 && kPlayerCurrentPotentialSlope == 0x678 && kPlayerNoPotentialSlope == 0x671);
static_assert(kObjMiddleSectionIndex == 0x27c && kObjOuterSectionIndex == 0x278 && kObjSomeOtherIndex == 0x270 && kObjIsActivated == 0x305);
static_assert(kObjGroupDisabled == 0x28e && kObjPassable == 0x515 && kObjLastPosition == 0x4d0 && kObjLastFrameStamp == 0x4dc);
static_assert(kPlayerStateHitHead == 0xb84 && kPlayerStateFlipGravity == 0xb88 && kPlayerUpsideDown == 0x9c7 && kPlayerPlatformer == 0xb78);
static_assert(kPlayerCurrentSlope == 0x680 && kEffSpecialTarget == 0x614);

static_assert(offsetof(GJBaseGameLayer, m_targetGroups) == 0x1060);

static_assert(offsetof(GameObject, m_innerSectionIndex) == 0x274 && offsetof(GameObject, m_outerSectionIndex) == 0x278 && offsetof(GameObject, m_middleSectionIndex) == 0x27c);
#endif
#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)

static_assert(sizeof(GJGameLevel) == 0x840, "the bindings' GJGameLevel must be the game's 0x840 bytes: GJGameLevel::create() allocates it inline");

static_assert(sizeof(cocos2d::CCObject) == 0x38);
static_assert(sizeof(cocos2d::CCNode) == 0x140);
static_assert(sizeof(cocos2d::CCNodeRGBA) == 0x158);
static_assert(sizeof(cocos2d::CCLayer) == 0x198);
static_assert(sizeof(cocos2d::CCLayerColor) == 0x220);
static_assert(sizeof(cocos2d::CCMenuItem) == 0x178);
static_assert(sizeof(FLAlertLayer) == 0x298);
static_assert(sizeof(CCMenuItemSpriteExtra) == 0x208);
static_assert(sizeof(ButtonSprite) == 0x2c8);
static_assert(sizeof(GJGameState) == 0x6d0);

static_assert(sizeof(EffectManagerState) == 0x340);

static_assert(sizeof(PulseEffectAction) == 72);

static_assert(sizeof(PlayerObject) == 0xc50);
static_assert(sizeof(GameObject) == 0x550);
static_assert(sizeof(EffectGameObject) == 0x740);
static_assert(sizeof(GJBaseGameLayer) == GD209(0x3978, 0x3938));
static_assert(sizeof(PlayLayer) == GD209(0x3d20, 0x3ce0));
static_assert(sizeof(GJEffectManager) == 0x828);
#endif
#if GEODE_COMP_GD_VERSION >= 22091 && defined(GEODE_IS_ANDROID64)

static_assert(sizeof(GJGameLevel) == 0x740, "the bindings' GJGameLevel must be the game's 0x740 bytes: GJGameLevel::create() allocates it inline");
static_assert(sizeof(PlayerObject) == 0xbf0);
static_assert(sizeof(EffectGameObject) == 0x730);
static_assert(sizeof(PlayLayer) == 0x3a38);
static_assert(sizeof(GJEffectManager) == 0x678);
#endif

}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
