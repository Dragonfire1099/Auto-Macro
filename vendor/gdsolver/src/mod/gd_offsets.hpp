#pragma once

#include <Geode/Geode.hpp>

#include <cstddef>
#include <cstdint>

#if GEODE_COMP_GD_VERSION >= 22091
#define GD209(earlier, update) (update)
#else
#define GD209(earlier, update) (earlier)
#endif
#if defined(GEODE_IS_WINDOWS)
#if GEODE_COMP_GD_VERSION >= 22090
#define GDOFF(win, win209, android64) (win209)
#define GD_WIN_LITERAL(win, win209, android64) (win209)
#else
#define GDOFF(win, win209, android64) (win)
#define GD_WIN_LITERAL(win, win209, android64) (win)
#endif
#elif defined(GEODE_IS_ANDROID64)
#define GDOFF(win, win209, android64) (android64)
#define GD_WIN_LITERAL(win, win209, android64) (android64)
#else
#error "gd_offsets.hpp: no raw offsets for this platform (Windows and android64 only)"
#endif

namespace gdoff {

inline constexpr std::size_t kGameState = offsetof(GJBaseGameLayer, m_gameState);
#define GDOFF_STATE(m) (kGameState + offsetof(GJGameState, m))
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif

inline constexpr std::size_t kLayerCameraZoom = GDOFF_STATE(m_cameraZoom);
inline constexpr std::size_t kLayerCameraOffsetY = GDOFF_STATE(m_cameraOffset) + offsetof(cocos2d::CCPoint, y);
inline constexpr std::size_t kLayerUnkPoint17Y = GDOFF(0x23c, 0x23c, 0x23c);
inline constexpr std::size_t kLayerUnkBool1 = GDOFF_STATE(m_dualStaticCamera);
inline constexpr std::size_t kLayerFreeMode = GDOFF_STATE(m_isFreeMode);
inline constexpr std::size_t kLayerCurrentChannel = GDOFF_STATE(m_currentChannel);
inline constexpr std::size_t kLayerSpawnChannel0 = GDOFF_STATE(m_spawnChannelRelated0);
inline constexpr std::size_t kLayerSpawnChannel1 = GDOFF_STATE(m_spawnChannelRelated1);
inline constexpr std::size_t kLayerUnkBool10 = GDOFF_STATE(m_isFlipped);
inline constexpr std::size_t kLayerLevelFlipping = GDOFF_STATE(m_levelFlipProgress);
inline constexpr std::size_t kLayerDualMode = GDOFF_STATE(m_isDualMode);
inline constexpr std::size_t kLayerTargetGroupsArray = offsetof(GJBaseGameLayer, m_targetGroupsArray);
inline constexpr std::size_t kLayerObjectParent = offsetof(GJBaseGameLayer, m_objectParent);
inline constexpr std::size_t kLayerAboveShaderParent = offsetof(GJBaseGameLayer, m_aboveShaderParent);
inline constexpr std::size_t kLayerObjectLayer = offsetof(GJBaseGameLayer, m_objectLayer);
inline constexpr std::size_t kLayerInShaderObjectLayer = offsetof(GJBaseGameLayer, m_inShaderObjectLayer);
inline constexpr std::size_t kLayerAboveShaderObjectLayer = offsetof(GJBaseGameLayer, m_aboveShaderObjectLayer);
inline constexpr std::size_t kLayerBatchNodes = offsetof(GJBaseGameLayer, m_batchNodes);
inline constexpr std::size_t kLayerVarianceValues = offsetof(GJBaseGameLayer, m_varianceValues);
inline constexpr std::size_t kLayerEnterEasingValues = offsetof(GJBaseGameLayer, m_enterEasingValues);
inline constexpr std::size_t kLayerShaderLayer = offsetof(GJBaseGameLayer, m_shaderLayer);

inline constexpr std::size_t kLayerGateMap = GDOFF(0x4f0, 0x4f0, 0x490);
inline constexpr std::size_t kLayerRandomSeed = offsetof(GJBaseGameLayer, m_randomSeed);
inline constexpr std::size_t kLayerNonEffectObjects = offsetof(GJBaseGameLayer, m_nonEffectObjects);
inline constexpr std::size_t kLayerCollisionBlockSections = offsetof(GJBaseGameLayer, m_collisionBlockSections);
inline constexpr std::size_t kLayerNonEffectObjectsSizes = offsetof(GJBaseGameLayer, m_nonEffectObjectsSizes);
inline constexpr std::size_t kLayerCollisionBlockSectionSizes = GDOFF(0x3670, GD209(0x37b0, 0x3770), 0x3510);
inline constexpr std::size_t kLayerMaxGameplayY = offsetof(GJBaseGameLayer, m_maxGameplayY);

inline constexpr std::size_t kPlayerSpriteWidthScale = offsetof(PlayerObject, m_spriteWidthScale);
inline constexpr std::size_t kPlayerSpriteHeightScale = offsetof(PlayerObject, m_spriteHeightScale);
inline constexpr std::size_t kPlayerSlopeStartTime = offsetof(PlayerObject, m_slopeStartTime);
inline constexpr std::size_t kPlayerCollisionLogBottom = offsetof(PlayerObject, m_collisionLogBottom);
inline constexpr std::size_t kPlayerCollisionLogLeft = offsetof(PlayerObject, m_collisionLogLeft);
inline constexpr std::size_t kPlayerCurrentSlope2 = offsetof(PlayerObject, m_currentSlope2);
inline constexpr std::size_t kPlayerCollidedObject = offsetof(PlayerObject, m_collidedObject);
inline constexpr std::size_t kPlayerLastGroundObject = offsetof(PlayerObject, m_lastGroundObject);
inline constexpr std::size_t kPlayerCollidingWithSlope = offsetof(PlayerObject, m_isCollidingWithSlope);
inline constexpr std::size_t kPlayerCurrentSlope = offsetof(PlayerObject, m_currentSlope);
inline constexpr std::size_t kPlayerSlopeFlipGravity = offsetof(PlayerObject, m_slopeIsDownhill);
inline constexpr std::size_t kPlayerRotationSpeed = offsetof(PlayerObject, m_rotationSpeed);

inline constexpr std::size_t kPlayerBallStake = GDOFF(0x728, 0x730, 0x6f8);
inline constexpr std::size_t kPlayerLastSpiderFlipTime = offsetof(PlayerObject, m_lastSpiderFlipTime);
inline constexpr std::size_t kPlayerAccelerating = offsetof(PlayerObject, m_isAccelerating);
inline constexpr std::size_t kPlayerCollidedBottomMaxY = offsetof(PlayerObject, m_collidedBottomMaxY);
inline constexpr std::size_t kPlayerCollidedLeftMaxX = offsetof(PlayerObject, m_collidedLeftMaxX);
inline constexpr std::size_t kPlayerJumpBuffered = offsetof(PlayerObject, m_jumpBuffered);
inline constexpr std::size_t kPlayerStateRingJump = offsetof(PlayerObject, m_stateRingJump);
inline constexpr std::size_t kPlayerStateJumpBuffered = offsetof(PlayerObject, m_stateJumpBuffered);
inline constexpr std::size_t kPlayerStateRingJump2 = offsetof(PlayerObject, m_statePreJump);
inline constexpr std::size_t kPlayerTouchedRing = offsetof(PlayerObject, m_touchedRing);

inline constexpr std::size_t kPlayerOnSlope = offsetof(PlayerObject, m_isOnSlope);
inline constexpr std::size_t kPlayerUpsideDownSlope = offsetof(PlayerObject, m_slopeResnapped);
inline constexpr std::size_t kPlayerUpsideDown = offsetof(PlayerObject, m_isUpsideDown);
inline constexpr std::size_t kPlayerOnGround = offsetof(PlayerObject, m_isOnGround);
inline constexpr std::size_t kPlayerGoingLeft = offsetof(PlayerObject, m_isGoingLeft);
inline constexpr std::size_t kPlayerSideways = offsetof(PlayerObject, m_isSideways);
inline constexpr std::size_t kPlayerDashing = offsetof(PlayerObject, m_isDashing);

inline constexpr std::size_t kPlayerFlagsDumpBegin = offsetof(PlayerObject, m_collidedObject);
inline constexpr std::size_t kPlayerFlagsDumpEnd = offsetof(PlayerObject, m_lastGroundXDeltaTime);
inline constexpr std::size_t kPlayerLocked = offsetof(PlayerObject, m_isLocked);
inline constexpr std::size_t kPlayerPosition = offsetof(PlayerObject, m_position);
inline constexpr std::size_t kPlayerTotalTime = offsetof(PlayerObject, m_totalTime);
inline constexpr std::size_t kPlayerPlatformer = offsetof(PlayerObject, m_isPlatformer);
inline constexpr std::size_t kPlayerStateNoAutoJump = offsetof(PlayerObject, m_stateNoAutoJump);
inline constexpr std::size_t kPlayerStateDartSlide = offsetof(PlayerObject, m_stateDartSlide);
inline constexpr std::size_t kPlayerStateHitHead = offsetof(PlayerObject, m_stateHitHead);
inline constexpr std::size_t kPlayerStateFlipGravity = offsetof(PlayerObject, m_stateFlipGravity);
inline constexpr std::size_t kPlayerGravityMod = offsetof(PlayerObject, m_gravityMod);
inline constexpr std::size_t kPlayerStateForce = offsetof(PlayerObject, m_stateForce);
inline constexpr std::size_t kPlayerOutOfBounds = offsetof(PlayerObject, m_isOutOfBounds);
inline constexpr std::size_t kPlayerIgnoreDamage = offsetof(PlayerObject, m_ignoreDamage);

inline constexpr std::size_t kObjOuterSectionIndex = offsetof(GameObject, m_outerSectionIndex);
inline constexpr std::size_t kObjGroupDisabled = offsetof(GameObject, m_isGroupDisabled);
inline constexpr std::size_t kObjPositionXOffset = offsetof(GameObject, m_positionXOffset);
inline constexpr std::size_t kObjPositionYOffset = offsetof(GameObject, m_positionYOffset);
inline constexpr std::size_t kObjTempOffsetXRelated = offsetof(GameObject, m_tempOffsetXRelated);
inline constexpr std::size_t kObjGlowSprite = offsetof(GameObject, m_glowSprite);
inline constexpr std::size_t kObjUniqueID = offsetof(GameObject, m_uniqueID);

inline constexpr std::size_t kGlobalUidCounter = GDOFF(0x6ba158, GD209(0x8f9470, 0x8fe470), 0x1548018);

inline constexpr std::size_t kGlobalObjSeed = GDOFF(0x6c2ee0, GD209(0x906fd8, 0x90bfd8), 0x155c680);

inline constexpr std::size_t kAndObjectFromVectorRva = 0x7807c4;
inline constexpr std::size_t kAndAssignUniqueIdRva = 0x76da74;
inline constexpr std::size_t kAndResetMidRva = 0x76da64;
inline constexpr std::size_t kObjVarianceIndex = offsetof(GameObject, m_varianceIndex);
inline constexpr std::size_t kObjAreaStamp = offsetof(GameObject, m_unk4C8);
inline constexpr std::size_t kObjPassable = offsetof(GameObject, m_isPassable);
inline constexpr std::size_t kObjAreaMoveSkip = offsetof(GameObject, m_unk508);
inline constexpr std::size_t kRingClaimTouch = offsetof(RingObject, m_claimTouch);
inline constexpr std::size_t kCheckpointObject = offsetof(CheckpointObject, m_physicalCheckpointObject);

inline constexpr std::size_t kStateMaxPortalY = offsetof(GJGameState, m_maxPortalY);
inline constexpr std::size_t kPlayerDashY = offsetof(PlayerObject, m_dashY);
inline constexpr std::size_t kPlayerSlopeVelocity = offsetof(PlayerObject, m_slopeVelocity);
inline constexpr std::size_t kPlayerWasOnSlope = offsetof(PlayerObject, m_wasOnSlope);
inline constexpr std::size_t kPlayerIsShip = offsetof(PlayerObject, m_isShip);
inline constexpr std::size_t kPlayerIsBird = offsetof(PlayerObject, m_isBird);
inline constexpr std::size_t kPlayerIsBall = offsetof(PlayerObject, m_isBall);
inline constexpr std::size_t kPlayerIsDart = offsetof(PlayerObject, m_isDart);
inline constexpr std::size_t kPlayerIsSwing = offsetof(PlayerObject, m_isSwing);
inline constexpr std::size_t kPlayerIconSprite = offsetof(PlayerObject, m_iconSprite);
inline constexpr std::size_t kPlayerGameLayer = offsetof(PlayerObject, m_gameLayer);
inline constexpr std::size_t kPlayerCanRunIntoBlocks = offsetof(PlayerObject, m_maybeCanRunIntoBlocks);
inline constexpr std::size_t kPlayerDashFireSprite = offsetof(PlayerObject, m_dashFireSprite);
inline constexpr std::size_t kPlayerIsBallRotating = offsetof(PlayerObject, m_isBallRotating);
inline constexpr std::size_t kPlayerCurrentPotentialSlope = offsetof(PlayerObject, m_currentPotentialSlope);
inline constexpr std::size_t kPlayerNoPotentialSlope = offsetof(PlayerObject, m_noPotentialSlope);
inline constexpr std::size_t kObjMiddleSectionIndex = offsetof(GameObject, m_middleSectionIndex);
inline constexpr std::size_t kObjSomeOtherIndex = offsetof(GameObject, m_someOtherIndex);
inline constexpr std::size_t kObjIsActivated = offsetof(GameObject, m_isActivated);
inline constexpr std::size_t kObjLastPosition = offsetof(GameObject, m_lastPosition);
inline constexpr std::size_t kObjLastFrameStamp = offsetof(GameObject, m_unk4C4);
inline constexpr std::size_t kEffSpecialTarget = offsetof(EffectGameObject, m_specialTarget);

inline constexpr std::size_t kEnterStartAngle = offsetof(EnterEffectObject, m_startAngle);
inline constexpr std::size_t kEnterAnglePosition = offsetof(EnterEffectObject, m_anglePosition);
inline constexpr std::size_t kEnterRelative = offsetof(EnterEffectObject, m_relative);
inline constexpr std::size_t kEnterRelativeFade = offsetof(EnterEffectObject, m_relativeFade);
inline constexpr std::size_t kEnterEasingInType = offsetof(EnterEffectObject, m_easingInType);
inline constexpr std::size_t kEnterEasingInRate = offsetof(EnterEffectObject, m_easingInRate);
inline constexpr std::size_t kEnterEasingInBuffer = offsetof(EnterEffectObject, m_easingInBuffer);
inline constexpr std::size_t kEnterEasingOutType = offsetof(EnterEffectObject, m_easingOutType);
inline constexpr std::size_t kEnterEasingOutRate = offsetof(EnterEffectObject, m_easingOutRate);
inline constexpr std::size_t kEnterEasingOutBuffer = offsetof(EnterEffectObject, m_easingOutBuffer);
inline constexpr std::size_t kEnterDirectionType = offsetof(EnterEffectObject, m_directionType);
inline constexpr std::size_t kEnterXYMode = offsetof(EnterEffectObject, m_xyMode);
inline constexpr std::size_t kEnterEaseOutEnabled = offsetof(EnterEffectObject, m_easeOutEnabled);
inline constexpr std::size_t kEnterInbound = offsetof(EnterEffectObject, m_inbound);
inline constexpr std::size_t kEnterDontEditAreaParent = offsetof(EnterEffectObject, m_dontEditAreaParent);

inline constexpr std::size_t kInstLength = offsetof(EnterEffectInstance, m_length);
inline constexpr std::size_t kInstLengthVariance = offsetof(EnterEffectInstance, m_lengthVariance);
inline constexpr std::size_t kInstOffsetVariance = offsetof(EnterEffectInstance, m_offsetVariance);
inline constexpr std::size_t kInstOffsetYVariance = offsetof(EnterEffectInstance, m_offsetYVariance);
inline constexpr std::size_t kInstModFront = offsetof(EnterEffectInstance, m_modFront);
inline constexpr std::size_t kInstModBack = offsetof(EnterEffectInstance, m_modBack);
inline constexpr std::size_t kInstDeadzone = offsetof(EnterEffectInstance, m_deadzone);
inline constexpr std::size_t kInstMoveDistance = offsetof(EnterEffectInstance, m_moveDistance);
inline constexpr std::size_t kInstMoveDistanceVariance = offsetof(EnterEffectInstance, m_moveDistanceVariance);
inline constexpr std::size_t kInstMoveAngle = offsetof(EnterEffectInstance, m_moveAngle);
inline constexpr std::size_t kInstMoveAngleVariance = offsetof(EnterEffectInstance, m_moveAngleVariance);
inline constexpr std::size_t kInstMoveX = offsetof(EnterEffectInstance, m_moveX);
inline constexpr std::size_t kInstMoveXVariance = offsetof(EnterEffectInstance, m_moveXVariance);
inline constexpr std::size_t kInstMoveY = offsetof(EnterEffectInstance, m_moveY);
inline constexpr std::size_t kInstMoveYVariance = offsetof(EnterEffectInstance, m_moveYVariance);
inline constexpr std::size_t kInstScaleXVariance = offsetof(EnterEffectInstance, m_scaleXVariance);
inline constexpr std::size_t kInstScaleYVariance = offsetof(EnterEffectInstance, m_scaleYVariance);
inline constexpr std::size_t kInstRotateVariance = offsetof(EnterEffectInstance, m_unusedKey285);
inline constexpr std::size_t kInstGameObject = offsetof(EnterEffectInstance, m_gameObject);
inline constexpr std::size_t kInstTargetGroupIndex = offsetof(EnterEffectInstance, m_targetGroupIndex);

inline constexpr std::size_t kLevelInfoBusy = offsetof(LevelInfoLayer, m_isBusy);
inline constexpr std::size_t kLevelInfoTransitionDone = offsetof(LevelInfoLayer, m_enterTransitionFinished);
inline constexpr std::size_t kLevelPageBusy = offsetof(LevelPage, m_isBusy);
inline constexpr std::size_t kEditLevelExiting = offsetof(EditLevelLayer, m_exiting);
inline constexpr std::size_t kLevelRequiredCoins = offsetof(GJGameLevel, m_requiredCoins);
#if defined(GEODE_IS_WINDOWS) && GEODE_COMP_GD_VERSION >= 22090

inline constexpr std::size_t kLevelPracticeAttempts = 0x6ac;
#endif

inline constexpr std::size_t kPlayLayerEndLatch = GD_WIN_LITERAL(0x3878, GD209(0x3a68, 0x3a28), 0x3798);
inline constexpr std::size_t kLayerLevelEndAnimStarted = GD_WIN_LITERAL(0x3570, GD209(0x36b0, 0x3670), 0x3418);
inline constexpr std::size_t kLayerSectionSizeX = GD_WIN_LITERAL(0x36a0, GD209(0x37e0, 0x37a0), 0x3540);
inline constexpr std::size_t kLayerSectionSizeY = GD_WIN_LITERAL(0x36a4, GD209(0x37e4, 0x37a4), 0x3544);
#if defined(GEODE_IS_WINDOWS)

inline constexpr std::size_t kPlayerPendingCheckpoint = GD_WIN_LITERAL(0x890, 0x898, 0);
inline constexpr std::size_t kObjPositionVtblSlot = GD_WIN_LITERAL(0x4a8, 0x4b8, 0);
#endif

#if defined(GEODE_IS_WINDOWS) && GEODE_COMP_GD_VERSION >= 22091
inline constexpr std::size_t kEffMgrFollowNodes = 0x7b0;
inline constexpr std::size_t kNodeDeltaX = 0x38;
inline constexpr std::size_t kNodeDeltaY = 0x40;
inline constexpr std::size_t kNodeCenter = 0x74;
inline constexpr std::size_t kNodeFlag = 0x78;
inline constexpr std::size_t kNodeXMod = 0x80;
inline constexpr std::size_t kNodeYMod = 0x88;
inline constexpr std::size_t kNodeCommand = 0xc8;
inline constexpr std::size_t kObjRealX = 0x3b8;
inline constexpr std::size_t kObjRealY = 0x3c0;
inline constexpr std::size_t kObjLastX = 0x4d0;
inline constexpr std::size_t kObjLastY = 0x4d4;
inline constexpr std::size_t kObjLastFrame = 0x4dc;
inline constexpr std::size_t kLayerFrameCounter = 0x3e0;
#endif
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#undef GDOFF_STATE

#include "mod/gd_globals.hpp"
}
