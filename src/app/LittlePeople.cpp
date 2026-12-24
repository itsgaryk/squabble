#include "app/LittlePeople.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "effects/Effects3D.h"
#include "effects/Props.h"
#include "engine/Debug.h"
#include "engine/File.h"
#include "game/WordList.h"
#include "ui/CardRows.h"

namespace app {

namespace {

constexpr float kDegreesToRadians = 0.0174533f;  // 0x82008d30
constexpr int kNoSound = 20;                       // action table: no voice
// Animation ids.
constexpr int kIdle01 = 6, kIdle02 = 7, kIdle03 = 8, kIdleBlink = 52;
constexpr int kHoldIdle = 33, kHoldIdleBlink = 53;
constexpr std::array<int, 4> kVictoryAnimations = {0, 1, 3, 28};    // 0x821b1ac0, in 0x3e
constexpr std::array<int, 4> kRestlessAnimations = {0, 1, 21, 48};  // at 0x821b2e98
constexpr float kSlowest = 0.75f, kSpeedRange = 0.5f;  // 0x820086e4, 0x82002528: times the speed
constexpr int kFidgetAction = 0x11;
constexpr int kQuickReady = 73;                    // action 0x49 after walking
constexpr float kFrameRate = 60.0f;
constexpr int kThrowFrame = 9;                     // at 0x821b3828
constexpr int kBlinkFrame = 24;                    // at 0x821b3c50
constexpr float kThrowHeight = 185.0f;             // 0x8200e134
constexpr float kHeadHeight = 75.0f;              // 0x82009cc0
constexpr float kPushDecay = 0.7407407f;           // 0x8200e118: of the push left after each frame
constexpr float kSmokeHeight = 2.2f;               // 0x820094b8
constexpr float kSmokeTime = 0.1f;                 // 0x82003b34
// The letter and its score on a card, in the level's units from the middle of it (0x821b8b88):
// how far, at which angle to the card, and their size against the card's.
constexpr float kLetterRadius = 3.0f;              // 0x820085c8
constexpr float kLetterAngle = 1.5714285f;         // 0x82009cb0
constexpr float kLetterSize = 0.8f;                // 0x82006fb0
constexpr float kScoreRadius = 18.0f;              // 0x82001870
constexpr float kScoreAngle = -0.9285714f;         // at minus 0x8200e1e0
constexpr float kScoreSize = 0.2f;                 // 0x82006f6c
constexpr float kWalkSeconds = 1.0f;               // action 61: 60 frames at 60 Hz
constexpr float kDustDistance = 5.0f;              // shorter walks raise no dust
constexpr float kDustGap = 1.0f / 12.0f;           // between two puffs
constexpr float kDustZoom = 0.9f;                  // only seen from nearer than this
constexpr float kRetreatSpeed = 5.0f;              // of a loser stepping back
constexpr int kShuffleReact = 17;                  // the one animation that starts again on itself

// 0x827e5800 (index 9 is the charred Alien).
constexpr std::array<const char*, 10> kSkinTextures = {
    "Textures/Alien.xbjampack",  "Textures/Caveman.xbjampack", "Textures/GI.xbjampack",
    "Textures/Highlander.xbjampack", "Textures/Ninja.xbjampack", "Textures/Pirate.xbjampack",
    "Textures/Robot.xbjampack",  "Textures/Valkyrie.xbjampack", "Textures/Charred.xbjampack",
    "Textures/Charred.xbjampack"};
constexpr std::array<const char*, 10> kSkinNames = {"Alien", "Caveman", "GI",    "Highlander", "Ninja",
                                                    "Pirate", "Robot",  "Valkyrie", "Charred", "CharredAlien"};
// 0x827e4240: card back image in Textures/Cards.xbjampack per owner
// (red, blue, yellow, green, neutral).
constexpr std::array<int, 5> kCardBacks = {4, 1, 5, 2, 3};
// 0x827e4320: the clothes of each skin, also in Textures/Cards. A prisoner wears its captors'.
constexpr std::array<int, 8> kPrisonerClothes = {0, 58, 60, 61, 62, 63, 64, 65};
constexpr const char* kBodyPart = "Plane02";  // 0x8200e194
// Person scale and spacing per level (0x8200d50c / 0x8200d53c, level order of
// GameCamera.lua: Q2 Jungle 2-4, Q1 Forest 2-4, Q3 Lava 2-4, Q0 Paradise 2-4).
constexpr std::array<float, 12> kLevelPersonScale = {0.17f, 0.17f, 0.17f, 0.14f, 0.17f, 0.12f,
                                                     0.17f, 0.17f, 0.17f, 0.18f, 0.17f, 0.17f};
constexpr std::array<float, 12> kLevelSpacing = {9, 9, 9, 8, 9, 6, 9, 9, 9, 10, 9, 9};

// 0x827e5860: {animation, loop, random delay, sound, wait frames, random frame, random speed, next}
constexpr std::array<SLittleAction, kNumLittleActions> kActions = {{
    {42, false, 0.0f, 3, 0, false, false, 16},  // 0
    {43, false, 0.5f, 20, 60, false, false, 16},  // 1
    {6, true, 0.1f, 20, 0, true, false, 85},  // 2
    {12, true, 0.25f, 20, 0, false, true, 85},  // 3
    {12, true, 0.25f, 20, 0, false, true, 85},  // 4
    {44, false, 0.5f, 1, 0, false, false, 19},  // 5
    {12, true, 0.25f, 20, 0, false, true, 85},  // 6
    {12, true, 0.25f, 20, 0, false, true, 85},  // 7
    {10, true, 0.1f, 20, 0, true, false, 85},  // 8
    {10, true, 0.1f, 20, 0, true, false, 85},  // 9
    {10, true, 0.1f, 20, 0, true, false, 85},  // 10
    {10, true, 0.1f, 20, 0, true, false, 85},  // 11
    {6, true, 0.1f, 20, 0, true, false, 85},  // 12
    {6, true, 0.1f, 20, 0, true, false, 85},  // 13
    {21, true, 0.1f, 20, 0, true, false, 85},  // 14
    {13, true, 0.1f, 20, 0, true, false, 85},  // 15
    {6, true, 0.0f, 20, 0, true, false, 85},  // 16
    {6, true, 0.5f, 15, 0, false, false, 16},  // 17
    {44, false, 0.5f, 20, 0, false, false, 19},  // 18
    {45, true, 0.05f, 20, 0, false, false, 85},  // 19
    {46, false, 0.3f, 0, 0, false, false, 22},  // 20
    {47, false, 0.3f, 20, 0, false, false, 4},  // 21
    {10, true, 0.25f, 20, 30, false, false, 85},  // 22
    {6, true, 0.1f, 19, 30, true, false, 16},  // 23
    {9, true, 0.0f, 13, 20, false, false, 85},  // 24
    {10, true, 0.0f, 3, 20, false, false, 85},  // 25
    {42, false, 0.0f, 3, 0, false, false, 74},  // 26
    {6, false, 0.0f, 1, 20, false, false, 74},  // 27
    {16, false, 0.0f, 19, 20, false, false, 74},  // 28
    {17, false, 0.0f, 18, 0, false, false, 74},  // 29
    {6, true, 0.25f, 20, 20, false, false, 85},  // 30
    {6, true, 0.25f, 20, 20, false, false, 85},  // 31
    {6, true, 0.15f, 20, 20, false, false, 74},  // 32
    {6, true, 0.15f, 20, 20, false, false, 74},  // 33
    {6, true, 0.15f, 20, 20, false, false, 74},  // 34
    {6, true, 0.15f, 20, 20, false, false, 74},  // 35
    {6, true, 0.15f, 6, 20, false, false, 74},  // 36
    {6, true, 0.15f, 20, 20, true, false, 85},  // 37
    {6, true, 0.0f, 20, 0, false, false, 85},  // 38
    {6, true, 0.0f, 20, 0, false, false, 85},  // 39
    {23, false, 0.25f, 20, 0, false, false, 74},  // 40
    {20, false, 0.0f, 12, 60, false, false, 74},  // 41
    {6, true, 0.0f, 20, 60, false, false, 74},  // 42
    {6, true, 0.0f, 20, 60, false, false, 74},  // 43
    {6, true, 0.0f, 20, 60, false, false, 74},  // 44
    {6, true, 0.0f, 20, 60, false, false, 74},  // 45
    {21, true, 0.0f, 20, 0, false, false, 85},  // 46
    {21, true, 0.0f, 20, 0, false, false, 85},  // 47
    {21, true, 0.0f, 20, 0, false, false, 85},  // 48
    {4, true, 0.0f, 20, 0, false, false, 85},  // 49
    {5, false, 0.0f, 5, 0, false, false, 49},  // 50
    {18, true, 0.0f, 5, 30, false, false, 85},  // 51
    {19, true, 0.0f, 5, 30, false, false, 85},  // 52
    {26, false, 0.0f, 5, 0, false, false, 85},  // 53
    {2, true, 0.25f, 9, 0, true, false, 85},  // 54
    {2, true, 0.25f, 9, 0, true, false, 85},  // 55
    {2, true, 0.25f, 14, 0, true, false, 85},  // 56
    {2, true, 0.25f, 9, 0, true, false, 85},  // 57
    {0, true, 0.25f, 4, 0, false, false, 85},  // 58
    {0, true, 0.25f, 7, 0, false, false, 85},  // 59
    {0, true, 0.25f, 6, 120, false, false, 74},  // 60
    {9, true, 0.0f, 3, 60, false, false, 85},  // 61
    {0, true, 0.25f, 4, 0, false, false, 85},  // 62
    {0, true, 0.25f, 3, 60, false, false, 85},  // 63
    {0, true, 0.5f, 3, 120, false, false, 74},  // 64
    {48, true, 0.5f, 3, 120, false, false, 16},  // 65
    {1, true, 0.1f, 3, 0, true, false, 85},  // 66
    {3, true, 0.1f, 7, 120, true, false, 16},  // 67
    {2, true, 0.1f, 7, 120, true, false, 16},  // 68
    {24, true, 0.0f, 20, 0, true, false, 85},  // 69
    {25, true, 0.0f, 20, 0, true, false, 85},  // 70
    {6, false, 0.25f, 20, 0, false, false, 74},  // 71
    {6, false, 0.1f, 20, 0, false, false, 74},  // 72
    {28, false, 0.1f, 20, 0, false, false, 74},  // 73
    {6, true, 0.0f, 20, 0, true, false, 85},  // 74
    {42, false, 0.0f, 3, 0, false, false, 84},  // 75
    {6, true, 0.5f, 3, 0, true, false, 85},  // 76
    {54, false, 0.0f, 20, 0, false, false, 80},  // 77
    {55, false, 0.0f, 20, 0, false, false, 85},  // 78
    {56, true, 0.0f, 20, 0, false, false, 85},  // 79
    {57, true, 0.0f, 20, 0, false, false, 85},  // 80
    {58, false, 0.0f, 20, 0, false, false, 80},  // 81
    {0, false, 0.0f, 0, 0, false, false, 0},  // 82
    {0, false, 0.0f, 0, 0, false, false, 0},  // 83
    {0, false, 0.0f, 0, 0, false, false, 0},  // 84
}};
// 0x827e6300: the same actions while the person holds a card (the quarrel).
constexpr std::array<SLittleAction, kNumLittleActions> kHoldActions = {{
    {42, false, 0.0f, 3, 0, false, false, 16},  // 0
    {43, false, 0.5f, 20, 60, false, false, 16},  // 1
    {6, true, 0.5f, 20, 0, false, false, 85},  // 2
    {12, true, 0.5f, 20, 0, false, false, 85},  // 3
    {12, true, 0.5f, 20, 0, false, false, 85},  // 4
    {44, false, 0.1f, 20, 0, false, false, 19},  // 5
    {12, true, 0.5f, 20, 0, false, false, 85},  // 6
    {12, true, 0.5f, 20, 0, false, false, 85},  // 7
    {10, true, 0.5f, 20, 0, false, false, 85},  // 8
    {10, true, 0.5f, 20, 0, false, false, 85},  // 9
    {10, true, 0.5f, 20, 0, false, false, 85},  // 10
    {10, true, 0.5f, 20, 0, false, false, 85},  // 11
    {6, true, 0.5f, 20, 0, false, false, 85},  // 12
    {6, true, 0.5f, 20, 0, false, false, 85},  // 13
    {14, true, 0.5f, 20, 0, false, false, 85},  // 14
    {13, true, 0.5f, 20, 0, false, false, 85},  // 15
    {33, true, 0.5f, 20, 0, false, false, 85},  // 16
    {6, true, 0.5f, 15, 0, false, false, 16},  // 17
    {44, false, 0.1f, 20, 0, false, false, 19},  // 18
    {45, true, 0.0f, 20, 0, false, false, 85},  // 19
    {46, false, 0.1f, 1, 0, false, false, 22},  // 20
    {47, false, 0.1f, 20, 0, false, false, 4},  // 21
    {10, true, 0.25f, 20, 30, false, false, 85},  // 22
    {6, true, 0.25f, 19, 30, false, false, 16},  // 23
    {9, true, 0.0f, 13, 20, false, false, 85},  // 24
    {33, true, 0.25f, 20, 60, true, false, 85},  // 25
    {42, false, 0.0f, 3, 0, false, false, 74},  // 26
    {15, false, 0.0f, 1, 20, false, false, 74},  // 27
    {33, false, 0.0f, 19, 20, false, false, 85},  // 28
    {41, false, 0.0f, 18, 0, false, true, 74},  // 29
    {33, true, 0.25f, 2, 20, true, false, 85},  // 30
    {35, true, 0.25f, 14, 20, true, false, 85},  // 31
    {6, false, 0.15f, 0, 20, false, false, 74},  // 32
    {6, false, 0.15f, 4, 20, false, false, 74},  // 33
    {6, false, 0.15f, 6, 20, false, false, 74},  // 34
    {6, false, 0.15f, 6, 20, false, false, 74},  // 35
    {51, false, 0.15f, 6, 20, false, false, 74},  // 36
    {40, true, 0.05f, 20, 60, true, false, 85},  // 37
    {22, false, 0.0f, 20, 0, false, false, 74},  // 38
    {22, false, 0.0f, 20, 0, false, false, 74},  // 39
    {31, false, 0.25f, 20, 0, false, false, 74},  // 40
    {33, false, 0.0f, 12, 0, false, false, 74},  // 41
    {36, false, 0.0f, 16, 0, false, false, 74},  // 42
    {37, false, 0.0f, 10, 0, false, false, 74},  // 43
    {38, false, 0.0f, 11, 0, false, false, 74},  // 44
    {39, false, 0.0f, 8, 0, false, false, 74},  // 45
    {31, true, 0.5f, 17, 0, true, false, 85},  // 46
    {31, true, 0.5f, 17, 0, true, false, 85},  // 47
    {31, true, 0.5f, 17, 0, true, false, 85},  // 48
    {33, true, 0.0f, 20, 0, true, false, 85},  // 49
    {33, true, 0.0f, 20, 0, true, false, 49},  // 50
    {33, true, 0.0f, 20, 0, true, false, 49},  // 51
    {33, true, 0.0f, 20, 0, true, false, 85},  // 52
    {6, false, 0.0f, 5, 0, false, false, 85},  // 53
    {34, true, 0.25f, 9, 0, true, false, 85},  // 54
    {33, true, 0.25f, 9, 0, true, false, 85},  // 55
    {33, true, 0.25f, 14, 0, true, false, 85},  // 56
    {34, true, 0.25f, 9, 0, true, false, 85},  // 57
    {32, true, 0.25f, 4, 0, true, false, 85},  // 58
    {32, true, 0.25f, 7, 0, true, false, 85},  // 59
    {32, true, 0.25f, 6, 120, true, false, 74},  // 60
    {33, true, 0.0f, 20, 60, true, false, 74},  // 61
    {33, true, 0.25f, 4, 0, true, false, 85},  // 62
    {33, true, 0.25f, 20, 60, true, false, 85},  // 63
    {33, true, 0.5f, 20, 120, true, false, 74},  // 64
    {33, true, 0.5f, 20, 120, true, false, 16},  // 65
    {33, true, 0.5f, 20, 120, true, false, 85},  // 66
    {34, true, 0.5f, 7, 120, true, false, 16},  // 67
    {34, true, 0.5f, 7, 120, true, false, 16},  // 68
    {29, true, 0.0f, 20, 0, true, false, 85},  // 69
    {30, true, 0.0f, 20, 0, true, false, 85},  // 70
    {27, false, 0.3f, 20, 0, false, false, 74},  // 71
    {50, true, 0.25f, 20, 0, false, false, 74},  // 72
    {33, true, 0.25f, 20, 0, true, false, 85},  // 73
    {33, true, 0.0f, 20, 0, true, false, 85},  // 74
    {42, false, 0.0f, 3, 0, false, false, 84},  // 75
    {6, true, 0.5f, 3, 0, true, false, 85},  // 76
    {54, false, 0.0f, 20, 0, false, false, 80},  // 77
    {55, false, 0.0f, 20, 0, false, false, 85},  // 78
    {56, true, 0.0f, 20, 0, false, false, 85},  // 79
    {57, true, 0.0f, 20, 0, false, false, 85},  // 80
    {58, false, 0.0f, 20, 0, false, false, 80},  // 81
    {0, false, 0.0f, 0, 0, false, false, 0},  // 82
    {0, false, 0.0f, 0, 0, false, false, 0},  // 83
    {0, false, 0.0f, 0, 0, false, false, 0},  // 84
}};
// 0x827e5330
constexpr std::array<const char*, kNumLittleAnimations> kAlienAnimations = {
    "AlienCelebrateQuarrel", "AlienCelebrate02", "AlienDistraught", "AlienTurnEndPositive", "AlienCower",
    "AlienSelectBouncePositive", "AlienIdle01", "AlienIdle02", "AlienIdle03", "AlienMovement",
    "AlienSelectReady", "AlienUnhappy", "AlienAsleep", "AlienWaving", "AlienFightReady", "AlienGrabCard",
    "AlienReleaseCard", "AlienShuffleReact", "AlienReactLightning", "AlienCharred", "AlienSpeechless",
    "AlienBattleCheer", "AlienDropCard", "AlienJumpBack", "AlienAnxious", "AlienAnxious02", "AlienAngel",
    "AlienHoldCardCelebrateWin", "AlienQuickReady", "AlienHoldCardAnxious01", "AlienHoldCardAnxious02",
    "AlienHoldCardAttack", "AlienHoldCardHappy01", "AlienHoldCardNeutral01", "AlienHoldCardSad01",
    "AlienHoldCardInvalidWord", "AlienHoldCardWhisper", "AlienHoldCardSaying01", "AlienHoldCardShout",
    "AlienHoldCardRoar", "AlienHoldCardUncertain", "AlienHoldCardShuffleReact", "AlienGameStartFall",
    "AlienGameStartWave", "AlienHighLightBounce", "AlienHighLightWave", "AlienSelectBouncePositive",
    "AlienSelectBounceNegative", "AlienCelebrateKnockOut", "AlienFreefall", "AlienSameWordAnxious",
    "AlienSubmitWord", "AlienIdleBlink", "AlienHoldCardIdleBlink", "AlienFrontEndAppear",
    "AlienFrontEndDisappear", "AlienFrontEndTalk", "AlienIdle01", "AlienIdleBlink",
};
// 0x827e5420
constexpr std::array<const char*, kNumLittleAnimations> kGenericAnimations = {
    "GenericCelebrateQuarrel", "GenericCelebrate02", "GenericDistraught", "GenericTurnEndPositive",
    "GenericCower", "GenericRockHitReact", "GenericIdle01", "GenericIdle02", "GenericIdle03",
    "GenericMovement01", "GenericSelectReady", "GenericUnhappy", "GenericAsleep", "GenericWaving",
    "GenericFightReady", "GenericGrabCard", "GenericReleaseCard", "GenericShuffleReact",
    "GenericReactLightning", "GenericCharred", "GenericSpeechless", "GenericBattleCheer", "GenericDropCard",
    "GenericJumpBack", "GenericAnxious", "GenericAnxious02", "GenericAngel", "GenericHoldCardCelebrateWin",
    "GenericQuickReady", "GenericHoldCardAnxious01", "GenericHoldCardAnxious02", "GenericHoldCardAttack01",
    "GenericHoldCardHappy01", "GenericHoldCardNeutral01", "GenericHoldCardSad01",
    "GenericHoldCardInvalidWord", "GenericHoldCardWhisper", "GenericHoldCardSaying01", "GenericHoldCardShout",
    "GenericHoldCardRoar", "GenericHoldCardUncertain", "GenericHoldCardShuffleReact", "GenericGameStartFall",
    "GenericGameStartWave", "GenericHighLightBounce", "GenericHighLightWave", "GenericSelectBouncePositive",
    "GenericSelectBounceNegative", "GenericCelebrateKnockOut", "GenericFreefall", "GenericSameWordAnxious",
    "GenericSubmitWord", "GenericIdleBlink", "GenericHoldCardIdleBlink", "GenericFrontEndAppear",
    "GenericFrontEndDisappear", "GenericFrontEndTalk", "GenericIdle01", "GenericIdleBlink",
};
// 0x26: as kLoseCard.
constexpr int kDropCardQuiet = 38;

// Part of 0x821b3548: the frame at which each shout (actions 0x29 to 0x2d) stops.
constexpr float kFallHeight = 5.1f;
constexpr int kLandFrame = 0x20;                     // of the drop-in
constexpr float kRowSpacing = 1.5f, kRowDepth = 0.1f;  // a lined up squad
constexpr int kJumpAnimation = 0x31;
constexpr float kJumpSeconds = 0.25f, kJumpSteps = 30.0f;

int RetShoutFrame(int action) {
    constexpr int kFrames[] = {7, 6, 10, 9, 19};
    return action >= little_action::kSpeechless && action < little_action::kSpeechless + 5
               ? kFrames[action - little_action::kSpeechless]
               : -1;
}

// The sizes of a person seen from level with their territory (0x821b2518).
constexpr float kSmallSize = 0.02799f;
constexpr float kBusySize = 0.07f;   // actions 2 to 15
constexpr float kFightSize = 0.05f;

bool IsThrow(int action) { return action >= little_action::kThrowShot && action <= little_action::kThrowLob; }

// 0x821b18d0 and 0x821b3338: seconds between two sparkles of a person whose squad has won `streak` times.
float RetSparkleGap(int streak) { return std::max(0.5f / static_cast<float>(streak), 0.125f); }

// Part of 0x821b3548: the action that follows when the time of this one is over, or kNone.
int RetActionAfterWait(int action) {
    switch (action) {
    case 0x20: case 0x21: case 0x22: case 0x23: case 0x3c: case 0x40: return little_action::kTerritoryIdle;
    case 0x17: case 0x41: case 0x43: case 0x44: return little_action::kStand;
    case little_action::kReactLightning: return little_action::kCower;
    default: return little_action::kNone;
    }
}

// Pointers at 0x827e57a0: Pirate image index -> skin image index for Generic animations (null: Alien uses its own)
constexpr std::array<std::array<uint8_t, 28>, 10> kGenericRemap = {{
    {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}},
    {{0, 1, 2, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 3, 4, 5, 27}},
    {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}},
    {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}},
    {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}},
    {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}},
    {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}},
    {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 25, 26, 27, 24}},
    {{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 2, 3, 5}},
    {{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 2, 4, 5}},
}};
// 0x827e5830: voices per skin
constexpr std::array<std::array<const char*, 20>, 8> kVoices = {{
    {{"Alien_Affirmative_01", "Alien_Appreciative_01", "Alien_Confused_01", "Alien_Excited_01", "Alien_Happy_01", "Alien_Hurt_01", "Alien_Impressed_01", "Alien_Relieved_01", "Alien_Roar_01", "Alien_Sad_01", "Alien_Say_01", "Alien_Shout_01", "Alien_Speechless_01", "Alien_Transferring_01", "Alien_Unimpressed_01", "Alien_Waiting_01", "Alien_Whisper_01", "Alien_Attack_01", "Alien_Shuffle_01", "Alien_Disappointed_01"}},
    {{"Caveman_Affirmative", "Caveman_Appreciative", "Caveman_Confused", "Caveman_Excited", "Caveman_Happy", "Caveman_Hurt", "Caveman_Impressed", "Caveman_Relieved", "Caveman_Roar", "Caveman_Sad", "Caveman_Say", "Caveman_Shout", "Caveman_Speechless", "Caveman_Transferring", "Caveman_Unimpressed", "Caveman_Waiting", "Caveman_Whisper", "Caveman_Attack", "Caveman_Shuffle", "Caveman_Disappointed"}},
    {{"GI_Affirmative_01", "GI_Appreciative_01", "GI_Confused_01", "GI_Excited_01", "GI_Happy_01", "GI_Hurt_01", "GI_Impressed_01", "GI_Relieved_01", "GI_Roar_01", "GI_Sad_01", "GI_Say_01", "GI_Shout_01", "GI_Speechless_01", "GI_Transferring_01", "GI_Unimpressed_01", "GI_Waiting_01", "GI_Whisper_01", "GI_Attack_01", "GI_Shuffle_01", "GI_Disappointed_01"}},
    {{"Highlander_Affirmative_01", "Highlander_Appreciative_01", "Highlander_Confused_01", "Highlander_Excited_01", "Highlander_Happy_01", "Highlander_Hurt_01", "Highlander_Impressed_01", "Highlander_Relieved_01", "Highlander_Roar_01", "Highlander_Sad_01", "Highlander_Say_01", "Highlander_Shout_01", "Highlander_Speechless_01", "Highlander_Transferring_01", "Highlander_Unimpressed_01", "Highlander_Waiting_01", "Highlander_Whisper_01", "Highlander_Attack_01", "Highlander_Shuffle_01", "Highlander_Disappointed_01"}},
    {{"Ninja_Affirmative_01", "Ninja_Appreciative_01", "Ninja_Confused_01", "Ninja_Excited_01", "Ninja_Happy_01", "Ninja_Hurt_01", "Ninja_Impressed_01", "Ninja_Relieved_01", "Ninja_Roar_01", "Ninja_Sad_01", "Ninja_Say_01", "Ninja_Shout_01", "Ninja_Speechless_01", "Ninja_Transferring_01", "Ninja_Unimpressed_01", "Ninja_Waiting_01", "Ninja_Whisper_01", "Ninja_Attack_01", "Ninja_Shuffle_01", "Ninja_Disappointed_01"}},
    {{"Pirate_Affirmative_01", "Pirate_Appreciative_01", "Pirate_Confused_01", "Pirate_Excited_01", "Pirate_Happy_01", "Pirate_Hurt_01", "Pirate_Impressed_01", "Pirate_Relieved_01", "Pirate_Roar_01", "Pirate_Sad_01", "Pirate_Say_01", "Pirate_Shout_01", "Pirate_Speechless_01", "Pirate_Transferring_01", "Pirate_Unimpressed_01", "Pirate_Waiting_01", "Pirate_Whisper_01", "Pirate_Attack_01", "Pirate_Shuffle_01", "Pirate_Disappointed_01"}},
    {{"Robot_Affirmative_01", "Robot_Appreciative_01", "Robot_Confused_01", "Robot_Excited_01", "Robot_Happy_01", "Robot_Hurt_01", "Robot_Impressed_01", "Robot_Relieved_01", "Robot_Roar_01", "Robot_Sad_01", "Robot_Say_01", "Robot_Shout_01", "Robot_Speechless_01", "Robot_Transferring_01", "Robot_Unimpressed_01", "Robot_Waiting_01", "Robot_Whisper_01", "Robot_Attack_01", "Robot_Shuffle_01", "Robot_Disappointed_01"}},
    {{"Valkyrie_Affirmative_01", "Valkyrie_Appreciative_01", "Valkyrie_Confused_01", "Valkyrie_Excited_01", "Valkyrie_Happy_01", "Valkyrie_Hurt_01", "Valkyrie_Impressed_01", "Valkyrie_Relieved_01", "Valkyrie_Roar_01", "Valkyrie_Sad_01", "Valkyrie_Say_01", "Valkyrie_Shout_01", "Valkyrie_Speechless_01", "Valkyrie_Transferring_01", "Valkyrie_Unimpressed_01", "Valkyrie_Waiting_01", "Valkyrie_Whisper_01", "Valkyrie_Attack_01", "Valkyrie_Shuffle_01", "Valkyrie_Disappointed_01"}},
}};

std::string Upper(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

std::string Stem(const std::string& material) {
    const size_t dot = material.rfind('.');
    return dot == std::string::npos ? material : material.substr(0, dot);
}

// 0x821b5478: people in row `row` of a territory holding `count`.
int PeopleInRow(int count, int row) {
    if (row == 0) {
        switch (count) {
        case 1: case 3: case 5: return 1;
        case 2: case 4: case 6: case 7: return 2;
        case 8: return 3;
        default: return 0;
        }
    }
    if (row == 1) return count >= 3 && count <= 8 ? 2 : 0;
    if (row == 2) {
        if (count == 5 || count == 6) return 2;
        if (count == 7 || count == 8) return 3;
    }
    return 0;
}

}  // namespace

const char* RetSkinName(ELittleSkin skin) { return kSkinNames[static_cast<size_t>(skin)]; }

const SLittleAction& RetLittleAction(int action, bool holdingCard) {
    if (holdingCard) return kHoldActions[static_cast<size_t>(std::clamp(action, 0, kNumLittleActions - 1))];
    return kActions[static_cast<size_t>(std::clamp(action, 0, kNumLittleActions - 1))];
}

const char* RetLittleAnimationName(ELittleSkin skin, int animation) {
    animation = std::clamp(animation, 0, kNumLittleAnimations - 1);
    return skin == ELittleSkin::Alien ? kAlienAnimations[animation] : kGenericAnimations[animation];
}

// ---------------------------------------------------------------------------

struct CLittlePeopleView::SGuy {
    int id = 0;
    int territory = -1;
    int owner = -1;
    ELittleSkin skin = ELittleSkin::Pirate;
    XBJam::Vec3 position, walkFrom, walkTo;
    float walkTime = -1;           // >= 0 while walking
    bool dusty = false;            // +0x248
    float dust = 0;                // +0x244 until the next puff
    float jumpTime = -1;           // >= 0 while jumping to another territory
    float speed = 1.0f;            // +0x94 of the animation
    float sparkle = 0;             // +0x250 until the next sparkle
    bool landed = false;           // the drop-in has shaken its territory
    float height = 0;              // above the territory's resting height
    float fallDelay = 0, fallSpeed = 0;
    int bounces = 0;               // > 0 while falling
    bool holding = false;          // +0x10 holds a card: table 0x827e6300
    char letter = 0;               // +0x12 on its face
    bool thrown = false;           // +0x98 the action's one throw is done
    bool frozen = false;           // +0x241 held on a shout's widest frame
    bool freezes = false;          // +0x242 the shout has not got there yet
    bool aimedAt = false;          // +0x243
    bool charred = false;          // +0xa4
    int captor = -1;               // +0x08 the skin of the squad that holds it prisoner; -1: its own squad
    bool blinked = false;          // +0x284
    float smoke = 0;               // +0x26c
    float wait = 0;                // +0x20 seconds until the action changes by itself
    XBJam::Vec3 push;              // +0x230
    float pushForce = 0;           // +0x23c
    int action = little_action::kNone;
    int pendingAction = little_action::kNone;
    float delay = 0;               // +0x24 start delay of the pending action
    int animation = -1;            // +0x48
    bool loop = false;             // +0x50
    int next = little_action::kNone;  // +0x1c the action after an animation that does not loop
    bool charredShown = false;     // the skin that `data` is for
    float frame = 0;               // +0x4c
    int shownFrame = -1;           // +0x5c
    bool finished = false;
    float size = 1.0f;             // +0x84
    SAnimation* data = nullptr;    // +0x58
    XBJam::CBillboard3DGroup* group = nullptr;  // +0x44
};

CLittlePeopleView::CLittlePeopleView(XBJam::CRenderManager& manager, XBJam::CRenderTree3D& tree)
    : mManager(manager), mTree(tree) {}

CLittlePeopleView::~CLittlePeopleView() { Clear(); }

void CLittlePeopleView::Clear() {
    for (STerritory& t : mTerritories)
        for (auto& guy : t.guys) DestroyGuy(*guy);
    mTerritories.clear();
    miBattle = 0;
}

// 0x821b8380: the manager
void CLittlePeopleView::Build(const engine::data::Level& level, int levelIndex) {
    Clear();
    if (levelIndex >= 0 && levelIndex < static_cast<int>(kLevelPersonScale.size())) {
        mfScale = kLevelPersonScale[levelIndex];
        mfSpacing = kLevelSpacing[levelIndex];
    }
    mpCards = mManager.TextureManager().LoadTexture("Textures/Cards.xbjampack");
    for (const engine::data::LevelObject* object : engine::data::Territories(level)) {
        STerritory t;
        // CMap::LoadLevel reads every vector as CVector3(X, Z, Y) (0x821c232c).
        const engine::data::Vec3 home = object->territory && object->territory->home ? *object->territory->home
                                                                                      : object->position;
        t.home = {home.x, home.z, home.y};
        mTerritories.push_back(std::move(t));
    }
}

void CLittlePeopleView::SetSkin(int owner, ELittleSkin skin) {
    if (owner < 0 || owner > 3) return;
    maSkins[owner] = skin;
}

void CLittlePeopleView::SetRandomSeed(uint32_t seed) { mRandom.seed(seed ? seed : 1); }

float CLittlePeopleView::RandFloat(float max) {
    return std::uniform_real_distribution<float>(0.0f, std::max(max, 0.0f))(mRandom);
}

int CLittlePeopleView::RandInt(int max) {
    return max <= 1 ? 0 : std::uniform_int_distribution<int>(0, max - 1)(mRandom);
}

XBJam::Vec3 CLittlePeopleView::RetHome(int territory) const {
    return territory >= 0 && territory < RetNumTerritories() ? mTerritories[territory].home : XBJam::Vec3{};
}

int CLittlePeopleView::RetNumPeople(int territory) const {
    return territory >= 0 && territory < RetNumTerritories() ? static_cast<int>(mTerritories[territory].guys.size())
                                                              : 0;
}

int CLittlePeopleView::RetTerritoryAction(int territory) const {
    if (territory < 0 || territory >= RetNumTerritories() || mTerritories[territory].guys.empty())
        return little_action::kNone;
    const SGuy& guy = *mTerritories[territory].guys.front();
    return guy.pendingAction != little_action::kNone ? guy.pendingAction : guy.action;
}

// 0x821b7018 with 0x821b5478.
std::vector<XBJam::Vec3> CLittlePeopleView::Layout(int count, float spacing) {
    std::vector<XBJam::Vec3> out;
    const int rows = count < 3 ? 1 : (count < 5 ? 2 : 3);
    const float half = spacing * 0.5f;
    const float zCentre = half * static_cast<float>(rows - 1);
    for (int row = 0; row < rows; ++row) {
        const int inRow = PeopleInRow(count, row);
        const float xOffset = inRow == 2 ? half : (inRow == 3 ? spacing : 0.0f);
        const float z = (static_cast<float>(rows - 1) * spacing - static_cast<float>(row) * spacing) - zCentre;
        for (int i = 0; i < inRow; ++i) {
            float extra = 0.0f;
            if (count > 4 && row == 1) extra = i == 0 ? spacing * -0.5f : (i == 1 ? half : 0.0f);
            out.push_back({static_cast<float>(i) * spacing - xOffset + extra, 0.0f, z});
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Animations

void LoadLittleAnimation(XBJam::CTextureManager& textures, const XBJam::CTexture* cards, ELittleSkin skin,
                         int animation, SLittleAnimation& anim) {
    const std::string name = RetLittleAnimationName(skin, animation);
    // "LittlePeople/%s.txt",
    // converted by the importer to LittlePeople/<name>.json.
    bool ok = false;
    const std::vector<uint8_t> bytes = XBJam::CFile::ReadAll("LittlePeople/" + name + ".json", &ok);
    engine::data::LittlePersonAnimation source;
    std::string error;
    if (!ok || !engine::data::LoadLittlePerson(
                   std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), source, &error)) {
        XBJam::Debug_SetChannel("Game");
        XBJam::Debug_Printf("Trying to load non-valid little person data %s", name.c_str());
        return;
    }
    anim.fps = source.fps > 0 ? source.fps : 30.0f;

    const XBJam::CTexture* skinTexture = textures.LoadTexture(kSkinTextures[static_cast<size_t>(skin)]);
    const bool generic = name.compare(0, 7, "Generic") == 0;
    const XBJam::CTexture* pirate = generic ? textures.LoadTexture("Textures/Pirate.xbjampack") : nullptr;
    const auto& remap = kGenericRemap[static_cast<size_t>(skin)];

    // Material -> image (ProcessData: "Unable to find little person image").
    struct SImage { int image = -2; const XBJam::CTexture* texture = nullptr; };
    std::vector<SImage> images(source.materials.size());
    for (size_t m = 0; m < source.materials.size(); ++m) {
        const std::string stem = Upper(Stem(source.materials[m]));
        if (stem == "CARDBACK") {
            images[m] = {-1, cards};
        } else if (generic) {
            const int index = pirate ? pirate->FindImage("PIRATE_" + stem) : -1;
            if (index >= 0 && index < static_cast<int>(remap.size())) images[m] = {remap[index], skinTexture};
        } else if (skinTexture) {
            const int index = skinTexture->FindImage("ALIEN_" + stem);
            if (index >= 0) images[m] = {index, skinTexture};
        }
    }

    const int numFrames = static_cast<int>(source.frameCount());
    anim.frames.resize(static_cast<size_t>(numFrames));
    for (const engine::data::LittlePersonPart& part : source.parts) {
        if (part.name != "Head" || part.frames.empty()) continue;
        for (int f = 0; f < numFrames; ++f) {
            const engine::data::LittlePersonFrame& k = part.frames[std::min<size_t>(f, part.frames.size() - 1)];
            anim.heads.push_back({k.x, k.y});
        }
    }
    for (const engine::data::LittlePersonPart& part : source.parts) {
        if (part.name != kBodyPart || part.frames.empty()) continue;
        for (int f = 0; f < numFrames; ++f)
            anim.bodies.push_back(part.frames[std::min<size_t>(f, part.frames.size() - 1)].y);
    }
    std::vector<std::pair<float, SLittleAnimation::SPart>> sorted;
    for (int f = 0; f < numFrames; ++f) {
        sorted.clear();
        for (const engine::data::LittlePersonPart& part : source.parts) {
            if (part.frames.empty()) continue;
            const engine::data::LittlePersonFrame& k = part.frames[std::min<size_t>(f, part.frames.size() - 1)];
            if (k.material < 0 || k.material >= static_cast<int>(images.size())) continue;
            const SImage& im = images[k.material];
            if (im.image < -1 || !im.texture) continue;
            sorted.push_back({k.z, {k.x, k.y, k.sx, k.sy, -k.rotation * kDegreesToRadians, im.image, im.texture, part.name == kBodyPart}});
        }
        // Back to front: the largest Z first (ProcessData's per-frame sort).
        std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        for (const auto& p : sorted) anim.frames[f].push_back(p.second);
    }
}

CLittlePeopleView::SAnimation* CLittlePeopleView::RetAnimation(ELittleSkin skin, int animation) {
    const std::string key = std::string(RetSkinName(skin)) + "/" + RetLittleAnimationName(skin, animation);
    if (auto it = mAnimations.find(key); it != mAnimations.end()) return it->second.get();
    auto anim = std::make_unique<SAnimation>();
    LoadLittleAnimation(mManager.TextureManager(), mpCards, skin, animation, *anim);
    SAnimation* result = anim.get();
    mAnimations[key] = std::move(anim);
    return result;
}

// ---------------------------------------------------------------------------
// People

// 0x821b2f80: the constructor
// 0x821b8630: a new person
std::unique_ptr<CLittlePeopleView::SGuy> CLittlePeopleView::CreateGuy(int territory, int owner, XBJam::Vec3 position) {
    auto guy = std::make_unique<SGuy>();
    guy->id = miNextId++;
    guy->territory = territory;
    guy->owner = owner;
    guy->skin = owner >= 0 && owner < 4 ? maSkins[owner] : ELittleSkin::Pirate;
    guy->position = position;
    guy->size = mfScale;
    XBJam::CTexture* texture = mManager.TextureManager().LoadTexture(kSkinTextures[static_cast<size_t>(guy->skin)]);
    guy->group = mManager.CreateBillboard3DGroup(nullptr, texture);
    guy->group->mbCameraPlane = true;
    guy->group->mfPlaneScale = mfScale;
    guy->group->SetCastsShadow(false);
    guy->group->SetWorldMatrix(XBJam::Mat4::Translation(position));
    mTree.AddRenderObject(guy->group);
    return guy;
}

void CLittlePeopleView::DestroyGuy(SGuy& guy) {
    if (!guy.group) return;
    mTree.RemoveRenderObject(guy.group);
    mManager.DestroyBillboard3DGroup(guy.group);
    guy.group = nullptr;
}

// 0x821b27c8: with or without a card, the same action looks different.
void CLittlePeopleView::SetHolding(SGuy& guy, bool holding) {
    if (guy.holding == holding) return;
    guy.holding = holding;
    if (guy.action == little_action::kNone) return;
    const SLittleAction& a = RetLittleAction(guy.action, holding);
    guy.wait = static_cast<float>(a.waitFrames) / kFrameRate;
    if (!IsThrow(guy.action) && RetShoutFrame(guy.action) < 0) PlayVoice(guy);
    StartAnimation(guy, a.animation, a.loop, a.randomFrame, a.randomSpeed, a.next);
}

// 0x821b27e8 (CLittleGuy::SetAction): the action starts after its random delay.
void CLittlePeopleView::StartAction(SGuy& guy, int action, bool withDelay) {
    if (action < 0 || action >= kNumLittleActions) return;
    const SLittleAction& a = RetLittleAction(action, guy.holding);
    // The charred skin comes and goes before the delay. (Action 0x33 has one too, Electrocuted, but
    // nobody in the game ever throws the letter that leads to it.)
    guy.charred = action == little_action::kCharred;
    if (guy.charred != guy.charredShown && guy.data) {
        guy.charredShown = guy.charred;
        guy.data = RetAnimation(RetShownSkin(guy), guy.animation);
        guy.shownFrame = -1;
    }
    guy.blinked = false;
    guy.delay = withDelay ? RandFloat(a.randomDelay) : 0.0f;
    if (guy.delay > 0.0f) {
        guy.pendingAction = action;
        return;
    }
    guy.pendingAction = little_action::kNone;
    guy.action = action;
    if (action == kFidgetAction) {  // 0x821b2018: they only say something
        PlayVoice(guy);
        return;
    }
    if (action == little_action::kRestless) {  // 0x821b22b0
        StartAnimation(guy, kRestlessAnimations[0], false, false, true, little_action::kNone);
        return;
    }
    guy.wait = static_cast<float>(a.waitFrames) / kFrameRate;
    // 0x821b2018
    if (action == little_action::kGameStartFall || action == little_action::kBackupFall || action == little_action::kDropIn)
        guy.landed = false;
    if (action == kDropCardQuiet || action == little_action::kLoseCard) DropCard(guy);
    if (IsThrow(action) || action == little_action::kJumpBack) guy.thrown = false;
    if (action == little_action::kStand || action == little_action::kCower) guy.aimedAt = false;
    // 0x821b1ac0: the voice, then the animation. Throwers shout when they throw, and a squad's
    // shout sounds on the frame that it stops at.
    if (RetShoutFrame(action) >= 0) guy.freezes = true;
    else if (!IsThrow(action)) PlayVoice(guy);
    StartAnimation(guy, a.animation, a.loop, a.randomFrame, a.randomSpeed, a.next);
    if (action == little_action::kVictory) PickAnimation(guy);
}

void CLittlePeopleView::PlayVoice(const SGuy& guy) {
    const int sound = RetLittleAction(guy.action, guy.holding).sound;
    if (mPlaySound && sound >= 0 && sound < kNoSound && static_cast<int>(guy.skin) < kNumPlayableSkins)
        mPlaySound(kVoices[static_cast<size_t>(guy.skin)][static_cast<size_t>(sound)]);
}

// 0x821b27e8: the charred have a skin of their own.
ELittleSkin CLittlePeopleView::RetShownSkin(const SGuy& guy) {
    if (!guy.charred) return guy.skin;
    return guy.skin == ELittleSkin::Alien ? ELittleSkin::CharredAlien : ELittleSkin::Charred;
}

// 0x821b12d8: set the animation. One that plays already carries on as it was started, also with what
// follows it.
void CLittlePeopleView::StartAnimation(SGuy& guy, int animation, bool loop, bool randomFrame, bool randomSpeed,
                                       int next) {
    if (guy.animation == animation && guy.data && animation != kShuffleReact) return;
    guy.animation = animation;
    guy.next = next;
    guy.finished = false;
    guy.charredShown = guy.charred;
    guy.loop = loop;
    guy.frame = 0;
    guy.speed = randomSpeed ? kSlowest + RandFloat(kSpeedRange) : 1.0f;
    guy.shownFrame = -1;
    guy.data = RetAnimation(RetShownSkin(guy), animation);
    if (randomFrame && guy.data && guy.data->RetNumFrames() > 1)
        guy.frame = RandFloat(static_cast<float>(guy.data->RetNumFrames() - 1));
}

// Part of 0x821b3548 and 0x821b1ac0: some actions choose their animation again after each loop.
void CLittlePeopleView::PickAnimation(SGuy& guy) {
    const auto start = [&](int animation) {
        if (animation == guy.animation) return;
        StartAnimation(guy, animation, true, false, false, little_action::kNone);
    };
    switch (guy.action) {
    case little_action::kIdle: case 0xc: case 0xd: case little_action::kStand: {
        const int roll = RandInt(100);
        start(roll < 50 ? kIdle01 : roll < 80 ? kIdle02 : kIdle03);
        break;
    }
    case little_action::kVictory:
        start(kVictoryAnimations[static_cast<size_t>(RandInt(100) / 25)]);
        break;
    case little_action::kTerritoryIdle:
        // Now and then a blink.
        start(guy.holding ? kHoldIdle : kIdle01);
        if (RandInt(100) < 25) start(guy.holding ? kHoldIdleBlink : kIdleBlink);
        break;
    case little_action::kRestless: {
        int animation = guy.animation;
        while (animation == guy.animation)
            animation = kRestlessAnimations[static_cast<size_t>(RandInt(static_cast<int>(kRestlessAnimations.size())))];
        StartAnimation(guy, animation, false, false, true, little_action::kNone);
        break;
    }
    default: break;
    }
}

// 0x821b0fd0: SetBillboardData
void CLittlePeopleView::BuildBillboards(SGuy& guy) {
    if (!guy.group) return;
    guy.group->mBillboards.clear();
    if (!guy.data || guy.data->frames.empty()) return;
    const int frame = std::clamp(guy.shownFrame, 0, guy.data->RetNumFrames() - 1);
    const int card = guy.owner >= 0 && guy.owner < 4 ? kCardBacks[guy.owner] : kCardBacks[4];
    for (const SAnimation::SPart& p : guy.data->frames[frame]) {
        if (p.sx == 0.0f || p.sy == 0.0f) continue;
        XBJam::CBillboard3DGroup::SBillboard b;
        b.position = {p.x, p.y, 0.0f};
        b.size = {p.sx, p.sy};
        b.rotation = p.rotation;
        b.frame = p.image < 0 ? card : p.image;
        b.texture = p.texture;
        if (p.body && guy.captor >= 0 && !guy.charred) {
            b.frame = kPrisonerClothes[static_cast<size_t>(guy.captor)];
            b.texture = mpCards;
        }
        if (p.image >= 0 || !guy.letter) {
            guy.group->mBillboards.push_back(b);
            continue;
        }
        b.frame = ui::cards::FaceForOwner(guy.owner);
        guy.group->mBillboards.push_back(b);
        const auto add = [&](int image, float radius, float angle, float size) {
            const XBJam::STextureImage* rect = p.texture->RetImage(image);
            if (!rect || rect->height == 0) return;
            XBJam::CBillboard3DGroup::SBillboard mark = b;
            mark.position.x += std::cos(p.rotation + angle) * radius;
            mark.position.y += std::sin(p.rotation + angle) * radius;
            const float height = p.sy * size;
            mark.size = {height * static_cast<float>(rect->width) / static_cast<float>(rect->height), height};
            mark.frame = image;
            guy.group->mBillboards.push_back(mark);
        };
        add(ui::cards::LetterFrame(guy.letter), kLetterRadius, kLetterAngle, kLetterSize);
        add(ui::cards::ScoreFrame(game::CWordList::RetScoreForLetter(guy.letter)), kScoreRadius, kScoreAngle, kScoreSize);
    }
}

// ---- cards and letters ----

CLittlePeopleView::SGuy* CLittlePeopleView::RetPerson(int territory, int person) const {
    if (person < 0 || person >= RetNumPeople(territory)) return nullptr;
    return mTerritories[territory].guys[static_cast<size_t>(person)].get();
}

CLittlePeopleView::SGuy* CLittlePeopleView::FindPerson(int id) const {
    for (const STerritory& t : mTerritories)
        for (const auto& guy : t.guys)
            if (guy->id == id) return guy.get();
    return nullptr;
}

// 0x821b6540: somebody who cowers and was not aimed at yet; then anybody who cowers or burns;
// then somebody just hit.
CLittlePeopleView::SGuy* CLittlePeopleView::PickTarget() {
    using namespace little_action;
    const auto pick = [this](auto&& wanted) -> SGuy* {
        std::vector<SGuy*> found;
        for (const STerritory& t : mTerritories)
            for (const auto& guy : t.guys)
                if (wanted(*guy)) found.push_back(guy.get());
        return found.empty() ? nullptr : found[static_cast<size_t>(RandInt(static_cast<int>(found.size())))];
    };
    if (SGuy* guy = pick([](const SGuy& g) { return g.action == kCower && !g.aimedAt; })) {
        guy->aimedAt = true;
        return guy;
    }
    if (SGuy* guy = pick([](const SGuy& g) { return g.action == kCower || g.action == kCharred; })) return guy;
    return pick([](const SGuy& g) { return g.action == kRockHitReact; });
}

// Part of 0x821b3548: the letter leaves the hands, but the card stays in them for the next one.
void CLittlePeopleView::Throw(SGuy& guy) {
    guy.thrown = true;
    const SGuy* target = PickTarget();
    if (!target) return;
    const auto at = [this](const SGuy& g, float height) {
        return g.position + XBJam::Vec3{0.0f, g.height + height * g.size, 0.0f};
    };
    using ELetter = effects::CFlyingLetter;
    const ELetter::EKind kind = guy.action == little_action::kThrowShot    ? ELetter::kShot
                                : guy.action == little_action::kThrowQuick ? ELetter::kQuick
                                                                           : ELetter::kLob;
    if (effects::Installed()) {
        const char letter = guy.letter ? static_cast<char>(std::tolower(static_cast<unsigned char>(guy.letter))) : ' ';
        effects::Spawn<ELetter>(at(guy, kThrowHeight), at(*target, kHeadHeight), guy.owner, letter, kind, 1.0f,
                                [this, id = target->id](ELetter::EKind hit, XBJam::Vec3 direction) {
                                    HitPerson(id, hit, direction);
                                });
    }
    PlayVoice(guy);
}

// Part of 0x82168198, the letter's arrival. The person may be gone by then.
void CLittlePeopleView::HitPerson(int id, int kind, XBJam::Vec3 direction) {
    using namespace little_action;
    using ELetter = effects::CFlyingLetter;
    SGuy* guy = FindPerson(id);
    if (!guy) return;
    const int reaction = kind == ELetter::kLob ? kCharred : kind == ELetter::kQuick ? kReactLightning : kRockHitReact;
    if (guy->action != kCower && guy->action != reaction) return;
    StartAction(*guy, reaction, true);
    if (kind != ELetter::kShot) return;
    // 0x821b2748: straight back, along the axis that the squads face each other on (+0x270).
    const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
    if (length <= 0.0f) return;
    guy->push = mTerritories[guy->territory].alongZ ? XBJam::Vec3{direction.x / length, 0.0f, 0.0f}
                                                    : XBJam::Vec3{0.0f, 0.0f, direction.z / length};
    guy->pushForce = mfHitForce;
}

// Part of 0x821b2018
void CLittlePeopleView::DropCard(const SGuy& guy) {
    if (!effects::Installed()) return;
    const XBJam::Vec3 height{0.0f, guy.height + kHeadHeight * guy.size, 0.0f};
    effects::Spawn<effects::CCardHop>(guy.position + height, guy.owner, ' ');
    effects::PlayCue("Letter_Attack");
}

// 0x821b2518: small + (level scale - small) * zoom.
void CLittlePeopleView::Resize(SGuy& guy) {
    const bool action2to15 = guy.action >= little_action::kIdle && guy.action <= little_action::kWaving;
    const float small = mbFighting ? kFightSize : action2to15 ? kBusySize : kSmallSize;
    guy.size = small + (mfScale - small) * std::clamp(mfZoom, 0.0f, 1.0f);
    if (guy.group) guy.group->mfPlaneScale = guy.size;
}

// 0x821b1690: a territory that drops away leaves its people in the air. They hang for a
// moment, fall and bounce twice.
void CLittlePeopleView::Fall(SGuy& guy, float ground, float dt) {
    if (guy.bounces == 0) {
        if (guy.height - ground > kFallHeight) {
            guy.bounces = 2;
            guy.fallDelay = RandFloat(0.1f);
            guy.fallSpeed = 0.0f;
        } else {
            guy.height = ground;
        }
        return;
    }
    if (guy.fallDelay > 0.0f) {
        guy.fallDelay -= dt;
        return;
    }
    const float frames = dt * kFrameRate;
    guy.height += guy.fallSpeed * frames;
    guy.fallSpeed -= 0.8f * frames;
    if (guy.height < ground) {
        guy.height = ground;
        guy.fallSpeed *= -0.5f;
        --guy.bounces;
    }
}

// 0x821b3338: the more attacks a squad has won, the faster it sparkles.
// 0x821b18d0: the sparkle rate
void CLittlePeopleView::Sparkle(SGuy& guy, float dt) {
    // An angel trails sparkles across its body, square to where the camera looks (part of 0x821b3548).
    if (guy.action == little_action::kAngel && !guy.finished && effects::Installed()) {
        XBJam::Vec3 body = guy.position + XBJam::Vec3{0.0f, guy.height, 0.0f};
        if (guy.data && !guy.data->bodies.empty()) {  // 0x821b1578
            const int frame = std::clamp(static_cast<int>(guy.frame), 0, static_cast<int>(guy.data->bodies.size()) - 1);
            body.y += guy.data->bodies[static_cast<size_t>(frame)] * guy.size;
        }
        for (int i = 0; i < 3; ++i) {
            const float across = (RandFloat(100.0f) - 50.0f) * guy.size * 0.5f;
            effects::Spawn<effects::CTrailSparkle>(1.5f, body + XBJam::Vec3{-mView.z, mView.y, mView.x} * across);
        }
    }
    const int streak = mTerritories[guy.territory].streak;
    if (streak <= 0 || !effects::Installed()) return;
    for (guy.sparkle -= dt; guy.sparkle <= 0.0f; guy.sparkle += RetSparkleGap(streak)) {
        const float x = RandFloat(40.0f) - 20.0f, y = RandFloat(80.0f), z = RandFloat(40.0f) - 20.0f;
        const XBJam::Vec3 at = guy.position + XBJam::Vec3{x * guy.size, guy.height + y * guy.size, z * guy.size};
        effects::Spawn<effects::CPopSparkle>(guy.size * 80.0f, at);
    }
}

// Part of 0x821b3548 (CLittleGuy::Update).
// 0x821b3548: CLittleGuy::Update
// 0x821b2df0: frames and jumps
void CLittlePeopleView::UpdateGuy(SGuy& guy, float dt) {
    Resize(guy);
    Sparkle(guy, dt);
    if ((guy.action == little_action::kDropIn || guy.action == little_action::kGameStartFall ||
         guy.action == little_action::kBackupFall) &&
        !guy.landed && static_cast<int>(guy.frame) >= kLandFrame) {
        guy.landed = true;
        if (mBounce) mBounce(guy.territory, !mTerritories[guy.territory].linedUp);  // lighter in a quarrel
    }
    if (guy.jumpTime >= 0.0f) {
        UpdateJump(guy, dt);
        return;
    }
    if (guy.walkTime >= 0.0f) Walk(guy, dt);
    // Losing a letter, they back away from the other squad.
    if (guy.action == little_action::kJumpBack) {
        guy.position = guy.position + mTerritories[guy.territory].retreat * (kRetreatSpeed * dt);
        guy.group->SetWorldMatrix(XBJam::Mat4::Translation(guy.position));
    }
    if (guy.pendingAction != little_action::kNone) {
        guy.delay -= dt;
        if (guy.delay <= 0.0f) StartAction(guy, guy.pendingAction, false);
    }
    // 0x821b1808
    if (guy.pushForce > 0.0f && !guy.frozen) {
        guy.position = guy.position + guy.push * (guy.pushForce * dt);
        guy.group->SetWorldMatrix(XBJam::Mat4::Translation(guy.position));
        guy.pushForce *= std::pow(kPushDecay, dt * kFrameRate);
    }
    if (const int next = RetActionAfterWait(guy.action); next != little_action::kNone && (guy.wait -= dt) <= 0.0f)
        StartAction(guy, next, true);
    // 0x821b1958
    if (guy.charred && effects::Installed() && (guy.smoke -= dt) < 0.0f) {
        effects::Spawn<effects::CRisingSmoke>(kSmokeTime, guy.position + XBJam::Vec3{0.0f, guy.height + kSmokeHeight, 0.0f});
        guy.smoke = kSmokeTime;
    }
    if (guy.charred && !guy.blinked && static_cast<int>(guy.frame) >= kBlinkFrame) {
        guy.blinked = true;
        if (mPlaySound) mPlaySound("Blink");
    }
    if (guy.holding && !guy.thrown && static_cast<int>(guy.frame) >= kThrowFrame) {
        if (IsThrow(guy.action)) Throw(guy);
        else if (guy.action == little_action::kJumpBack) {
            guy.thrown = true;
            guy.holding = false;
            DropCard(guy);
        }
    }
    if (!guy.data || guy.data->frames.empty()) return;
    const int numFrames = guy.data->RetNumFrames();
    if (guy.frozen) return;
    if (!guy.finished) guy.frame += guy.data->fps * guy.speed * dt;
    if (const int stop = RetShoutFrame(guy.action);
        guy.freezes && stop >= 0 && static_cast<int>(guy.frame) >= stop) {
        PlayVoice(guy);
        guy.frozen = true;
        guy.freezes = false;
        guy.frame = static_cast<float>(std::min(stop, numFrames - 1));
        guy.shownFrame = std::min(stop, numFrames - 1);
        BuildBillboards(guy);
        return;
    }
    if (guy.frame >= static_cast<float>(numFrames)) {
        if (guy.loop || guy.action == little_action::kRestless) {
            guy.frame = std::fmod(guy.frame, static_cast<float>(numFrames));
            if (IsThrow(guy.action)) guy.thrown = false;
            guy.blinked = false;
            PickAnimation(guy);
        } else {
            guy.frame = static_cast<float>(numFrames - 1);
            if (guy.next == little_action::kNone) {
                guy.finished = true;
            } else if (guy.pendingAction == little_action::kNone) {
                StartAction(guy, guy.next, true);
                PickAnimation(guy);
            }
        }
    }
    const int shown = std::clamp(static_cast<int>(guy.frame), 0, numFrames - 1);
    if (shown != guy.shownFrame) {
        guy.shownFrame = shown;
        BuildBillboards(guy);
    }
}

// Part of 0x821b3548, action 0x3d. Anything else they are told to do on the way stops them.
void CLittlePeopleView::Walk(SGuy& guy, float dt) {
    if (guy.action != little_action::kWalk) {
        guy.walkTime = -1.0f;
        return;
    }
    guy.walkTime += dt;
    const float t = std::min(guy.walkTime / kWalkSeconds, 1.0f);
    guy.position = guy.walkFrom + (guy.walkTo - guy.walkFrom) * t;
    guy.group->SetWorldMatrix(XBJam::Mat4::Translation(guy.position));
    if (t >= 1.0f) {
        StartAction(guy, kQuickReady, true);
        return;
    }
    if (!guy.dusty || mfZoom >= kDustZoom || (guy.dust -= dt) > 0.0f) return;
    guy.dust = kDustGap;
    if (effects::Installed())
        effects::Spawn<effects::CDustPuff>(guy.position + XBJam::Vec3{0.0f, guy.height, 0.0f},
                                           (guy.walkTo - guy.walkFrom) * (1.0f / kWalkSeconds));
}

// 0x821b0e00: place at once
// 0x821b2b60: or walk there
// 0x821b7e60: lay a squad out
// 0x821b2b08: and stand
void CLittlePeopleView::LayOut(STerritory& territory, bool atOnce) {
    const std::vector<XBJam::Vec3> slots = Layout(static_cast<int>(territory.guys.size()), mfSpacing);
    const float count = static_cast<float>(territory.guys.size());
    for (size_t i = 0; i < territory.guys.size() && i < slots.size(); ++i) {
        // Some rows are filled from the other end, so that a word reads from left to right.
        SGuy& guy = *territory.guys[territory.linedUp && territory.reversed ? territory.guys.size() - 1 - i : i];
        XBJam::Vec3 target = territory.home + slots[i];
        if (territory.linedUp) {
            const float along = static_cast<float>(i) * kRowSpacing - (count - 1.0f) * kRowSpacing * 0.5f;
            const float depth = static_cast<float>(i) * kRowDepth;
            target = territory.join + (territory.alongZ ? XBJam::Vec3{depth, 0.0f, along} : XBJam::Vec3{along, 0.0f, depth});
        }
        if (guy.jumpTime >= 0.0f) {
            guy.walkTo = target;  // lands there
            continue;
        }
        if (guy.walkTime < 0.0f && guy.position.x == target.x && guy.position.z == target.z) continue;
        if (guy.action == little_action::kDropIn || guy.action == little_action::kGameStartFall ||
            guy.action == little_action::kBackupFall || atOnce) {
            // Still falling in: just move (0x821b0e00).
            guy.position = target;
            guy.group->SetWorldMatrix(XBJam::Mat4::Translation(target));
            guy.walkTime = -1.0f;
            if (guy.action == little_action::kWalk) StartAction(guy, little_action::kStand, false);
            continue;
        }
        // Walk to the new place (0x821b2b60, action 0x3d).
        guy.walkFrom = guy.position;
        guy.walkTo = target;
        guy.walkTime = 0.0f;
        const float x = guy.walkTo.x - guy.walkFrom.x, z = guy.walkTo.z - guy.walkFrom.z;
        guy.dusty = std::sqrt(x * x + z * z) >= kDustDistance;
        guy.dust = 0.0f;
        StartAction(guy, little_action::kWalk, false);
    }
}

// 0x821b7e60 at the end of 0x821bb900, a transfer that is taken back.
void CLittlePeopleView::StandAtOnce(int territory) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    STerritory& t = mTerritories[territory];
    for (auto& guy : t.guys) {
        if (guy->jumpTime < 0.0f) continue;
        guy->jumpTime = -1.0f;
        guy->position = guy->walkTo;
        StartAction(*guy, little_action::kStand, false);
    }
    LayOut(t, true);
}

// 0x821b7510: line a squad up
void CLittlePeopleView::LineUp(int territory, XBJam::Vec3 join, XBJam::Vec3 opposite, bool alongZ, bool reversed) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    STerritory& t = mTerritories[territory];
    if (t.linedUp) return;
    t.linedUp = true;
    t.join = join;
    t.alongZ = alongZ;
    t.reversed = reversed;
    const float away = alongZ ? join.x - opposite.x : join.z - opposite.z;
    t.retreat = alongZ ? XBJam::Vec3{away < 0.0f ? -1.0f : 1.0f, 0.0f, 0.0f}
                       : XBJam::Vec3{0.0f, 0.0f, away < 0.0f ? -1.0f : 1.0f};
    LayOut(t);
}

void CLittlePeopleView::StandDown() {
    for (STerritory& t : mTerritories) {
        if (!t.linedUp) continue;
        t.linedUp = false;
        LayOut(t);
    }
}

// 0x821b2c60, 0x821b25e0: an arc of thirty steps in a quarter of a second.
// 0x821b22b0: the jump's animation
void CLittlePeopleView::Jump(SGuy& guy, int territory) {
    const float from = mTerritories[guy.territory].raise, to = mTerritories[territory].raise;
    if (mBounce) mBounce(guy.territory, false);
    SetHolding(guy, false);
    guy.territory = territory;
    guy.height = to;
    guy.bounces = 0;
    guy.walkTime = -1.0f;
    guy.walkFrom = guy.position + XBJam::Vec3{0.0f, from - to, 0.0f};
    guy.walkTo = guy.position;
    guy.jumpTime = 0.0f;
    guy.action = little_action::kMovement;
    guy.pendingAction = little_action::kNone;
    guy.frozen = guy.freezes = false;
    StartAnimation(guy, kJumpAnimation, false, false, true, little_action::kNone);
}

// 0x821b2cf0
// 0x821b25e0: the arc's points
void CLittlePeopleView::UpdateJump(SGuy& guy, float dt) {
    guy.jumpTime += dt;
    if (guy.jumpTime >= kJumpSeconds) {
        guy.jumpTime = -1.0f;
        guy.position = guy.walkTo;
        StartAction(guy, little_action::kStand, false);
        if (mBounce) mBounce(guy.territory, true);
    } else {
        const float step = std::floor(guy.jumpTime / kJumpSeconds * kJumpSteps);
        guy.position = guy.walkFrom + (guy.walkTo - guy.walkFrom) * (step / kJumpSteps);
        guy.position.y = guy.walkFrom.y + step * 5.0f - step * (step - 1.0f) / 6.0f;
        if (guy.shownFrame != 0) {  // one picture all the way (0x821b2df0)
            guy.shownFrame = 0;
            BuildBillboards(guy);
        }
    }
    const XBJam::Vec3 raise{0.0f, mTerritories[guy.territory].raise, 0.0f};
    guy.group->SetWorldMatrix(XBJam::Mat4::Translation(guy.position + raise));
}

// 0x821b7d88, and the choice in 0x821b8788 and 0x821b8978: people leave from the front of the squad.
// `keepOwn` holds back the first who is not a prisoner.
std::unique_ptr<CLittlePeopleView::SGuy> CLittlePeopleView::TakePerson(STerritory& t, bool keepOwn) {
    const auto kept = keepOwn ? std::find_if(t.guys.begin(), t.guys.end(), [](const auto& g) { return g->captor < 0; })
                              : t.guys.end();
    const auto at = std::find_if(t.guys.begin(), t.guys.end(), [&](const auto& g) { return kept == t.guys.end() || g != *kept; });
    if (at == t.guys.end()) return nullptr;
    std::unique_ptr<SGuy> guy = std::move(*at);
    t.guys.erase(at);
    return guy;
}

// 0x821b17e8, 0x821b7ca8: somebody in a squad of `owner`, as a prisoner or back home.
void CLittlePeopleView::Join(SGuy& guy, int owner) {
    if (owner < 0 || owner >= 4) return;
    guy.owner = owner;
    guy.captor = maSkins[static_cast<size_t>(owner)] == guy.skin ? -1 : static_cast<int>(maSkins[static_cast<size_t>(owner)]);
    guy.shownFrame = -1;
}

// 0x821b6d50 looks for one player's people in one squad.
int CLittlePeopleView::RetPrisonerOwners(int owner) const {
    int count = 0;
    for (int other = 0; other < static_cast<int>(maSkins.size()); ++other) {
        if (other == owner) continue;
        count += std::any_of(mTerritories.begin(), mTerritories.end(), [&](const STerritory& t) {
            return t.owner == owner && std::any_of(t.guys.begin(), t.guys.end(), [&](const auto& guy) {
                       return guy->captor >= 0 && guy->skin == maSkins[static_cast<size_t>(other)];
                   });
        });
    }
    return count;
}

// 0x821b81e8, 0x821b18d0: the squad's people do not sparkle in step.
void CLittlePeopleView::SetStreak(STerritory& territory, int wins) {
    territory.streak = std::max(wins, 0);
    if (territory.streak == 0) return;
    for (auto& guy : territory.guys) guy->sparkle = RandFloat(RetSparkleGap(territory.streak));
}

void CLittlePeopleView::ClearStreak(int territory) {
    if (territory >= 0 && territory < RetNumTerritories()) SetStreak(mTerritories[territory], 0);
}

// 0x821be238
void CLittlePeopleView::ClearStreaks() {
    for (STerritory& t : mTerritories) SetStreak(t, 0);
}

// The people in 0x821bec60 (the attacker won) and 0x821be3d0: who is beaten goes, who is left over
// of the bigger squad that lost is taken prisoner, and the winners move in.
void CLittlePeopleView::ShowBattle(const game::CMap::SBattle& battle) {
    if (battle.iFrom < 0 || battle.iTo < 0 || battle.iFrom >= RetNumTerritories() || battle.iTo >= RetNumTerritories()) return;
    STerritory &from = mTerritories[battle.iFrom], &to = mTerritories[battle.iTo];
    const int attackers = static_cast<int>(from.guys.size()), defenders = static_cast<int>(to.guys.size());
    if (attackers != battle.iAttackers || defenders != battle.iDefenders) return;
    const auto remove = [this](STerritory& t, int count, bool keepOwn) {
        for (int i = 0; i < count; ++i)
            if (auto guy = TakePerson(t, keepOwn)) DestroyGuy(*guy);
    };
    const auto move = [this, &battle](STerritory& a, STerritory& b, int count, bool keepOwn) {
        for (int i = 0; i < count; ++i) {
            auto guy = TakePerson(a, keepOwn);
            if (!guy) return;
            Jump(*guy, battle.iTo);
            Join(*guy, b.owner);
            b.guys.push_back(std::move(guy));
        }
    };
    if (battle.bAttackerWon) {
        const bool prisoners = attackers < defenders;
        remove(to, std::min(attackers, defenders), false);
        to.owner = from.owner;
        for (auto& guy : to.guys) Join(*guy, to.owner);
        remove(from, battle.iDamage, false);
        move(from, to, static_cast<int>(from.guys.size()) - 1, !prisoners);
    } else {
        move(from, to, attackers - defenders, false);
        remove(to, battle.iDamage, false);
        remove(from, static_cast<int>(from.guys.size()) - 1, true);
    }
    LayOut(from);
    LayOut(to);
}

// 0x821bd5b0: with a winner, the losers are cleared away.
// 0x821b8788: people taken away
// 0x821b8978: people moved
// 0x821b0db0: to another territory
void CLittlePeopleView::Sync(const game::CMap& map, int arrival, int winner) {
    const int count = std::min(RetNumTerritories(), map.RetNumTerritories());
    const auto troopsOf = [&](int i) {
        const game::CTerritory& territory = map.RetTerritory(i);
        return winner >= 0 && territory.RetOwnership() != winner ? 0 : std::clamp(territory.RetNumTroops(), 0, 8);
    };
    if (const game::CMap::SBattle& battle = map.RetLastBattle(); battle.iNumber != miBattle) {
        if (battle.iNumber == miBattle + 1) ShowBattle(battle);
        miBattle = battle.iNumber;
        ClearStreak(battle.iFrom);
        if (battle.iTo >= 0 && battle.iTo < count)
            SetStreak(mTerritories[battle.iTo], battle.bAttackerWon ? map.RetSquadWins(battle.iTo) : 0);
    }
    std::vector<bool> changed(static_cast<size_t>(count), false), joined = changed;
    std::vector<std::unique_ptr<SGuy>> leaving;
    for (int i = 0; i < count; ++i) {
        STerritory& t = mTerritories[i];
        const int owner = map.RetTerritory(i).RetOwnership();
        if (owner != t.owner) {
            // A new owner: the people are replaced (a quarrel is shown above; this is for anything else).
            for (auto& guy : t.guys) DestroyGuy(*guy);
            t.guys.clear();
            t.owner = owner;
            changed[i] = true;
        }
        while (static_cast<int>(t.guys.size()) > troopsOf(i)) {
            leaving.push_back(TakePerson(t, false));
            changed[i] = true;
        }
    }
    for (int i = 0; i < count; ++i) {
        STerritory& t = mTerritories[i];
        while (static_cast<int>(t.guys.size()) < troopsOf(i)) {
            changed[i] = true;
            // Troops moved across the map jump there (0x821b0db0).
            const auto mover = std::find_if(leaving.begin(), leaving.end(),
                                            [&](const auto& guy) { return guy && guy->owner == t.owner; });
            if (winner < 0 && mover != leaving.end()) {
                Jump(**mover, i);
                t.guys.push_back(std::move(*mover));
                continue;
            }
            const std::vector<XBJam::Vec3> slots = Layout(static_cast<int>(t.guys.size()) + 1, mfSpacing);
            auto guy = CreateGuy(i, t.owner, t.home + slots.back());
            StartAction(*guy, arrival, arrival == little_action::kTerritoryIdle);
            t.guys.push_back(std::move(guy));
            joined[i] = arrival != little_action::kBackupFall;  // 0x821bbe68 leaves the others to walk
        }
    }
    for (auto& guy : leaving)
        if (guy) DestroyGuy(*guy);
    for (int i = 0; i < count; ++i) {
        if (changed[i]) LayOut(mTerritories[i], joined[i]);
    }
}

// 0x821b6e48: update everybody
void CLittlePeopleView::Update(float dt) {
    for (STerritory& t : mTerritories) {
        for (auto& guy : t.guys) {
            UpdateGuy(*guy, dt);
            Fall(*guy, t.raise, dt);
            if (guy->group)
                guy->group->SetWorldMatrix(XBJam::Mat4::Translation(guy->position + XBJam::Vec3{0.0f, guy->height, 0.0f}));
        }
        // KEEP(sharp-letters): a squad that shows a word is sharp however near the camera is, all of
        // it, as sharp cards in blurred hands would look wrong.
        const bool word = std::any_of(t.guys.begin(), t.guys.end(), [](const auto& guy) { return guy->letter != 0; });
        for (auto& guy : t.guys)
            if (guy->group) guy->group->SetInFocus(word);
    }
}

// 0x821b5e38: a squad takes cards
void CLittlePeopleView::SetTerritoryHoldingCards(int territory, bool holding) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    for (auto& guy : mTerritories[territory].guys) {
        SetHolding(*guy, holding);
        guy->letter = 0;
    }
}

// 0x821ba338
// 0x821b62f8: one person's action
void CLittlePeopleView::PlayPersonAction(int territory, int person, int action, float delay) {
    SGuy* guy = RetPerson(territory, person);
    if (!guy) return;
    if (delay <= 0.0f) {
        StartAction(*guy, action, delay < 0.0f);
        return;
    }
    guy->pendingAction = action;
    guy->delay = delay;
}

// 0x821ba2d0
// 0x821b5fa8: one person's card
void CLittlePeopleView::SetPersonHoldingCard(int territory, int person, bool holding) {
    if (SGuy* guy = RetPerson(territory, person)) SetHolding(*guy, holding);
}

int CLittlePeopleView::RetCaptor(int territory, int person) const {
    const SGuy* guy = RetPerson(territory, person);
    return guy ? guy->captor : -1;
}

ELittleSkin CLittlePeopleView::RetPersonSkin(int territory, int person) const {
    const SGuy* guy = RetPerson(territory, person);
    return guy ? guy->skin : ELittleSkin::Alien;
}

// 0x821ba2d8
bool CLittlePeopleView::RetPersonHoldingCard(int territory, int person) const {
    const SGuy* guy = RetPerson(territory, person);
    return guy && guy->holding;
}

// 0x821ba320
// 0x821b61a0: the letter on it
void CLittlePeopleView::SetPersonLetter(int territory, int person, char letter) {
    SGuy* guy = RetPerson(territory, person);
    if (!guy || guy->letter == letter) return;
    guy->letter = letter;
    guy->shownFrame = -1;
}

char CLittlePeopleView::RetPersonLetter(int territory, int person) const {
    const SGuy* guy = RetPerson(territory, person);
    return guy ? guy->letter : '\0';
}

int CLittlePeopleView::RetPersonAction(int territory, int person) const {
    const SGuy* guy = RetPerson(territory, person);
    if (!guy) return little_action::kNone;
    return guy->pendingAction != little_action::kNone ? guy->pendingAction : guy->action;
}

// 0x821b8050
bool CLittlePeopleView::RetAnyFrozen(int territory) const {
    for (int i = 0; i < RetNumPeople(territory); ++i)
        if (RetPerson(territory, i)->frozen) return true;
    return false;
}

// 0x821b8120
void CLittlePeopleView::Unfreeze(int territory) {
    for (int i = 0; i < RetNumPeople(territory); ++i) RetPerson(territory, i)->frozen = false;
}

float CLittlePeopleView::RetPersonSize(int territory, int person) const {
    const SGuy* guy = RetPerson(territory, person);
    return guy ? guy->size : mfScale;
}

// 0x821b14a0
// 0x821b1578: from the animation
// 0x821b6048: for one person
bool CLittlePeopleView::RetHead(int territory, int person, XBJam::Vec3* origin, XBJam::Vec2* offset) const {
    const SGuy* guy = RetPerson(territory, person);
    if (!guy) return false;
    *origin = guy->position + XBJam::Vec3{0.0f, guy->height, 0.0f};
    *offset = {};
    if (guy->data && !guy->data->heads.empty()) {
        const int frame = std::clamp(static_cast<int>(guy->frame), 0, static_cast<int>(guy->data->heads.size()) - 1);
        *offset = guy->data->heads[static_cast<size_t>(frame)] * guy->size;
    }
    return true;
}

// 0x821b0cf0: where the card is
// 0x821b6048: for one person
bool CLittlePeopleView::RetCard(int territory, int person, XBJam::Vec3* origin, XBJam::Vec2* offset) {
    const SGuy* guy = RetPerson(territory, person);
    if (!guy || guy->action == little_action::kNone) return false;
    // Where it is as they take it, also for somebody without one yet.
    const SAnimation* data =
        guy->holding ? guy->data : RetAnimation(RetShownSkin(*guy), RetLittleAction(guy->action, true).animation);
    if (!data || data->frames.empty()) return false;
    for (const SAnimation::SPart& p : data->frames.front()) {
        if (p.image >= 0) continue;  // only the card has no picture of its own
        *origin = guy->position + XBJam::Vec3{0.0f, guy->height, 0.0f};
        *offset = XBJam::Vec2{p.x, p.y} * guy->size;
        return true;
    }
    return false;
}

// 0x821b2ad0, 0x821ba340
// 0x821b6360
void CLittlePeopleView::SetWaitingAction(int territory, int action) {
    using namespace little_action;
    for (int i = 0; i < RetNumPeople(territory); ++i) {
        SGuy& guy = *RetPerson(territory, i);
        const bool waits = guy.action == kAnxious || guy.action == kPanic || guy.action == kTerritoryIdle;
        if (waits && guy.action != action && guy.pendingAction != action) StartAction(guy, action, true);
    }
}

// 0x821b61f8: a squad's action
void CLittlePeopleView::PlayTerritoryAction(int territory, int action) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    for (auto& guy : mTerritories[territory].guys) StartAction(*guy, action, true);
}

void CLittlePeopleView::SetTerritoryHighlight(int territory, bool highlighted) {
    PlayTerritoryAction(territory, highlighted ? little_action::kHighlightBounce : little_action::kTerritoryIdle);
}

// 0x821b31f8 for each.
void CLittlePeopleView::SetTerritoryColour(int territory, XBJam::Colour colour) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    for (auto& guy : mTerritories[territory].guys)
        if (guy->group) guy->group->SetColour(colour);
}

// 0x821b5c40
void CLittlePeopleView::PlayOwnerAction(int owner, int action) {
    for (STerritory& t : mTerritories)
        for (auto& guy : t.guys)
            if (guy->owner == owner) StartAction(*guy, action, true);
}

// 0x821bcbe8
void CLittlePeopleView::Fidget(int owner) {
    std::vector<STerritory*> team;
    int count = 0;
    for (auto& t : mTerritories) {
        if (t.owner != owner || t.guys.empty()) continue;
        team.push_back(&t);
        count += static_cast<int>(t.guys.size());
    }
    if (team.empty()) return;
    for (int n = std::max(1, count * 10 / 100); n > 0; --n) {
        STerritory& t = *team[static_cast<size_t>(RandInt(static_cast<int>(team.size())))];
        StartAction(*t.guys[static_cast<size_t>(RandInt(static_cast<int>(t.guys.size())))], kFidgetAction, true);
    }
}

}  // namespace app
