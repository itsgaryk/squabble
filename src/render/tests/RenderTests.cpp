// CPU-side tests for the draw engine. They use NullRenderDevice and in-memory
// assets only: no GPU and no original game data.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "render/Json.h"
#include "render/NullRenderDevice.h"
#include "render/FontGlyphs.h"
#include "render/RenderManager.h"

using namespace XBJam;

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond)                                                                 \
    do {                                                                            \
        ++g_checks;                                                                 \
        if (!(cond)) {                                                              \
            ++g_failures;                                                           \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);             \
        }                                                                           \
    } while (0)
#define CHECK_NEAR(a, b) CHECK(std::fabs(double(a) - double(b)) < 1e-3)

namespace {

class MemoryAssets final : public IAssetSource {
public:
    std::map<std::string, std::string> files;
    bool ReadFile(const std::string& path, std::vector<uint8_t>* out) override {
        auto it = files.find(path);
        if (it == files.end()) return false;
        out->assign(it->second.begin(), it->second.end());
        return true;
    }
};

// "Decodes" any file into a WxH image, W and H read from the text "WxH".
class FakeDecoder final : public IImageDecoder {
public:
    bool Decode(const std::vector<uint8_t>& file, DecodedImage* out) override {
        std::string s(file.begin(), file.end());
        if (std::sscanf(s.c_str(), "%dx%d", &out->width, &out->height) != 2) return false;
        out->rgba.assign(size_t(out->width) * out->height * 4, 255);
        return true;
    }
};

const char* kAtlas = R"({
  "format": "squabble-atlas-1",
  "pages": [{"file": "Test_0.png", "width": 256, "height": 256},
            {"file": "Test_1.png", "width": 256, "height": 256}],
  "entries": [
    {"id": 0, "name": "TEST_A", "page": 0, "x": 0, "y": 0, "width": 16, "height": 32, "uv": [0, 0, 0.0625, 0.125]},
    {"id": 1, "name": "TEST_B", "page": 0, "x": 16, "y": 0, "width": 8, "height": 32, "uv": [0.0625, 0, 0.09375, 0.125]},
    {"id": 2, "page": 1, "x": 0, "y": 0, "width": 32, "height": 32, "uv": [0, 0, 0.125, 0.125]}
  ]
})";

struct Fixture {
    NullRenderDevice device;
    MemoryAssets assets;
    FakeDecoder decoder;
    Fixture() {
        assets.files["Textures/Test.atlas.json"] = kAtlas;
        assets.files["Textures/Test_0.png"] = "256x256";
        assets.files["Textures/Test_1.png"] = "256x256";
        assets.files["Particles/Smoke.png"] = "64x32";
    }
};

void TestViewport() {
    CHECK((ComputeLetterbox(1280, 720) == ViewportRect{0, 0, 1280, 720}));
    CHECK((ComputeLetterbox(1920, 1080) == ViewportRect{0, 0, 1920, 1080}));
    CHECK((ComputeLetterbox(1920, 1200) == ViewportRect{0, 60, 1920, 1080}));   // letterbox
    CHECK((ComputeLetterbox(2560, 1080) == ViewportRect{0, 0, 2560, 1080}));    // a wide view: no bars
    CHECK((ComputeLetterbox(3840, 1080) == ViewportRect{624, 0, 2592, 1080}));  // pillarbox beyond the widest
    CHECK((ComputeLetterbox(0, 0) == ViewportRect{}));
    ViewportRect box = ComputeLetterbox(1920, 1200);
    Vec2 p = DrawableToLogical(box, 1200, {960, 600});
    CHECK_NEAR(p.x, 640);
    CHECK_NEAR(p.y, 360);
    p = DrawableToLogical(box, 1200, {0, 60});
    CHECK_NEAR(p.x, 0);
    CHECK_NEAR(p.y, 0);
}

// KEEP(wide-screen): a phone's screen is filled; the original's shape and taller ones have the original's view.
void TestWideView() {
    CHECK(ComputeViewWidth(1280, 720) == 1280);
    CHECK(ComputeViewWidth(1024, 768) == 1280);
    CHECK(ComputeViewWidth(1366, 768) == 1280);
    CHECK(ComputeViewWidth(2400, 1080) == 1600);
    CHECK(ComputeViewWidth(5000, 1080) == kWidestView);
    CHECK(ComputeViewWidth(0, 0) == 1280);
    const ViewportRect box = ComputeLetterbox(2400, 1080);
    CHECK((box == ViewportRect{0, 0, 2400, 1080}));
    CHECK_NEAR(DrawableToLogical(box, 1080, {0, 540}).x, -160);
    CHECK_NEAR(DrawableToLogical(box, 1080, {2400, 540}).x, 1440);
    CHECK_NEAR(DrawableToLogical(box, 1080, {1200, 540}).x, 640);
    CHECK_NEAR(DrawableToLogical(ComputeLetterbox(2532, 1170), 1170, {2532, 0}).x, 1416);  // 1558 wide, drawn as 1552

    SetViewWidth(1600);
    CHECK_NEAR(RetViewMargin(), 160);
    CHECK_NEAR((Projection2D() * Vec4(-160, 0, 0, 1)).x, -1);
    CHECK_NEAR((Projection2D() * Vec4(1440, 0, 0, 1)).x, 1);
    CHECK_NEAR((Projection2D() * Vec4(640, 0, 0, 1)).x, 0);
    CHECK_NEAR(RetButtonMargin(), 160);
    SetSafeInset(90, 2400, 1080);  // a camera: 60 logical pixels
    CHECK_NEAR(RetButtonMargin(), 100);
    SetSafeInset(600, 2400, 1080);
    CHECK_NEAR(RetButtonMargin(), 0);
    SetSafeInset(100, 5000, 1080);  // it only takes from the bar beside the picture
    CHECK_NEAR(RetButtonMargin(), 160);
    SetSafeInset(0, 2400, 1080);
    SetViewWidth(kLogicalWidth);
    CHECK_NEAR(RetViewMargin(), 0);
}

void TestMath() {
    Mat4 view = Mat4::LookAtLH({0, 0, -10}, {0, 0, 0}, {0, 1, 0});
    Vec3 v = view.TransformPoint({0, 0, 0});
    CHECK_NEAR(v.z, 10); // target is in front: +z in left-handed view space
    v = view.TransformPoint({1, 0, 0});
    CHECK_NEAR(v.x, 1);  // +x stays to the right
    Mat4 proj = Mat4::PerspectiveFovLH(kPi / 2, 1.0f, 1.0f, 100.0f);
    Vec4 c = proj * Vec4(0, 0, 1, 1);
    CHECK_NEAR(c.z / c.w, -1.0f);
    c = proj * Vec4(0, 0, 100, 1);
    CHECK_NEAR(c.z / c.w, 1.0f);
    c = proj * Vec4(1, 1, 1, 1);
    CHECK_NEAR(c.x / c.w, 1.0f); // 90 degree fov: 45 degrees maps to the edge
    Mat4 p2 = Projection2D();
    Vec4 tl = p2 * Vec4(0, 0, 0, 1);       // top-left pixel (y negated internally)
    Vec4 br = p2 * Vec4(1280, -720, 0, 1); // bottom-right pixel
    CHECK_NEAR(tl.x, -1); CHECK_NEAR(tl.y, 1);
    CHECK_NEAR(br.x, 1); CHECK_NEAR(br.y, -1);
    Mat4 r = Mat4::RotationZ(kPi / 2);
    v = r.TransformPoint({1, 0, 0});
    CHECK_NEAR(v.x, 0); CHECK_NEAR(v.y, 1);
    CHECK((Mat4::Translation({1, 2, 3}) * Mat4::Identity()).At(1, 3) == 2.0f);
    CHECK(PackColour({1, 0, 0, 1}) == 0xFF0000FFu);
}

struct Probe : CRenderObject {
    std::vector<int>* log;
    int id;
    Probe(std::vector<int>* l, int i) : log(l), id(i) {}
    void Render(CRenderContext&) override { log->push_back(id); }
};

void TestRenderTreeOrdering() {
    Fixture f;
    CTextureManager tm(f.device, f.assets, f.decoder);
    CSpriteBatch batch(f.device);
    CRenderContext ctx(f.device, tm, batch);
    std::vector<int> log;
    CRenderTree tree;
    Probe a(&log, 1), b(&log, 2), c(&log, 3), d(&log, 4);
    a.SetDepth(10);
    b.SetDepth(50);
    c.SetDepth(10);
    d.SetDepth(-5);
    CHECK(tree.AddRenderObject(&a));
    CHECK(tree.AddRenderObject(&b));
    CHECK(tree.AddRenderObject(&c));
    CHECK(tree.AddRenderObject(&d));
    CHECK(!tree.AddRenderObject(&a)); // "You've already added this object"
    tree.Render(ctx);
    // Larger depth is further back and drawn first; equal depths keep insertion order.
    CHECK((log == std::vector<int>{2, 1, 3, 4}));
    log.clear();
    d.SetDepth(100); // re-sorts lazily
    c.SetVisible(false);
    tree.Render(ctx);
    CHECK((log == std::vector<int>{4, 2, 1}));
    CHECK(tree.RemoveRenderObject(&b));
    CHECK(!tree.RemoveRenderObject(&b));
    CHECK(b.RetParent() == nullptr);
    {
        Probe temp(&log, 9);
        tree.AddRenderObject(&temp);
        CHECK(tree.RetNumRenderObjects() == 4);
    } // destructor unlinks
    CHECK(tree.RetNumRenderObjects() == 3);
    tree.RemoveAllRenderObjects();
    CHECK(tree.RetNumRenderObjects() == 0);
    CHECK(a.RetParent() == nullptr);

    // Nested trees draw their children in place, and hidden trees hide children.
    log.clear();
    CRenderTree child;
    Probe e(&log, 5), g(&log, 6);
    child.AddRenderObject(&e);
    child.SetDepth(20);
    g.SetDepth(30);
    tree.AddRenderObject(&child);
    tree.AddRenderObject(&g);
    tree.Render(ctx);
    CHECK((log == std::vector<int>{6, 5}));
    log.clear();
    child.SetVisible(false);
    tree.Render(ctx);
    CHECK((log == std::vector<int>{6}));
}

void TestTransforms() {
    Fixture f;
    CTextureManager tm(f.device, f.assets, f.decoder);
    CTexture* tex = tm.LoadTexture("Textures/Test.xbjampack");
    CRenderTree root;
    root.SetPosition({100, 50});
    CSprite s;
    s.SetTexture(tex, 0);
    s.SetPosition({10, 20});
    root.AddRenderObject(&s);
    SBatchVertex q[4];
    // Scale 1 draws the image (16x32) at its own size.
    s.BuildQuad(q);
    CHECK_NEAR(q[2].x - q[0].x, 16); CHECK_NEAR(q[0].y - q[2].y, 32);
    // The scale multiplies the image size: 200x100 pixels.
    s.SetScale({200.0f / 16.0f, 100.0f / 32.0f});
    s.BuildQuad(q);
    // Top-left at parent + position (pixels, y down => negated internally).
    CHECK_NEAR(q[0].x, 110); CHECK_NEAR(q[0].y, -70);
    CHECK_NEAR(q[2].x, 310); CHECK_NEAR(q[2].y, -170);
    CHECK_NEAR(q[1].u, 0.0625f); CHECK_NEAR(q[2].v, 0.125f);
    // Centre anchor: the position is the centre.
    s.SetAnchor({0.5f, 0.5f});
    s.BuildQuad(q);
    CHECK_NEAR(q[0].x, 10); CHECK_NEAR(q[0].y, -20);
    CHECK_NEAR(q[2].x, 210); CHECK_NEAR(q[2].y, -120);
    // A quarter turn clockwise on screen about the anchor.
    s.SetRotation(kPi / 2);
    s.BuildQuad(q);
    // Top-left corner (-100,-50 from centre, y down) goes to (+50,-100).
    CHECK_NEAR(q[0].x, 100 + 10 + 50); CHECK_NEAR(q[0].y, -(50 + 20 - 100));
    // Parent moves propagate.
    root.SetPosition({0, 0});
    s.SetRotation(0);
    s.BuildQuad(q);
    CHECK_NEAR(q[0].x, -90); CHECK_NEAR(q[0].y, 30);
    // Opacity multiplies down the tree.
    root.SetOpacity(0.5f);
    s.SetOpacity(0.5f);
    CHECK_NEAR(s.RetWorldColour().w, 0.25f);
}

void TestTexturesAndAtlas() {
    Fixture f;
    CTextureManager tm(f.device, f.assets, f.decoder);
    CHECK(AtlasPathFor("Textures/HUD.xbjampack") == "Textures/HUD.atlas.json");
    CHECK(AtlasPathFor("Particles\\Smoke.png") == "Particles/Smoke.png");
    CTexture* t = tm.LoadTexture("Textures/Test.xbjampack");
    CHECK(t != nullptr);
    if (!t) return;
    CHECK(t->RetNumPages() == 2);
    CHECK(t->RetNumImages() == 3);
    CHECK(t->FindImage("TEST_B") == 1);
    CHECK(t->RetImage(2)->page == 1);
    CHECK(t->RetImage(3) == nullptr);
    CHECK(tm.LoadTexture("Textures/Test.xbjampack") == t); // cached
    CHECK(tm.BindTexture(t, 0) != tm.BindTexture(t, 2));     // different pages
    CHECK(tm.BindTexture(nullptr, 0) == tm.RetWhiteTexture());
    CTexture* png = tm.LoadTexture("Particles/Smoke.png");
    CHECK(png && png->RetImage(0)->width == 64 && png->RetImage(0)->height == 32);
    CHECK(tm.LoadTexture("Textures/Missing.xbjampack") == nullptr);
    CTextureDynamic* dyn = tm.CreateTexture("dyn", 4, 4);
    int pitch = 0;
    uint8_t* px = dyn->LockRectangle(&pitch);
    CHECK(pitch == 16 && px != nullptr);
    dyn->UnlockRectangle(f.device);
    CHECK(f.device.textureUpdates == 1);
    size_t before = f.device.textures.size();
    tm.DestroyDynamicTexture(dyn);
    CHECK(f.device.textures.size() == before - 1);
}

void TestBatching() {
    Fixture f;
    CTextureManager tm(f.device, f.assets, f.decoder);
    CSpriteBatch batch(f.device);
    CRenderContext ctx(f.device, tm, batch);
    CTexture* t = tm.LoadTexture("Textures/Test.xbjampack");
    CRenderTree tree;
    CSprite s1, s2, s3, s4;
    s1.SetTexture(t, 0); s1.SetDepth(4);
    s2.SetTexture(t, 1); s2.SetDepth(3); // same page as s1
    s3.SetTexture(t, 2); s3.SetDepth(2); // page 1
    s4.SetTexture(t, 0); s4.SetDepth(1); // back to page 0: must not merge with s1 (order)
    for (CSprite* s : {&s1, &s2, &s3, &s4}) tree.AddRenderObject(s);
    f.device.BeginFrame(1280, 720);
    batch.Begin(Projection2D());
    tree.Render(ctx);
    batch.End();
    CHECK(batch.RetDrawCalls() == 3);
    CHECK(f.device.draws.size() == 3);
    CHECK(f.device.draws[0].call.count == 12); // s1 + s2
    CHECK(f.device.draws[1].call.count == 6);
    CHECK(f.device.draws[2].call.count == 6);
    CHECK(f.device.draws[0].call.vertexFormat == EVertexFormat::PositionColourTex);
    CHECK(f.device.draws[0].call.blend == EBlendMode::Alpha);
    // A special technique is never merged.
    s2.SetTechnique(ETechnique::PieSlice);
    f.device.BeginFrame(1280, 720);
    batch.Begin(Projection2D());
    tree.Render(ctx);
    batch.End();
    CHECK(batch.RetDrawCalls() == 4);
    CHECK(f.device.draws[1].call.technique == ETechnique::PieSlice);
}

void TestText() {
    Fixture f;
    CTextureManager tm(f.device, f.assets, f.decoder);
    CTexture* t = tm.LoadTexture("Textures/Test.xbjampack");
    // Image 0 = 'A' (16 px wide), image 1 = 'B' (8 px), image 2 = ' ' (32 px).
    std::vector<int> map = CBitmapFont::CharMapFromString("AB ");
    CHECK(map['A'] == 0 && map['B'] == 1 && map[' '] == 2);
    CBitmapFont font(t, map, {2, 4}, 0);
    CHECK(font.RetSize() == 32);
    CHECK(font.RetSpansPages());
    CBitmapText text(&font);
    text.SetText("AB A");
    const auto& g = text.UpdateVerts();
    CHECK(g.size() == 3); // space advances but draws nothing
    CHECK_NEAR(g[0].x0, 0);
    CHECK_NEAR(g[1].x0, 18);          // 16 + spacing 2
    CHECK_NEAR(g[2].x0, 18 + 10 + 34); // B 8+2, space 32+2
    Vec2 size = text.RetTextSize();
    CHECK_NEAR(size.x, 18 + 10 + 34 + 16); // the last glyph's spacing is not counted
    CHECK_NEAR(size.y, 32);
    text.SetText("A\nBB");
    const auto& g2 = text.UpdateVerts();
    CHECK(g2.size() == 3);
    CHECK_NEAR(g2[1].y0, 36); // size 32 + spacing.y 4
    CHECK_NEAR(g2[1].x0, 0);
    CHECK_NEAR(text.RetTextSize().y, 32 + 36);
    text.SetText("A?A"); // no glyph: skipped without advancing
    const auto& gq = text.UpdateVerts();
    CHECK(gq.size() == 2);
    CHECK_NEAR(gq[1].x0, 18);
    text.SetCentred(true);
    text.SetText("BB");
    const auto& g3 = text.UpdateVerts();
    CHECK_NEAR(g3[0].x0, -9); // line width 18 centred
    CBitmapFont bold(t, CBitmapFont::CharMapFromString("BA "), {0, 0}, 0);
    text.SetCentred(false);
    text.SetStyleFonts(nullptr, &bold);
    text.SetText("A<b>A</b>A");
    const auto& g4 = text.UpdateVerts();
    CHECK(g4.size() == 3);
    // Image indices come from the main font's table; the bold font supplies
    // the texture and its own spacing.
    CHECK(g4[0].image == 0 && g4[1].image == 0 && g4[2].image == 0);
    CHECK_NEAR(g4[2].x0, 18 + 16);
    CHECK(DecodeUtf8("\xC3\xA9") == std::u32string(1, char32_t(0xE9)));
}

void TestFontGlyphs() {
    CHECK(kGameTextGlyphs.size() == 182 && kShoutGlyphs.size() == 27);
    const std::vector<int> map = CharMapFromGlyphs(kGameTextGlyphs);
    CHECK(map['!'] == 0 && map['Z'] == 57 && map['a'] == 58 && map['z'] == 83 && map[' '] == 181);
    CHECK(map[0xC4] == 92 && map[0xD6] == 106 && map[0xDC] == 110 && map[0xDF] == 111); // Ä Ö Ü ß
    CHECK(map[0xE4] == 117 && map[0xF6] == 131 && map[0xFC] == 135);                   // ä ö ü
    CHECK(map[0x2160] == 168 && map[0x216C] == 180);
    CHECK(BuiltInGlyphsForPack("Textures/ShoutFont.xbjampack") == kShoutGlyphs);
    CHECK(DefaultSpacingForPack("Textures/GenericFont.xbjampack").y == -44.0f);
    CHECK(FontDescriptionPathFor("Textures\\BlackFont.xbjampack") == "Textures/BlackFont.font.json");
    CHECK(ExpandGameTextTags("Press <A> or <LB>/<RS>, <ID> x<q>") ==
          "Press \xE2\x85\xA0 or \xE2\x85\xA4/\xE2\x85\xA8, \xE2\x85\xA9 xq");
    CHECK(ExpandGameTextTags("3 > 2") == "3 > 2");  // only a text with a tag loses its '>'

    // CRenderManager::LoadBitmapFont: the description when present, the
    // built-in table otherwise.
    Fixture f;
    f.assets.files["Textures/Test.font.json"] =
        R"({"format": "squabble-font-1", "spacing": [3, 1], "lineHeight": 40,
            "glyphs": [{"char": 65, "entry": 1}, {"char": 66, "entry": 0}]})";
    CRenderManager rm(f.device, f.assets, f.decoder);
    CBitmapFont* font = rm.LoadBitmapFont("Textures/Test.xbjampack");
    CHECK(font && font->RetImageForChar('A') == 1 && font->RetImageForChar('B') == 0);
    CHECK(font && font->RetSize() == 40 && font->RetSpacing().x == 3.0f);
    const Vec2 sp{-16, 0};
    font = rm.LoadBitmapFont("Textures/Test.xbjampack", &sp);
    CHECK(font && font->RetSpacing().x == -16.0f);
    f.assets.files.erase("Textures/Test.font.json");
    font = rm.LoadBitmapFont("Textures/Test.xbjampack");
    CHECK(font && font->RetImageForChar('!') == 0 && font->RetImageForChar('a') == 58);
    CHECK(font && font->RetSize() == 32 && font->RetSpacing().x == 2.0f);
    CHECK(rm.LoadBitmapFont("Textures/Missing.xbjampack") == nullptr);
}

void TestCamera() {
    CCamera cam;
    cam.SetPosition({0, 0, -10});
    cam.SetLookAt({0, 0, 0});
    Vec2 s;
    CHECK(cam.WorldToScreen({0, 0, 0}, &s));
    CHECK_NEAR(s.x, 640); CHECK_NEAR(s.y, 360);
    CHECK(cam.WorldToScreen({0, 1, 0}, &s));
    CHECK(s.y < 360); // up is up on screen
    CHECK(cam.WorldToScreen({1, 0, 0}, &s));
    CHECK(s.x > 640);
    CHECK(!cam.WorldToScreen({0, 0, -20}, nullptr)); // behind
    CHECK_NEAR(cam.RetViewDepth({0, 0, 5}), 15);
    cam.MoveTo({0, 10, -10}, {0, 0, 0}, 1.0f);
    CHECK(!cam.RetMoveFinished());
    cam.Update(0.5f);
    CHECK_NEAR(cam.RetPosition().y, 5); // smoothstep midpoint
    cam.Update(0.6f);
    CHECK(cam.RetMoveFinished());
    CHECK_NEAR(cam.RetPosition().y, 10);
}

struct Probe3D : CRenderObject3D {
    std::vector<int>* log;
    int id;
    Probe3D(std::vector<int>* l, int i, Vec3 p) : log(l), id(i) { SetWorldMatrix(Mat4::Translation(p)); }
    void Render(CRenderContext3D&) override { log->push_back(id); }
};

void TestRenderTree3D() {
    Fixture f;
    CTextureManager tm(f.device, f.assets, f.decoder);
    CCamera cam;
    cam.SetPosition({0, 0, -10});
    cam.SetLookAt({0, 0, 0});
    std::vector<int> log;
    Probe3D o1(&log, 1, {0, 0, 5}), o2(&log, 2, {0, 0, -5}), o3(&log, 3, {0, 0, 0});
    Probe3D t1(&log, 11, {0, 0, 5}), t2(&log, 12, {0, 0, -5}), t3(&log, 13, {0, 0, 10});
    for (auto* t : {&t1, &t2, &t3}) t->SetTransparent(true);
    t3.SetLayer(-1); // lower layer first regardless of depth
    CRenderTree3D tree;
    for (CRenderObject3D* o : std::initializer_list<CRenderObject3D*>{&t1, &o1, &t2, &o2, &t3, &o3}) CHECK(tree.AddRenderObject(o));
    CHECK(!tree.AddRenderObject(&o1));
    tree.Sort(cam);
    SScene3D scene;
    CRenderContext3D ctx(f.device, tm, cam, scene);
    tree.Render(ctx);
    // Opaque front to back, then transparent by layer, back to front.
    CHECK((log == std::vector<int>{2, 3, 1, 13, 11, 12}));
    log.clear();
    ctx.mePass = ERenderPass3D::ShadowMap;
    o3.SetCastsShadow(false);
    tree.Render(ctx);
    CHECK((log == std::vector<int>{2, 1})); // only opaque objects throw shadows
    CHECK(tree.RemoveRenderObject(&o2));
    CHECK(tree.RetOpaqueObjects().size() == 2);
}

void TestParticles() {
    CParticleSystem ps;
    SParticle p;
    p.velocity = {10, 0, 0};
    p.life = 1.0f;
    p.colour = {1, 1, 1, 1};
    p.colourEnd = {1, 1, 1, 0};
    p.size = 10;
    p.sizeEnd = 20;
    ps.Emit(p);
    ps.Update(0.5f);
    CHECK(ps.RetNumParticles() == 1);
    CHECK_NEAR(ps.RetParticles()[0].position.x, 5);
    CHECK_NEAR(CParticleSystem::CurrentColour(ps.RetParticles()[0]).w, 0.5f);
    CHECK_NEAR(CParticleSystem::CurrentSize(ps.RetParticles()[0]), 15);
    ps.Update(0.6f);
    CHECK(ps.RetNumParticles() == 0);
}

void TestJson() {
    json::Value v;
    CHECK(json::Parse(R"({"a": [1, 2.5, -3e2], "b": {"c": "x\u00e9\n"}, "d": true, "e": null})", &v));
    CHECK(v["a"].size() == 3);
    CHECK_NEAR(v["a"][2].number(), -300);
    CHECK(v["b"]["c"].string() == "x\xC3\xA9\n");
    CHECK(v["d"].boolean());
    CHECK(v["e"].isNull());
    CHECK(v["missing"]["deeper"].isNull());
    std::string err;
    CHECK(!json::Parse("{\"a\": }", &v, &err));
    CHECK(!err.empty());
    CHECK(!json::Parse("[1, 2] x", &v));
}

void TestGltf() {
    // One triangle: positions (3 x vec3) + indices (3 x u16 + pad), base64 data URI.
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint16_t idx[4] = {0, 1, 2, 0};
    std::string bin(reinterpret_cast<const char*>(pos), sizeof(pos));
    bin.append(reinterpret_cast<const char*>(idx), sizeof(idx));
    static const char* b64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string enc;
    for (size_t i = 0; i < bin.size(); i += 3) {
        uint32_t n = uint32_t(uint8_t(bin[i])) << 16;
        if (i + 1 < bin.size()) n |= uint32_t(uint8_t(bin[i + 1])) << 8;
        if (i + 2 < bin.size()) n |= uint8_t(bin[i + 2]);
        enc += b64[(n >> 18) & 63];
        enc += b64[(n >> 12) & 63];
        enc += i + 1 < bin.size() ? b64[(n >> 6) & 63] : '=';
        enc += i + 2 < bin.size() ? b64[n & 63] : '=';
    }
    std::string gltf = R"({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
      "nodes": [{"mesh": 0, "translation": [10, 0, 0]}],
      "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "indices": 1, "material": 0}]}],
      "materials": [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "baseColorFactor": [1, 0.5, 1, 1]}, "alphaMode": "MASK"}],
      "textures": [{"source": 0}], "images": [{"uri": "Textures/Rock.png"}],
      "buffers": [{"byteLength": 42, "uri": "data:application/octet-stream;base64,)" + enc + R"("}],
      "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": 36}, {"buffer": 0, "byteOffset": 36, "byteLength": 6}],
      "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
                    {"bufferView": 1, "componentType": 5123, "count": 3, "type": "SCALAR"}]})";
    Fixture f;
    f.assets.files["Models/Tri.gltf"] = gltf;
    f.assets.files["Models/Textures/Rock.png"] = "8x8";
    CTextureManager tm(f.device, f.assets, f.decoder);
    CModelDataManager mm(f.device, tm, f.assets);
    CModelData* md = mm.LoadModelData("Models/Tri.xbg");
    CHECK(md != nullptr);
    if (!md) return;
    CHECK(md->mMeshes.size() == 1);
    const SModelMesh& m = md->mMeshes[0];
    CHECK(m.vertices.size() == 3 && m.indices.size() == 3);
    CHECK_NEAR(m.vertices[1].position.x, 11); // node translation baked in
    CHECK_NEAR(m.colour.y, 0.5f);
    CHECK(m.alphaTest);
    CHECK(m.texturePath == "Models/Textures/Rock.png");
    CHECK(m.texture != nullptr);
    CHECK(m.vertexBuffer != 0 && m.indexBuffer != 0);
    CHECK(mm.LoadModelData("Models/Tri.xbg") == md);
    CHECK(mm.LoadModelData("Models/Nope.xbg") == nullptr);
}

void TestRenderManagerFrame() {
    Fixture f;
    SRenderManagerConfig cfg;
    cfg.shadowMapSize = 256;
    CRenderManager rm(f.device, f.assets, f.decoder, cfg);
    CTexture* t = rm.TextureManager().LoadTexture("Textures/Test.xbjampack");
    CRenderTree* ui = rm.CreateRenderTree();
    CHECK(rm.RetScriptRenderTree() == ui);
    CSprite* s = rm.CreateSprite(ui, t, 0);
    s->SetScale({100, 100});
    CBitmapFont* font = rm.CreateBitmapFont(t, CBitmapFont::CharMapFromString("AB "), {0, 0});
    rm.CreateBitmapText(ui, font, "AB");

    // 2D only: no 3D passes, the final target is cleared, 2D drawn, then presented.
    rm.Render(1920, 1200);
    CHECK(f.device.framesEnded == 1);
    CHECK((f.device.backBufferViewport == ViewportRect{0, 60, 1920, 1080}));
    CHECK(rm.RetLastFrame2DDrawCalls() >= 1);
    CHECK(!f.device.draws.empty());
    CHECK(f.device.draws.back().call.technique == ETechnique::DefaultPostCopy);
    CHECK(f.device.draws.back().target == 0);

    // With a 3D tree: shadow, DoF factor and main passes, then the post chain.
    CCamera* cam = rm.CreateCamera();
    CRenderTree3D* world = rm.CreateRenderTree3D(cam);
    auto data = std::make_unique<CModelData>("quad");
    SModelMesh mesh;
    mesh.vertices.resize(3);
    mesh.indices = {0, 1, 2};
    data->mMeshes.push_back(mesh);
    CModelData* md = rm.ModelDataManager().AddModelData(std::move(data));
    rm.CreateModel3D(world, md);
    rm.CreateBillboard3D(world, t, 2)->SetPosition({0, 1, 0});
    const int framesBefore = f.device.framesEnded;
    bool callbackRan = false;
    rm.SetRenderCallback([&] { callbackRan = true; });
    rm.Update(1.0f / 60); // IRenderManager::Update: whole frame at 1280x720 (no window)
    CHECK(f.device.framesEnded == framesBefore + 1);
    CHECK(callbackRan);
    std::vector<ETechnique> seq;
    for (auto& d : f.device.draws) seq.push_back(d.call.technique);
    auto indexOf = [&](ETechnique tq) {
        for (size_t i = 0; i < seq.size(); ++i)
            if (seq[i] == tq) return int(i);
        return -1;
    };
    int shadow = indexOf(ETechnique::DefaultShadowMap);
    int hblur = indexOf(ETechnique::HorizontalDepthVariance);
    int glow = indexOf(ETechnique::DefaultGlowAndBlur);
    int addGlow = indexOf(ETechnique::DefaultPostApplyGlow);
    int main = indexOf(ETechnique::DefaultShadowTexturedLit);
    int billboard = indexOf(ETechnique::DefaultTexturedFog);
    int calc = indexOf(ETechnique::DefaultPostCalcBlurEffect);
    int scaled = indexOf(ETechnique::DefaultPostScaledEffect);
    int post = indexOf(ETechnique::DefaultPostEffect);
    CHECK(shadow >= 0 && hblur > shadow && glow > hblur && main > glow);
    CHECK(scaled > glow && main > scaled); // the glow is scaled down first
    CHECK(addGlow > main && billboard > addGlow); // and added between the opaque and transparent objects
    CHECK(f.device.draws[size_t(addGlow)].call.blend == EBlendMode::Add);
    CHECK(calc > billboard && seq[size_t(calc) + 1] == ETechnique::DefaultPostScaledEffect && post == calc + 2);
    CHECK(f.device.draws[size_t(main)].call.blend == EBlendMode::Opaque);
    CHECK(f.device.draws[size_t(main)].call.alphaRef > 0.99f);
    CHECK(f.device.draws[size_t(billboard)].call.alphaRef < 0.0f);
    CHECK(seq.back() == ETechnique::DefaultPostCopy);
    CHECK(f.device.draws[size_t(main)].call.textures[1] != 0); // shadow map bound to s1
    // 256 pixels: copies of 128, 64 and 32, each made from the one before and laid side by side.
    const TextureHandle copies = f.device.draws[size_t(main)].call.textures[2];
    CHECK(copies != 0 && f.device.textures[copies].width == 192 && f.device.textures[copies].height == 128);
    int smaller = 0, laid = 0;
    for (const auto& d : f.device.draws) {
        if (d.call.technique != ETechnique::VerticalDepthVariance) continue;
        if (d.constants.userVec3.z == 1.0f) ++smaller;
        if (d.constants.userVec3.z == 2.0f) ++laid;
    }
    CHECK(smaller == 3 && laid == 3);
    CHECK(f.device.draws[size_t(main)].constants.zBias == 1.0f);

    // Destroy calls find their objects once, and report unknown ones.
    rm.DestroySprite(s);
    rm.DestroySprite(s); // logs "Failed to find sprite"
    rm.DestroyRenderTree(ui);
    CHECK(rm.RetScriptRenderTree() == nullptr);
}

} // namespace

// The engine core drives render objects through the engine/RenderObject.h
// interfaces (CEntity, CEntity3D).
void TestEngineInterfaces() {
    std::vector<int> log;
    CRenderTree tree;
    Probe a(&log, 1);
    IRenderTree& itree = tree;
    IRenderObject& iobj = a;
    itree.AddRenderObject(&iobj);
    CHECK(tree.RetNumRenderObjects() == 1);
    iobj.SetPosition(CVector2{100, 50});
    iobj.SetScale(2, 3);
    CHECK_NEAR(a.RetPosition().x, 100);
    CHECK_NEAR(a.RetScale().y, 3);
    itree.RemoveRenderObject(&iobj);
    CHECK(tree.RetNumRenderObjects() == 0);

    CRenderTree3D tree3d;
    std::vector<int> log3;
    Probe3D b(&log3, 1, {0, 0, 0});
    IRenderTree3D& itree3d = tree3d;
    itree3d.AddRenderObject(&b, true);
    CHECK(tree3d.RetTransparentObjects().size() == 1 && tree3d.RetOpaqueObjects().empty());
    static_cast<IRenderObject3D&>(b).SetPosition(CVector3{1, 2, 3});
    CHECK_NEAR(b.RetSortPosition().z, 3);
    itree3d.RemoveRenderObject(&b);
    CHECK(tree3d.RetTransparentObjects().empty());
}

int main() {
    TestViewport();
    TestWideView();
    TestMath();
    TestRenderTreeOrdering();
    TestTransforms();
    TestTexturesAndAtlas();
    TestBatching();
    TestText();
    TestFontGlyphs();
    TestCamera();
    TestRenderTree3D();
    TestParticles();
    TestJson();
    TestGltf();
    TestRenderManagerFrame();
    TestEngineInterfaces();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
