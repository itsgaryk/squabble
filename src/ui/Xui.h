#pragma once
// The XUI subset the game uses, on the scene JSON the importer writes from
// GameProject.xzp (tools/importer/converters/xui, format "squabble.xui";
// quarrel-game docs/formats/xui.md).
//
// The retail scenes are shells: an XuiCanvas holding one XuiScene whose
// ClassOverride names the C++ handler class (CMainMenuScene, ...) and whose
// DefaultFocus names a control that does not exist. Everything visible is
// drawn by the handler classes (Scene.h, Button.h). This runtime still covers
// what XUI did with the data: element tree and properties, named frames and
// timelines, focus navigation between controls (Nav* properties) and drawing
// of text and image elements, so the scenes load the same way and edited or
// new XUI data behaves.
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "engine/data/Json.h"
#include "ui/XuiTypes.h"

namespace XBJam {
class CBitmapFont;
class CRenderManager;
class CRenderObject;
class CRenderTree;
}  // namespace XBJam

namespace ui::xui {

using Value = engine::json::Value;

// XUI timeline frame rate. Keyframe and named-frame times are frame numbers.
constexpr float kFramesPerSecond = 60.0f;

struct SNamedFrame {
    enum ECommand { Play, Stop, Goto, GotoAndPlay, GotoAndStop };
    std::string name;
    int time = 0;
    ECommand command = Play;
    std::string target;  // frame name for the goto commands
};

struct SKeyframe {
    enum EInterpolation { Linear, None, Ease };
    int time = 0;
    EInterpolation interpolation = Linear;
    int easeIn = 0, easeOut = 0, easeScale = 0;  // -100..100
    std::vector<Value> values;                   // one per STimeline::props
};

struct STimeline {
    std::string element;             // child id
    std::vector<std::string> props;  // property paths ("Position", "Fill.FillColor")
    std::vector<SKeyframe> keys;
};

// Interpolates two property values of the same type: numbers, vectors
// (arrays of numbers) and colours ("#AARRGGBB") blend, anything else steps.
Value Interpolate(const Value& a, const Value& b, float t);
// Maps linear progress t through the keyframe's interpolation.
float EaseProgress(const SKeyframe& from, float t);

// Colour "#AARRGGBB" -> 0xAARRGGBB (0xffffffff when malformed).
unsigned ParseColour(const std::string& s);

class CXuiElement {
public:
    // Builds an element tree from a squabble.xui element object.
    static std::unique_ptr<CXuiElement> FromJson(const Value& element, std::string* error = nullptr);

    const std::string& RetClass() const { return msClass; }
    const std::string& RetId() const { return msId; }
    CXuiElement* RetParent() const { return mpcParent; }
    const std::vector<std::unique_ptr<CXuiElement>>& RetChildren() const { return mChildren; }

    // Property access: the animated value when a timeline set one, else the
    // value from the file, else null.
    const Value& RetProp(std::string_view name) const;
    void SetProp(std::string_view name, Value v);
    float RetFloat(std::string_view name, float fallback = 0.0f) const;
    bool RetBool(std::string_view name, bool fallback = false) const;
    std::string RetString(std::string_view name) const;
    // Vector property component (x = 0, y = 1, z = 2).
    float RetVector(std::string_view name, int component, float fallback = 0.0f) const;

    // XUI class test through the base chain the game data uses.
    bool IsA(std::string_view xuiClass) const;
    bool IsControl() const;  // XuiControl or derived: focusable
    bool RetIsVisible() const { return RetBool("Show", true); }

    CXuiElement* FindChild(std::string_view id, bool recursive = true);
    // The XuiScene element of a scene file (the root itself or its first
    // XuiScene descendant).
    CXuiElement* FindScene();

    // ---- named frames and timelines (XuiElementPlayTimeline) -------------
    const std::vector<SNamedFrame>& RetNamedFrames() const { return mNamedFrames; }
    const std::vector<STimeline>& RetTimelines() const { return mTimelines; }
    const SNamedFrame* FindNamedFrame(std::string_view name) const;
    // Plays from a named frame until a stop command (or the last keyframe).
    // False if the frame does not exist.
    bool PlayNamedFrame(std::string_view name);
    // Plays frames [start, end]; end < 0 = to the last keyframe or stop.
    void Play(int startFrame, int endFrame = -1);
    void Stop() { mbPlaying = false; }
    bool RetIsPlaying() const { return mbPlaying; }
    int RetCurrentFrame() const { return miFrame; }
    // Applies the timelines at the current frame to the child elements.
    void ApplyFrame(int frame);
    // Advances this element's timeline and every child's.
    void Update(float dt);

    // ---- focus ------------------------------------------------------------
    // The control reached from this one with a direction key (Nav*
    // properties, ids of sibling controls). Null when there is none.
    CXuiElement* Navigate(std::uint16_t vk);

private:
    int RetLastKeyTime() const;
    void ApplyTimeline(const STimeline& tl, int frame);
    void HandleFrameCommands(int fromFrame, int toFrame);

    std::string msClass, msId;
    CXuiElement* mpcParent = nullptr;
    Value mProps = Value::MakeObject();     // from the file
    Value mAnimated = Value::MakeObject();  // set by timelines and SetProp
    std::vector<std::unique_ptr<CXuiElement>> mChildren;
    std::vector<SNamedFrame> mNamedFrames;
    std::vector<STimeline> mTimelines;

    bool mbPlaying = false;
    int miFrame = 0;
    int miEndFrame = -1;
    float mfFrameTime = 0.0f;
};

// A loaded scene file.
struct SXuiSceneFile {
    std::unique_ptr<CXuiElement> root;   // usually an XuiCanvas
    CXuiElement* scene = nullptr;        // the XuiScene element
    std::string source;                  // original file name, e.g. "MainMenuScene.xur"

    // XuiScene / XuiControl properties the scene manager reads.
    std::string RetClassOverride() const;
    std::string RetDefaultFocus() const;
};

// Parses a squabble.xui document. False with *error on bad data.
bool LoadSceneFile(std::string_view jsonText, SXuiSceneFile* out, std::string* error = nullptr);

// Draws the text and image elements of a tree through the render manager.
// Retail scenes have none; this keeps edited scene data visible.
class CXuiView {
public:
    CXuiView(XBJam::CRenderManager* manager, XBJam::CRenderTree* parent, XBJam::CBitmapFont* font);
    ~CXuiView();
    CXuiView(const CXuiView&) = delete;
    CXuiView& operator=(const CXuiView&) = delete;

    void Build(CXuiElement* root);
    // Copies position, scale, opacity, visibility and text to the objects.
    void Sync();
    XBJam::CRenderTree* RetTree() const { return mpcTree; }
    size_t RetNumObjects() const { return mObjects.size(); }

private:
    struct SObject {
        CXuiElement* element;
        XBJam::CRenderObject* object;
        bool text;
    };
    void BuildElement(CXuiElement* e);

    XBJam::CRenderManager* mpcManager;
    XBJam::CRenderTree* mpcTree = nullptr;
    XBJam::CBitmapFont* mpcFont;
    std::vector<SObject> mObjects;
};

}  // namespace ui::xui
