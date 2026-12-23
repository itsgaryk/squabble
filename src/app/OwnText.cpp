#include "app/OwnText.h"

namespace app {

// The accented letters are written as UTF-8 bytes: compilers differ on \u in plain strings.
void AddOwnText(engine::data::StringTable& table, bool german) {
    static constexpr struct {
        const char *key, *english, *german;
    } kTexts[] = {
        {"Squabble_Name", "Name: %s", "Name: %s"},
        {"Squabble_Name_Title", "YOUR NAME", "DEIN NAME"},
        {"Squabble_Name_Space", "Space", "Leer"},
        {"Squabble_Name_Delete", "Delete", "L\xC3\xB6" "schen"},
        {"Squabble_Name_Done", "Done", "Fertig"},
        {"Squabble_Name_FooterDelete", "<X> Delete", "<X> L\xC3\xB6" "schen"},
        {"Squabble_Name_FooterSpace", "<Y> Space", "<Y> Leer"},
        // The four keys after the letters on the name screen.
        {"Squabble_Name_Keys", "'-.!", "\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F"},
        {"Squabble_Name_PlayPal", "What should I call you?", "Wie soll ich dich nennen?"},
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
}

}  // namespace app
