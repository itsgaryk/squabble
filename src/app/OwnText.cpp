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
    };
    for (const auto& t : kTexts) table.set(t.key, german ? t.german : t.english);
}

}  // namespace app
