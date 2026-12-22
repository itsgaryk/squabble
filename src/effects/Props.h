#pragma once
// The larger things built out of effects: the letter card thrown in a quarrel,
// the treasure chests of the spoils and the spotlight's frame.
#include <functional>
#include <memory>
#include <vector>

#include "effects/Effects2D.h"
#include "effects/Effects3D.h"
#include "render/Model.h"

namespace effects {

// ------------------------------------------------------------- flying letter

// 0x82167f50: a letter card (or a plain card) thrown from `from` to `to`.
// Update 0x82168198.
class CFlyingLetter final : public CGroupEffect {
public:
    // What happens in flight and on arrival.
    enum EKind { kShot, kQuick, kLob, kTumble };
    // Who was aimed at; called on arrival with the direction of travel, before
    // the hit effects. The little people react here.
    using THit = std::function<void(EKind kind, Vec3 direction)>;

    CFlyingLetter(Vec3 from, Vec3 to, int owner, char letter, EKind kind, float speed = 1.0f, THit onHit = {},
                  bool silentArrival = false);
    bool Update(float dt) override;
    // The little person aimed at. Broadcasting it (as it dies) makes the letter
    // forget it and hit nothing.
    void SetTarget(const void* target) { mpTarget = target; }
    void HandleMessage(void* message) override; // 0x82164978
    void Whiten();                              // 0x821678c0

    // 0x8284b6ac: past eight of these in a quarrel, shots tumble as they fly.
    static void SetQuarrelThrows(int throws);
    // 0x8284b6a4: "soldier lost" popups come at most four a second. The
    // application counts this down every frame.
    static void CountDownPopups(float dt);

private:
    void Arrive();
    void Popup(bool alternate);
    void Turn(float dt);

    Vec3 mvFrom, mvTo;
    THit mOnHit;
    const void* mpTarget = nullptr;
    EKind meKind;
    int miOwner;
    char mcLetter;
    bool mbSilentArrival;
    float mfDuration;
    float mfTime = 0.0f;
    float mfAngle = 0.0f;
};

// ------------------------------------------------------------- treasure chest

// 0x8216a198: a chest with a hinged lid (Models/TreasureChestBase and
// TreasureChestLid). Update 0x8216a4f0. Not in the 3D tree until Show().
class CTreasureChest final : public CEntity3D {
public:
    enum EMode { kOpen, kSquash };

    explicit CTreasureChest(Vec3 position);
    ~CTreasureChest() override; // 0x8216a3c0
    bool Update(float dt) override;

    void Show(bool transparent);
    void Hide();
    void MoveTo(Vec3 position);   // 0x82169f50
    void SetTurn(float radians);  // 0x82169f90
    void SetMode(EMode mode);     // 0x82169fe0
    void SetSize(float size);     // 0x8216a118
    void ShutLid();               // 0x8216a078
    void OpenLid();               // 0x8216a0c0
    void SetLighting(float brightness, float alpha); // 0x8216a358
    Vec3 Position() const { return mvPos; }
    bool RetShown() const { return mbShown; }
    bool RetTransparent() const { return mbTransparent; }
    float LidAngle() const { return mfLid; }
    int RetNumGlints() const { return static_cast<int>(mGlints.size()); }

private:
    void Place();

    XBJam::CRenderManager* mpRenderer;
    XBJam::CModel3D* mpBase = nullptr;
    XBJam::CModel3D* mpLid = nullptr;
    std::vector<std::unique_ptr<CTrailSparkle>> mGlints;
    Vec3 mvPos;
    EMode meMode = kOpen;
    float mfTurn = 0.0f;
    float mfWide = 1.0f;
    float mfTall = 1.0f;
    float mfSize = 1.0f;
    float mfLid = 0.0f;
    float mfLidTarget = 0.0f;
    float mfBrightness = 1.0f;
    float mfAlpha = 1.0f;
    float mfTime = 0.0f;
    bool mbShown = false;
    bool mbTransparent = false;
};

// ------------------------------------------------------------- spoils

// 0x821ed2b0: the row of up to five chests that holds the spoils, and the
// coins that fly out of them to the winner. Owned by its caller, not by the
// entity manager.
class CSpoilsChests {
public:
    static constexpr int kMaxChests = 5;

    CSpoilsChests();
    ~CSpoilsChests(); // 0x821ed3b0

    // 0x821ecae0: `count` open chests around `centre`, for `owner`.
    void Start(Vec3 centre, int count, int owner);
    // 0x821ecbc8: how many coins to pay out, and where they leave from when
    // they do not leave from the first chest.
    void SetPayout(int coins, Vec2 from);
    void SetFrom(Vec2 from) { mvFrom = from; } // 0x821ecc10
    void Close(bool squash);                   // 0x821ecc40
    void SetLighting(float brightness, float alpha); // 0x821ecce8
    void Remove();                             // 0x821ecf70
    bool IsFinished() const;                   // 0x821ed0c0
    // 0x821ed840. `spread` (0-1) sizes the row.
    void Update(float dt, float spread);

    // Where a coin goes (the winner's counter, 0x821c89b0) and what one adds
    // on arrival (0x821c8aa8). Asked with the owner given to Start().
    std::function<Vec2(int owner)> destination;
    std::function<void(int owner)> arrived;

    int RetNumChests() const { return miCount; }
    int RetNumCoins() const { return static_cast<int>(mCoins.size()); }

private:
    struct SCoin {
        XBJam::CSprite* sprite;
        Vec2 velocity;
        float age;
    };
    void SpawnCoin(); // 0x821ed6c0

    XBJam::CRenderManager* mpRenderer;
    std::vector<std::unique_ptr<CTreasureChest>> mChests;
    std::vector<SCoin> mCoins;
    Vec3 mvCentre;
    Vec2 mvFrom;
    int miCount = 0;
    int miOwner = 0;
    int miPayout = 0;
    float mfTime = 0.0f;
    float mfSize = 1.0f;
    bool mbClosing = false;
    bool mbFromGiven = false;
    bool mbFromChest = false;
};

// ------------------------------------------------------------- spotlight

// 0x821edb78: darkens the screen around a 96 x 72 opening. It sits where it is
// put, at whatever size, and can glide between places.
class CSpotlight {
public:
    CSpotlight();
    ~CSpotlight(); // 0x821edf40

    void SetVisible(bool visible);
    bool RetVisible() const { return mbVisible; }
    void SetPosition(Vec2 position); // 0x821ee008
    // 0x821ee038: change size over `duration`, optionally hiding at the end.
    void ScaleTo(float scale, float duration, bool hideAtEnd);
    // 0x821ee070
    void MoveTo(Vec2 position, float scale, float duration);
    void Update(float dt); // 0x821ee0a0
    float RetScale() const { return mfScale; }
    Vec2 RetPosition() const;

private:
    XBJam::CRenderManager* mpRenderer;
    XBJam::CRenderTree* mpGroup;
    std::vector<XBJam::CSprite*> mSprites;
    Vec2 mvFrom{0, 0}, mvTo{0, 0};
    float mfScaleFrom = 1.0f;
    float mfScaleTo = 1.0f;
    float mfScale = 1.0f;
    float mfTime = 0.0f;
    float mfDuration = 0.0f;
    bool mbVisible = false;
    bool mbScaling = false;
    bool mbMoving = false;
    bool mbHideAtEnd = false;
};

} // namespace effects
