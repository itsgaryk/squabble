#pragma once
// Logical screen and letterboxing.
//
// Quarrel renders everything for a fixed 1280x720 screen (the 2D layer uses
// pixel coordinates in that space). KEEP(wide-screen): on a wider screen, such
// as a phone's, the view is wider by the same margin on both sides, up to
// kWidestView: 2D x runs from -margin to 1280 + margin. All projection/viewport
// maths that depends on the output size lives here.
#include "render/RenderMath.h"

namespace XBJam {

constexpr int kLogicalWidth = 1280;
constexpr int kLogicalHeight = 720;
constexpr float kLogicalAspect = float(kLogicalWidth) / float(kLogicalHeight);

constexpr int kWidestView = 1728;  // 2.4 to 1, a little more than phones have
constexpr float kWidestMargin = 0.5f * float(kWidestView - kLogicalWidth);  // for sheets that cover any view

// The width of the view, 720 high, for a drawable of this size.
int ComputeViewWidth(int drawableWidth, int drawableHeight);
// The width in use, and how far it goes beyond 0 and 1280. The render manager sets it as it draws.
void SetViewWidth(int width);
int RetViewWidth();
inline float RetViewMargin() { return 0.5f * float(RetViewWidth() - kLogicalWidth); }
// How far beyond 0 and 1280 buttons go: the margin, less what a phone's camera or round corners take
// on either side (in drawable pixels). Never inside the original's screen.
void SetSafeInset(int inset, int drawableWidth, int drawableHeight);
float RetButtonMargin();

struct ViewportRect {
    int x = 0, y = 0, width = 0, height = 0; // in drawable pixels, origin bottom-left (GL)
    constexpr bool operator==(const ViewportRect&) const = default;
};

// Largest rectangle of the view's shape centred in a drawable of the given size (letter- or pillar-boxed).
ViewportRect ComputeLetterbox(int drawableWidth, int drawableHeight);

// Maps a point in drawable pixels (origin top-left, as reported by the OS)
// to logical coordinates. Points outside the box map outside the view.
Vec2 DrawableToLogical(const ViewportRect& box, int drawableHeight, Vec2 p);

// Projection for the 2D layer. Objects are positioned in logical pixels with
// the origin top-left and y down; internally the 2D world is y-up (y negated),
// as in XBJam, so this maps x 0..1280 (and the margins) and y 0..-720 to the screen.
Mat4 Projection2D();

// Aspect ratio used by 3D cameras.
inline float CameraAspect() { return float(RetViewWidth()) / float(kLogicalHeight); }

} // namespace XBJam
