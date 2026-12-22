#pragma once
// The game's sound events (DECOMP-61): every cue the original C++ code plays
// on the UI sound bank, the tables it picks cues from, and a small facade the
// rest of squabble calls instead of spelling cue names.
//
// How the original plays sounds (default.xex):
//   * CGlobals::RetUISoundBank (0x821a21c8) returns a handle to the UI bank
//     (Audio/UI.xsb, loaded by 0x821a5350). Thin handle methods at
//     0x82202a30..0x82202a88 forward to XBJam::CSoundBank:
//       0x82202a30 PlaySound(name)        0x82202a38 StopSound(name, immediate)
//       0x82202a40 SetVolume(name, v)     0x82202a48 SetPitch(name, v)
//       0x82202a50 RetIsPlaying(name)     0x82202a58 PauseAll
//       0x82202a60 StopAll                0x82202a68 StopSound(id, release)
//       0x82202a70 SetVolume(id, v)       0x82202a78 RetVolume(id)
//       0x82202a80 SetPitch(id, v)        0x82202a88 RetIsPlaying(id)
//     The game calls PlaySound from 146 places; 128 pass a literal cue name
//     (ESound below), the rest pick one from a table (voices, play pal) or
//     come from the music manager and Script.PlaySound.
//   * The Lua scripts play another 95 cues with Script.PlaySound("Audio/UI.xsb",
//     cue) (0x82226bb0); those already work through CLuaManager.
//   * Music and ambience go through CMusicManager (audio/MusicManager.h).
//
// Every cue is in Audio/UI.xsb except the four of Audio/Loading.xsb (ELoading*)
// and the names marked "not in any bank": the retail code asks for them and
// XACT finds nothing (CSoundBank::PlaySound returns -1), so nothing is heard.
// Squabble keeps that behaviour: the names stay so the call sites read like the
// original, and the real-asset test lists exactly these as missing.
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

class CMusicManager;
namespace XBJam {
class CSoundBank;
}

namespace audio {

// Fixed cue names, grouped by where the original plays them. The address is
// the function (or call site) that plays it.
enum class ESound : uint16_t {
    // ---- front end (scenes, buttons) ----
    Back,                               // CXuiScene key handler 0x8213f1e8, scene back buttons
    ProductOptionIndicated,             // button focus 0x8215cbe8, 0x82144868, 0x82146608
    ProductOptionSelected,              // button press 0x8215cbe8, scene handlers
    ProductOptionSelectedUnselectable,  // 0x82155aa8: pressing a locked option
    ProductOptionChanged,               // option sliders 0x8215e448, 0x8215ed58, 0x8215f050 (pitched)
    ModeSelect,                         // CMainMenuScene::OnInit 0x82152474 (not in any bank)
    Upsell,                             // upsell scene OnInit 0x82155058 (not in any bank)
    QuickPlayShuffle,                   // 0x82156b64
    WorldSeriesLevelSelected,           // 0x821595f4
    WorldSeriesLevelUnlocked,           // 0x8214a6bc, 0x8214c184; stopped by 0x82142e50
    WorldSeriesModeComplete,            // 0x8214bfe0
    ChallengeLevelUnlocked,             // 0x8214c5d4
    ChallengeChallengeSelected,         // 0x8215a8b0
    ChallengeModeComplete,              // 0x8214cd68; stopped by 0x82143910
    ShowdownOpponentSelected,           // 0x82159de8
    ShowdownModeComplete,               // 0x8214cb00; stopped by 0x82143818
    Statistics,                         // player statistics 0x8219e1e4
    Error,                              // 0x821d0620 (error message box)
    // ---- strategy map (CGame / CMap) ----
    EndTurnPrompt,                      // CGame::EnterState(SelectingTerritory) 0x8218fbd8
    PlayerQuit04,                       // EnterState(PlayerLeft / Leaving) 0x82191c84, 0x821920a0
    PlayPaused,                         // CGame pause 0x8218e3b8
    PlayPause,                          // CGame pause 0x8218e3b8 (stopped on resume)
    TerritoryCreated,                   // CMap 0x821ba7f0 (level assemble)
    TerritoryClaimed,                   // CMap 0x821bec60
    TerritoryIndicatedSelectable,       // 0x821f0248 cursor over a selectable territory
    TerritoryDown,                      // 0x821f099c (not in any bank)
    TerritorySelectedUnselectable,      // 0x821f09e8 (not in any bank)
    TerritorySelected01,                // territory selection 0x82188850
    TerritorySelected02,                // 0x82188850 (target chosen)
    TerritoryDeselected,                // 0x821887c0
    TransferInitiated,                  // 0x82188850
    TransferComplete,                   // 0x82188850
    TransferAbort,                      // 0x821887c0, 0x82188850
    TransferOut,                        // 0x821889f0
    PlayerOrder01,                      // who-goes-first 0x821736b0, 0x82177f28
    PlayerOrder04,                      // 0x821736b0
    PlayerOrderRandom,                  // volume set by 0x8217a450 (played by Lua)
    PowerupEarned,                      // 0x82177e00
    RampageReinforcement,               // 0x821846d0 (not in any bank)
    SuddenDeathWarning01,               // 0x82188b90 picks _01.._04 (see RetSuddenDeathWarning)
    SuddenDeathWarning02,
    SuddenDeathWarning03,
    SuddenDeathWarning04,
    LevelCompleteBronze,                // Game.EndLevelCermony 0x8218a9e4
    LevelCompleteSilver,                // 0x8218aa08
    LevelCompleteGold,                  // 0x8218aa2c
    // ---- ambient effects and little people ----
    Explosion,                          // 0x82168380
    FireballExplosion,                  // 0x82165974 (volume by distance)
    FireballLaunched,                   // AmbientEffectManager.GenerateRandomFireball 0x82172d00
    Firework,                           // 0x82172620
    ChestShut,                          // 0x8216a09c
    LetterAttack,                       // 0x82168144, 0x821b2220, 0x821b3804
    LetterHit,                          // 0x8216825c, 0x82168494
    Blink,                              // little guy 0x821b3c74 (not in any bank)
    UnitDead,                           // 0x821d6480
    WhisperExit,                        // speech bubbles 0x821eb5a8
    SpeechExit,
    ShoutExit,
    RoarExit,
    PlayPalEnter,                       // play pal 0x821d1c10
    PlayPalExit,                        // 0x821d2a34
    // ---- quarrel (word battle) ----
    WordSubmitValid,                    // 0x821d91e8, 0x821e2eb4, ...
    WordSubmitInvalid01,                // CGame::Update 0x82193c50, 0x821e755c
    WordSubmitInvalid02,                // 0x82193c94 (not in any bank)
    WordClear,                          // 0x82193dd4
    LetterShuffle,                      // 0x82193d4c
    LetterAppear,                       // 0x821ae524
    LetterIndicated,                    // 0x821e6180
    LetterSelected,                     // 0x821e72b8
    LetterDeleted,                      // 0x821e7174
    AnagramReveal,                      // 0x821dd8a4
    PowerupPlayed,                      // 0x821da9e8
    SpoilsAdded,                        // 0x821d6cf8, 0x821e3b3c, 0x821eda4c
    Rampage01,                          // Quarrel.SetNumSquadWins 0x821d5460
    ResultsDrama,                       // CQuarrel::EnterState 0x821df298
    SuddenDeathResultsDrama,            // 0x821df2ac
    SuddenDeathTotal,                   // 0x821e7f04..0x821e8168
    Denki,                              // 0x821e3400, 0x821e6af4 (Denki bonus word)
    HurryUp,                            // stopped by 0x821e5ba8 (played by Lua)
    QuarrelAmbience,                    // pitch raised by the quarrel timer 0x821e9b58
    QuarrelAmbience01,                  // quarrel music (not in any bank, see RetQuarrelMusic)
    // ---- timers (CTimerSounds) ----
    TimerCountdown,
    TimerWarning,
    TimerPanic,
    TimeUp,
    // ---- music and ambience (CMusicManager) ----
    ProductAmbience,                    // front-end music: most scenes' OnTransitionStart, 1 s crossfade
    ProductAmbience02,                  // 0x821433d8
    ProductAmbience03,                  // 0x8214ae38 (world series winner)
    ProductAmbience04,                  // 0x8214b520
    PlayAmbience01,                     // level ambience (RetLevelAmbience)
    PlayAmbience02,
    PlayAmbience03,
    PlayAmbience04,
    PlayAmbienceNatural01,
    PlayAmbienceNatural02,
    PlayAmbienceNatural03,
    PlayAmbienceNatural04,
    GameReview,                         // EnterState(GameReview) 0x821911c4 (ambience channel 0)
    QuarrelAmbience02,                  // quarrel music 0x821dd2f4
    NotQuarrelling,                     // quarrel music for onlookers 0x821dd334
    FightAmbience,                      // CQuarrel::EnterState 0x821e1f4c (not in any bank)
    // ---- Audio/Loading.xsb (loading scene 0x821c5b80..0x821c70c0) ----
    LoadingLoop,                        // "Loading"
    LoadingQuarrel,                     // "QUARREL"
    LoadingCountingIn,                  // "Counting_In"
    LoadingHuh,                         // "HUH"
    Count
};

// The XACT cue name of a sound.
const char* RetCueName(ESound sound);
// The sounds the retail code asks for that are in no bank.
bool RetIsMissingFromBanks(ESound sound);
// Cues of Audio/Loading.xsb rather than Audio/UI.xsb.
bool RetIsLoadingBankSound(ESound sound);

// ---- characters -----------------------------------------------------------

// Avatar characters, in the order of the cue tables (and the wave banks).
enum class ECharacter : uint8_t { Alien, Caveman, GI, Highlander, Ninja, Pirate, Robot, Valkyrie, Count };
const char* RetCharacterName(ECharacter character);

// Voice lines, the columns of the character cue table 0x827e5520.
enum class EVoice : uint8_t {
    Affirmative, Appreciative, Confused, Excited, Happy, Hurt, Impressed, Relieved, Roar, Sad,
    Say, Shout, Speechless, Transferring, Unimpressed, Waiting, Whisper, Attack, Shuffle, Disappointed,
    Count,
    None = Count  // 20: "no voice" in the little-guy state tables
};

// 0x827e5520 (rows through 0x827e5830): "<Character>_<Voice>_01" for every
// character except Caveman, whose cues have no suffix. The *_Shuffle cues
// and GI_Disappointed_01 (the bank has "GI_Disappointed") are in no bank.
const char* RetVoiceCue(ECharacter character, EVoice voice);
// 0x827e4550: the play pal speech loop of a character ("Play_Pal_Speech_GI"),
// played by the play pal (0x821d1bd0..0x821d2a34) while its text shows.
const char* RetPlayPalSpeechCue(ECharacter character);

// Little-guy animation states (CLittleGuy, 0x821b1ac0): each state's row in a
// 32-byte table names the voice the character says when it enters the state
// (+0xc). CLittleGuy +0x10 picks the table: 0x827e6300 when set, 0x827e5860
// otherwise. States 41..48 (speech, attack) never voice from here: their
// ceremonies play those cues themselves.
constexpr int kNumLittleGuyStates = 85;
EVoice RetLittleGuyStateVoice(bool alternateTable, int state);

// ---- music and ambience -----------------------------------------------------

// CMap +0x74 (0x821c2f9c): the world of a level, from its file name after
// "Levels/Qn_": Paradise 0, Forest 1, Jungle 2, Lava 3; -1 if none matches.
int RetLevelWorld(std::string_view levelName);

// CGame::EnterState(StartGame) 0x8218e5cc: ambience channel 0 plays the
// world's loop at 0.25, channel 1 its natural loop at 0.5.
struct SLevelAmbience {
    ESound ambience;
    ESound natural;
};
SLevelAmbience RetLevelAmbience(int world);
constexpr float kLevelAmbienceVolume = 0.25f;   // 0x82006d38
constexpr float kNaturalAmbienceVolume = 0.5f;  // 0x82002528

// Music of the quarrel screen (0x821dd2ac): onlookers hear Not_Quarrelling;
// players hear Quarrel_Ambience_02 in local multiplayer (0x8284b6a1) or when
// the alternate flag holds (0x8284b5c1 while 0x82170bb8 is false), otherwise
// Quarrel_Ambience_01, which is in no bank (Quarrel_Ambience and
// Quarrel_Ambience_02 both play Game wave 34). Squabble (KEEP(quarrel-music)) returns
// Quarrel_Ambience there so single-player quarrels have music.
ESound RetQuarrelMusic(bool quarrelling, bool localMultiplayer, bool alternate);

// Sudden death countdown warnings _01.._04 (0x82188b90), index 0..3.
ESound RetSuddenDeathWarning(int index);

// Front-end music crossfade time (most scenes' OnTransitionStart).
constexpr float kFrontEndMusicFade = 1.0f;  // 0x82001584

// ---- timer ticks ------------------------------------------------------------

// The countdown sounds of the two timers: the HUD turn timer (Start 0x821c4bd0,
// Stop 0x821c4c40, Reset 0x821c4538, Update 0x821c4cb8) and the quarrel
// word timer (Start 0x821e8fd8, Stop 0x821e9058, Update 0x821e9980). Only the
// sound side is here; the dial drawing belongs to the HUD.
//
//   * Start: Timer_Countdown (a loop) plays; state Running, or Fast when the
//     timer was flagged to run fast.
//   * Each whole second crossed while Running: at 5 s Timer_Countdown stops
//     and Timer_Warning starts; from 5 s down to 0 s a Timer_Panic tick plays,
//     its "Pitch" variable rising 0, 600, 1428, 2364, 2906, 3448.
//   * Reaching 0 (Running, or Fast at fFastRate x speed): the three cues stop
//     and Time_Up plays; state TimeUp.
//   * The quarrel timer also raises "Quarrel_Ambience"'s pitch to 700 as time
//     runs out, ticks when it runs fast too, and is heard only by the local
//     player (+0x24).
class CTimerSounds {
public:
    enum class EState { Idle, Running, Fast, Stopped, TimeUp };
    using Sink = std::function<void(ESound sound, int action, float value)>;
    enum EAction { kPlay = 0, kStop = 1, kSetPitch = 2 };

    struct SOptions {
        bool quarrelTimer = false;  // 0x821e9980 variant
        float fastRate = 6.0f;      // HUD: 0x82008cac; quarrel: per timer (+0x10)
        bool localPlayer = true;    // quarrel timer +0x24: ticks and Time_Up only when set
    };

    CTimerSounds() : CTimerSounds(SOptions()) {}
    explicit CTimerSounds(SOptions options);
    // The sounds go to `sink`; by default CGameSounds plays them.
    void SetSink(Sink sink) { mSink = std::move(sink); }

    // 0x821c4538: time left (HUD: 30.99 s) and total; stops the cues.
    void Reset(float timeLeft, float total = 0.0f);
    // 0x821c4bd0: from Idle or Stopped only.
    void Start(bool fast = false);
    // 0x821c4c40
    void Stop();
    // 0x821c4cb8 / 0x821e9980. dt in seconds.
    void Update(float dt);
    // 0x821c4248: a running timer runs fast from now on (+0xc), e.g. once
    // every player has finished.
    void SpeedUp();
    // 0x821e90e0 (quarrel timer): more time, which runs fast. Starts a timer that was over.
    void AddTime(float seconds);

    EState RetState() const { return meState; }
    float RetTimeLeft() const { return mfTime; }

private:
    void Emit(ESound sound, int action, float value = 0.0f);
    void StopAll();
    void TimeIsUp();

    SOptions mOptions;
    Sink mSink;
    EState meState = EState::Idle;
    float mfTime = 0.0f;   // +0x4 (+0x8 quarrel)
    float mfTotal = 0.0f;  // +0x8 (+0x14 quarrel)
    bool mbFast = false;   // +0xc
};

// ---- facade -------------------------------------------------------------------

// What the game's code calls. Bound once the UI sound bank is loaded
// (CGameGlobals::StartLoadExtra); before that every call does nothing.
class CGameSounds {
public:
    using BankGetter = std::function<XBJam::CSoundBank*()>;
    using MusicGetter = std::function<CMusicManager*()>;

    static void Bind(BankGetter uiBank, MusicGetter music, BankGetter loadingBank = {});
    static void Unbind();

    // Cue instance id, or -1 (no bank, or the cue is in no bank).
    static int Play(ESound sound);
    static int Play(std::string_view cue);
    static void Stop(ESound sound, bool immediate = true);
    static bool IsPlaying(ESound sound);
    static void SetVolume(ESound sound, float volume);  // "Volume" 0..100
    static void SetPitch(ESound sound, float pitch);    // "Pitch" -10000..10000
    static int PlayVoice(ECharacter character, EVoice voice);
    static int PlayPlayPalSpeech(ECharacter character);
    static void StopPlayPalSpeech(ECharacter character);

    // CMusicManager wrappers (no-ops without a music manager).
    static void CrossfadeMusic(float fadeTime, ESound music);
    static void CrossfadeMusic(float fadeTime, std::string_view cue);
    static void PlayMusicNow(ESound music);
    static void StopMusic();
    static void StartLevelAmbience(int world);  // EnterState(StartGame)
    static void FadeAmbience(float target, float duration, int channel = 0);
    static void SetAmbienceVolume(float volume, int channel);
    static void PlayAmbience(int channel, ESound cue);
    static void StopAmbience();                 // both channels (0x82192b10)
    // Quarrel.ReturnAmbience (0x821d5af0): channel 0 back to full over 1 s.
    static void ReturnAmbience();
    // CGame pause (0x8218e3b8): Play_Paused and Play_Pause; resuming stops Play_Pause.
    static void OnGamePaused(bool paused);

    static XBJam::CSoundBank* RetBank();
    static CMusicManager* RetMusic();
};

}  // namespace audio
