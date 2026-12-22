#pragma once
// The match review of the GameReview state (0x8219e100), on ui::CMatchReview.
namespace app::match {

struct SInput;

// One frame of the review; true once the players have seen it and pressed to go on.
bool UpdateMatchReview(const SInput& in, float dt);
void CloseMatchReview();

}  // namespace app::match
