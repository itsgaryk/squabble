#include "app/OwnText.h"

#include <string>

#include "app/Version.h"

namespace app {

namespace {
constexpr char kPressText[] = "Squabble_Press_";
}  // namespace

std::string PressTextKey(const engine::data::StringTable& table, const std::string& key) {
    const std::string press = kPressText + key;
    return table.find(press) ? press : key;
}

// The accented letters are written as UTF-8 bytes: compilers differ on \u in plain strings.
void AddOwnText(engine::data::StringTable& table, bool german) {
    static constexpr struct {
        const char *key, *english, *german;
    } kTexts[] = {
        {"Squabble_Name", "Name: %s", "Name: %s"},
        {"Squabble_Music", "Music: %s", "Musik: %s"},
        {"Squabble_Effects", "Effects: %s", "Effekte: %s"},
        {"Squabble_Volume_Off", "Off", "Aus"},
        {"Squabble_Music_PlayPal", "How loud should the music be?", "Wie laut soll die Musik sein?"},
        {"Squabble_Effects_PlayPal", "How loud should everything else be?", "Wie laut soll alles andere sein?"},
        {"Squabble_Name_Title", "YOUR NAME", "DEIN NAME"},
        {"Squabble_Name_Space", "Space", "Leer"},
        {"Squabble_Name_Delete", "Delete", "L\xC3\xB6" "schen"},
        {"Squabble_Name_Done", "Done", "Fertig"},
        {"Squabble_Name_FooterDelete", "<X> Delete", "<X> L\xC3\xB6" "schen"},
        {"Squabble_Name_FooterSpace", "<Y> Space", "<Y> Leer"},
        // The four keys after the letters on the name screen.
        {"Squabble_Name_Keys", "'-.!", "\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F"},
        {"Squabble_Name_PlayPal", "What should I call you?", "Wie soll ich dich nennen?"},
        // The match's buttons (ui/CornerButtons.h), and the keys that do the same.
        {"Squabble_Button_EndTurn", "End Turn", "Runde beenden"},
        {"Squabble_Button_Deselect", "Deselect", "Abw\xC3\xA4hlen"},
        {"Squabble_Button_Confirm", "Confirm", "Best\xC3\xA4tigen"},
        {"Squabble_Button_Cancel", "Cancel", "Abbrechen"},
        {"Squabble_Button_Submit", "Submit", "Best\xC3\xA4tigen"},
        {"Squabble_Button_Backspace", "Backspace", "Zur\xC3\xBC" "ck"},
        {"Squabble_Button_Shuffle", "Shuffle", "Mischen"},
        {"Squabble_Button_Clear", "Clear", "L\xC3\xB6schen"},
        {"Squabble_Button_Concede", "Concede", "Aufgeben"},
        // The box that asks first (ui/ConfirmBox.h).
        {"Squabble_Confirm_EndTurn", "End your turn?", "Runde beenden?"},
        {"Squabble_Confirm_Concede", "Concede this quarrel?", "Kampf aufgeben?"},
        {"Squabble_Key_Enter", "Enter", "Enter"},
        {"Squabble_Key_Esc", "Esc", "Esc"},
        {"Squabble_Key_Tab", "Tab", "Tab"},
        {"Squabble_Key_E", "E", "E"},
        {"Squabble_Key_Backspace", "Bksp", "R\xC3\xBC" "ck"},
        {"Squabble_Key_Delete", "Del", "Entf"},
        {"Squabble_Button_PreviousPage", "Previous", "Vorige"},
        {"Squabble_Button_NextPage", "Next", "N\xC3\xA4" "chste"},
        // The Controls pages without a pad (ui/HelpScenes.cpp).
        {"Squabble_Controls_Letters", "Tap letters to make a word.", "Tippe auf Buchstaben, um ein Wort zu bilden."},
        {"Squabble_Controls_LettersKeys", "Type or click letters to make a word.",
         "Tippe oder klicke Buchstaben, um ein Wort zu bilden."},
        {"Squabble_Controls_Submit", "Hand in your word", "Dein Wort abgeben"},
        {"Squabble_Controls_Backspace", "Take back the last letter", "Den letzten Buchstaben zur\xC3\xBC" "cknehmen"},
        {"Squabble_Controls_Shuffle", "See your letters in a new order", "Die Buchstaben neu anordnen"},
        {"Squabble_Controls_Clear", "Take back the whole word", "Das ganze Wort zur\xC3\xBC" "cknehmen"},
        {"Squabble_Controls_Backup", "Call in a Backup Troop", "Verst\xC3\xA4rkung rufen"},
        {"Squabble_Controls_Arrows", "Press the arrows to move troops.", "Dr\xC3\xBC" "cke die Pfeile, um Truppen zu bewegen."},
        {"Squabble_Controls_Confirm", "Make the transfer", "Den Transfer ausf\xC3\xBChren"},
        {"Squabble_Controls_Cancel", "Leave your troops where they were", "Die Truppen bleiben, wo sie waren"},
        {"Squabble_Controls_Squads", "Press your squad, then where it should go.",
         "Dr\xC3\xBC" "cke deinen Trupp und dann sein Ziel."},
        {"Squabble_Controls_EndTurn", "Finish your turn", "Deine Runde beenden"},
        {"Squabble_Controls_Deselect", "Choose another squad", "Einen anderen Trupp w\xC3\xA4hlen"},
        // Online matches (ui/OnlineScenes.h).
        {"MainMenu_XboxLiveGame", "Play Online", "Online spielen"},
        {"PlayPal_MainMenu_MultiPlayer", "Play against your friends,\nwherever they are.",
         "Spiel gegen deine Freunde,\nwo sie auch sind."},
        {"Squabble_Online_Title", "PLAY ONLINE", "ONLINE SPIELEN"},
        {"Squabble_Online_Create", "Make a match", "Spiel erstellen"},
        {"Squabble_Online_Create_PlayPal", "You get a code to give to your friends.",
         "Du bekommst einen Code f\xC3\xBCr deine Freunde."},
        {"Squabble_Online_Join", "Join with a code", "Mit Code beitreten"},
        {"Squabble_Online_Join_PlayPal", "A friend gave you a code? Come in!",
         "Du hast einen Code bekommen? Komm rein!"},
        {"Squabble_Online_JoinTitle", "ENTER THE CODE", "CODE EINGEBEN"},
        {"Squabble_Online_JoinNow", "Join", "Beitreten"},
        {"Squabble_Online_Paste", "Paste Code", "Code einf\xC3\xBCgen"},
        {"Squabble_Online_NoPaste", "There's no code to paste.", "Da ist kein Code zum Einf\xC3\xBCgen."},
        {"Squabble_Online_Code_PlayPal", "What's the code?", "Wie lautet der Code?"},
        {"Squabble_Online_Code", "Code: %s", "Code: %s"},
        {"Squabble_Online_Start", "Start the match", "Spiel starten"},
        {"Squabble_Online_Start_PlayPal", "Is everybody here?", "Sind alle da?"},
        {"Squabble_Online_Map", "Map: %s", "Karte: %s"},
        {"Squabble_Online_Map_PlayPal", "Where shall we play?", "Wo wollen wir spielen?"},
        {"Squabble_Online_Players_PlayPal", "Computer players take the empty places.",
         "Computerspieler f\xC3\xBCllen freie Pl\xC3\xA4tze."},
        {"Squabble_Online_Players", "Players: %s", "Spieler: %s"},
        {"Squabble_Online_Order", "Starting order: %s", "Reihenfolge: %s"},
        {"Squabble_Online_OrderRandom", "Random", "Zufall"},
        {"Squabble_Online_OrderBattle", "Battle", "Kampf"},
        {"Squabble_Online_Order_PlayPal", "Leave it to chance, or battle for who goes first?",
         "Zufall oder ein Kampf um den ersten Zug?"},
        {"Squabble_Online_Copy", "Copy the code", "Code kopieren"},
        {"Squabble_Online_Copy_PlayPal", "Then paste it in a message to your friends.",
         "F\xC3\xBCg ihn dann in eine Nachricht an deine Freunde ein."},
        {"Squabble_Online_Copied", "Code copied", "Code kopiert"},
        {"Squabble_Online_Connecting", "Connecting...", "Verbinden..."},
        {"Squabble_Online_GiveCode", "Give your friends the code.", "Gib deinen Freunden den Code."},
        {"Squabble_Online_Ready", "Start when everybody is here.", "Starte, wenn alle da sind."},
        {"Squabble_Online_WaitForHost", "Waiting for %s to start the match.", "%s startet das Spiel gleich."},
        {"Squabble_Online_HostAway", "Waiting for the others to come back.", "Warten auf die anderen."},
        {"Squabble_Online_Unreachable", "Can't reach the server. Is your internet connection working?",
         "Der Server antwortet nicht. Funktioniert deine Internetverbindung?"},
        {"Squabble_Online_NoSuchRoom", "There is no match with that code.", "Zu diesem Code gibt es kein Spiel."},
        {"Squabble_Online_RoomFull", "That match is full.", "Dieses Spiel ist voll."},
        {"Squabble_Online_AlreadyStarted", "That match has already started.",
         "Dieses Spiel hat schon begonnen."},
        {"Squabble_Online_OtherVersion", "You and your friend have different versions of Squabble.",
         "Ihr habt verschiedene Versionen von Squabble."},
        {"Squabble_Online_OtherWords", "You and your friend have different word lists.",
         "Ihr habt verschiedene Wortlisten."},
        {"Squabble_Online_ConnectionLost", "The connection was lost.", "Die Verbindung wurde unterbrochen."},
        {"Squabble_Online_HostLeft", "The match has ended: the player who made it has left.",
         "Das Spiel ist zu Ende: Der Ersteller ist gegangen."},
        {"Squabble_Online_Reconnecting", "Your connection is gone.", "Deine Verbindung ist weg."},
        {"Squabble_Online_Reconnecting2", "Trying to connect again...", "Verbinde wieder..."},
        {"Squabble_Online_Connected", "Connected again.", "Wieder verbunden."},
        {"Squabble_Online_Connected2", "The match goes on.", "Das Spiel geht weiter."},
        {"Squabble_Online_Away", "%s has lost the connection.", "%s hat keine Verbindung mehr."},
        {"Squabble_Online_Away2", "The match waits after this battle.", "Das Spiel wartet nach diesem Kampf."},
        {"Squabble_Online_Disconnected", "%s has disconnected.", "%s hat keine Verbindung mehr."},
        {"Squabble_Online_WaitForThem", "Waiting for them to reconnect...", "Warten auf die Verbindung..."},
        {"Squabble_Online_Replace", "Replace with a bot", "Durch Bot ersetzen"},
        {"Squabble_Online_Paused", "%s has paused the match.", "%s macht eine Pause."},
        {"Squabble_Online_YouPaused", "You have paused the match.", "Du machst eine Pause."},
        {"Squabble_Online_WhoResumes", "They or the host can resume it.", "Weiter geht es dort oder beim Gastgeber."},
        {"Squabble_Online_PlayOn", "The others play on.", "Die anderen spielen weiter."},
        {"Squabble_Online_Pause", "Pause", "Pause"},
        {"Squabble_Online_PauseLater", "The match pauses after this battle", "Pause nach diesem Kampf"},
        {"Squabble_Online_NoPause", "Unable to pause during a battle", "Keine Pause w\xC3\xA4hrend eines Kampfes"},
        {"Squabble_Online_Left", "%s is gone.", "%s ist weg."},
        {"Squabble_Online_Left2", "A computer player goes on instead.", "Der Computer spielt weiter."},
        {"Squabble_Online_Back", "%s is back.", "%s ist wieder da."},
        {"Squabble_Online_Back2", "The match goes on.", "Das Spiel geht weiter."},
        {"Squabble_Online_OutOfStep", "The match has ended: something went wrong.",
         "Das Spiel ist zu Ende: Etwas ist schiefgelaufen."},
        // The achievements (Achievements.h): names, and how each is earned.
        {"Squabble_Achievement_01", "First anagram", "Erstes Anagramm"},
        {"Squabble_Achievement_01_How", "Make an anagram: a word that uses all eight letters.",
         "Bilde ein Anagramm: ein Wort aus allen acht Buchstaben."},
        {"Squabble_Achievement_02", "Anagram expert", "Anagramm-Experte"},
        {"Squabble_Achievement_02_How", "Make 100 anagrams.",
         "Bilde 100 Anagramme."},
        {"Squabble_Achievement_03", "Prison warden", "Gef\xC3\xA4ngnisw\xC3\xA4rter"},
        {"Squabble_Achievement_03_How", "Take 100 prisoners.",
         "Mach 100 Gefangene."},
        {"Squabble_Achievement_04", "Mixed company", "Gemischte Truppe"},
        {"Squabble_Achievement_04_How", "Hold a prisoner from each of three opponents at once.",
         "Halte von drei Gegnern gleichzeitig je einen Gefangenen."},
        {"Squabble_Achievement_05", "Heavyweight word", "Schweres Wort"},
        {"Squabble_Achievement_05_How", "Make a word whose letters add up to 20 or more.",
         "Bilde ein Wort, dessen Buchstaben 20 oder mehr z\xC3\xA4hlen."},
        {"Squabble_Achievement_06", "Top marks", "Bestnote"},
        {"Squabble_Achievement_06_How", "Win a match with a Word IQ of 200.",
         "Gewinne ein Spiel mit einem Wort-IQ von 200."},
        {"Squabble_Achievement_07", "Showdown champion", "Showdown-Meister"},
        {"Squabble_Achievement_07_How", "Beat every opponent in Showdown.",
         "Besiege jeden Gegner im Showdown."},
        {"Squabble_Achievement_08", "All gold", "Alles Gold"},
        {"Squabble_Achievement_08_How", "Reach gold in every Challenge.",
         "Erreiche Gold in jeder Herausforderung."},
        {"Squabble_Achievement_09", "Domination complete", "Alles erobert"},
        {"Squabble_Achievement_09_How", "Win every match in Domination.",
         "Gewinne jedes Spiel in Domination."},
        {"Squabble_Achievement_10", "First-round win", "Sieg in Runde eins"},
        {"Squabble_Achievement_10_How", "Win %s against %s, %s and %s in round one. No sudden death.",
         "%s: Schlag %s, %s und %s in Runde eins, ohne Sudden Death."},
        {"Squabble_Achievement_11", "Flawless", "Makellos"},
        {"Squabble_Achievement_11_How", "Win %s in Domination. Lose no quarrel, and no sudden death.",
         "Gewinne %s in Domination, ohne Niederlage und Sudden Death."},
        {"Squabble_Achievement_12", "Beat the best", "Die Besten besiegt"},
        {"Squabble_Achievement_12_How", "Beat %s, %s and %s in one timed match. No sudden death.",
         "Besiege %s, %s und %s in einem Spiel auf Zeit, ohne Sudden Death."},
        {"Squabble_Achievements_Total", "%s of %s earned, %s of %s points", "%s von %s verdient, %s von %s Punkten"},
        {"Squabble_Achievements_Progress", "%s of %s so far.", "Bisher %s von %s."},
    };
    for (const auto& t : kTexts) table.set(t.key, german ? t.german : t.english);
    table.set("MainMenu_Version", RetVersionLine(kVersion, kVersionDate, german));
    // The play pal's tips that name a pad's button, for the buttons on the screen (PressTextKey). The
    // German game has none of these tips. As in the game's texts, the last full stop is not shown.
    static constexpr struct {
        const char *key, *english;
    } kPressTexts[] = {
        {"PlayPal_KeyFacts_7_a", "Press Shuffle\nto see your\nletters in a\nnew order.."},
        {"PlayPal_Backup_2_a", "Press Backspace to take back a letter held by your troops.."},
        {"PlayPal_Transferring_1_b", "Press Confirm\nto make your\ntransfer or\nCancel to\nleave it.."},
        {"PlayPal_EndTurn_1_a", "Use Previous\nand Next to step\nthrough the latest\nword made by\neach player.."},
        {"PlayPal_Surrender_1_b", "Otherwise, press Concede to give up this quarrel.."},
        {"TUTORIAL_BEGIN_05", "Press your\nhighlighted\nterritory to\nselect it.."},
        {"TUTORIAL_QUARREL_1_04", "Pressing Submit\nhands in your word.\nRight now I'll only\nlet you submit\nRAG.."},
        {"TUTORIAL_STRATEGY_05", "Press the arrow\nthat points UP\nTWICE to send\nacross TWO\ntroops.."},
        {"TUTORIAL_STRATEGY_06", "That's it!\nNext you need\nto press Confirm\nto make the\ntransfer.."},
        {"TUTORIAL_STRATEGY_10", "Transfer TWO troops forward then press Confirm.."},
        {"TUTORIAL_STRATEGY_11", "Next, press\nEnd Turn to finish\nyour turn and\ncall in more\ntroops.."},
        {"TUTORIAL_QUARREL_7_02", "When prompted,\npress Call Backup\nto call in a\nBackup Troop to\ngive you an\nadvantage!."},
        {"TUTORIAL_QUARREL_MISS_01", "Pressing Backspace\nwill take back\nthe last letter\nadded to your\nword.."},
        {"TUTORIAL_QUARREL_MISS_02", "Pressing Clear\nwill clear the\nwhole word.."},
    };
    table.set(std::string(kPressText) + "PlayPal_GameReady_Prompt",
              german ? "Dr\xC3\xBC" "cke auf Spielen!, wenn du bereit bist." : "Press Play! whenever you're ready.");
    if (german) {
        table.set("Option_B_Quit", "\xE2\x85\xA1 Beenden");  // the German game has no text for it
        return;
    }
    for (const auto& t : kPressTexts) table.set(kPressText + std::string(t.key), t.english);
}

}  // namespace app
