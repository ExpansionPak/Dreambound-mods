// online button + online page on the main menu
// button: 4th scn::titlemenunew::Option, layout "Online", hung off unused GourmetN
// borrows cursor item 16 (delete file) while focused, game cursor hidden, own outline
// page: layouts OnlineMenu / OnlineCode / OnlineRoom, shown and moved from here
// popups OnlineWarn (red) / OnlineAsk, over header and footer
// the game keeps 18 text panes a layout, more and it writes past its list
// art by cast, layouts and textures from patch/ and textures/

#include "lobby.h"
#include "wc_mod_api.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>

extern const WcModApi* g_api;
bool NetplayActive();
void MenuLog(const char* fmt, ...);

namespace {

// SUKE01
constexpr uint32_t kNew = 0x801CC8BC;             // operator new(u32)
constexpr uint32_t kNewAlloc = 0x801CC8B8;        // operator new(u32, IAllocator&)
constexpr uint32_t kLayoutContextCt = 0x801B947C; // lyt::LayoutContext(name, layout, alloc)
constexpr uint32_t kLayoutPane = 0x801B8408;      // lyt::Layout::pane(out, this, name)
constexpr uint32_t kPaneSetTrans = 0x801B99AC;    // lyt::PaneAccessor::setTrans(this, vec3)
constexpr uint32_t kTextTitleMenu = 0x8017E34C;   // app::Message::TextTitleMenu(label)
constexpr uint32_t kModePanelCt = 0x80667BDC;
constexpr uint32_t kModePanelDt = 0x8066B0C0;
constexpr uint32_t kModePanelUpdate = 0x8066872C;
constexpr uint32_t kModePanelCursorParent = 0x806690AC; // (out, this, kind)
constexpr uint32_t kOptionCt = 0x80669A3C;              // (this, alloc, pane, kind, syncer)
constexpr uint32_t kOptionUpdate = 0x80669E58;
constexpr uint32_t kOptionFocus = 0x8066A90C;
constexpr uint32_t kOptionUnfocus = 0x8066A918;
constexpr uint32_t kOptionDecide = 0x8066A924;
constexpr uint32_t kOptionCursorParent = 0x8066A764; // (out, this)
constexpr uint32_t kCursorSetPos = 0x80661BE4;       // (this, item, pane)
constexpr uint32_t kCursorFocus = 0x80661D3C;
constexpr uint32_t kCursorSelectItem = 0x80661D48;
constexpr uint32_t kCursorMove = 0x80661F04;
constexpr uint32_t kSceneFocusMode = 0x8066C0CC;
constexpr uint32_t kSceneUnfocusMode = 0x8066C0D4;
constexpr uint32_t kSceneDecideSequence = 0x8066D6F0;
constexpr uint32_t kSceneUpdateMain = 0x8066B550;
constexpr uint32_t kSeStart = 0x80703058; // snd::SERequestor::start(this, id)

constexpr uint32_t kSequenceDt = 0x801AD7C4;
constexpr uint32_t kPaneAccessorDt = 0x8017D074;
constexpr uint32_t kDelete = 0x801CC8C0; // operator delete(void*)
constexpr uint32_t kLayoutDt = 0x801B81F4;
constexpr uint32_t kLayoutCt = 0x801B770C;        // (this, ctx)
constexpr uint32_t kLayoutSetParent = 0x801B8738; // (this, pane)
constexpr uint32_t kLayoutPlay = 0x801B858C;      // (this, name)
constexpr uint32_t kLayoutUpdate = 0x801B86B0;
constexpr uint32_t kLayoutRoot = 0x801B83BC;      // (out, this)
constexpr uint32_t kPaneVisible = 0x801B9A54;     // (this, bool)
constexpr uint32_t kPaneSetScale = 0x801B9988;    // (this, vec2)
constexpr uint32_t kPaneSetText = 0x801B9B04;     // (this, wchar*)
constexpr uint32_t kPanelAppear = 0x806689F4;     // (this, file)
// scn::titlemenunew::FrameIcon, the corner disc, is a lyt::Layout
constexpr uint32_t kFrameIconCt = 0x80664DCC;
constexpr uint32_t kFrameIconHideAll = 0x80664B74; // (layout)
constexpr uint32_t kFrameIconMode = 0x80665034;
// file, mode, sound, theater, option
constexpr uint32_t kFrameIconPicks[] = {0x80664FE4, 0x80665034, 0x806651E4, 0x80665234, 0x80665288};
constexpr uint32_t kSpinFrames = 14;
constexpr float kSpinTurns = 1.0f;
// nw4r::lyt::Pane rotate z, pane at accessor + 16
constexpr uint32_t kPaneRotZ = 64;
constexpr uint32_t kPaneSetAlpha = 0x801B9A98; // (this, u8)
constexpr uint32_t kPanelDisappear = 0x80668A88;
constexpr uint32_t kFrameUpSetText = 0x806675C8;
constexpr uint32_t kFramesBack = 0x806662B4;
// pane of the frames by name, the game hangs its popup on this one
constexpr uint32_t kFramesPane = 0x8066541C; // (out, frames, name)
constexpr uint32_t kFramesInScene = 940;
constexpr uint32_t kPopupPaneName = 0x102C;   // off r13
constexpr uint32_t kWiiButtonHide = 0x801B57D0;
constexpr uint32_t kFileSelectBgm = 0x80670C18;
constexpr uint32_t kSceneCancelSequence = 0x8066DD78;
constexpr uint32_t kPaneHide = 0x801B19D8;
constexpr uint32_t kPaneShow = 0x801B1B80;
constexpr uint32_t kWiiButtonBlink = 0x801B5D04;
// scn::titlemenunew::UnlockMessage, scene owned, scene updates it
constexpr uint32_t kUnlockInScene = 7084;
constexpr uint32_t kUnlockState = 804;
constexpr uint32_t kUnlockButton = 400;
// game strings
constexpr uint32_t kStrClose = 0x808BEDE0 + 4320;
constexpr uint32_t kStrOpen = 0x808BEDE0 + 4336;
constexpr uint32_t kStrWiiButtonN = 0x807D4094;
constexpr uint32_t kStrConfirmText = 0x807D40A0;

constexpr uint32_t kOptionSize = 1088;
constexpr uint32_t kLayoutSize = 400;
constexpr uint32_t kFrameUpInScene = 940 + 400;
constexpr uint32_t kKindOption = 2;
constexpr uint32_t kRows = 4;
constexpr int kInFrames = 9;
// main menu is gone by then
constexpr int kOpenWait = 8;
constexpr uint32_t kOutFrames = 6;
// letter keys in OnlineMenu
constexpr float kKeyX = -228.75f;
constexpr float kKeyStep = 82.0f;
constexpr float kKeyY = -36.5f;
// letter spacing and room of the name panes, in font units
constexpr float kNameSpacing = -3.7f;
constexpr float kNameMax = 372.0f;
// matchmaker's code letters
constexpr char kCodeChars[] = "BCDFGHJKLMNPQRSTVWXZ";
constexpr uint32_t kCodeCount = sizeof(kCodeChars) - 1;
// CommonEB advance, from space to ~
constexpr uint8_t kGlyphWidth[95] = {
    11, 16, 19, 24, 24, 33, 28, 13, 16, 17, 17, 22, 12, 17, 12, 18, 32, 32, 32,
    32, 32, 32, 32, 32, 32, 32, 12, 12, 21, 22, 21, 24, 32, 30, 27, 28, 29, 25,
    24, 28, 27, 12, 23, 26, 23, 32, 28, 29, 27, 30, 29, 25, 24, 28, 26, 32, 26,
    28, 26, 15, 18, 15, 21, 22, 15, 24, 23, 22, 24, 24, 19, 24, 22, 14, 16, 23,
    13, 30, 22, 24, 23, 24, 19, 22, 17, 23, 23, 28, 23, 24, 22, 16, 10, 17, 20,
};
constexpr uint32_t kModeOption = 8;
constexpr uint32_t kItemOption = 16;
constexpr uint32_t kCursorInScene = 6288;
constexpr uint32_t kCursorItem = 772;
constexpr uint32_t kSceneSe = 11332;
constexpr uint32_t kSeMove = 133;
constexpr uint32_t kSeDecide = 371;
constexpr uint32_t kSceneState = 11024;
constexpr uint32_t kSceneDeciding = 11044;

enum Dir : uint32_t { kLeft = 0, kRight = 1, kUp = 2, kDown = 3 };

// guest scratch, filled on first panel
struct Scratch {
    uint32_t base = 0;
    uint32_t pane = 0;   // PaneAccessor, 20 bytes
    uint32_t cursor = 0; // PaneAccessor
    uint32_t vec = 0;    // Vector3
    uint32_t ctx = 0;    // LayoutContext, 100 bytes
    uint32_t sGourmet = 0;
    uint32_t sTheater = 0;
    uint32_t sSound = 0;
    uint32_t sOption = 0;
    uint32_t sOnline = 0;
    uint32_t sPages[5] = {};
    uint32_t sOnlineLine = 0;
    uint32_t sArchive = 0; // "titlemenunew/Main"
    uint32_t sModeBase = 0;
    uint32_t sOpen = 0;
    uint32_t sClose = 0;
    uint32_t sMainTitle = 0; // "ModeSelectTitle"
    uint32_t wOnline = 0;
    uint32_t wStatus = 0; // 32 wchars
    uint32_t wRestart = 0;
    uint32_t wError = 0;
    uint32_t wVersion = 0;
    uint32_t wMods = 0;
    uint32_t wBlocked = 0;
    uint32_t sTopN = 0;
    uint32_t sTransN = 0;
    uint32_t sModeN = 0;
    uint32_t sModeIcon = 0;
    uint32_t sDisc = 0; // "OnlineDisc"
    uint32_t name = 0;  // pane name
    uint32_t wText = 0; // 64 wchars
};
Scratch s;

enum class View { Menu, List, Code, Room };

struct Page {
    // menu + lists, code entry, room, red question, plain question
    uint32_t layouts[5] = {};
    // 2nd ModeSelectBase, only for its blue circle
    uint32_t base = 0;
    bool ready = false;
    // questions are on the popup layer
    bool asksUp = false;
    bool open = false;
    View view = View::Menu;
    uint32_t sel = 0;
    // right hand buttons of the list
    bool side = false;
    // first room shown
    uint32_t top = 0;
    uint32_t code[4] = {};
    bool badCode = false;
    // question popup, 0 = none
    uint32_t ask = 0;
    bool askDanger = false;
    bool askYes = false;
    int askIn = 0;
    int askWait = 0;
    // button with the outline, its clock, press countdown
    std::string cursor;
    uint32_t pulse = 0;
    uint32_t press = 0;
    // below 0: waits
    int in = 0;
    uint32_t out = 0;
    int blink = 0;
    // what the panes hold now
    std::map<std::string, bool> shown;
    std::map<std::string, std::string> text;
};
Page g_page;
// OnlineLine, outline of the main menu button
uint32_t g_line = 0;
uint32_t g_linePulse = 0;

// online disc: OnlineDisc layout under the FrameIcon's TransN, swapped in at the edge of the game's own flip
struct Disc {
    uint32_t layout = 0;
    bool shown = false;
    bool spinning = false;
    uint32_t frame = 0;
};
Disc g_disc;
uint32_t g_frameIcon = 0;
bool g_cancel = false;
uint32_t g_pageScene = 0;
// host restart prompt, a lost connection, or a room on another version
enum class Popup { None, HostStart, Error, Version, CodeMods, Blocked };
Popup g_popup = Popup::None;
uint32_t g_popupScene = 0;
// back from a dropped session, show once the main menu is up
bool g_bootError = false;
bool g_menuUp = false;
std::string g_status;
uint32_t g_panel = 0;
uint32_t g_online = 0;
uint32_t g_alloc = 0;
bool g_building = false;
bool g_focused = false;
bool g_self = false;
// scene state to put back after a pick
uint32_t g_pickScene = 0;
uint32_t g_pickState = 0;

uint32_t Call(WcCpu* cpu, uint32_t fn, std::initializer_list<uint32_t> args)
{
    uint32_t a[8] = {};
    int n = 0;
    for (uint32_t v : args) {
        a[n++] = v;
    }
    return g_api->call_guest(cpu, fn, a, n);
}

// accessors hold layout refs
void Drop(WcCpu* cpu, uint32_t accessor)
{
    Call(cpu, kPaneAccessorDt, {accessor, 0xFFFFFFFFu});
}

void PutString(uint32_t at, const char* text)
{
    for (size_t i = 0;; ++i) {
        g_api->write8(at + static_cast<uint32_t>(i), static_cast<uint8_t>(text[i]));
        if (!text[i]) {
            break;
        }
    }
}

void PutWide(uint32_t at, const char* text)
{
    for (size_t i = 0;; ++i) {
        g_api->write16(at + static_cast<uint32_t>(i * 2), static_cast<uint8_t>(text[i]));
        if (!text[i]) {
            break;
        }
    }
}

bool GuestStringIs(uint32_t at, const char* text)
{
    for (size_t i = 0;; ++i) {
        uint8_t c = 0;
        if (!g_api->read8(at + static_cast<uint32_t>(i), &c) || c != static_cast<uint8_t>(text[i])) {
            return false;
        }
        if (!c) {
            return true;
        }
    }
}

void PutF32(uint32_t at, float v)
{
    g_api->writef32(at, v);
}

bool EnsureScratch(WcCpu* cpu)
{
    if (s.base) {
        return true;
    }
    s.base = Call(cpu, kNew, {4096});
    if (!s.base) {
        return false;
    }
    s.pane = s.base;
    s.cursor = s.base + 32;
    s.vec = s.base + 64;
    s.ctx = s.base + 96;
    uint32_t at = s.base + 256;
    auto str = [&](uint32_t& slot, const char* text) {
        slot = at;
        PutString(at, text);
        at += (static_cast<uint32_t>(std::strlen(text)) + 4) & ~3u;
    };
    auto wide = [&](uint32_t& slot, const char* text) {
        slot = at;
        PutWide(at, text);
        at += (static_cast<uint32_t>(std::strlen(text)) * 2 + 4) & ~3u;
    };
    str(s.sGourmet, "GourmetN");
    str(s.sTheater, "TheaterN");
    str(s.sSound, "SoundN");
    str(s.sOption, "OptionN");
    str(s.sOnline, "Online");
    str(s.sPages[0], "OnlineMenu");
    str(s.sPages[1], "OnlineCode");
    str(s.sPages[2], "OnlineRoom");
    str(s.sPages[3], "OnlineWarn");
    str(s.sPages[4], "OnlineAsk");
    str(s.sOnlineLine, "OnlineLine");
    str(s.sArchive, "titlemenunew/Main");
    str(s.sModeBase, "ModeSelectBase");
    str(s.sOpen, "Open");
    str(s.sClose, "Close");
    str(s.sMainTitle, "ModeSelectTitle");
    wide(s.wOnline, "Online");
    wide(s.wRestart, "The game must be restarted\nto start Online mode.");
    wide(s.wError, "A communication error\nhas occurred.");
    wide(s.wVersion, "This room uses a different\nversion. Please update.");
    wide(s.wMods, "Code mods are on. They can\nVERY EASILY desync the game\nand likely aren't tested.");
    wide(s.wBlocked, "Couldn't reach this room.\nOne of your networks blocks\nplaying directly.");
    str(s.sTopN, "TopN");
    str(s.sTransN, "TransN");
    str(s.sModeN, "ModeN");
    str(s.sModeIcon, "ModeSelectIcon");
    str(s.sDisc, "OnlineDisc");
    s.wStatus = at;
    at += 64;
    s.name = at;
    at += 32;
    s.wText = at;
    at += 128;
    return true;
}

void MovePane(WcCpu* cpu, uint32_t panel, uint32_t name, float x, float y)
{
    Call(cpu, kLayoutPane, {s.pane, panel, name});
    PutF32(s.vec, x);
    PutF32(s.vec + 4, y);
    PutF32(s.vec + 8, 0.0f);
    Call(cpu, kPaneSetTrans, {s.pane, s.vec});
    Drop(cpu, s.pane);
}

void FreeWithAllocator(WcCpu* cpu, uint32_t obj)
{
    uint32_t vt = 0;
    uint32_t freeFn = 0;
    if (g_alloc && g_api->read32(g_alloc, &vt) && g_api->read32(vt + 16, &freeFn) && freeFn) {
        Call(cpu, freeFn, {g_alloc, obj});
    }
}

// same teardown as the game's option array
void FreePill(WcCpu* cpu, uint32_t obj)
{
    if (!obj) {
        return;
    }
    const uint32_t neg = 0xFFFFFFFFu;
    Call(cpu, kSequenceDt, {obj + 812, neg});
    Call(cpu, kLayoutDt, {obj + 404, neg});
    Call(cpu, kLayoutDt, {obj + 4, neg});
    FreeWithAllocator(cpu, obj);
}

void SetRootVisible(WcCpu* cpu, uint32_t layout, bool visible)
{
    Call(cpu, kLayoutRoot, {s.pane, layout});
    Call(cpu, kPaneVisible, {s.pane, visible ? 1u : 0u});
    Drop(cpu, s.pane);
}

void SetPaneVisible(WcCpu* cpu, uint32_t layout, uint32_t name, bool visible)
{
    Call(cpu, kLayoutPane, {s.pane, layout, name});
    Call(cpu, kPaneVisible, {s.pane, visible ? 1u : 0u});
    Drop(cpu, s.pane);
}

// a named pane of layout, held in s.pane until Drop
void Pane(WcCpu* cpu, uint32_t layout, const std::string& name)
{
    PutString(s.name, name.c_str());
    Call(cpu, kLayoutPane, {s.pane, layout, s.name});
}

// page layout a pane lives in
uint32_t LayoutOf(const std::string& pane)
{
    auto starts = [&](const char* p) { return pane.rfind(p, 0) == 0; };
    if (starts("Key") || starts("Code") || starts("Arrow") || starts("CJoin")) {
        return g_page.layouts[1];
    }
    if (starts("Ask")) {
        return g_page.layouts[g_page.askDanger ? 3 : 4];
    }
    return g_page.layouts[starts("Seat") || starts("RoomN") || starts("Act") ? 2 : 0];
}

void SetPaneScale(WcCpu* cpu, uint32_t layout, const std::string& name, float x, float y)
{
    Pane(cpu, layout, name);
    PutF32(s.vec, x);
    PutF32(s.vec + 4, y);
    Call(cpu, kPaneSetScale, {s.pane, s.vec});
    Drop(cpu, s.pane);
}

void SetPaneAlpha(WcCpu* cpu, uint32_t layout, const std::string& name, float a)
{
    a = a < 0.0f ? 0.0f : a > 1.0f ? 1.0f : a;
    Pane(cpu, layout, name);
    Call(cpu, kPaneSetAlpha, {s.pane, static_cast<uint32_t>(a * 255.0f + 0.5f)});
    Drop(cpu, s.pane);
}

// page panes, only touched on change
void Show(WcCpu* cpu, const std::string& name, bool visible)
{
    const auto it = g_page.shown.find(name);
    if (it != g_page.shown.end() && it->second == visible) {
        return;
    }
    g_page.shown[name] = visible;
    Pane(cpu, LayoutOf(name), name);
    Call(cpu, kPaneVisible, {s.pane, visible ? 1u : 0u});
    Drop(cpu, s.pane);
}

// text size of a CommonEB string at scale 1
float TextWidth(const std::string& text)
{
    float w = 0.0f;
    for (const unsigned char c : text) {
        w += (c >= 32 && c < 127 ? static_cast<float>(kGlyphWidth[c - 32]) : 29.0f) + kNameSpacing;
    }
    return w;
}

// maxWidth: squeeze to fit, already in font units
void Text(WcCpu* cpu, const std::string& name, const std::string& text, float maxWidth = 0.0f)
{
    const auto it = g_page.text.find(name);
    if (it != g_page.text.end() && it->second == text) {
        return;
    }
    g_page.text[name] = text;
    PutWide(s.wText, text.substr(0, 60).c_str());
    Pane(cpu, LayoutOf(name), name);
    Call(cpu, kPaneSetText, {s.pane, s.wText});
    Drop(cpu, s.pane);
    if (maxWidth > 0.0f) {
        const float w = TextWidth(text);
        SetPaneScale(cpu, LayoutOf(name), name, w > maxWidth ? maxWidth / w : 1.0f, 1.0f);
    }
}

uint32_t MakeLayout(WcCpu* cpu, uint32_t alloc, uint32_t name)
{
    const uint32_t layout = Call(cpu, kNewAlloc, {kLayoutSize, alloc});
    if (layout) {
        Call(cpu, kLayoutContextCt, {s.ctx, s.sArchive, name, alloc});
        Call(cpu, kLayoutCt, {layout, s.ctx});
    }
    return layout;
}

void FreeLayout(WcCpu* cpu, uint32_t layout)
{
    if (layout) {
        Call(cpu, kLayoutDt, {layout, 0xFFFFFFFFu});
        FreeWithAllocator(cpu, layout);
    }
}

void SetPageVisible(WcCpu* cpu, bool visible)
{
    for (const uint32_t layout : g_page.layouts) {
        SetRootVisible(cpu, layout, visible);
    }
}

void SetPageAlpha(WcCpu* cpu, float a)
{
    for (const uint32_t layout : g_page.layouts) {
        SetPaneAlpha(cpu, layout, "TopN", a);
    }
}

void BuildPage(WcCpu* cpu, uint32_t alloc, uint32_t parent)
{
    g_page.base = MakeLayout(cpu, alloc, s.sModeBase);
    if (g_page.base) {
        Call(cpu, kLayoutSetParent, {g_page.base, parent});
        SetRootVisible(cpu, g_page.base, false);
    }
    g_page.ready = true;
    for (int i = 0; i < 5; ++i) {
        g_page.layouts[i] = MakeLayout(cpu, alloc, s.sPages[i]);
        if (!g_page.layouts[i]) {
            g_page.ready = false;
            continue;
        }
        if (i < 3) {
            Call(cpu, kLayoutSetParent, {g_page.layouts[i], parent});
        }
        SetRootVisible(cpu, g_page.layouts[i], false);
    }
    // outline of the main menu button, scales with it
    g_line = MakeLayout(cpu, alloc, s.sOnlineLine);
    if (g_line) {
        Pane(cpu, g_online + 404, "ScaleN");
        Call(cpu, kLayoutSetParent, {g_line, s.pane});
        Drop(cpu, s.pane);
    }
}

void BuildDisc(WcCpu* cpu, uint32_t alloc)
{
    if (!g_frameIcon) {
        return;
    }
    const uint32_t layout = Call(cpu, kNewAlloc, {kLayoutSize, alloc});
    if (!layout) {
        return;
    }
    Call(cpu, kLayoutContextCt, {s.ctx, s.sArchive, s.sDisc, alloc});
    Call(cpu, kLayoutCt, {layout, s.ctx});
    Call(cpu, kLayoutPane, {s.pane, g_frameIcon, s.sTransN});
    Call(cpu, kLayoutSetParent, {layout, s.pane});
    Drop(cpu, s.pane);
    MovePane(cpu, layout, s.sTopN, 0.0f, 0.0f);
    Call(cpu, kFrameIconHideAll, {layout});
    SetPaneVisible(cpu, layout, s.sModeN, true);
    SetRootVisible(cpu, layout, false);
    g_disc = Disc{};
    g_disc.layout = layout;
}

void FreeDisc(WcCpu* cpu)
{
    if (g_disc.layout) {
        Call(cpu, kLayoutDt, {g_disc.layout, 0xFFFFFFFFu});
        FreeWithAllocator(cpu, g_disc.layout);
    }
    g_disc = Disc{};
}

void SetRotZ(WcCpu* cpu, uint32_t layout, uint32_t name, float deg)
{
    Call(cpu, kLayoutPane, {s.pane, layout, name});
    uint32_t pane = 0;
    if (g_api->read32(s.pane + 16, &pane) && pane) {
        PutF32(pane + kPaneRotZ, deg);
    }
    Drop(cpu, s.pane);
}

void SetAlpha(WcCpu* cpu, uint32_t layout, uint32_t name, float a)
{
    Call(cpu, kLayoutPane, {s.pane, layout, name});
    Call(cpu, kPaneSetAlpha, {s.pane, static_cast<uint32_t>(a * 255.0f + 0.5f)});
    Drop(cpu, s.pane);
}

// both faces turn together, ours drawn over the stock one
void PoseDisc(WcCpu* cpu, float deg, float ours)
{
    SetRotZ(cpu, g_frameIcon, s.sModeN, deg);
    SetRotZ(cpu, g_disc.layout, s.sTopN, deg);
    SetAlpha(cpu, g_frameIcon, s.sModeIcon, 1.0f - ours);
    SetAlpha(cpu, g_disc.layout, s.sModeIcon, ours);
}

// eased turns, faces crossfade through the middle
void DiscTick(WcCpu* cpu)
{
    if (!g_disc.layout || !g_frameIcon) {
        return;
    }
    Call(cpu, kLayoutUpdate, {g_disc.layout});
    const bool want = g_page.open;
    if (!g_disc.spinning) {
        if (want == g_disc.shown) {
            return;
        }
        g_disc.spinning = true;
        g_disc.frame = 0;
        Call(cpu, kFrameIconMode, {g_frameIcon});
        SetRootVisible(cpu, g_disc.layout, true);
    }
    ++g_disc.frame;
    const float x = static_cast<float>(g_disc.frame) / static_cast<float>(kSpinFrames);
    const float turn = x < 0.5f ? 2.0f * x * x : 1.0f - 2.0f * (1.0f - x) * (1.0f - x);
    float fade = (turn - 0.35f) / 0.3f;
    fade = fade < 0.0f ? 0.0f : fade > 1.0f ? 1.0f : fade;
    const bool toOurs = !g_disc.shown;
    // clockwise in, back the other way out
    const float deg = 360.0f * kSpinTurns * turn;
    PoseDisc(cpu, toOurs ? -deg : deg, toOurs ? fade : 1.0f - fade);
    if (g_disc.frame < kSpinFrames) {
        return;
    }
    g_disc.spinning = false;
    g_disc.shown = toOurs;
    PoseDisc(cpu, 0.0f, toOurs ? 1.0f : 0.0f);
    if (toOurs) {
        Call(cpu, kFrameIconHideAll, {g_frameIcon});
        SetAlpha(cpu, g_frameIcon, s.sModeIcon, 1.0f);
    } else {
        SetRootVisible(cpu, g_disc.layout, false);
    }
}

int OnFrameIconCt(WcCpu*, const WcHookCall* call, void*)
{
    g_frameIcon = call->args[0];
    return 1;
}

// game picked an icon itself, ours steps aside
int OnFrameIconPick(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (call->args[0] == g_frameIcon && g_disc.layout && (g_disc.shown || g_disc.spinning)) {
        PoseDisc(cpu, 0.0f, 0.0f);
        SetRootVisible(cpu, g_disc.layout, false);
        g_disc.shown = false;
        g_disc.spinning = false;
    }
    return 1;
}

// panel built: lay out the bottom row, add ours
int OnPanelBuilt(WcCpu* cpu, const WcHookCall* call, void*)
{
    const uint32_t panel = call->args[0];
    const uint32_t alloc = call->args[1];
    const uint32_t syncer = call->args[4];
    g_panel = panel;
    g_online = 0;
    g_focused = false;
    // no online button inside a session
    if (NetplayActive()) {
        return 1;
    }
    if (!EnsureScratch(cpu)) {
        return 1;
    }
    MovePane(cpu, panel, s.sTheater, -235.0f, -132.0f);
    MovePane(cpu, panel, s.sSound, -80.0f, -143.0f);
    MovePane(cpu, panel, s.sOption, 85.0f, -127.0f);
    MovePane(cpu, panel, s.sGourmet, 250.0f, -132.0f);

    const uint32_t obj = Call(cpu, kNewAlloc, {kOptionSize, alloc});
    if (!obj) {
        return 1;
    }
    Call(cpu, kLayoutPane, {s.pane, panel, s.sGourmet});
    g_building = true;
    Call(cpu, kOptionCt, {obj, alloc, s.pane, kKindOption, syncer});
    g_building = false;
    Drop(cpu, s.pane);
    g_online = obj;
    g_alloc = alloc;
    g_page = Page{};
    BuildPage(cpu, alloc, call->args[2]);
    BuildDisc(cpu, alloc);
    if (LobbyTakeBootError()) {
        g_bootError = true;
    }
    MenuLog("online button at %08x, page %s", obj, g_page.ready ? "ok" : "missing");
    return 1;
}

// same teardown as the game's option array
int OnPanelGone(WcCpu* cpu, const WcHookCall*, void*)
{
    LobbyLeave();
    g_pageScene = 0;
    g_popup = Popup::None;
    g_popupScene = 0;
    g_menuUp = false;
    FreeLayout(cpu, g_line);
    g_line = 0;
    FreePill(cpu, g_online);
    for (const uint32_t layout : g_page.layouts) {
        FreeLayout(cpu, layout);
    }
    FreeLayout(cpu, g_page.base);
    g_page = Page{};
    FreeDisc(cpu);
    MenuLog("online button freed");
    if (s.base) {
        Call(cpu, kDelete, {s.base});
        s = Scratch{};
    }
    g_panel = 0;
    g_online = 0;
    g_focused = false;
    return 1;
}

void ClosePage(WcCpu* cpu, uint32_t scene);
void SetView(WcCpu* cpu, View view, uint32_t sel, bool side);
void Refresh(WcCpu* cpu);
void PageTick(WcCpu* cpu);

std::string StatusText()
{
    // banner fits about 13 characters
    switch (LobbyCurrentPhase()) {
    case LobbyPhase::Hosting:
        return "Opening room";
    case LobbyPhase::Browsing:
        return g_page.view == View::Code ? "Room Code" : "Rooms";
    case LobbyPhase::Searching:
        return "Joining";
    case LobbyPhase::InRoom:
        if (LobbyReady() < LobbyPlayers()) {
            return "Connecting";
        }
        if (LobbyModPercent() >= 0) {
            return "Mods " + std::to_string(LobbyModPercent()) + "%";
        }
        // banner wraps past 12 characters
        return "Room " + LobbyCode();
    default:
        return "Online";
    }
}

// UnlockMessage::open without its bgm swap
void OpenPopup(WcCpu* cpu, uint32_t scene, Popup kind)
{
    g_popupScene = scene;
    const uint32_t msg = scene + kUnlockInScene;
    Call(cpu, kLayoutPane, {s.pane, msg, kStrClose});
    Call(cpu, kPaneHide, {s.pane});
    Drop(cpu, s.pane);
    Call(cpu, kLayoutPane, {s.pane, msg, kStrWiiButtonN});
    Call(cpu, kPaneHide, {s.pane});
    Drop(cpu, s.pane);
    Call(cpu, kLayoutPane, {s.pane, msg, kStrConfirmText});
    Call(cpu, kPaneSetText, {s.pane, kind == Popup::Error ? s.wError : kind == Popup::Version ? s.wVersion : kind == Popup::CodeMods ? s.wMods : kind == Popup::Blocked ? s.wBlocked : s.wRestart});
    Drop(cpu, s.pane);
    Call(cpu, kLayoutRoot, {s.pane, msg});
    Call(cpu, kPaneShow, {s.pane});
    Drop(cpu, s.pane);
    Call(cpu, kLayoutPlay, {msg, kStrOpen});
    Call(cpu, kWiiButtonBlink, {msg + kUnlockButton});
    g_api->write32(msg + kUnlockState, 1);
    g_popup = kind;
    MenuLog(kind == Popup::Error ? "error window up" : kind == Popup::Version ? "version warning up" : kind == Popup::CodeMods ? "code mod warning up" : kind == Popup::Blocked ? "blocked network window up" : "restart prompt up");
}

// same as the close press, no action
void DropPopup(WcCpu* cpu)
{
    if (g_popup == Popup::None || !g_popupScene) {
        return;
    }
    const uint32_t msg = g_popupScene + kUnlockInScene;
    Call(cpu, kLayoutPlay, {msg, kStrClose});
    g_api->write32(msg + kUnlockState, 4);
    g_popup = Popup::None;
}

bool PopupClosed()
{
    uint32_t state = 1;
    g_api->read32(g_popupScene + kUnlockInScene + kUnlockState, &state);
    return state == 0;
}

void LobbyTick(WcCpu* cpu)
{
    LobbyPoll();
    if (g_popup != Popup::None && g_popupScene && PopupClosed()) {
        const Popup was = g_popup;
        g_popup = Popup::None;
        MenuLog("popup closed");
        if (was == Popup::HostStart && !LobbyStart()) {
            MenuLog("start failed after prompt");
        }
        // error read, off the online page
        if (was == Popup::Error && g_page.open && g_pageScene) {
            ClosePage(cpu, g_pageScene);
            return;
        }
    }
    // guests follow the host straight away
    if (LobbyShouldRestart()) {
        LobbyRestart();
    }
    const LobbyNote note = LobbyTakeNote();
    if (!g_page.open || !g_pageScene) {
        return;
    }
    if (note == LobbyNote::HostLeft) {
        MenuLog("host left");
        DropPopup(cpu);
        SetView(cpu, View::Menu, 0, false);
        OpenPopup(cpu, g_pageScene, Popup::Error);
        return;
    }
    if (note == LobbyNote::Lost) {
        MenuLog("lost the matchmaker");
        DropPopup(cpu);
        SetView(cpu, View::Menu, 0, false);
    }
    if (note == LobbyNote::JoinFailed) {
        MenuLog("couldn't join");
        g_page.badCode = g_page.view == View::Code;
    }
    if (note == LobbyNote::OtherVersion) {
        MenuLog("room is on another version");
        DropPopup(cpu);
        OpenPopup(cpu, g_pageScene, Popup::Version);
    }
    if (note == LobbyNote::Unreachable) {
        DropPopup(cpu);
        SetView(cpu, View::Menu, 0, false);
        OpenPopup(cpu, g_pageScene, Popup::Blocked);
        return;
    }
    if (note == LobbyNote::CodeMods) {
        DropPopup(cpu);
        OpenPopup(cpu, g_pageScene, Popup::CodeMods);
    }
    const LobbyPhase phase = LobbyCurrentPhase();
    if (phase == LobbyPhase::InRoom && g_page.view != View::Room) {
        SetView(cpu, View::Room, 0, false);
    } else if (phase == LobbyPhase::Idle && g_page.view != View::Menu) {
        SetView(cpu, View::Menu, 0, false);
    }
    Refresh(cpu);
    const std::string text = StatusText();
    if (text != g_status) {
        g_status = text;
        PutWide(s.wStatus, text.c_str());
        Call(cpu, kFrameUpSetText, {g_pageScene + kFrameUpInScene, s.wStatus});
    }
}

int OnPanelUpdate(WcCpu* cpu, const WcHookCall*, void*)
{
    LobbyTick(cpu);
    DiscTick(cpu);
    if (g_online) {
        Call(cpu, kOptionUpdate, {g_online});
    }
    PageTick(cpu);
    return 1;
}

// layout name swap while ours is built
int OnLayoutContext(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (g_building && GuestStringIs(call->args[2], "Option")) {
        g_api->gpr_set(cpu, 5, s.sOnline);
    }
    return 1;
}

int OnTitleText(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (g_building && GuestStringIs(call->args[0], "ButtonOption")) {
        g_api->gpr_set(cpu, 3, s.wOnline);
        return 0;
    }
    return 1;
}

void Enter(WcCpu* cpu, uint32_t cursor)
{
    const uint32_t scene = cursor - kCursorInScene;
    g_self = true;
    Call(cpu, kSceneUnfocusMode, {scene, kModeOption});
    Call(cpu, kOptionFocus, {g_online});
    Call(cpu, kOptionCursorParent, {s.cursor, g_online});
    Call(cpu, kCursorSetPos, {cursor, kItemOption, s.cursor});
    Drop(cpu, s.cursor);
    Call(cpu, kCursorSelectItem, {cursor, kItemOption});
    Call(cpu, kCursorFocus, {cursor});
    SetRootVisible(cpu, cursor, false);
    Call(cpu, kSeStart, {scene + kSceneSe, kSeMove});
    g_self = false;
    g_focused = true;
    MenuLog("focus online");
}

// hand item 16 back to delete file
void Restore(WcCpu* cpu, uint32_t cursor)
{
    g_self = true;
    Call(cpu, kOptionUnfocus, {g_online});
    Call(cpu, kModePanelCursorParent, {s.cursor, g_panel, kModeOption});
    Call(cpu, kCursorSetPos, {cursor, kItemOption, s.cursor});
    Drop(cpu, s.cursor);
    SetRootVisible(cpu, cursor, true);
    g_self = false;
    g_focused = false;
    MenuLog("focus back to delete file");
}

// same beat as the game's cursor: up in 3, hold to 8, out by 30, off to 40
float PulseAlpha(uint32_t frame)
{
    const float t = static_cast<float>(frame % 40);
    if (t < 3.0f) {
        return t / 3.0f;
    }
    if (t < 8.0f) {
        return 1.0f;
    }
    if (t >= 30.0f) {
        return 0.0f;
    }
    const float x = (t - 8.0f) / 22.0f;
    return 1.0f - x * x * (3.0f - 2.0f * x);
}

uint32_t RoomCount()
{
    return LobbyListed() ? static_cast<uint32_t>(LobbyRooms().size()) : 0;
}

bool NoRooms()
{
    return LobbyListed() && LobbyRooms().empty();
}

// button under the cursor, empty for none
std::string Picked()
{
    if (g_page.ask) {
        return g_page.askYes ? "AskYes" : "AskNo";
    }
    switch (g_page.view) {
    case View::Menu:
        return g_page.sel == 0 ? "Host" : "Join";
    case View::List:
        if (g_page.side) {
            return g_page.sel == 0 ? "Enter" : "Again";
        }
        if (NoRooms()) {
            return "NHost";
        }
        return RoomCount() ? "Row" + std::to_string(g_page.sel - g_page.top) : "";
    case View::Code:
        return g_page.sel < 4 ? "Key" + std::to_string(g_page.sel) : "CJoin";
    case View::Room:
        return "Act";
    }
    return "";
}

void CursorTick(WcCpu* cpu)
{
    const std::string now = Picked();
    if (now != g_page.cursor) {
        if (!g_page.cursor.empty()) {
            SetPaneAlpha(cpu, LayoutOf(g_page.cursor), g_page.cursor + "L", 0.0f);
            SetPaneScale(cpu, LayoutOf(g_page.cursor), g_page.cursor + "L", 1.0f, 1.0f);
            SetPaneScale(cpu, LayoutOf(g_page.cursor), g_page.cursor, 1.0f, 1.0f);
        }
        g_page.cursor = now;
        g_page.pulse = 0;
        g_page.press = 0;
    }
    if (now.empty()) {
        return;
    }
    if (g_page.press) {
        // decide: outline flies off, button dips
        const float t = static_cast<float>(16 - g_page.press);
        const float out = t < 10.0f ? t / 10.0f : 1.0f;
        SetPaneScale(cpu, LayoutOf(now), now + "L", 1.0f + 0.35f * out, 1.0f + 0.35f * out);
        SetPaneAlpha(cpu, LayoutOf(now), now + "L", 1.0f - t / 15.0f);
        const float dip = t < 2.0f ? t / 2.0f : t < 10.0f ? 1.0f - (t - 2.0f) / 8.0f : 0.0f;
        SetPaneScale(cpu, LayoutOf(now), now, 1.0f - 0.1f * dip, 1.0f - 0.1f * dip);
        if (--g_page.press == 0) {
            SetPaneScale(cpu, LayoutOf(now), now + "L", 1.0f, 1.0f);
            SetPaneScale(cpu, LayoutOf(now), now, 1.0f, 1.0f);
            g_page.pulse = 0;
        }
        return;
    }
    SetPaneAlpha(cpu, LayoutOf(now), now + "L", PulseAlpha(g_page.pulse++));
}

void FadeIn(WcCpu* cpu, const char* pane, float x)
{
    const float e = 1.0f - (1.0f - x) * (1.0f - x);
    SetPaneAlpha(cpu, LayoutOf(pane), pane, x);
    SetPaneScale(cpu, LayoutOf(pane), pane, 0.9f + 0.1f * e, 0.9f + 0.1f * e);
}

void FadeScreens(WcCpu* cpu, float x)
{
    for (const char* pane : {"MenuN", "ListN", "NoneN", "SideN", "CodeN", "RoomN"}) {
        FadeIn(cpu, pane, x);
    }
}

constexpr int kAskFrames = 10;
constexpr int kAskYesWait = 300;

// be as blunt as possible to prevent people from fucking themselves over
void AskTick(WcCpu* cpu)
{
    const LobbyAsk* ask = g_popup == Popup::None ? LobbyQuestion() : nullptr;
    const uint32_t want = ask ? ask->serial : 0;
    if (want != g_page.ask) {
        if (g_page.ask) {
            Show(cpu, "AskN", false);
            Show(cpu, "AskBG", false);
            // outline off before the layout switches
            const std::string old = g_page.askYes ? "AskYes" : "AskNo";
            SetPaneAlpha(cpu, LayoutOf(old), old + "L", 0.0f);
            g_page.cursor.clear();
        }
        for (auto it = g_page.text.begin(); it != g_page.text.end();) {
            it = it->first.rfind("Ask", 0) == 0 ? g_page.text.erase(it) : std::next(it);
        }
        for (auto it = g_page.shown.begin(); it != g_page.shown.end();) {
            it = it->first.rfind("Ask", 0) == 0 ? g_page.shown.erase(it) : std::next(it);
        }
        g_page.ask = want;
        g_page.askYes = false;
        g_page.askIn = 0;
        if (ask) {
            g_page.askDanger = ask->danger;
            g_page.askWait = ask->danger ? kAskYesWait : 0;
            FadeIn(cpu, "AskN", 0.0f);
            Show(cpu, "AskBG", true);
            Show(cpu, "AskN", true);
            Text(cpu, "AskT", ask->title);
            for (size_t i = 0; i < 6; ++i) {
                Text(cpu, "AskL" + std::to_string(i), i < ask->lines.size() ? ask->lines[i] : "");
            }
            Text(cpu, "AskNoT", ask->no);
            MenuLog(ask->danger ? "code mod question up" : "question up");
        }
    }
    if (!ask) {
        return;
    }
    if (g_page.askIn < kAskFrames) {
        FadeIn(cpu, "AskN", static_cast<float>(++g_page.askIn) / kAskFrames);
    }
    g_page.askWait = std::max(0, g_page.askWait - 1);
    const int left = (g_page.askWait + 59) / 60;
    Text(cpu, "AskYesT", left ? ask->yes + " (" + std::to_string(left) + ")" : ask->yes);
}

void PageTick(WcCpu* cpu)
{
    if (g_line) {
        const bool lit = g_focused && !g_page.open;
        SetPaneAlpha(cpu, g_line, "Line", lit ? PulseAlpha(g_linePulse++) : 0.0f);
        if (!lit) {
            g_linePulse = 0;
        }
        Call(cpu, kLayoutUpdate, {g_line});
    }
    if (!g_page.ready) {
        return;
    }
    for (const uint32_t layout : g_page.layouts) {
        Call(cpu, kLayoutUpdate, {layout});
    }
    if (g_page.base) {
        Call(cpu, kLayoutUpdate, {g_page.base});
    }
    if (!g_page.open) {
        if (g_page.out) {
            SetPageAlpha(cpu, static_cast<float>(--g_page.out) / kOutFrames);
            if (!g_page.out) {
                SetPageVisible(cpu, false);
            }
        }
        return;
    }
    if (g_page.in < kInFrames) {
        const float x = std::max(0.0f, static_cast<float>(++g_page.in) / kInFrames);
        FadeScreens(cpu, x);
    } else if (g_page.blink < kInFrames) {
        FadeIn(cpu, "ListN", static_cast<float>(++g_page.blink) / kInFrames);
    }
    AskTick(cpu);
    CursorTick(cpu);
}

void ShowScreen(WcCpu* cpu)
{
    const View v = g_page.view;
    Show(cpu, "MenuN", v == View::Menu);
    Show(cpu, "ListN", v == View::List && !NoRooms());
    Show(cpu, "NoneN", v == View::List && NoRooms());
    Show(cpu, "SideN", v == View::List);
    Show(cpu, "CodeN", v == View::Code);
    Show(cpu, "RoomN", v == View::Room);
}

void RefreshMenu(WcCpu* cpu)
{
    Text(cpu, "HelpT", g_page.sel == 0 ? "Start a room and invite up to three friends."
                                       : "Find a room, or type in a code from a friend.");
}

void RefreshRooms(WcCpu* cpu)
{
    // hold the list still while joining
    if (LobbyCurrentPhase() != LobbyPhase::Browsing) {
        return;
    }
    const auto& rooms = LobbyRooms();
    const uint32_t n = RoomCount();
    if (!g_page.side) {
        g_page.sel = n == 0 ? 0 : std::min(g_page.sel, n - 1);
        if (g_page.sel < g_page.top) {
            g_page.top = g_page.sel;
        } else if (g_page.sel >= g_page.top + kRows) {
            g_page.top = g_page.sel + 1 - kRows;
        }
    }
    g_page.top = std::min(g_page.top, n > kRows ? n - kRows : 0);
    ShowScreen(cpu);
    for (uint32_t i = 0; i < kRows; ++i) {
        const std::string row = "Row" + std::to_string(i);
        const uint32_t at = g_page.top + i;
        Show(cpu, row, at < n);
        if (at >= n) {
            continue;
        }
        Text(cpu, row + "C", LobbyCodeText(rooms[at].code));
        Text(cpu, row + "N", rooms[at].name, kNameMax);
        for (uint32_t p = 0; p < 4; ++p) {
            Show(cpu, row + "P" + std::to_string(p), p < rooms[at].players);
        }
    }
}

void RefreshCode(WcCpu* cpu)
{
    for (uint32_t i = 0; i < 4; ++i) {
        Text(cpu, "Key" + std::to_string(i) + "T", std::string(1, kCodeChars[g_page.code[i]]));
    }
    Text(cpu, "CodeD", g_page.badCode ? "No open room with that code." : "Enter the code from your friend.");
    Show(cpu, "ArrowN", g_page.sel < 4);
    if (g_page.sel < 4) {
        Pane(cpu, g_page.layouts[1], "ArrowN");
        PutF32(s.vec, kKeyX + kKeyStep * static_cast<float>(g_page.sel));
        PutF32(s.vec + 4, kKeyY);
        PutF32(s.vec + 8, 0.0f);
        Call(cpu, kPaneSetTrans, {s.pane, s.vec});
        Drop(cpu, s.pane);
    }
}

void RefreshRoom(WcCpu* cpu)
{
    const auto names = LobbyNames();
    const auto pings = LobbyPings();
    for (uint32_t i = 0; i < kRows; ++i) {
        const std::string seat = "Seat" + std::to_string(i);
        const bool here = i < names.size();
        Show(cpu, seat + "S", here);
        Show(cpu, seat + "F", here);
        Show(cpu, seat + "O", !here);
        Show(cpu, seat + "V", !here);
        Text(cpu, seat + "N", here ? names[i] : "", kNameMax);
        const int ms = here && i < pings.size() ? pings[i] : -1;
        Text(cpu, seat + "M", ms < 0 ? "" : std::to_string(std::min(ms, 999)) + "ms");
    }
    Text(cpu, "ActT", !LobbyIsHost() ? "Joined" : LobbyCanStart() ? "Start Game" : "Waiting");
}

void Refresh(WcCpu* cpu)
{
    switch (g_page.view) {
    case View::Menu:
        RefreshMenu(cpu);
        break;
    case View::List:
        RefreshRooms(cpu);
        break;
    case View::Code:
        RefreshCode(cpu);
        break;
    case View::Room:
        RefreshRoom(cpu);
        break;
    }
}

void SetView(WcCpu* cpu, View view, uint32_t sel = 0, bool side = false)
{
    static const char* const kNames[] = {"menu", "rooms", "code", "room"};
    g_page.view = view;
    g_page.sel = sel;
    g_page.side = side;
    g_page.in = 0;
    g_page.blink = kInFrames;
    FadeScreens(cpu, 0.0f);
    ShowScreen(cpu);
    Refresh(cpu);
    MenuLog("online screen: %s", kNames[static_cast<int>(view)]);
}

void OpenPage(WcCpu* cpu, uint32_t scene)
{
    if (!g_page.ready) {
        return;
    }
    g_self = true;
    Call(cpu, kOptionUnfocus, {g_online});
    Call(cpu, kPanelDisappear, {g_panel, 0});
    Call(cpu, kFrameUpSetText, {scene + kFrameUpInScene, s.wOnline});
    g_self = false;
    // after the game's own popup, over header and footer
    if (!g_page.asksUp) {
        g_page.asksUp = true;
        for (int i = 3; i < 5; ++i) {
            Call(cpu, kFramesPane, {s.pane, scene + kFramesInScene, g_api->gpr_get(cpu, 13) + kPopupPaneName});
            Call(cpu, kLayoutSetParent, {g_page.layouts[i], s.pane});
            Drop(cpu, s.pane);
        }
    }
    SetPageAlpha(cpu, 1.0f);
    SetPageVisible(cpu, true);
    if (g_page.base) {
        SetRootVisible(cpu, g_page.base, true);
        Call(cpu, kLayoutPlay, {g_page.base, s.sOpen});
    }
    g_page.open = true;
    g_page.out = 0;
    g_pageScene = scene;
    g_status = "Online";
    SetView(cpu, View::Menu);
    g_page.in = -kOpenWait;
    MenuLog("online page open");
}

void ClosePage(WcCpu* cpu, uint32_t scene)
{
    DropPopup(cpu);
    LobbyLeave();
    g_self = true;
    Call(cpu, kPanelAppear, {g_panel, 0});
    const uint32_t title = Call(cpu, kTextTitleMenu, {s.sMainTitle});
    Call(cpu, kFrameUpSetText, {scene + kFrameUpInScene, title});
    // back onto the online button
    Call(cpu, kOptionFocus, {g_online});
    g_self = false;
    if (g_page.base) {
        Call(cpu, kLayoutPlay, {g_page.base, s.sClose});
    }
    g_page.open = false;
    g_page.out = kOutFrames;
    MenuLog("online page closed");
}

void MoveSound(WcCpu* cpu)
{
    Call(cpu, kSeStart, {g_pageScene + kSceneSe, kSeMove});
}

int PageMove(WcCpu* cpu, uint32_t dir)
{
    // nothing to move while a room opens
    const LobbyPhase phase = LobbyCurrentPhase();
    if (phase == LobbyPhase::Hosting || phase == LobbyPhase::Searching) {
        return 0;
    }
    if (g_page.ask) {
        const bool yes = dir == kRight ? true : dir == kLeft ? false : g_page.askYes;
        if (yes != g_page.askYes) {
            g_page.askYes = yes;
            MoveSound(cpu);
        }
        return 0;
    }
    const uint32_t sel = g_page.sel;
    const bool side = g_page.side;
    bool spun = false;
    if (g_page.view == View::Menu) {
        g_page.sel = dir == kLeft ? 0 : dir == kRight ? 1 : sel;
    } else if (g_page.view == View::List) {
        const uint32_t n = RoomCount();
        if (!side) {
            if (dir == kRight) {
                g_page.side = true;
                g_page.sel = sel - g_page.top >= 2 ? 1 : 0;
            } else if (dir == kUp && sel > 0) {
                --g_page.sel;
            } else if (dir == kDown && sel + 1 < n) {
                ++g_page.sel;
            }
        } else if (dir == kUp || dir == kDown) {
            g_page.sel = dir == kDown ? 1 : 0;
        } else if (dir == kLeft && LobbyListed()) {
            g_page.side = false;
            g_page.sel = n ? std::min(g_page.top + 1 + sel, n - 1) : 0;
        }
    } else if (g_page.view == View::Code) {
        if (dir == kLeft && sel > 0) {
            --g_page.sel;
        } else if (dir == kRight && sel < 4) {
            ++g_page.sel;
        } else if (sel < 4 && (dir == kUp || dir == kDown)) {
            uint32_t& c = g_page.code[sel];
            c = (c + (dir == kUp ? 1 : kCodeCount - 1)) % kCodeCount;
            spun = true;
        }
    }
    if (spun || sel != g_page.sel || side != g_page.side) {
        g_page.badCode = false;
        MoveSound(cpu);
        Refresh(cpu);
    }
    return 0;
}

// true when the press did something
bool PageDecide(WcCpu* cpu)
{
    const LobbyPhase phase = LobbyCurrentPhase();
    if (phase == LobbyPhase::Hosting || phase == LobbyPhase::Searching) {
        return false;
    }
    const std::string at = Picked();
    if (at == "AskNo" || at == "AskYes") {
        // too early for a yes, mashing doesn't count
        if (g_page.askIn < kAskFrames || (g_page.askYes && g_page.askWait)) {
            return false;
        }
        LobbyAnswer(g_page.askYes);
        return true;
    }
    if (at == "Host" || at == "NHost") {
        LobbyAskHost();
        return true;
    }
    if (at == "Join") {
        if (!LobbyBrowse()) {
            return false;
        }
        g_page.top = 0;
        SetView(cpu, View::List);
        return true;
    }
    if (at == "Enter") {
        g_page.badCode = false;
        SetView(cpu, View::Code);
        return true;
    }
    if (at == "Again") {
        LobbyRefresh();
        g_page.blink = 0;
        return true;
    }
    if (at.compare(0, 3, "Row") == 0) {
        LobbyJoinCode(LobbyRooms()[g_page.sel].code);
        return true;
    }
    if (g_page.view == View::Code) {
        if (g_page.sel < 4) {
            ++g_page.sel;
            Refresh(cpu);
            return true;
        }
        std::string code;
        for (const uint32_t c : g_page.code) {
            code += kCodeChars[c];
        }
        LobbyJoinCode(LobbyCodeFrom(code));
        return true;
    }
    if (g_page.view == View::Room && LobbyIsHost() && LobbyCanStart()) {
        OpenPopup(cpu, g_pickScene, Popup::HostStart);
        return true;
    }
    if (g_page.view == View::Room) {
        return LobbyAskAgain();
    }
    return false;
}

void PageCancel(WcCpu* cpu)
{
    if (g_page.ask) {
        // back out, no room
        if (LobbyAsksHost()) {
            LobbyDropAsk();
            return;
        }
        LobbyAnswer(false);
        return;
    }
    const LobbyPhase phase = LobbyCurrentPhase();
    if (phase == LobbyPhase::Searching) {
        // call off the join, stay here
        LobbyBrowse();
        return;
    }
    if (g_page.view == View::Code) {
        SetView(cpu, View::List, 0, true);
        return;
    }
    if (g_page.view == View::Menu && phase == LobbyPhase::Idle) {
        ClosePage(cpu, g_pickScene);
        return;
    }
    const uint32_t back = g_page.view == View::List ? 1 : 0;
    LobbyLeave();
    SetView(cpu, View::Menu, back);
}

int OnCursorMove(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (g_popup != Popup::None) {
        return 0;
    }
    if (g_page.open) {
        return PageMove(cpu, call->args[1]);
    }
    const uint32_t cursor = call->args[0];
    const uint32_t dir = call->args[1];
    uint32_t item = 0;
    g_api->read32(cursor + kCursorItem, &item);
    if (!g_online || !g_panel) {
        return 1;
    }
    if (!g_focused) {
        if (item == kItemOption && dir == kRight) {
            Enter(cpu, cursor);
            return 0;
        }
        return 1;
    }
    if (dir == kRight) {
        return 0;
    }
    const uint32_t scene = cursor - kCursorInScene;
    Restore(cpu, cursor);
    if (dir == kLeft) {
        g_self = true;
        Call(cpu, kCursorSelectItem, {cursor, kItemOption});
        Call(cpu, kSceneFocusMode, {scene, kModeOption});
        Call(cpu, kCursorFocus, {cursor});
        Call(cpu, kSeStart, {scene + kSceneSe, kSeMove});
        g_self = false;
        return 0;
    }
    // up/down: normal move from delete file
    Call(cpu, kCursorMove, {cursor, dir});
    uint32_t now = 0;
    g_api->read32(cursor + kCursorItem, &now);
    if (now == kItemOption) {
        // nowhere to go, stay on ours
        Enter(cpu, cursor);
    }
    return 0;
}

// anything else moving the cursor ends our focus
int OnCursorSelect(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (g_page.open && !g_self) {
        g_page.open = false;
        g_page.out = kOutFrames;
    }
    if (g_focused && !g_self) {
        Restore(cpu, call->args[0]);
    }
    return 1;
}

// a press on ours: no delete file sequence
int OnDecideSequence(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (!g_focused && !g_page.open && g_popup == Popup::None) {
        return 1;
    }
    g_pickScene = call->args[0];
    g_api->read32(g_pickScene + kSceneState, &g_pickState);
    if (g_popup != Popup::None) {
        return 0;
    }
    if (!g_page.open) {
        OpenPage(cpu, g_pickScene);
        return 0;
    }
    const std::string at = g_page.cursor;
    const bool ok = PageDecide(cpu);
    MenuLog("%s picked, %s", at.c_str(), ok ? "ok" : "ignored");
    if (ok) {
        g_page.press = at == Picked() ? 15 : 0;
        Call(cpu, kSeStart, {g_pickScene + kSceneSe, kSeDecide});
    }
    return 0;
}

// b on the page: back to the main menu, skip the file select return
int OnCancelSequence(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (!g_page.open && g_popup == Popup::None) {
        return 1;
    }
    g_pickScene = call->args[0];
    g_api->read32(g_pickScene + kSceneState, &g_pickState);
    g_cancel = true;
    if (g_popup != Popup::None) {
        return 0;
    }
    PageCancel(cpu);
    return 0;
}

int SkipWhileCancel(WcCpu*, const WcHookCall*, void*)
{
    return g_cancel ? 0 : 1;
}

int OnPanelAppear(WcCpu*, const WcHookCall*, void*)
{
    g_menuUp = true;
    return 1;
}

int OnSceneUpdate(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (g_bootError && g_menuUp && g_popup == Popup::None) {
        g_bootError = false;
        OpenPopup(cpu, call->args[0], Popup::Error);
    }
    if (g_pickScene) {
        g_api->write32(g_pickScene + kSceneState, g_pickState);
        g_api->write32(g_pickScene + kSceneDeciding, 0);
        g_pickScene = 0;
    }
    g_cancel = false;
    return 1;
}

} // namespace

void MenuInstall()
{
    g_api->hook_add(kModePanelCt, WC_HOOK_POST, OnPanelBuilt, nullptr, 0);
    g_api->hook_add(kModePanelDt, WC_HOOK_PRE, OnPanelGone, nullptr, 0);
    g_api->hook_add(kModePanelUpdate, WC_HOOK_POST, OnPanelUpdate, nullptr, 0);
    g_api->hook_add(kLayoutContextCt, WC_HOOK_PRE, OnLayoutContext, nullptr, 0);
    g_api->hook_add(kTextTitleMenu, WC_HOOK_PRE, OnTitleText, nullptr, 0);
    g_api->hook_add(kCursorMove, WC_HOOK_PRE, OnCursorMove, nullptr, 0);
    g_api->hook_add(kCursorSelectItem, WC_HOOK_PRE, OnCursorSelect, nullptr, 0);
    g_api->hook_add(kSceneDecideSequence, WC_HOOK_PRE, OnDecideSequence, nullptr, 0);
    g_api->hook_add(kSceneUpdateMain, WC_HOOK_POST, OnSceneUpdate, nullptr, 0);
    g_api->hook_add(kSceneCancelSequence, WC_HOOK_PRE, OnCancelSequence, nullptr, 0);
    g_api->hook_add(kPanelAppear, WC_HOOK_POST, OnPanelAppear, nullptr, 0);
    g_api->hook_add(kFramesBack, WC_HOOK_PRE, SkipWhileCancel, nullptr, 0);
    g_api->hook_add(kSceneUnfocusMode, WC_HOOK_PRE, SkipWhileCancel, nullptr, 0);
    g_api->hook_add(kWiiButtonHide, WC_HOOK_PRE, SkipWhileCancel, nullptr, 0);
    g_api->hook_add(kFileSelectBgm, WC_HOOK_PRE, SkipWhileCancel, nullptr, 0);
    g_api->hook_add(kFrameIconCt, WC_HOOK_PRE, OnFrameIconCt, nullptr, 0);
    for (uint32_t pick : kFrameIconPicks) {
        g_api->hook_add(pick, WC_HOOK_PRE, OnFrameIconPick, nullptr, 0);
    }
}
