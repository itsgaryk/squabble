#pragma once
// Squabble addition: pointer input for mouse, touch screens (iOS, Android) and
// the web. The console game had none; the UI lane can use these events to make
// the XUI scenes clickable and tappable.
//
// Raw downs, moves and ups (from SDL mouse or finger events) become a queue of
// SPointerEvent with gestures on top:
//   Tap        down and up within kTapMaxTime, moving less than kDragThreshold
//   DragBegin  the pointer moved kDragThreshold away from where it went down
//   Drag       every later move of that pointer (dx/dy since the last event)
//   DragEnd    the pointer was released after a drag
// Coordinates are normalised to the window: 0..1 from the top-left corner.
#include <cstdint>
#include <deque>
#include <mutex>
#include <vector>

namespace XBJam {

enum class EPointerSource : std::uint8_t { Mouse, Touch };

enum class EPointerEventType : std::uint8_t { Down, Move, Up, Tap, DragBegin, Drag, DragEnd, Cancel };

struct SPointerEvent {
    EPointerEventType type = EPointerEventType::Down;
    EPointerSource source = EPointerSource::Mouse;
    std::uint64_t id = 0;   // finger id, or 0 for the mouse
    float x = 0.0f, y = 0.0f;
    float dx = 0.0f, dy = 0.0f;           // since the previous event of this pointer
    float startX = 0.0f, startY = 0.0f;   // where the pointer went down
    double time = 0.0;                    // seconds
};

struct SPointerState {
    std::uint64_t id = 0;
    EPointerSource source = EPointerSource::Mouse;
    float x = 0.0f, y = 0.0f;
    float startX = 0.0f, startY = 0.0f;
    double downTime = 0.0;
    bool dragging = false;
};

constexpr float kDragThreshold = 0.02f; // fraction of the window
constexpr double kTapMaxTime = 0.35;    // seconds

class CPointerInput {
public:
    void Down(EPointerSource source, std::uint64_t id, float x, float y, double time);
    void Move(EPointerSource source, std::uint64_t id, float x, float y, double time);
    void Up(EPointerSource source, std::uint64_t id, float x, float y, double time);
    // Drops every pointer (focus lost, touch cancelled) and emits Cancel.
    void CancelAll(double time);

    // Hover position of the mouse (moves without a button held).
    void Hover(float x, float y);
    bool RetHover(float& x, float& y) const;

    // Takes the queued events, oldest first.
    std::vector<SPointerEvent> TakeEvents();
    bool PopEvent(SPointerEvent& out);
    std::vector<SPointerState> RetActivePointers() const;

    // Queue bound so an unread queue cannot grow without limit.
    static constexpr std::size_t kMaxQueued = 256;

    // The instance the SDL input devices feed.
    static CPointerInput& Get();

private:
    SPointerState* Find(EPointerSource source, std::uint64_t id);
    void Push(const SPointerEvent& e);

    mutable std::mutex mMutex;
    std::vector<SPointerState> mPointers;
    std::deque<SPointerEvent> mEvents;
    bool mHasHover = false;
    float mHoverX = 0.0f, mHoverY = 0.0f;
};

} // namespace XBJam
