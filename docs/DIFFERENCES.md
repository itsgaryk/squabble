# Differences from the original

Squabble copies the original game except where this page says otherwise. Read it before you
replace behaviour with what the original code does.

**The rule**

* An estimated value (`ESTIMATE` in the source) may always be replaced with the original's.
* A difference in the first table stays, even where the original code contradicts it. Only the project owner
  can change that. If you find such a contradiction, keep squabble's version, note what the
  original does in the "Original" column and carry on.
* A new deliberate difference needs a row here, a `KEEP(id)` comment in the source and a test.
  `tools/check_differences.py` checks all three, and ctest runs it.

## Kept because the owner asked for them

| Id | Squabble | Original | Where it came from | Tests |
| --- | --- | --- | --- | --- |
| `quarrel-music` | Single-player quarrels play `Quarrel_Ambience` | Asks for `Quarrel_Ambience_01`, which is in no sound bank, so they are silent (0x821dd2ac) | PR 29 | `LevelWorldAndAmbience` |
| `mouse` | Mouse, and touch in the same way, in the menus, on the map, on the prompts and in word entry | Pad only | DECOMP-145, PR 39 | `PointerWindowToLogical`, `PointerHitTerritory`, `PointerHitCards`, `PointerHitPrompts`, `WordEntryRemoveAt`, `SelectPromptPressesTheChosenOption`, `NoMenuButtonIsADeadEnd`, `LocalTurnThroughTheHud` |
| `unit-portraits` | The player rings, and the ring of the player to beat on a challenge's level panel, show the player's unit type (Pirate, Ninja and so on) with a name. The menus show no rings | Moves the players' Xbox avatars | DECOMP-110, PR 37 | `UnitPortraits` |
| `automatic-order` | Quick Play decides the order of play without a word quarrel, and "The winner!" clears when a turn starts | The same: 0x82189590 decides the order in every mode, and no mode plays a word quarrel for it (online the host may choose one: `order-battle`). A random order never repeats the one before. "The winner!" clearing when a turn starts is squabble's | DECOMP-140, PR 38 | `FrontEndStartsALocalGame`, `OrderOfPlayIsAutomatic` |
| `player-name` | The player sets a name in the Settings menu (`NameEntryScene`) or the Windows launcher: up to 15 characters the game's fonts have. It shows wherever the match and the menus name the player; without one that is "Player 1". The texts that say "You" still do | Shows the Xbox gamertag, and has no such option | DECOMP-111 | `PlayerNameCharacters`, `PlayerNameIsSaved`, `SettingsPlayerName`, `NameEntryKeys`, `TypingAName` |
| `volume` | Settings has Music and Effects, each from Off to 10, in the main menu and the pause menu. Left and right, the arrows on them or A change them at once, and they are saved. Music includes the jingles, as in the original's sound categories; voices and everything else are effects. 10 is the original's loudness | Has no volume options: the console's dashboard had them | DECOMP-83 | `SettingsVolumes`, `SoundVolumesAreSaved`, `XactPlayerVolumeIsNotInherited` |
| `offline-achievements` | The original's twelve achievements can be earned offline, by its own rules, and are kept on the computer. Achievements in the main and pause menus opens a list (`AchievementsScene`), and earning one shows a pop-up. The list, the pop-up, the names and the descriptions are squabble's; the pictures and points are the original's | Reports them to Xbox Live, whose console screens show the list and the pop-up. Its names and descriptions are only inside the executable, which the importer does not read | DECOMP-238 | `AchievementsCountWordsAndPrisoners`, `AchievementForABigWord`, `AchievementsForWinning`, `AchievementsForProgress`, `AchievementTexts`, `AchievementsOpensTheList` |
| `no-leaderboards` | The main and pause menus have no Leaderboards, and the options under it stand a row higher | Leaderboards opens the scores kept by Xbox Live. Squabble has none, so the screen was empty | Asked for on 2026-12-27 | `NoLeaderboardsInTheMenus`, `UnlockFullGameLeavesTheMenuUp` |
| `no-logos` | Starts straight at the main menu. `--intro` plays the logos | Plays the publisher and developer logos, a crowd and the title on the loading screen, with no way to skip them (0x821c6718) | DECOMP-217 | `NoOpeningLogos` |
| `online-play` | Play Online in the main menu makes a match with a code to give to friends, or joins one with a code. Two to four people on their own computers, computer players in the empty places, always against the clock. The launcher takes the address of another room server. Any player can pause the match for everybody, except during a battle, and that player or the host resumes it; there is no restart. Who loses the connection is brought back into the match by itself, or with the code; the match waits for them until then, or until the host replaces them with a computer player, which goes on until they are back. The units look the same on every screen, so a player's own need not look like the play pal. Achievements are for offline play | Xbox LIVE matches with friends, invitations, ranked matches and leaderboards | DECOMP-264 | `OnlineMenusOfTheHost`, `OnlineMenusOfAGuest`, `OnlinePauseMenu`, `AMatchWaits`, `NoPauseDuringAQuarrel`, `TheClockIsTheSameForEverybody`, `CopiesInARoomPlayAMatch`, `AnotherMatchInTheSameRoom`, `AMatchSurvivesBrokenConnections`, `APlayerComesBackIntoTheMatch`, `AComputerPlayerGoesOnForWhoeverLeaves` |
| `order-battle` | The host of an online match chooses in the lobby how the starting order is made: Random, as in every other match, or Battle. In a battle everybody, computer players too, makes one word from the same letters before the first turn. The best score plays first, the faster of two that are equal is ahead, and troops do not count; whoever is still equal keeps the order that was drawn. Nobody can pause during it | Only leftovers: the state `WhoGoesFirstCeremony` does nothing, and nothing runs the scripts `Ceremony_WhoGoesFirst` and `Ceremony_WhoGoesFirstSolvedAnagram`. Its one word battle of all the players is the sudden death (0x8218ed20) | DECOMP-318 | `TheBestWordPlaysFirst`, `TheBattleForTheOrderOfPlay`, `TheRoomBattlesForTheOrder`, `OnlineMenusOfTheHost`, `OnlineBattleForTheOrder` |
| `sharp-letters` | The troop flags, the letters in the air and a squad that shows its word are sharp at any distance from the camera. They blur with everything else only where the whole picture is a backdrop (sudden death, watching a quarrel, the game review) | Its depth of field blurs them like the ground they stand on (0x821994b0, `GlowBlur.fx`): the player's own squad, flag and letters once the word is in and the camera looks at the other side, and the other side's before that | DECOMP-312 | `LettersAndFlagsStayInFocus` |
| `corner-buttons` | With a mouse, a keyboard or a finger the match has buttons to press in place of the pad's prompts: the main one on the lower right, the others on the left. The Controls pages name the keys that do the same. Two round buttons with arrows move troops in place of the arrows beside the squads. Previous, Next and the review's pages take presses, and there is a pause button. The picture of a quarrel moves aside when the buttons would cover the word. A pad has the original's prompts, and the match changes over when another device is used | Prompts for a pad only | DECOMP-314 | `CornerButtonsOfTheMap`, `CornerButtonsOfAQuarrel`, `TransferButtonsMoveTroops`, `ButtonsLeaveTheWordFree`, `ButtonWordsWithoutPadButtons`, `InputKindFollowsTheLastDevice`, `LocalTurnThroughTheHud` |
| `menu-buttons` | With a mouse, a keyboard or a finger the menus have a Back button on the lower left in place of "B Back", and a main button (Select, Play!) only where a list turns or a match starts. "A Select" is gone below options, which take the press themselves. The help pages have Previous and Next, and the Controls pages show the match's buttons in place of the Xbox pad. A pad has the original's prompts and pages | Prompts for a pad only | DECOMP-315 | `MenuFootersAreButtonsWithoutAPad`, `MenuButtonsUnderAList`, `ShuffleButtonOfAQuickMatch`, `HelpPagesTurnAndWrap`, `SelectPromptPressesTheChosenOption` |
| `confirm-box` | End Turn and Concede open a box that asks first, on every device and in online matches too. The match and its clock go on behind it, and it closes when the time runs out. A turn that the clock ends and a third bad word ask nothing | Both happen at once | DECOMP-322 | `ConfirmBoxTakesThePresses`, `EndTurnAsksFirst`, `OnlineEndTurnAsksFirst`, `ConcedeAsksFirst`, `LocalTurnThroughTheHud` |
| `escape-key` | On a keyboard Escape is both Back and Start: in a match it goes back from a chosen squad, a transfer or a box that asks, and otherwise pauses | Back and Start are two buttons of a pad | DECOMP-331 | `SdlEscapeIsAKeyOfItsOwn`, `EscapeGoesBackOrPauses` |
| `version` | The main menu shows the game's version and its date on the right of the title bar. The number counts the commits on `main`, and the date is that of the last one (`cmake/Version.cmake`) | Has the text in the same place, but hides it (0x82151f98) | Asked for on 2026-12-27 | `VersionLine` |
| `wide-screen` | On a screen wider than 16:9, such as a phone's, the picture is wider too, up to 2.4:1, instead of having black bars at the sides. The island and the quarrels show more to the left and the right, title bars and sheets go on to the edges, and buttons stand at the edges, clear of a phone's camera. Texts, badges and lists keep their places around the middle. 16:9 screens and taller ones have the original's view | 1280x720 only | DECOMP-316 | `PointerWindowToLogical`, `CornerButtonsInAWideView` |

`LocalTurnThroughTheHud`, `EndTurnAsksFirst`, `OnlineEndTurnAsksFirst`, `ConcedeAsksFirst` and `FrontEndStartsALocalGame` need imported game data, so CI skips
them. Run them locally with `SQUABBLE_ASSETS` set.

## The owner's other requests: these restore the original

Later work may correct these to match the original more closely. It must not remove them.

| Request | What the original has | Still unconfirmed |
| --- | --- | --- |
| Show how the order of play is decided (DECOMP-97, PRs 31 and 34) | `Ceremony_WhoGoesFirstResults` and `Game.StartAvatarAction` (0x821875d8) | Where the avatars go; the text list in the centre is squabble's own |
| When troops can be transferred (DECOMP-98, PR 30) | At any time in the turn, but both squads are then used up (0x821bb7d8, flag +0x64, 0x821bb068). The owner expected transfers only after battles; the original does not do that | |
| Two music tracks at once (DECOMP-99, PR 31) | Front-end music fades out when a match loads | |
| Onlookers make a word (DECOMP-141, PRs 38, 41 and 42) | 0x821e5064 scores the word, 0x8284cd84 holds its points. They earn a fifth of their score as spoils (0x821d9210). They are told to hurry when one side has answered, and have 1.5 s left when both have (0x821e5a30). Their points show at once (0x821e6c94) | A knocked-out player watches only when several people play (`Ceremony_StartQuarrelAnagramKnockedOut`); alone, the match ends for them (0x82195540). Passing with LT+RT is squabble's own |
| Word points and the extra troop (DECOMP-142, PRs 38 and 41) | 50 points earn one backup troop (0x821cdd08). A fighter earns the word's score, with no bonus on top (0x821df688, 0x821e01c8). A winning attacker also earns the chest (0x821d6c00), a word that uses every letter earns 50 (0x821e3b08), and wiping a player out takes their spoils (0x82190820) | How the meter is drawn |
| Info bar (DECOMP-143, PRs 40 and 41) | `CInfoBar` (update 0x821acd18). On the map it says whose turn it is (0x8218b410) over the last quarrel's definitions, and goes when the next quarrel starts (0x82192160, 0x8218e4a8) | Definitions taken from a word's root |
| Raised territories, arrow, flags (DECOMP-144, PR 40) | `CSelector` 0x821e9ff8, `CTerritory::Update` 0x821f0c58; heights, times and sizes are the original's (DECOMP-207) | None known: the highlight, the dust when a territory is taken and the fading decorations are drawn |

PRs 33, 35 and 36 were decomp work, not changes the owner asked for after a test.

## Squabble's own additions

Nobody asked for these to stay as they are. Replace one if the original's way is recovered and
works on every platform, but do not drop what it is for.

| Squabble | Why |
| --- | --- |
| Letters typed on a keyboard, and keys for every pad button ([controls](controls.md)) | Desktop has no pad by default |
| The selector jumps between territories with the d-pad or stick | The original moves a free arrow |
| The d-pad moves troops in a transfer, as well as the stick | The original uses the stick (0x821889f0) |
| A computer player ends its transfers when the one it picked would move nobody (`PlayerArtificial.cpp`) | The original picks the same transfer again until its transfer limit or the turn timer stops it, which with neither is never. The outcome is the same |
| A ceremony that runs longer than 20 s is abandoned (`MatchCeremony.cpp`) | A script can never hang the match |
| The players' names either side of "vs" once a cup or challenge level is picked, and the level's map in the middle of the player cup (`MatchSetupScenes.cpp`, `SelectionList.cpp`) | The original shows the players' Xbox avatars there, and squabble has none in the menus |
| Each sound is read when it is first played (`AudioManager.cpp`, DECOMP-108) | The original reads 13 sound banks at the start. Imported, they are 2,417 files, and a virus scanner checks each one |
| `--autoplay` and scripted input | Tests |
