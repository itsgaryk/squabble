// The little people: the cardboard troops standing on the territories
// (..\Source\CLittleGuy.cpp, CLittlePeopleAnimationManager.cpp and the
// manager the map keeps at CMap +0x3c).
//
// Original structure, as recovered from the binary:
//   * Manager (ctor 0x821b8380, 0x20 bytes): one list of guys per territory
//     (0x24-byte slots), the four players (their skins), the person scale and
//     spacing of the level (+0x18, +0x1c).
//   * CMap::AddLittlePerson (0x821ba948) -> manager 0x821b8630: new CLittleGuy
//     (0x28c bytes, ctor 0x821b2f80) for territory t with the skin of the
//     territory owner's player, then 0x821b7018 lays the territory out.
//   * Layout 0x821b7018: 1 row for 1-2 people, 2 rows for 3-4, 3 rows for 5+;
//     people per row from 0x821b5478; rows step `spacing` apart in z and
//     people `spacing` apart in x, centred on the territory's <Home>.
//   * CLittleGuy: one billboard group (0x822000f8) scaled by the level's person
//     scale, textures "Textures/<Skin>.xbjampack" and "Textures/Cards.xbjampack"
//     (0x82203c98). An action (+0x14) picks an animation through the action
//     table 0x827e5860 (0x827e6300 while holding a card); the animation is
//     looked up by name in the skin's table (0x827e6da0: Alien names
//     0x827e5330, Generic names 0x827e5420) and loaded through
//     CLittlePeopleAnimationManager (0x821b98d8, ProcessData 0x821b8b88).
//   * ProcessData stores per frame and part a 0x18-byte record {x, y, sx, sy,
//     -r * 0.0174533, image}; each frame's parts are sorted by descending Z
//     (back to front). Images are found by name in the skin's pack; Generic
//     animations name the Pirate images and the billboard group remaps them per
//     skin (tables 0x827e57a0 / 0x827e57d0, set by 0x82203d10).
//   * Update 0x821b3548: frame += fps * speed * dt; at the end a looping
//     animation wraps (idle actions pick Idle01/02/03 or IdleBlink at random),
//     others hold the last frame and start the table's next action.
//   * The held card shows the owner's card back (Cards image 0x827e4240[owner]).
//
// Squabble keeps the tables and behaviour, draws each person with an
// XBJam::CBillboard3DGroup in camera-plane mode, and uses its own random
// stream so the visuals never disturb the game's CRandom.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "engine/data/LevelData.h"
#include "engine/data/LittlePersonAnimation.h"
#include "game/Map.h"
#include "render/RenderManager.h"

namespace app {

// CPlayer +0x1c (set by 0x821c8940 "Set skin type"); texture table 0x827e5800.
enum class ELittleSkin : int { Alien, Caveman, GI, Highlander, Ninja, Pirate, Robot, Valkyrie, Charred, CharredAlien };
constexpr int kNumPlayableSkins = 8;
const char* RetSkinName(ELittleSkin skin);

// Actions: indices into the action table 0x827e5860. The values the game uses
// most; any index below kNumLittleActions is valid.
namespace little_action {
constexpr int kGameStartFall = 0;      // dropped in by the opening ceremony
constexpr int kGameStartWave = 1;
constexpr int kIdle = 2;               // Idle01, random idles
constexpr int kAsleep = 3;
constexpr int kHighlightBounce = 5;    // territory selected (then HighlightWave)
constexpr int kSelectReady = 8;
constexpr int kBattleCheer = 14;
constexpr int kWaving = 15;
constexpr int kStand = 16;             // Idle01 loop
constexpr int kHighlightBounceQuiet = 18;
constexpr int kHighlightWave = 19;
constexpr int kSelectBouncePositive = 20;  // valid target
constexpr int kSelectBounceNegative = 21;  // invalid target
constexpr int kMovement = 24;
constexpr int kSpeechless = 41;
constexpr int kBackupFall = 26;        // 0x1a: a backup troop joins a quarrel
constexpr int kGrabCard = 27;          // a letter card lands in the hands
constexpr int kReleaseCard = 28;
constexpr int kLoseCard = 39;          // the card hops away
constexpr int kJumpBack = 40;          // the same, on the ninth frame
constexpr int kThrowShot = 46;
constexpr int kThrowQuick = 47;
constexpr int kThrowLob = 48;
constexpr int kCower = 49;
constexpr int kRockHitReact = 50;
constexpr int kReactLightning = 51;
constexpr int kCharred = 52;
constexpr int kAngel = 53;             // died in a quarrel
constexpr int kDistraught = 54;
constexpr int kWalk = 61;              // 0x3d: to a new place
constexpr int kCelebrateQuarrel = 58;
constexpr int kVictory = 62;           // 0x3e
constexpr int kCelebrateKnockOut = 65;
constexpr int kCelebrate = 66;
constexpr int kTurnEndPositive = 67;
constexpr int kTurnEndNegative = 68;
constexpr int kAnxious = 69;
constexpr int kPanic = 70;
constexpr int kTerritoryIdle = 74;     // 0x4a: standing on a territory
constexpr int kDropIn = 75;            // 0x4b: AddLittlePerson during the ceremony
constexpr int kRestless = 84;          // 0x54: dropped in, they wave and cheer until told otherwise
constexpr int kNone = 85;              // 0x55
}  // namespace little_action
constexpr int kNumLittleActions = 85;
constexpr int kNumLittleAnimations = 59;

// One row of the action table 0x827e5860 (32 bytes each).
struct SLittleAction {
    int animation;      // +0x00 animation id (name tables below)
    bool loop;          // +0x04
    float randomDelay;  // +0x08 start delay, random in [0, value] seconds
    int sound;          // +0x0c voice index (0x827e5830 tables), 20 = none
    int waitFrames;     // +0x10
    bool randomFrame;   // +0x14 starts on any frame
    bool randomSpeed;   // +0x15 plays at 0.75 to 1.25 of its speed
    int next;           // +0x1c action after a non-looping animation, 85 = none
};
// `holdingCard`: the table 0x827e6300 used while a person holds a card.
const SLittleAction& RetLittleAction(int action, bool holdingCard = false);
// Animation names (without "LittlePeople/" and ".txt") for a skin.
const char* RetLittleAnimationName(ELittleSkin skin, int animation);

// An animation resolved for one skin: per frame, the parts back to front. The
// front end's play pal draws the same ones flat.
struct SLittleAnimation {
    struct SPart {
        float x, y, sx, sy, rotation;
        int image;  // image in `texture`, or -1 for the owner's card back
        const XBJam::CTexture* texture;
        bool body = false;  // the part called "Plane02"
    };
    float fps = 30;
    std::vector<std::vector<SPart>> frames;
    std::vector<XBJam::Vec2> heads;  // per frame, the part called "Head"
    std::vector<float> bodies;       // per frame, the height of the part called "Plane02"
    int RetNumFrames() const { return static_cast<int>(frames.size()); }
};

// CLittlePeopleAnimationManager (0x821b98d8): loads animation `animation` of
// a skin. Without `cards`, parts showing the held card are left out. An
// animation that cannot be read is left with no frames.
void LoadLittleAnimation(XBJam::CTextureManager& textures, const XBJam::CTexture* cards, ELittleSkin skin,
                         int animation, SLittleAnimation& out);

class CLittlePeopleView {
public:
    CLittlePeopleView(XBJam::CRenderManager& manager, XBJam::CRenderTree3D& tree);
    ~CLittlePeopleView();
    CLittlePeopleView(const CLittlePeopleView&) = delete;
    CLittlePeopleView& operator=(const CLittlePeopleView&) = delete;

    // Reads the territories' <Home> points (CMap order) and the level's
    // person scale and spacing (0x821a28c8, tables 0x8200d50c / 0x8200d53c).
    void Build(const engine::data::Level& level, int levelIndex);
    void Clear();

    // Skin of an owner's people (CPlayer::SetSkinType 0x821c8940). The quick
    // match default (0x821a2ff0) gives each player a different random skin.
    void SetSkin(int owner, ELittleSkin skin);
    ELittleSkin RetSkin(int owner) const { return maSkins[owner & 3]; }
    // +0x08: the skin of the squad that holds a person prisoner, whose clothes it wears; -1 for none.
    int RetCaptor(int territory, int person) const;
    ELittleSkin RetPersonSkin(int territory, int person) const;
    void SetRandomSeed(uint32_t seed);

    // Adds and removes people so each territory shows its troops in its
    // owner's skin, then lays the changed territories out (0x821b7018). New people
    // start with the action `arrival`.
    // With a `winner`, everyone else's people are taken away (0x821bd5b0).
    void Sync(const game::CMap& map, int arrival, int winner = -1);
    void Update(float dt);
    // For a quarrel of two, a squad walks to its side of the join with the other one and stands
    // in a row along it (0x821b7510); `alongZ` when the squads face each other along x. `opposite` is
    // the other squad's end of the join; `reversed` fills the row from its other end.
    void LineUp(int territory, XBJam::Vec3 join, XBJam::Vec3 opposite, bool alongZ, bool reversed);
    // Lined up squads walk back to their places.
    void StandDown();
    // Territories bounce as people leave them and land on them (0x821efe80).
    void SetBouncer(std::function<void(int, bool)> bounce) { mBounce = std::move(bounce); }

    // ---- API for the HUD and the game flow (DECOMP-67) ----
    // Plays an action on every person of a territory (e.g. kHighlightBounce
    // when the territory is selected, kCelebrateQuarrel for the winner of a
    // quarrel, kDistraught for the loser). People return to kTerritoryIdle
    // when the action's chain ends.
    void PlayTerritoryAction(int territory, int action);
    // The people of a territory hold their owner's card (the quarrel): their
    // actions use the hold-card table 0x827e6300 and its animations.
    void SetTerritoryHoldingCards(int territory, bool holding);
    // One person of a territory. `delay` in seconds, or below zero for the action's own random one.
    void PlayPersonAction(int territory, int person, int action, float delay = -1.0f);
    void SetPersonHoldingCard(int territory, int person, bool holding);
    bool RetPersonHoldingCard(int territory, int person) const;
    // The letter on the face of the person's card, or 0 for its back.
    void SetPersonLetter(int territory, int person, char letter);
    char RetPersonLetter(int territory, int person) const;
    int RetPersonAction(int territory, int person) const;
    // A squad's shout stops at its widest frame, voice and all, until the quarrel lets it go
    // (0x821ba478, 0x821ba480). True if anybody of the territory is stopped.
    bool RetAnyFrozen(int territory) const;
    void Unfreeze(int territory);
    // Where the person's head is: a world point, and an offset from it across and up the screen
    // (0x821b14a0, the "Head" part of the animation).
    bool RetHead(int territory, int person, XBJam::Vec3* origin, XBJam::Vec2* offset) const;
    // Where the card in the person's hands is, in the same terms (0x821b0cf0). False if the
    // animation has no card.
    bool RetCard(int territory, int person, XBJam::Vec3* origin, XBJam::Vec2* offset);
    // People who only wait (idle, anxious or panicking) change to `action`; the others carry on.
    void SetWaitingAction(int territory, int action);
    // 0x8284b6a8: how far a letter that hits pushes its target.
    void SetHitForce(float force) { mfHitForce = force; }
    // Selection highlight: bounce and wave while selected, stand otherwise.
    void SetTerritoryHighlight(int territory, bool highlighted);
    // Plays an action on all of an owner's people (0x821ba328).
    void PlayOwnerAction(int owner, int action);
    // The people of `territory` are at their places at once, standing (0x821b7e60).
    void StandAtOnce(int territory);
    // The squads that have won stop sparkling.
    void ClearStreak(int territory);
    void ClearStreaks();
    // A tenth of an owner's people, at least one, picked at random, play action 0x11
    // (CMap, 0x821bcbe8).
    void Fidget(int owner);
    int RetNumPeople(int territory) const;
    int RetNumTerritories() const { return static_cast<int>(mTerritories.size()); }
    // Lifts a territory's people with the territory (CLevelView::SetTerritoryRaise).
    void SetTerritoryRaise(int territory, float height) {
        if (territory >= 0 && territory < RetNumTerritories()) mTerritories[territory].raise = height;
    }
    // 0x821ba470 and 0x821b7f48: the colour a territory's people are drawn in, which makes up for the
    // dimmed light of a quarrel.
    void SetTerritoryColour(int territory, XBJam::Colour colour);
    // 0x821bbb78: how many other players have somebody in the squads of `owner`.
    int RetPrisonerOwners(int owner) const;
    // World position of a territory's gathering point.
    XBJam::Vec3 RetHome(int territory) const;
    // Current action of a territory's first person, or kNone.
    int RetTerritoryAction(int territory) const;

    // Voices (UI sound bank cues, tables 0x827e5830) are played through this.
    void SetSoundPlayer(std::function<void(std::string_view)> play) { mPlaySound = std::move(play); }

    float RetPersonScale() const { return mfScale; }
    // People are drawn at the level's scale only from far off: they shrink as the camera comes
    // down (0x821b2518). `zoom` is CGameCamera::RetZoom of the territory looked at, 1 at the
    // strategic view; `fighting` while a quarrel's attack and deaths play (0x8284b6b2). `view` is
    // where the camera looks, one unit long.
    void SetZoom(float zoom, bool fighting, XBJam::Vec3 view = {0.0f, 0.0f, 1.0f}) {
        mView = view;
        mfZoom = zoom;
        mbFighting = fighting;
    }
    // The size a person is drawn at now.
    float RetPersonSize(int territory, int person) const;
    float RetSpacing() const { return mfSpacing; }

    // Layout of `count` people around a point (0x821b7018 / 0x821b5478):
    // offsets in world x/z, row by row.
    static std::vector<XBJam::Vec3> Layout(int count, float spacing);

private:
    using SAnimation = SLittleAnimation;
    struct SGuy;
    struct STerritory {
        XBJam::Vec3 home;
        std::vector<std::unique_ptr<SGuy>> guys;
        int owner = -2;
        float raise = 0.0f;  // the territory is lifted out of the board on its owner's turn
        bool linedUp = false;
        XBJam::Vec3 join;
        bool alongZ = false;
        bool reversed = false;
        XBJam::Vec3 retreat;  // away from the other squad
        int streak = 0;  // attacks its squad has won this turn: they sparkle (0x821b81e8)
    };

    SAnimation* RetAnimation(ELittleSkin skin, int animation);
    void StartAction(SGuy& guy, int action, bool withDelay);
    void StartAnimation(SGuy& guy, int animation, bool loop, bool randomFrame, bool randomSpeed, int next);
    static ELittleSkin RetShownSkin(const SGuy& guy);
    void Walk(SGuy& guy, float dt);
    void PickAnimation(SGuy& guy);
    void UpdateGuy(SGuy& guy, float dt);
    void BuildBillboards(SGuy& guy);
    void Resize(SGuy& guy);
    SGuy* RetPerson(int territory, int person) const;
    SGuy* FindPerson(int id) const;
    SGuy* PickTarget();
    void SetHolding(SGuy& guy, bool holding);
    void Throw(SGuy& guy);
    void DropCard(const SGuy& guy);
    void HitPerson(int id, int kind, XBJam::Vec3 direction);
    void PlayVoice(const SGuy& guy);
    void LayOut(STerritory& territory, bool atOnce = false);
    void SetStreak(STerritory& territory, int wins);
    void Jump(SGuy& guy, int territory);
    void UpdateJump(SGuy& guy, float dt);
    void Sparkle(SGuy& guy, float dt);
    void Fall(SGuy& guy, float ground, float dt);
    std::unique_ptr<SGuy> CreateGuy(int territory, int owner, XBJam::Vec3 position);
    void DestroyGuy(SGuy& guy);
    std::unique_ptr<SGuy> TakePerson(STerritory& territory, bool keepOwn);
    void Join(SGuy& guy, int owner);
    void ShowBattle(const game::CMap::SBattle& battle);
    float RandFloat(float max);
    int RandInt(int max);  // 0..max-1

    XBJam::CRenderManager& mManager;
    XBJam::CRenderTree3D& mTree;
    XBJam::CTexture* mpCards = nullptr;
    std::array<ELittleSkin, 4> maSkins{ELittleSkin::Pirate, ELittleSkin::Ninja, ELittleSkin::Robot, ELittleSkin::Valkyrie};
    std::vector<STerritory> mTerritories;
    std::map<std::string, std::unique_ptr<SAnimation>> mAnimations;
    float mfScale = 0.17f;
    float mfZoom = 1.0f;
    XBJam::Vec3 mView{0.0f, 0.0f, 1.0f};
    bool mbFighting = false;
    float mfSpacing = 9.0f;
    float mfHitForce = 0.0f;
    int miNextId = 1;
    int miBattle = 0;  // the last quarrel shown on the map
    std::minstd_rand mRandom{0x5157};
    std::function<void(std::string_view)> mPlaySound;
    std::function<void(int, bool)> mBounce;
};

}  // namespace app
