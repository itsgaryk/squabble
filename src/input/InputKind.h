#pragma once
// KEEP(corner-buttons): what the player used last. The match shows the pad's prompts to a pad, and
// buttons to press to a mouse, a keyboard or a finger.
namespace XBJam {

enum class EInputKind {
    Pad,
    Computer,  // mouse or keyboard
    Touch,
};

EInputKind RetInputKind();
void SetInputKind(EInputKind kind);

}  // namespace XBJam
