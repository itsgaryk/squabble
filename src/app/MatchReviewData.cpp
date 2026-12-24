// The words of the match review: 0x8219d4d0's two pages from the match's statistics.
#include <algorithm>
#include <cctype>
#include <memory>
#include <string>

#include "app/GameGlobals.h"
#include "app/MatchReviewScreen.h"
#include "app/MatchState.h"
#include "effects/Context.h"
#include "effects/Effects2DMore.h"
#include "input/InputKind.h"
#include "ui/MatchReview.h"

namespace app::match {
namespace {

using game::EReviewStat;

constexpr float kAutoplayHold = 2.0f;

struct SScreen {
    std::unique_ptr<ui::CMatchReview> review;
    effects::CSparkleField* sparkles = nullptr;
    float held = 0.0f;
};
SScreen& S() {
    static SScreen screen;
    return screen;
}

std::string Text(const char* key) { return CGameGlobals::RetGameText().get(key); }

// "%s Points" and the like.
std::string Counted(const char* key, int value) {
    std::string out = Text(key);
    const size_t at = out.find("%s");
    if (at != std::string::npos) out.replace(at, 2, std::to_string(value));
    return out;
}
std::string Points(int value) { return Counted(value == 1 ? "GameReview_Point" : "GameReview_Points", value); }

std::string TwoDigits(int value) { return (value < 10 ? "0" : "") + std::to_string(value); }

std::string Grouped(int value) {  // 0x8219ec78
    std::string out = std::to_string(value);
    for (int i = static_cast<int>(out.size()) - 3; i > 0; i -= 3) out.insert(static_cast<size_t>(i), ",");
    return out;
}

// 0x8219d2f8: the rank of an average word score.
std::string ScoreRank(int score) {
    const int rank = std::clamp(score, 1, 13);
    return Text(("GameStatistic_WordScore_Rank_" + TwoDigits(rank)).c_str());
}

ui::SReview BuildReview(game::CGame& g) {
    SHost& h = H();
    const game::CPlayerData& data = g.RetMap().RetPlayerData();
    auto stat = [&](EReviewStat s, int owner) { return data.RetGameReviewStat(s, owner); };
    const int challenge = g.RetChallengeLevelId();
    // The fourth column: the match time, or what a tutorial or challenge counts.
    const char* fourth = h.setup.tutorial ? "GameReview_Attacks"
                         : challenge < 0  ? "GameReview_GameTime"
                         : challenge < 3  ? "GameReview_Rampage"
                         : challenge < 6  ? "GameReview_Fightback"
                         : challenge < 9  ? "GameReview_Colossus"
                                          : "GameReview_Prisoners";
    ui::SReview r;
    r.headings = {Text("GameReview_Heading_Match"), Text("GameReview_Heading_Score")};
    r.toggles = {Text("GameOption_ToggleReviewValues_Score"), Text("GameOption_ToggleReviewValues_Match")};
    r.labels[0] = {Text("GameReview_BestWord"), Text("GameReview_WordIQ"), Text("GameReview_WordScoreAvg"), Text(fourth)};
    r.labels[1] = {Text("GameReview_Quarrels"), Text("GameReview_BodyCount"), Text("GameReview_AnagramsSolved"),
                   Text("GameReview_MatchSpoils")};
    r.continuePrompt = Text("GameOption_Continue");
    r.winner = Text("GameReview_Winner");
    r.showPlaces = challenge < 0;

    std::vector<int> owners = g.RetPlayerOrder();
    std::stable_sort(owners.begin(), owners.end(), [&](int a, int b) {
        return stat(EReviewStat::PlayersBeaten, a) > stat(EReviewStat::PlayersBeaten, b);
    });
    for (int owner : owners) {
        ui::SReviewRow row;
        row.owner = owner;
        row.place = std::clamp(stat(EReviewStat::Place, owner), 0, 3);
        row.name = CMatchHost::RetPlayerName(owner);
        std::string best = data.RetBestWord(owner);
        for (char& c : best) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        const int iq = data.RetWordIQ(owner);
        // Against one person at the machine, a computer player's Word IQ is blurred by up to ten.
        const int shown = IsLocal(owner) ? iq : iq + CGameGlobals::RetRandom().RetRandInt(20) - 10;
        const int average = stat(EReviewStat::AverageWordScore, owner);
        row.cells[0][0] = {best, Points(stat(EReviewStat::BestWordScore, owner))};
        row.cells[0][1] = {std::to_string(shown), Text(game::CPlayerData::RetWordIQRankText(iq).c_str())};
        row.cells[0][2] = {Points(average), ScoreRank(average)};
        const int seconds = stat(EReviewStat::MatchTime, owner);
        std::string last = "-";
        if (!h.setup.tutorial && challenge < 0) {
            const int minutes = seconds / 60;
            last = TwoDigits(minutes) + ":" + TwoDigits(seconds % 60);
        } else if (IsLocal(owner)) {
            last = std::to_string(g.RetChallengeCount());
        }
        row.cells[0][3] = {last, std::string()};
        const game::SGameReview& review = data.RetReview(owner);
        row.cells[1][0] = {Counted("GameReview_Won", review.iQuarrelsWonAll),
                           Counted("GameReview_Lost", review.iQuarrelsLost)};
        row.cells[1][1] = {std::to_string(stat(EReviewStat::TroopsKilled, owner)), std::to_string(review.iTroopsLost)};
        row.cells[1][2] = {std::to_string(stat(EReviewStat::AnagramsSolved, owner)), std::string()};
        row.cells[1][3] = {Grouped((data.RetPowerups(owner) * 50 + data.RetSpoilsOfWar(owner)) * 100), std::string()};
        r.rows.push_back(std::move(row));
    }
    return r;
}

}  // namespace

bool UpdateMatchReview(const SInput& in, float dt) {
    SHost& h = H();
    SScreen& s = S();
    game::CGame* g = CMatchHost::RetGame();
    if (!g || !CGameGlobals::RetRenderManager()) return true;  // nothing to show it on
    if (!s.review) {
        s.review = std::make_unique<ui::CMatchReview>(
            CGameGlobals::RetRenderManager(), CGameGlobals::RetMenuFont(), CGameGlobals::RetBlackFont(),
            CGameGlobals::RetShoutFont(), &CGameGlobals::RetRandom(), BuildReview(*g));
        s.held = 0.0f;
        if (effects::Installed()) {
            s.sparkles = effects::Spawn<effects::CSparkleField>(0x6e);
            s.review->onSparkle = [](XBJam::CVector2 at) {
                if (S().sparkles) S().sparkles->Emit(XBJam::Vec2{at.x, at.y}, 1.0f, 7);
            };
        }
    }
    s.review->Update(dt);
    if (!s.review->RetReady()) return false;
    const XBJam::EInputKind kind = XBJam::RetInputKind();
    const bool pad = kind == XBJam::EInputKind::Pad, keys = kind == XBJam::EInputKind::Computer;
    s.review->SetButtons(!pad, keys ? Text("Squabble_Key_Tab") : "", keys ? Text("Squabble_Key_Enter") : "");
    const bool toggled = !pad && in.click && s.review->HitToggle(in.px, in.py);
    if (in.lb || in.rb || in.shuffle || toggled) {
        s.review->TogglePage();
        effects::PlayCue("Statistics");
    }
    if (h.autoplay) s.held += dt;
    if (in.a || in.start || (in.click && !toggled) || s.held > kAutoplayHold) {
        effects::PlayCue("Product_Option_Selected");
        CloseMatchReview();
        return true;
    }
    return false;
}

void CloseMatchReview() {
    SScreen& s = S();
    if (s.sparkles) s.sparkles->Kill();
    s.sparkles = nullptr;
    s.review.reset();
}

}  // namespace app::match
