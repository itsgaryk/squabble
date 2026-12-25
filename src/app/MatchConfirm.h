#pragma once
// KEEP(confirm-box): End Turn and Concede ask first. The match and its clock go on behind the question
// (ui/ConfirmBox.h).
#include "app/MatchInput.h"
#include "ui/HudModel.h"

namespace app::match {

// Opens the box.
void AskFirst(ui::EConfirm what);
// What the box is asking. It closes by itself when the turn or the time for a word is over.
ui::EConfirm RetConfirm();
// Reads the answer, which goes into SInput::confirmed. Nothing else gets the input while the box is open.
void UpdateConfirm(SInput& in);

}  // namespace app::match
