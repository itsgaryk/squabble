#include "input/PointerInput.h"

#include <algorithm>
#include <cmath>

namespace XBJam {

CPointerInput& CPointerInput::Get() {
    static CPointerInput instance;
    return instance;
}

SPointerState* CPointerInput::Find(EPointerSource source, std::uint64_t id) {
    for (SPointerState& p : mPointers)
        if (p.source == source && p.id == id) return &p;
    return nullptr;
}

void CPointerInput::Push(const SPointerEvent& e) {
    if (mEvents.size() >= kMaxQueued) mEvents.pop_front();
    mEvents.push_back(e);
}

void CPointerInput::Down(EPointerSource source, std::uint64_t id, float x, float y, double time) {
    std::lock_guard lock(mMutex);
    SPointerState* p = Find(source, id);
    if (!p) {
        mPointers.push_back({});
        p = &mPointers.back();
    }
    *p = SPointerState{id, source, x, y, x, y, time, false};
    Push({EPointerEventType::Down, source, id, x, y, 0.0f, 0.0f, x, y, time});
}

void CPointerInput::Move(EPointerSource source, std::uint64_t id, float x, float y, double time) {
    std::lock_guard lock(mMutex);
    SPointerState* p = Find(source, id);
    if (!p) return;
    const float dx = x - p->x, dy = y - p->y;
    if (dx == 0.0f && dy == 0.0f) return;
    p->x = x;
    p->y = y;
    Push({EPointerEventType::Move, source, id, x, y, dx, dy, p->startX, p->startY, time});
    if (!p->dragging) {
        if (std::hypot(x - p->startX, y - p->startY) < kDragThreshold) return;
        p->dragging = true;
        Push({EPointerEventType::DragBegin, source, id, x, y, x - p->startX, y - p->startY, p->startX, p->startY, time});
        return;
    }
    Push({EPointerEventType::Drag, source, id, x, y, dx, dy, p->startX, p->startY, time});
}

void CPointerInput::Up(EPointerSource source, std::uint64_t id, float x, float y, double time) {
    std::lock_guard lock(mMutex);
    SPointerState* p = Find(source, id);
    if (!p) return;
    const SPointerState s = *p;
    mPointers.erase(mPointers.begin() + (p - mPointers.data()));
    const float dx = x - s.x, dy = y - s.y;
    Push({EPointerEventType::Up, source, id, x, y, dx, dy, s.startX, s.startY, time});
    if (s.dragging) {
        Push({EPointerEventType::DragEnd, source, id, x, y, dx, dy, s.startX, s.startY, time});
    } else if (time - s.downTime <= kTapMaxTime && std::hypot(x - s.startX, y - s.startY) < kDragThreshold) {
        Push({EPointerEventType::Tap, source, id, x, y, 0.0f, 0.0f, s.startX, s.startY, time});
    }
}

void CPointerInput::CancelAll(double time) {
    std::lock_guard lock(mMutex);
    for (const SPointerState& s : mPointers)
        Push({EPointerEventType::Cancel, s.source, s.id, s.x, s.y, 0.0f, 0.0f, s.startX, s.startY, time});
    mPointers.clear();
}

void CPointerInput::Hover(float x, float y) {
    std::lock_guard lock(mMutex);
    mHasHover = true;
    mHoverX = x;
    mHoverY = y;
}

bool CPointerInput::RetHover(float& x, float& y) const {
    std::lock_guard lock(mMutex);
    x = mHoverX;
    y = mHoverY;
    return mHasHover;
}

std::vector<SPointerEvent> CPointerInput::TakeEvents() {
    std::lock_guard lock(mMutex);
    std::vector<SPointerEvent> out(mEvents.begin(), mEvents.end());
    mEvents.clear();
    return out;
}

bool CPointerInput::PopEvent(SPointerEvent& out) {
    std::lock_guard lock(mMutex);
    if (mEvents.empty()) return false;
    out = mEvents.front();
    mEvents.pop_front();
    return true;
}

std::vector<SPointerState> CPointerInput::RetActivePointers() const {
    std::lock_guard lock(mMutex);
    return mPointers;
}

} // namespace XBJam
