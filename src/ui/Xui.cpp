#include "ui/Xui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/RenderObject.h"
#include "render/Sprite.h"
#include "render/Texture.h"

namespace ui::xui {

namespace {

const Value& Null() {
    static const Value v;
    return v;
}

// Base class of each XUI class the data or the skin uses (registered by
// XuiRegisterClass from 0x824eb0e8..0x824ee718; quarrel-game
// tools/xui/xui_schema.json). Classes not listed (the game's own C* classes
// as ClassOverride) count as XuiControl.
const std::unordered_map<std::string_view, std::string_view>& BaseClasses() {
    static const std::unordered_map<std::string_view, std::string_view> m = {
        {"XuiControl", "XuiElement"},      {"XuiScene", "XuiControl"},
        {"XuiTabScene", "XuiScene"},       {"XuiButton", "XuiControl"},
        {"XuiNavButton", "XuiButton"},     {"XuiCheckbox", "XuiButton"},
        {"XuiRadioButton", "XuiCheckbox"}, {"XuiListItem", "XuiCheckbox"},
        {"XuiList", "XuiControl"},         {"XuiCommonList", "XuiList"},
        {"XuiLabel", "XuiControl"},        {"XuiEdit", "XuiControl"},
        {"XuiSlider", "XuiControl"},       {"XuiProgressBar", "XuiControl"},
        {"XuiImagePresenter", "XuiElement"}, {"XuiTextPresenter", "XuiElement"},
        {"XuiText", "XuiElement"},         {"XuiImage", "XuiElement"},
        {"XuiFigure", "XuiElement"},       {"XuiGroup", "XuiElement"},
        {"XuiCanvas", "XuiElement"},       {"XuiVisual", "XuiElement"},
        {"XuiSound", "XuiElement"},        {"XuiVideo", "XuiElement"},
    };
    return m;
}

SNamedFrame::ECommand ParseCommand(const Value& v) {
    if (v.isNumber()) return static_cast<SNamedFrame::ECommand>(std::clamp(v.asInt(), 0, 4));
    const std::string& s = v.asString();
    if (s == "stop") return SNamedFrame::Stop;
    if (s == "goto") return SNamedFrame::Goto;
    if (s == "gotoAndPlay") return SNamedFrame::GotoAndPlay;
    if (s == "gotoAndStop") return SNamedFrame::GotoAndStop;
    return SNamedFrame::Play;
}

SKeyframe::EInterpolation ParseInterpolation(const Value& v) {
    if (v.isNumber()) return static_cast<SKeyframe::EInterpolation>(std::clamp(v.asInt(), 0, 2));
    const std::string& s = v.asString();
    if (s == "none") return SKeyframe::None;
    if (s == "ease") return SKeyframe::Ease;
    return SKeyframe::Linear;
}

std::string ColourString(unsigned argb) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "#%08X", argb);
    return buf;
}

}  // namespace

unsigned ParseColour(const std::string& s) {
    if (s.size() != 9 || s[0] != '#') return 0xffffffffu;
    unsigned v = 0;
    for (size_t i = 1; i < s.size(); ++i) {
        char c = s[i];
        unsigned d;
        if (c >= '0' && c <= '9') d = static_cast<unsigned>(c - '0');
        else if (c >= 'a' && c <= 'f') d = static_cast<unsigned>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = static_cast<unsigned>(c - 'A' + 10);
        else return 0xffffffffu;
        v = (v << 4) | d;
    }
    return v;
}

Value Interpolate(const Value& a, const Value& b, float t) {
    if (a.isNumber() && b.isNumber())
        return Value::FromFloat(static_cast<float>(a.asNumber() + (b.asNumber() - a.asNumber()) * t));
    if (a.isArray() && b.isArray() && a.size() == b.size()) {
        Value out = Value::MakeArray();
        for (size_t i = 0; i < a.size(); ++i) out.push(Interpolate(a[i], b[i], t));
        return out;
    }
    if (a.isString() && b.isString() && a.asString().size() == 9 && a.asString()[0] == '#' &&
        b.asString()[0] == '#') {
        unsigned ca = ParseColour(a.asString()), cb = ParseColour(b.asString()), out = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            float x = static_cast<float>((ca >> shift) & 0xff), y = static_cast<float>((cb >> shift) & 0xff);
            out |= static_cast<unsigned>(std::lround(x + (y - x) * t)) << shift;
        }
        return Value(ColourString(out));
    }
    return t < 1.0f ? a : b;
}

// XUI's ease keyframes bend the curve with ease-in/ease-out percentages. The
// exact XUI curve is not reconstructed; this is a Hermite curve whose end
// tangents shrink with the percentages (0/0 = linear, 100/100 = smoothstep).
float EaseProgress(const SKeyframe& from, float t) {
    switch (from.interpolation) {
        case SKeyframe::None: return 0.0f;
        case SKeyframe::Linear: return t;
        case SKeyframe::Ease: break;
    }
    const float m0 = 1.0f - std::clamp(from.easeOut, -100, 100) / 100.0f;
    const float m1 = 1.0f - std::clamp(from.easeIn, -100, 100) / 100.0f;
    const float t2 = t * t, t3 = t2 * t;
    return (t3 - 2 * t2 + t) * m0 + (-2 * t3 + 3 * t2) + (t3 - t2) * m1;
}

// ---- CXuiElement -------------------------------------------------------------

std::unique_ptr<CXuiElement> CXuiElement::FromJson(const Value& element, std::string* error) {
    if (!element.isObject() || !element["class"].isString()) {
        if (error) *error = "element without a class";
        return nullptr;
    }
    auto e = std::make_unique<CXuiElement>();
    e->msClass = element["class"].asString();
    e->msId = element["id"].asString();
    if (element["props"].isObject()) e->mProps = element["props"];
    for (const Value& c : element["children"].items()) {
        auto child = FromJson(c, error);
        if (!child) return nullptr;
        child->mpcParent = e.get();
        e->mChildren.push_back(std::move(child));
    }
    for (const Value& f : element["namedFrames"].items()) {
        SNamedFrame nf;
        nf.name = f["name"].asString();
        nf.time = f["time"].asInt();
        nf.command = ParseCommand(f["command"]);
        nf.target = f["target"].asString();
        e->mNamedFrames.push_back(std::move(nf));
    }
    for (const Value& t : element["timelines"].items()) {
        STimeline tl;
        tl.element = t["element"].asString();
        for (const Value& p : t["props"].items()) tl.props.push_back(p["path"].asString());
        for (const Value& k : t["keyframes"].items()) {
            SKeyframe kf;
            kf.time = k["time"].asInt();
            kf.interpolation = ParseInterpolation(k["interpolation"]);
            kf.easeIn = k["easeIn"].asInt();
            kf.easeOut = k["easeOut"].asInt();
            kf.easeScale = k["easeScale"].asInt();
            kf.values = k["values"].items();
            if (kf.values.size() != tl.props.size()) {
                if (error) *error = "keyframe value count does not match the timeline properties";
                return nullptr;
            }
            tl.keys.push_back(std::move(kf));
        }
        std::stable_sort(tl.keys.begin(), tl.keys.end(),
                         [](const SKeyframe& a, const SKeyframe& b) { return a.time < b.time; });
        e->mTimelines.push_back(std::move(tl));
    }
    return e;
}

const Value& CXuiElement::RetProp(std::string_view name) const {
    if (const Value* v = mAnimated.find(name)) return *v;
    if (const Value* v = mProps.find(name)) return *v;
    return Null();
}

void CXuiElement::SetProp(std::string_view name, Value v) { mAnimated.set(std::string(name), std::move(v)); }

float CXuiElement::RetFloat(std::string_view name, float fallback) const {
    const Value& v = RetProp(name);
    return v.isNumber() ? v.asFloat() : fallback;
}

bool CXuiElement::RetBool(std::string_view name, bool fallback) const {
    const Value& v = RetProp(name);
    return v.isBool() ? v.asBool() : fallback;
}

std::string CXuiElement::RetString(std::string_view name) const { return RetProp(name).asString(); }

float CXuiElement::RetVector(std::string_view name, int component, float fallback) const {
    const Value& v = RetProp(name);
    return v.isArray() && static_cast<size_t>(component) < v.size() ? v[component].asFloat(fallback) : fallback;
}

bool CXuiElement::IsA(std::string_view xuiClass) const {
    std::string_view c = msClass;
    const auto& bases = BaseClasses();
    for (int guard = 0; guard < 16; ++guard) {
        if (c == xuiClass) return true;
        auto it = bases.find(c);
        if (it == bases.end()) {
            if (c.rfind("Xui", 0) == 0) return xuiClass == "XuiElement";
            c = "XuiControl";  // game class registered on an XUI control
            continue;
        }
        c = it->second;
    }
    return false;
}

bool CXuiElement::IsControl() const { return IsA("XuiControl"); }

CXuiElement* CXuiElement::FindChild(std::string_view id, bool recursive) {
    for (auto& c : mChildren)
        if (c->msId == id) return c.get();
    if (recursive)
        for (auto& c : mChildren)
            if (CXuiElement* found = c->FindChild(id, true)) return found;
    return nullptr;
}

CXuiElement* CXuiElement::FindScene() {
    if (IsA("XuiScene")) return this;
    for (auto& c : mChildren)
        if (CXuiElement* s = c->FindScene()) return s;
    return nullptr;
}

const SNamedFrame* CXuiElement::FindNamedFrame(std::string_view name) const {
    for (const SNamedFrame& f : mNamedFrames)
        if (f.name == name) return &f;
    return nullptr;
}

int CXuiElement::RetLastKeyTime() const {
    int last = 0;
    for (const STimeline& tl : mTimelines)
        if (!tl.keys.empty()) last = std::max(last, tl.keys.back().time);
    for (const SNamedFrame& f : mNamedFrames) last = std::max(last, f.time);
    return last;
}

bool CXuiElement::PlayNamedFrame(std::string_view name) {
    const SNamedFrame* f = FindNamedFrame(name);
    if (!f) return false;
    Play(f->time, -1);
    return true;
}

void CXuiElement::Play(int startFrame, int endFrame) {
    miFrame = startFrame;
    miEndFrame = endFrame;
    mfFrameTime = 0.0f;
    mbPlaying = true;
    ApplyFrame(miFrame);
}

void CXuiElement::ApplyTimeline(const STimeline& tl, int frame) {
    if (tl.keys.empty()) return;
    CXuiElement* target = FindChild(tl.element, false);
    if (!target) return;
    size_t k = 0;
    while (k + 1 < tl.keys.size() && tl.keys[k + 1].time <= frame) ++k;
    const SKeyframe& a = tl.keys[k];
    const SKeyframe* b = k + 1 < tl.keys.size() && frame > a.time ? &tl.keys[k + 1] : nullptr;
    for (size_t p = 0; p < tl.props.size(); ++p) {
        if (a.values[p].isNull()) continue;  // object / custom values are not animated
        if (!b || frame < a.time) {
            target->SetProp(tl.props[p], a.values[p]);
            continue;
        }
        float t = static_cast<float>(frame - a.time) / static_cast<float>(b->time - a.time);
        target->SetProp(tl.props[p], Interpolate(a.values[p], b->values[p], EaseProgress(a, t)));
    }
}

void CXuiElement::ApplyFrame(int frame) {
    for (const STimeline& tl : mTimelines) ApplyTimeline(tl, frame);
}

void CXuiElement::HandleFrameCommands(int fromFrame, int toFrame) {
    for (int f = fromFrame; f <= toFrame && mbPlaying; ++f) {
        for (const SNamedFrame& nf : mNamedFrames) {
            if (nf.time != f) continue;
            const SNamedFrame* target = nf.target.empty() ? nullptr : FindNamedFrame(nf.target);
            switch (nf.command) {
                case SNamedFrame::Play: break;
                case SNamedFrame::Stop:
                    miFrame = f;
                    mbPlaying = false;
                    return;
                case SNamedFrame::Goto:
                case SNamedFrame::GotoAndPlay:
                    if (target) {
                        miFrame = target->time;
                        return;
                    }
                    break;
                case SNamedFrame::GotoAndStop:
                    if (target) miFrame = target->time;
                    mbPlaying = false;
                    return;
            }
        }
        miFrame = f;
    }
}

void CXuiElement::Update(float dt) {
    if (mbPlaying) {
        mfFrameTime += dt * kFramesPerSecond;
        const int steps = static_cast<int>(mfFrameTime);
        mfFrameTime -= static_cast<float>(steps);
        if (steps > 0) {
            const int last = miEndFrame >= 0 ? miEndFrame : RetLastKeyTime();
            const int from = miFrame + 1;
            const int to = std::min(miFrame + steps, last);
            HandleFrameCommands(from, to);
            if (mbPlaying && miFrame >= last) {
                miFrame = last;
                mbPlaying = false;
            }
            ApplyFrame(miFrame);
        }
    }
    for (auto& c : mChildren) c->Update(dt);
}

CXuiElement* CXuiElement::Navigate(std::uint16_t vk) {
    const char* prop = nullptr;
    switch (vk) {
        case VK_PAD_DPAD_UP: case VK_PAD_LTHUMB_UP: prop = "NavUp"; break;
        case VK_PAD_DPAD_DOWN: case VK_PAD_LTHUMB_DOWN: prop = "NavDown"; break;
        case VK_PAD_DPAD_LEFT: case VK_PAD_LTHUMB_LEFT: prop = "NavLeft"; break;
        case VK_PAD_DPAD_RIGHT: case VK_PAD_LTHUMB_RIGHT: prop = "NavRight"; break;
        default: return nullptr;
    }
    const std::string target = RetString(prop);
    if (target.empty() || !mpcParent) return nullptr;
    CXuiElement* e = mpcParent->FindChild(target, true);
    if (!e || !e->IsControl() || !e->RetIsVisible() || !e->RetBool("Enabled", true)) return nullptr;
    return e;
}

// ---- scene files -------------------------------------------------------------

std::string SXuiSceneFile::RetClassOverride() const { return scene ? scene->RetString("ClassOverride") : ""; }
std::string SXuiSceneFile::RetDefaultFocus() const { return scene ? scene->RetString("DefaultFocus") : ""; }

bool LoadSceneFile(std::string_view jsonText, SXuiSceneFile* out, std::string* error) {
    engine::json::ParseResult parsed = engine::json::Parse(jsonText);
    if (!parsed.ok) {
        if (error) *error = parsed.error;
        return false;
    }
    if (parsed.value["format"].asString() != "squabble.xui") {
        if (error) *error = "not a squabble.xui document";
        return false;
    }
    out->root = CXuiElement::FromJson(parsed.value["root"], error);
    if (!out->root) return false;
    out->scene = out->root->FindScene();
    out->source = parsed.value["source"].asString();
    return true;
}

// ---- CXuiView ----------------------------------------------------------------

CXuiView::CXuiView(XBJam::CRenderManager* manager, XBJam::CRenderTree* parent, XBJam::CBitmapFont* font)
    : mpcManager(manager), mpcFont(font) {
    if (mpcManager) mpcTree = mpcManager->CreateRenderTree(parent);
}

CXuiView::~CXuiView() {
    if (!mpcManager) return;
    for (SObject& o : mObjects) {
        if (o.text) mpcManager->DestroyBitmapText(static_cast<XBJam::CBitmapText*>(o.object));
        else mpcManager->DestroySprite(static_cast<XBJam::CSprite*>(o.object));
    }
    if (mpcTree) mpcManager->DestroyRenderTree(mpcTree);
}

void CXuiView::Build(CXuiElement* root) {
    if (root) BuildElement(root);
    Sync();
}

void CXuiView::BuildElement(CXuiElement* e) {
    if (mpcManager) {
        if (e->IsA("XuiText") || (e->IsControl() && !e->IsA("XuiScene") && !e->RetString("Text").empty())) {
            XBJam::CBitmapText* t = mpcManager->CreateBitmapText(mpcTree, mpcFont, e->RetString("Text"));
            mObjects.push_back({e, t, true});
        } else if (e->IsA("XuiImage") && !e->RetString("ImagePath").empty()) {
            XBJam::CTexture* tex = mpcManager->TextureManager().LoadTexture(e->RetString("ImagePath"));
            mObjects.push_back({e, mpcManager->CreateSprite(mpcTree, tex), false});
        }
    }
    for (auto& c : e->RetChildren()) BuildElement(c.get());
}

void CXuiView::Sync() {
    for (SObject& o : mObjects) {
        float x = 0, y = 0, opacity = 1;
        bool visible = true;
        for (CXuiElement* e = o.element; e; e = e->RetParent()) {
            x += e->RetVector("Position", 0);
            y += e->RetVector("Position", 1);
            opacity *= e->RetFloat("Opacity", 1.0f);
            visible = visible && e->RetIsVisible();
        }
        o.object->SetPosition(XBJam::Vec2{x, y});
        o.object->SetScale(XBJam::Vec2{o.element->RetVector("Scale", 0, 1.0f), o.element->RetVector("Scale", 1, 1.0f)});
        o.object->SetOpacity(opacity);
        o.object->SetVisible(visible);
        if (o.text) {
            auto* t = static_cast<XBJam::CBitmapText*>(o.object);
            const std::string s = o.element->RetString("Text");
            if (XBJam::DecodeUtf8(s) != t->RetText()) t->SetText(s);
        }
    }
}

}  // namespace ui::xui
