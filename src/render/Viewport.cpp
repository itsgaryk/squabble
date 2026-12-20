#include "render/Viewport.h"

namespace XBJam {

ViewportRect ComputeLetterbox(int drawableWidth, int drawableHeight) {
    ViewportRect r;
    if (drawableWidth <= 0 || drawableHeight <= 0) return r;
    // Compare aspect ratios with integers to avoid off-by-one rounding.
    if (int64_t(drawableWidth) * kLogicalHeight > int64_t(drawableHeight) * kLogicalWidth) {
        // wider than 16:9: pillarbox
        r.height = drawableHeight;
        r.width = int((int64_t(drawableHeight) * kLogicalWidth + kLogicalHeight / 2) / kLogicalHeight);
    } else {
        // taller than (or exactly) 16:9: letterbox
        r.width = drawableWidth;
        r.height = int((int64_t(drawableWidth) * kLogicalHeight + kLogicalWidth / 2) / kLogicalWidth);
    }
    r.x = (drawableWidth - r.width) / 2;
    r.y = (drawableHeight - r.height) / 2;
    return r;
}

Vec2 DrawableToLogical(const ViewportRect& box, int drawableHeight, Vec2 p) {
    if (box.width <= 0 || box.height <= 0) return {};
    // box.y is measured from the bottom; convert the top-left-origin point.
    float top = float(drawableHeight - (box.y + box.height));
    return {(p.x - float(box.x)) * float(kLogicalWidth) / float(box.width),
            (p.y - top) * float(kLogicalHeight) / float(box.height)};
}

Mat4 Projection2D() {
    // The 2D layer is y-up with screen y negated (see RenderObject.h):
    // x 0..1280 -> -1..1, y 0..-720 -> 1..-1, z -1..1.
    return Mat4::OrthoOffCenterLH(0.0f, float(kLogicalWidth), -float(kLogicalHeight), 0.0f, -1.0f, 1.0f);
}

} // namespace XBJam
