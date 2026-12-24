#include "render/Viewport.h"

#include <algorithm>

namespace XBJam {

namespace {
int gViewWidth = kLogicalWidth;
constexpr int kViewStep = 8;  // for the quarter-size passes, and a margin of whole pixels
float gSafeInset = 0.0f;  // in logical pixels, from the side of the view
}

int ComputeViewWidth(int drawableWidth, int drawableHeight) {
    if (drawableWidth <= 0 || drawableHeight <= 0) return kLogicalWidth;
    const int64_t width = int64_t(drawableWidth) * kLogicalHeight / drawableHeight / kViewStep * kViewStep;
    return int(std::clamp<int64_t>(width, kLogicalWidth, kWidestView));
}

void SetViewWidth(int width) { gViewWidth = width; }
int RetViewWidth() { return gViewWidth; }

void SetSafeInset(int inset, int drawableWidth, int drawableHeight) {
    const ViewportRect box = ComputeLetterbox(drawableWidth, drawableHeight);
    gSafeInset = box.height > 0 && inset > box.x ? float(inset - box.x) * float(kLogicalHeight) / float(box.height) : 0.0f;
}
float RetButtonMargin() { return std::max(RetViewMargin() - gSafeInset, 0.0f); }

ViewportRect ComputeLetterbox(int drawableWidth, int drawableHeight) {
    ViewportRect r;
    if (drawableWidth <= 0 || drawableHeight <= 0) return r;
    const int viewWidth = ComputeViewWidth(drawableWidth, drawableHeight);
    // Compare aspect ratios with integers to avoid off-by-one rounding.
    const int64_t beyond = int64_t(drawableWidth) * kLogicalHeight - int64_t(drawableHeight) * viewWidth;
    if (beyond >= 0 && beyond < int64_t(drawableHeight) * kViewStep) {
        // Less than a step wider: stretched by that part, rather than a sliver of black at the sides.
        r.width = drawableWidth;
        r.height = drawableHeight;
    } else if (beyond > 0) {
        // wider than the view: pillarbox
        r.height = drawableHeight;
        r.width = int((int64_t(drawableHeight) * viewWidth + kLogicalHeight / 2) / kLogicalHeight);
    } else {
        // taller than (or exactly) the view: letterbox
        r.width = drawableWidth;
        r.height = int((int64_t(drawableWidth) * kLogicalHeight + viewWidth / 2) / viewWidth);
    }
    r.x = (drawableWidth - r.width) / 2;
    r.y = (drawableHeight - r.height) / 2;
    return r;
}

Vec2 DrawableToLogical(const ViewportRect& box, int drawableHeight, Vec2 p) {
    if (box.width <= 0 || box.height <= 0) return {};
    // box.y is measured from the bottom; convert the top-left-origin point.
    float top = float(drawableHeight - (box.y + box.height));
    const float scale = float(kLogicalHeight) / float(box.height);
    const float scaleX = float(ComputeViewWidth(box.width, box.height)) / float(box.width);
    return {(p.x - float(box.x) - 0.5f * float(box.width)) * scaleX + 0.5f * float(kLogicalWidth),
            (p.y - top) * scale};
}

Mat4 Projection2D() {
    // The 2D layer is y-up with screen y negated (see RenderObject.h):
    // x 0..1280 -> -1..1, y 0..-720 -> 1..-1, z -1..1.
    const float margin = RetViewMargin();
    return Mat4::OrthoOffCenterLH(-margin, float(kLogicalWidth) + margin, -float(kLogicalHeight), 0.0f, -1.0f, 1.0f);
}

} // namespace XBJam
