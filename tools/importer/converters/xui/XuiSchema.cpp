// XUI class/property schema. See XuiSchema.h for where it comes from.
// Generated from the registration tables by tools/xui (quarrel-game) and
// checked in; the comment on each class is its property table address.
#include "XuiSchema.h"

namespace squabble::importer::xui {
namespace {

const PropDef kXuiElement[] = {
    {"Id", PropType::String, false, nullptr, 0},
    {"Width", PropType::Float, false, nullptr, 0},
    {"Height", PropType::Float, false, nullptr, 0},
    {"Position", PropType::Vector, false, nullptr, 0},
    {"Scale", PropType::Vector, false, nullptr, 0},
    {"Rotation", PropType::Quaternion, false, nullptr, 0},
    {"Opacity", PropType::Float, false, nullptr, 0},
    {"Anchor", PropType::Uint, false, nullptr, 0},
    {"Pivot", PropType::Vector, false, nullptr, 0},
    {"Show", PropType::Bool, false, nullptr, 0},
    {"BlendMode", PropType::Uint, false, nullptr, 0},
    {"DisableTimelineRecursion", PropType::Bool, false, nullptr, 0},
    {"DesignTime", PropType::Bool, false, nullptr, 0},
    {"ColorWriteFlags", PropType::Uint, false, nullptr, 0},
    {"ClipChildren", PropType::Bool, false, nullptr, 0},
    {"EnableEffects", PropType::Bool, false, nullptr, 0},
    {"DisableFocusRecursion", PropType::Bool, false, nullptr, 0},
};

const PropDef kXuiText[] = {
    {"Text", PropType::String, false, nullptr, 0},
    {"TextColor", PropType::Color, false, nullptr, 0},
    {"DropShadowColor", PropType::Color, false, nullptr, 0},
    {"PointSize", PropType::Float, false, nullptr, 0},
    {"Font", PropType::String, false, nullptr, 0},
    {"TextStyle", PropType::Uint, false, nullptr, 0},
    {"LineSpacingAdjust", PropType::Int, false, nullptr, 0},
};

const PropDef kXuiButton[] = {
    {"PressKey", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiNavButton[] = {
    {"PressPath", PropType::String, false, nullptr, 0},
    {"StayVisible", PropType::Bool, false, nullptr, 0},
    {"SrcTransIndex", PropType::Uint, false, nullptr, 0},
    {"DestTransIndex", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiCheckbox[] = {
    {"PressKey", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiRadioButton[] = {
    {"PressKey", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiTextPresenter[] = {
    {"TextColor", PropType::Color, false, nullptr, 0},
    {"DropShadowColor", PropType::Color, false, nullptr, 0},
    {"PointSize", PropType::Float, false, nullptr, 0},
    {"Font", PropType::String, false, nullptr, 0},
    {"TextStyle", PropType::Uint, false, nullptr, 0},
    {"LineSpacingAdjust", PropType::Int, false, nullptr, 0},
    {"DataAssociation", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiSound[] = {
    {"State", PropType::Uint, false, nullptr, 0},
    {"Loop", PropType::Bool, false, nullptr, 0},
    {"Finish", PropType::Bool, false, nullptr, 0},
    {"Volume", PropType::Float, false, nullptr, 0},
};

const PropDef kXuiScrollEnd[] = {
    {"Direction", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiScrollBar[] = {
    {"Direction", PropType::Uint, false, nullptr, 0},
    {"MinThumbSize", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiList[] = {
    {"Wrap", PropType::Bool, false, nullptr, 0},
};

const PropDef kXuiComboBox[] = {
    {"ComboBoxStyle", PropType::Uint, false, nullptr, 0},
    {"MaxVisibleVertItems", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiProgressBar[] = {
    {"RangeMin", PropType::Int, false, nullptr, 0},
    {"RangeMax", PropType::Int, false, nullptr, 0},
    {"Value", PropType::Int, false, nullptr, 0},
};

const PropDef kXuiSlider[] = {
    {"RangeMin", PropType::Int, false, nullptr, 0},
    {"RangeMax", PropType::Int, false, nullptr, 0},
    {"Value", PropType::Int, false, nullptr, 0},
    {"Step", PropType::Int, false, nullptr, 0},
    {"Vertical", PropType::Bool, false, nullptr, 0},
    {"AccelInc", PropType::Int, false, nullptr, 0},
    {"AccelTime", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiEdit[] = {
    {"TextLimit", PropType::Uint, false, nullptr, 0},
    {"AllowedChars", PropType::String, false, nullptr, 0},
    {"PasswordChar", PropType::String, false, nullptr, 0},
    {"ReadOnly", PropType::Bool, false, nullptr, 0},
    {"Multiline", PropType::Bool, false, nullptr, 0},
    {"SmoothScroll", PropType::Bool, false, nullptr, 0},
};

const PropDef kXuiImagePresenter[] = {
    {"SizeMode", PropType::Uint, false, nullptr, 0},
    {"DataAssociation", PropType::Uint, false, nullptr, 0},
    {"BrushFlags", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiImage[] = {
    {"SizeMode", PropType::Uint, false, nullptr, 0},
    {"ImagePath", PropType::String, false, nullptr, 0},
    {"BrushFlags", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiNineGrid[] = {
    {"TextureFileName", PropType::String, false, nullptr, 0},
    {"LeftOffset", PropType::Uint, false, nullptr, 0},
    {"TopOffset", PropType::Uint, false, nullptr, 0},
    {"RightOffset", PropType::Uint, false, nullptr, 0},
    {"BottomOffset", PropType::Uint, false, nullptr, 0},
    {"NoCenter", PropType::Bool, false, nullptr, 0},
};

const PropDef kXuiTextureEffect[] = {
    {"TextureFileName", PropType::String, false, nullptr, 0},
    {"Translation", PropType::Vector, false, nullptr, 0},
    {"Scale", PropType::Vector, false, nullptr, 0},
    {"Rotation", PropType::Float, false, nullptr, 0},
    {"ColorFactor", PropType::Quaternion, false, nullptr, 0},
    {"SrcBlendFactor", PropType::Uint, false, nullptr, 0},
    {"DstBlendFactor", PropType::Uint, false, nullptr, 0},
    {"WrapX", PropType::Uint, false, nullptr, 0},
    {"WrapY", PropType::Uint, false, nullptr, 0},
    {"BrushFlags", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiGrayscaleEffect[] = {
    {"GrayAmount", PropType::Float, false, nullptr, 0},
};

const PropDef kXuiRecolorEffect[] = {
    {"ColorFactor", PropType::Quaternion, false, nullptr, 0},
};

const PropDef kXuiBrightPassEffect[] = {
    {"Threshold", PropType::Float, false, nullptr, 0},
};

const PropDef kXuiHBlurEffect[] = {
    {"Brightness", PropType::Float, false, nullptr, 0},
    {"BlurAmount", PropType::Float, false, nullptr, 0},
};

const PropDef kXuiVBlurEffect[] = {
    {"Brightness", PropType::Float, false, nullptr, 0},
    {"BlurAmount", PropType::Float, false, nullptr, 0},
};

const PropDef kXuiControl[] = {
    {"ClassOverride", PropType::String, false, nullptr, 0},
    {"Visual", PropType::String, false, nullptr, 0},
    {"Enabled", PropType::Bool, false, nullptr, 0},
    {"UnfocusedInput", PropType::Bool, false, nullptr, 0},
    {"NavLeft", PropType::String, false, nullptr, 0},
    {"NavRight", PropType::String, false, nullptr, 0},
    {"NavUp", PropType::String, false, nullptr, 0},
    {"NavDown", PropType::String, false, nullptr, 0},
    {"NavTabForward", PropType::String, false, nullptr, 0},
    {"NavTabBackward", PropType::String, false, nullptr, 0},
    {"Text", PropType::String, false, nullptr, 0},
    {"PointSize", PropType::Float, false, nullptr, 0},
    {"ImagePath", PropType::String, false, nullptr, 0},
};

const PropDef kXuiListItem[] = {
    {"Layout", PropType::Uint, false, nullptr, 0},
    {"Checkable", PropType::Bool, false, nullptr, 0},
    {"SelectedSize", PropType::Vector, false, nullptr, 0},
    {"KeepSizeUnfocused", PropType::Bool, false, nullptr, 0},
    {"InterItemSpacing", PropType::Vector, false, nullptr, 0},
    {"SmoothScroll", PropType::Bool, false, nullptr, 0},
    {"SmoothScrollBaseSpeed", PropType::Float, false, nullptr, 0},
    {"SmoothScrollMaxSpeed", PropType::Float, false, nullptr, 0},
    {"SmoothScrollAcceleration", PropType::Float, false, nullptr, 0},
};

const PropDef kXuiEffect[] = {
    {"Id", PropType::String, false, nullptr, 0},
};

const PropDef kXuiHVBlurEffect[] = {
    {"Brightness", PropType::Float, false, nullptr, 0},
    {"BlurAmount", PropType::Float, false, nullptr, 0},
};

const PropDef kXuiFigure_Stroke[] = {
    {"StrokeWidth", PropType::Float, false, nullptr, 0},
    {"StrokeColor", PropType::Color, false, nullptr, 0},
};

const PropDef kXuiFigure_Fill_Gradient[] = {
    {"Radial", PropType::Bool, false, nullptr, 0},
    {"NumStops", PropType::Int, false, nullptr, 0},
    {"StopColor", PropType::Color, true, nullptr, 0},
    {"StopPos", PropType::Float, true, nullptr, 0},
};

const PropDef kXuiFigure_Fill[] = {
    {"FillType", PropType::Uint, false, nullptr, 0},
    {"FillColor", PropType::Color, false, nullptr, 0},
    {"TextureFileName", PropType::String, false, nullptr, 0},
    {"Gradient", PropType::Object, false, kXuiFigure_Fill_Gradient, 4},
    {"Translation", PropType::Vector, false, nullptr, 0},
    {"Scale", PropType::Vector, false, nullptr, 0},
    {"Rotation", PropType::Float, false, nullptr, 0},
    {"WrapX", PropType::Uint, false, nullptr, 0},
    {"WrapY", PropType::Uint, false, nullptr, 0},
    {"BrushFlags", PropType::Uint, false, nullptr, 0},
    {"TransformVersion", PropType::Uint, false, nullptr, 0},
};

const PropDef kXuiFigure[] = {
    {"Stroke", PropType::Object, false, kXuiFigure_Stroke, 2},
    {"Fill", PropType::Object, false, kXuiFigure_Fill, 11},
    {"Closed", PropType::Bool, false, nullptr, 0},
    {"Points", PropType::Custom, false, nullptr, 0},
};

const PropDef kXuiScene[] = {
    {"DefaultFocus", PropType::String, false, nullptr, 0},
    {"TransFrom", PropType::String, false, nullptr, 0},
    {"TransTo", PropType::String, false, nullptr, 0},
    {"TransBackFrom", PropType::String, false, nullptr, 0},
    {"TransBackTo", PropType::String, false, nullptr, 0},
    {"InterruptTransitions", PropType::Uint, false, nullptr, 0},
    {"IgnorePresses", PropType::Bool, false, nullptr, 0},
};

const PropDef kXuiCommonList[] = {
    {"ItemsText", PropType::String, false, nullptr, 0},
    {"ItemsImage", PropType::String, false, nullptr, 0},
    {"ItemsNavPath", PropType::String, false, nullptr, 0},
};

const PropDef kXuiVideo[] = {
    {"File", PropType::String, false, nullptr, 0},
    {"SizeMode", PropType::Uint, false, nullptr, 0},
    {"Pause", PropType::Bool, false, nullptr, 0},
    {"Loop", PropType::Bool, false, nullptr, 0},
    {"Volume", PropType::Float, false, nullptr, 0},
};

const ClassDef kClasses[] = {
    {"XuiElement", nullptr, kXuiElement, 17},  // table 0x8285fb88
    {"XuiCanvas", "XuiElement", nullptr, 0},  // table -
    {"XuiText", "XuiElement", kXuiText, 7},  // table 0x82806dc8
    {"XuiLabel", "XuiControl", nullptr, 0},  // table -
    {"XuiVisual", "XuiElement", nullptr, 0},  // table -
    {"XuiButton", "XuiControl", kXuiButton, 1},  // table 0x8285eb8c
    {"XuiNavButton", "XuiButton", kXuiNavButton, 4},  // table 0x82807068
    {"XuiBackButton", "XuiButton", nullptr, 0},  // table -
    {"XuiCheckbox", "XuiControl", kXuiCheckbox, 1},  // table 0x8285ebc0
    {"XuiRadioButton", "XuiControl", kXuiRadioButton, 1},  // table 0x8285ebf4
    {"XuiRadioGroup", "XuiControl", nullptr, 0},  // table -
    {"XuiTextPresenter", "XuiElement", kXuiTextPresenter, 7},  // table 0x8285f450
    {"XuiGroup", "XuiElement", nullptr, 0},  // table -
    {"XuiSound", "XuiElement", kXuiSound, 4},  // table 0x8285f5a8
    {"XuiScrollEnd", "XuiControl", kXuiScrollEnd, 1},  // table 0x8285f15c
    {"XuiScrollBar", "XuiControl", kXuiScrollBar, 2},  // table 0x8285f1c0
    {"XuiList", "XuiControl", kXuiList, 1},  // table 0x8285f824
    {"XuiComboBox", "XuiControl", kXuiComboBox, 2},  // table 0x828068b8
    {"XuiComboBoxList", "XuiList", nullptr, 0},  // table -
    {"XuiProgressBar", "XuiControl", kXuiProgressBar, 3},  // table 0x828071b8
    {"XuiSlider", "XuiControl", kXuiSlider, 7},  // table 0x82807248
    {"XuiEdit", "XuiControl", kXuiEdit, 6},  // table 0x8285f868
    {"XuiCaret", "XuiControl", nullptr, 0},  // table -
    {"XuiImagePresenter", "XuiElement", kXuiImagePresenter, 3},  // table 0x8285ec30
    {"XuiImage", "XuiElement", kXuiImage, 3},  // table 0x8285f990
    {"XuiNineGrid", "XuiElement", kXuiNineGrid, 6},  // table 0x82807398
    {"XuiTextureEffect", "XuiEffect", kXuiTextureEffect, 10},  // table 0x82806be8
    {"XuiGrayscaleEffect", "XuiEffect", kXuiGrayscaleEffect, 1},  // table 0x8285ecc4
    {"XuiRecolorEffect", "XuiEffect", kXuiRecolorEffect, 1},  // table 0x8285f360
    {"XuiBrightPassEffect", "XuiEffect", kXuiBrightPassEffect, 1},  // table 0x8285f3ac
    {"XuiEdgeEffect", "XuiEffect", nullptr, 0},  // table -
    {"XuiHBlurEffect", "XuiEffect", kXuiHBlurEffect, 2},  // table 0x8285ed60
    {"XuiVBlurEffect", "XuiEffect", kXuiVBlurEffect, 2},  // table 0x8285edc8
    {"XuiControl", "XuiElement", kXuiControl, 13},  // table 0x828074b8
    {"XuiTransition", "XuiElement", nullptr, 0},  // table -
    {"XuiListItem", "XuiCheckbox", kXuiListItem, 9},  // table 0x8285f670
    {"XuiEffect", "XuiElement", kXuiEffect, 1},  // table 0x8285fb50
    {"XuiHVBlurEffect", "XuiEffect", kXuiHVBlurEffect, 2},  // table 0x8285ecf8
    {"XuiFigure", "XuiElement", kXuiFigure, 4},  // table 0x82806b28
    {"XuiScene", "XuiControl", kXuiScene, 7},  // table 0x82806f18
    {"XuiCommonList", "XuiList", kXuiCommonList, 3},  // table 0x82807128
    {"XuiVideo", "XuiElement", kXuiVideo, 5},  // table 0x8283e2c0
};

}  // namespace

const ClassDef* FindClass(std::string_view name) {
    for (const ClassDef& c : kClasses)
        if (name == c.name) return &c;
    return nullptr;
}

std::string_view TypeName(PropType type) {
    switch (type) {
        case PropType::Bool: return "bool";
        case PropType::Int: return "int";
        case PropType::Uint: return "uint";
        case PropType::Float: return "float";
        case PropType::String: return "string";
        case PropType::Color: return "color";
        case PropType::Vector: return "vector";
        case PropType::Quaternion: return "quaternion";
        case PropType::Object: return "object";
        case PropType::Custom: return "custom";
    }
    return "?";
}

}  // namespace squabble::importer::xui
