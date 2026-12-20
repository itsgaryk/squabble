#pragma once
// Logical screen and letterboxing.
//
// Quarrel renders everything for a fixed 1280x720 screen (the 2D layer uses
// pixel coordinates in that space, and the post-process blur constants assume
// it). All projection/viewport maths that depends on the output size lives
// here, so widescreen / other aspect ratios can later be added in one place.
#include "render/RenderMath.h"

namespace XBJam {

constexpr int kLogicalWidth = 1280;
constexpr int kLogicalHeight = 720;
constexpr float kLogicalAspect = float(kLogicalWidth) / float(kLogicalHeight);

struct ViewportRect {
    int x = 0, y = 0, width = 0, height = 0; // in drawable pixels, origin bottom-left (GL)
    constexpr bool operator==(const ViewportRect&) const = default;
};

// Largest 16:9 rectangle centred in a drawable of the given size (letter- or pillar-boxed).
ViewportRect ComputeLetterbox(int drawableWidth, int drawableHeight);

// Maps a point in drawable pixels (origin top-left, as reported by the OS)
// to logical 1280x720 coordinates. Points outside the letterbox map outside 0..1280/0..720.
Vec2 DrawableToLogical(const ViewportRect& box, int drawableHeight, Vec2 p);

// Projection for the 2D layer. Objects are positioned in logical pixels with
// the origin top-left and y down; internally the 2D world is y-up (y negated),
// as in XBJam, so this maps x 0..1280 and y 0..-720 to the screen.
Mat4 Projection2D();

// Aspect ratio used by 3D cameras. Fixed to 16:9 for now.
inline float CameraAspect() { return kLogicalAspect; }

} // namespace XBJam
