// online button + online page on the main menu
// button: 4th scn::titlemenunew::Option, layout "Online", hung off unused GourmetN
// borrows cursor item 16 (delete file) while focused
// page: 2nd ModeSelectBase on the same parent, pills on items 15/14

#include "lobby.h"
#include "wc_mod_api.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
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
constexpr uint32_t kCursorSetShape = 0x80662168; // (this, item)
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
constexpr uint32_t kModeSound = 6;
constexpr uint32_t kModeTheater = 7;
constexpr uint32_t kItemSound = 14;
constexpr uint32_t kItemTheater = 15;
constexpr uint32_t kModeRooms = 5;
constexpr uint32_t kModeHelp = 9;
constexpr uint32_t kItemRooms = 13;
constexpr uint32_t kItemHelp = 17;
constexpr uint32_t kRoomPills = 4;
// borrowed cursor items, each with the mode to hand back to
constexpr uint32_t kRoomItems[kRoomPills] = {kItemTheater, kItemSound, kItemRooms, kItemHelp};
constexpr uint32_t kRoomModes[kRoomPills] = {kModeTheater, kModeSound, kModeRooms, kModeHelp};
constexpr uint32_t kKindOption = 2;
// room view
constexpr float kIconX = -180.0f;
constexpr float kIconScale = 0.8f;
constexpr float kRowTop = 118.0f;
constexpr float kRowStep = 58.0f;
constexpr float kRowScale = 1.0f;
constexpr float kBottomY = -128.0f;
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
    uint32_t sOnlinePage = 0; // page pills, fitted text
    uint32_t sOnlineWide = 0; // player rows, 3-slice
    uint32_t sArchive = 0; // "titlemenunew/Main"
    uint32_t sModeBase = 0;
    uint32_t sOpen = 0;
    uint32_t sClose = 0;
    uint32_t sTitleN = 0;  // "OptionTitleN"
    uint32_t sShadowN = 0; // "Titlehadow04"
    uint32_t sMainTitle = 0; // "ModeSelectTitle"
    uint32_t wOnline = 0;
    uint32_t wHost = 0;
    uint32_t wJoin = 0;
    uint32_t wStart = 0;
    uint32_t wWaiting = 0;
    uint32_t wSearching = 0;
    uint32_t wJoined = 0;
    uint32_t wStatus = 0; // 32 wchars
    uint32_t wRestart = 0;
    uint32_t wError = 0;
    uint32_t sRoomPane[kRoomPills] = {};
    uint32_t wRoom[kRoomPills] = {}; // 32 wchars each
    uint32_t sIcon[kRoomPills] = {}; // "OnlineKirbyN"
    uint32_t sNamePane[kRoomPills] = {};
    uint32_t wName[kRoomPills] = {};
    uint32_t wPing[kRoomPills] = {};
    uint32_t sTopN = 0;
    uint32_t sTransN = 0;
    uint32_t sModeN = 0;
    uint32_t sModeIcon = 0;
    uint32_t sDisc = 0; // "OnlineDisc"
};
Scratch s;

struct Page {
    uint32_t layout = 0;
    uint32_t host = 0;
    uint32_t join = 0;
    uint32_t rooms[kRoomPills] = {};
    std::string roomText[kRoomPills];
    bool roomShown[kRoomPills] = {};
    // player rows: wide pill, kirby icon in player color
    uint32_t names[kRoomPills] = {};
    uint32_t icons[kRoomPills] = {};
    std::string nameText[kRoomPills];
    std::string pingText[kRoomPills];
    bool nameShown[kRoomPills] = {};
    bool open = false;
    bool browse = false;
    // in a room: player rows, one pill at the bottom
    bool room = false;
    // index into the current pills
    uint32_t sel = 0;
};
Page g_page;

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
// host restart prompt, or a lost connection
enum class Popup { None, HostStart, Error };
Popup g_popup = Popup::None;
uint32_t g_popupScene = 0;
// back from a dropped session, show once the main menu is up
bool g_bootError = false;
bool g_menuUp = false;
std::string g_status;
// host pill: waiting until start is possible
int g_hostLabel = -1;

uint32_t g_panel = 0;
uint32_t g_online = 0;
uint32_t g_alloc = 0;
bool g_building = false;
// layout swapped in for Option while building
uint32_t g_buildLayout = 0;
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
    str(s.sOnlinePage, "OnlinePage");
    str(s.sOnlineWide, "OnlineWide");
    str(s.sArchive, "titlemenunew/Main");
    str(s.sModeBase, "ModeSelectBase");
    str(s.sOpen, "Open");
    str(s.sClose, "Close");
    str(s.sTitleN, "OptionTitleN");
    str(s.sShadowN, "Titlehadow04");
    str(s.sMainTitle, "ModeSelectTitle");
    wide(s.wOnline, "Online");
    wide(s.wHost, "Host Game");
    wide(s.wJoin, "Join Game");
    wide(s.wStart, "Start Game");
    wide(s.wWaiting, "Waiting");
    wide(s.wSearching, "Joining");
    wide(s.wJoined, "Joined");
    wide(s.wRestart, "The game must be restarted\nto start Online mode.");
    wide(s.wError, "A communication error\nhas occurred.");
    str(s.sRoomPane[0], "OptionN");
    str(s.sRoomPane[1], "GourmetN");
    // bungy/gun are moved by the open anim
    str(s.sRoomPane[2], "NormalN");
    str(s.sRoomPane[3], "ExtraN");
    str(s.sNamePane[0], "NormalOnlyN");
    str(s.sNamePane[1], "KakutouN0");
    str(s.sNamePane[2], "KakutouN1");
    str(s.sNamePane[3], "ShinKakutouN");
    str(s.sIcon[0], "OnlineKirby1");
    str(s.sIcon[1], "OnlineKirby2");
    str(s.sIcon[2], "OnlineKirby3");
    str(s.sIcon[3], "OnlineKirby4");
    str(s.sTopN, "TopN");
    str(s.sTransN, "TransN");
    str(s.sModeN, "ModeN");
    str(s.sModeIcon, "ModeSelectIcon");
    str(s.sDisc, "OnlineDisc");
    s.wStatus = at;
    at += 64;
    for (uint32_t& w : s.wRoom) {
        w = at;
        at += 64;
    }
    for (uint32_t& w : s.wName) {
        w = at;
        at += 64;
    }
    for (uint32_t& w : s.wPing) {
        w = at;
        at += 32;
    }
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

void MovePaneScaled(WcCpu* cpu, uint32_t layout, uint32_t name, float x, float y, float scale)
{
    Call(cpu, kLayoutPane, {s.pane, layout, name});
    PutF32(s.vec, x);
    PutF32(s.vec + 4, y);
    PutF32(s.vec + 8, 0.0f);
    Call(cpu, kPaneSetTrans, {s.pane, s.vec});
    PutF32(s.vec, scale);
    PutF32(s.vec + 4, scale);
    Call(cpu, kPaneSetScale, {s.pane, s.vec});
    Drop(cpu, s.pane);
}

// pink star pill under a pane of layout
uint32_t MakePill(WcCpu* cpu, uint32_t alloc, uint32_t syncer, uint32_t layout, uint32_t paneName, uint32_t look)
{
    const uint32_t obj = Call(cpu, kNewAlloc, {kOptionSize, alloc});
    if (!obj) {
        return 0;
    }
    Call(cpu, kLayoutPane, {s.pane, layout, paneName});
    g_building = true;
    g_buildLayout = look;
    Call(cpu, kOptionCt, {obj, alloc, s.pane, kKindOption, syncer});
    g_buildLayout = 0;
    g_building = false;
    Drop(cpu, s.pane);
    return obj;
}

void SetPillText(WcCpu* cpu, uint32_t pill, uint32_t wtext)
{
    for (uint32_t name : {s.sTitleN, s.sShadowN}) {
        Call(cpu, kLayoutPane, {s.pane, pill + 404, name});
        Call(cpu, kPaneSetText, {s.pane, wtext});
        Drop(cpu, s.pane);
    }
}

// one text pane of a pill
void SetPillPane(WcCpu* cpu, uint32_t pill, uint32_t name, uint32_t wtext)
{
    Call(cpu, kLayoutPane, {s.pane, pill + 404, name});
    Call(cpu, kPaneSetText, {s.pane, wtext});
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

void BuildPage(WcCpu* cpu, uint32_t alloc, uint32_t parent, uint32_t syncer)
{
    const uint32_t layout = Call(cpu, kNewAlloc, {kLayoutSize, alloc});
    if (!layout) {
        return;
    }
    Call(cpu, kLayoutContextCt, {s.ctx, s.sArchive, s.sModeBase, alloc});
    Call(cpu, kLayoutCt, {layout, s.ctx});
    Call(cpu, kLayoutSetParent, {layout, parent});
    SetRootVisible(cpu, layout, false);
    g_page.layout = layout;
    MovePaneScaled(cpu, layout, s.sTheater, -150.0f, 30.0f, 1.35f);
    MovePaneScaled(cpu, layout, s.sSound, 150.0f, 30.0f, 1.35f);
    g_page.host = MakePill(cpu, alloc, syncer, layout, s.sTheater, s.sOnlinePage);
    g_page.join = MakePill(cpu, alloc, syncer, layout, s.sSound, s.sOnlinePage);
    if (g_page.host) {
        SetPillText(cpu, g_page.host, s.wHost);
    }
    if (g_page.join) {
        SetPillText(cpu, g_page.join, s.wJoin);
    }
    for (uint32_t i = 0; i < kRoomPills; ++i) {
        MovePaneScaled(cpu, layout, s.sRoomPane[i], 0.0f, 95.0f - 62.0f * static_cast<float>(i), 1.2f);
        g_page.rooms[i] = MakePill(cpu, alloc, syncer, layout, s.sRoomPane[i], s.sOnlinePage);
        SetPaneVisible(cpu, layout, s.sRoomPane[i], false);
        MovePaneScaled(cpu, layout, s.sNamePane[i], 0.0f, kRowTop - kRowStep * static_cast<float>(i), kRowScale);
        g_page.names[i] = MakePill(cpu, alloc, syncer, layout, s.sNamePane[i], s.sOnlineWide);
        SetPaneVisible(cpu, layout, s.sNamePane[i], false);
        // icon left of the row pill
        const uint32_t icon = Call(cpu, kNewAlloc, {kLayoutSize, alloc});
        if (!icon) {
            continue;
        }
        Call(cpu, kLayoutContextCt, {s.ctx, s.sArchive, s.sIcon[i], alloc});
        Call(cpu, kLayoutCt, {icon, s.ctx});
        Call(cpu, kLayoutPane, {s.pane, layout, s.sNamePane[i]});
        Call(cpu, kLayoutSetParent, {icon, s.pane});
        Drop(cpu, s.pane);
        MovePaneScaled(cpu, icon, s.sTopN, kIconX, 0.0f, kIconScale);
        SetRootVisible(cpu, icon, false);
        g_page.icons[i] = icon;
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
    MovePane(cpu, panel, s.sGourmet, 258.0f, -127.0f);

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
    BuildPage(cpu, alloc, call->args[2], syncer);
    BuildDisc(cpu, alloc);
    if (LobbyTakeBootError()) {
        g_bootError = true;
    }
    MenuLog("online button at %08x, page %08x", obj, g_page.layout);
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
    FreePill(cpu, g_online);
    FreePill(cpu, g_page.host);
    FreePill(cpu, g_page.join);
    for (uint32_t pill : g_page.rooms) {
        FreePill(cpu, pill);
    }
    for (uint32_t pill : g_page.names) {
        FreePill(cpu, pill);
    }
    for (uint32_t icon : g_page.icons) {
        if (icon) {
            Call(cpu, kLayoutDt, {icon, 0xFFFFFFFFu});
            FreeWithAllocator(cpu, icon);
        }
    }
    if (g_page.layout) {
        Call(cpu, kLayoutDt, {g_page.layout, 0xFFFFFFFFu});
        FreeWithAllocator(cpu, g_page.layout);
    }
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
void EnterBrowse(WcCpu* cpu);
void LeaveBrowse(WcCpu* cpu);
void RefreshRooms(WcCpu* cpu);
void RefreshRoom(WcCpu* cpu);
void EnterRoom(WcCpu* cpu);
void LeaveRoom(WcCpu* cpu);

void ResetPills(WcCpu* cpu)
{
    if (g_page.host) {
        SetPillText(cpu, g_page.host, s.wHost);
    }
    if (g_page.join) {
        SetPillText(cpu, g_page.join, s.wJoin);
    }
}

std::string StatusText()
{
    // banner fits about 13 characters
    switch (LobbyCurrentPhase()) {
    case LobbyPhase::Hosting:
        return "Opening room";
    case LobbyPhase::Browsing:
        return "Rooms";
    case LobbyPhase::Searching:
        return "Joining";
    case LobbyPhase::InRoom:
        if (LobbyReady() < LobbyPlayers()) {
            return "Connecting";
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
    Call(cpu, kPaneSetText, {s.pane, kind == Popup::Error ? s.wError : s.wRestart});
    Drop(cpu, s.pane);
    Call(cpu, kLayoutRoot, {s.pane, msg});
    Call(cpu, kPaneShow, {s.pane});
    Drop(cpu, s.pane);
    Call(cpu, kLayoutPlay, {msg, kStrOpen});
    Call(cpu, kWiiButtonBlink, {msg + kUnlockButton});
    g_api->write32(msg + kUnlockState, 1);
    g_popup = kind;
    MenuLog(kind == Popup::Error ? "error window up" : "restart prompt up");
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
        LeaveRoom(cpu);
        LeaveBrowse(cpu);
        OpenPopup(cpu, g_pageScene, Popup::Error);
        return;
    }
    if (note == LobbyNote::Lost) {
        MenuLog("lost the matchmaker");
        LeaveRoom(cpu);
        LeaveBrowse(cpu);
        ResetPills(cpu);
    }
    if (note == LobbyNote::JoinFailed) {
        MenuLog("couldn't join, back to the list");
        ResetPills(cpu);
        EnterBrowse(cpu);
    }
    const bool inRoom = LobbyCurrentPhase() == LobbyPhase::InRoom;
    if (inRoom && !g_page.room) {
        LeaveBrowse(cpu);
        EnterRoom(cpu);
    } else if (!inRoom && g_page.room) {
        LeaveRoom(cpu);
    }
    if (g_page.room) {
        RefreshRoom(cpu);
    }
    if (g_page.browse) {
        RefreshRooms(cpu);
    }
    if (LobbyCurrentPhase() == LobbyPhase::InRoom && !LobbyIsHost()) {
        SetPillText(cpu, g_page.join, s.wJoined);
    }
    if (LobbyIsHost()) {
        const int label = LobbyCanStart() ? 1 : 0;
        if (label != g_hostLabel) {
            g_hostLabel = label;
            SetPillText(cpu, g_page.host, label ? s.wStart : s.wWaiting);
        }
    } else {
        g_hostLabel = -1;
    }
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
    if (g_page.layout) {
        Call(cpu, kLayoutUpdate, {g_page.layout});
    }
    for (uint32_t pill : {g_page.host, g_page.join}) {
        if (pill) {
            Call(cpu, kOptionUpdate, {pill});
        }
    }
    for (uint32_t pill : g_page.rooms) {
        if (pill) {
            Call(cpu, kOptionUpdate, {pill});
        }
    }
    for (uint32_t pill : g_page.names) {
        if (pill) {
            Call(cpu, kOptionUpdate, {pill});
        }
    }
    return 1;
}

// layout name swap while ours is built
int OnLayoutContext(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (g_building && GuestStringIs(call->args[2], "Option")) {
        g_api->gpr_set(cpu, 5, g_buildLayout ? g_buildLayout : s.sOnline);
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
    g_self = false;
    g_focused = false;
    MenuLog("focus back to delete file");
}

void SetItemPane(WcCpu* cpu, uint32_t cursor, uint32_t item, uint32_t pill)
{
    Call(cpu, kOptionCursorParent, {s.cursor, pill});
    Call(cpu, kCursorSetPos, {cursor, item, s.cursor});
    Drop(cpu, s.cursor);
}

void ResetItemPane(WcCpu* cpu, uint32_t cursor, uint32_t item, uint32_t mode)
{
    Call(cpu, kModePanelCursorParent, {s.cursor, g_panel, mode});
    Call(cpu, kCursorSetPos, {cursor, item, s.cursor});
    Drop(cpu, s.cursor);
}

uint32_t SlotCount()
{
    if (g_page.room) {
        return 1;
    }
    if (!g_page.browse) {
        return 2;
    }
    const uint32_t n = static_cast<uint32_t>(LobbyRooms().size());
    return n == 0 ? 1 : (n < kRoomPills ? n : kRoomPills);
}

uint32_t ItemAt(uint32_t i)
{
    if (g_page.room) {
        return LobbyIsHost() ? kItemTheater : kItemSound;
    }
    return g_page.browse ? kRoomItems[i] : (i == 0 ? kItemTheater : kItemSound);
}

uint32_t PillAt(uint32_t i)
{
    if (g_page.room) {
        return LobbyIsHost() ? g_page.host : g_page.join;
    }
    return g_page.browse ? g_page.rooms[i] : (i == 0 ? g_page.host : g_page.join);
}

void Select(WcCpu* cpu, uint32_t cursor, uint32_t next)
{
    g_self = true;
    Call(cpu, kOptionUnfocus, {PillAt(g_page.sel)});
    Call(cpu, kCursorSelectItem, {cursor, ItemAt(next)});
    // pills are delete file shaped
    Call(cpu, kCursorSetShape, {cursor, kItemOption});
    Call(cpu, kCursorFocus, {cursor});
    Call(cpu, kOptionFocus, {PillAt(next)});
    g_self = false;
    g_page.sel = next;
}

void OpenPage(WcCpu* cpu, uint32_t scene)
{
    if (!g_page.layout || !g_page.host || !g_page.join) {
        return;
    }
    const uint32_t cursor = scene + kCursorInScene;
    g_self = true;
    Call(cpu, kOptionUnfocus, {g_online});
    Call(cpu, kPanelDisappear, {g_panel, 0});
    SetRootVisible(cpu, g_page.layout, true);
    Call(cpu, kLayoutPlay, {g_page.layout, s.sOpen});
    Call(cpu, kFrameUpSetText, {scene + kFrameUpInScene, s.wOnline});
    SetItemPane(cpu, cursor, kItemTheater, g_page.host);
    SetItemPane(cpu, cursor, kItemSound, g_page.join);
    g_self = false;
    g_page.open = true;
    g_page.browse = false;
    g_page.sel = 0;
    Select(cpu, cursor, 0);
    g_pageScene = scene;
    g_status = "Online";
    MenuLog("online page open");
}

// room labels and which pills show
void RefreshRooms(WcCpu* cpu)
{
    const auto& rooms = LobbyRooms();
    const uint32_t shown = SlotCount();
    for (uint32_t i = 0; i < kRoomPills; ++i) {
        std::string text;
        if (i < rooms.size()) {
            text = LobbyCodeText(rooms[i].code) + "  " + std::to_string(rooms[i].players) + "/" +
                   std::to_string(rooms[i].cap);
        } else if (i == 0) {
            // narrow space in this font
            text = "No  rooms";
        }
        const bool visible = i < shown;
        if (visible != g_page.roomShown[i]) {
            g_page.roomShown[i] = visible;
            SetPaneVisible(cpu, g_page.layout, s.sRoomPane[i], visible);
        }
        if (text != g_page.roomText[i]) {
            g_page.roomText[i] = text;
            PutWide(s.wRoom[i], text.c_str());
            SetPillText(cpu, g_page.rooms[i], s.wRoom[i]);
        }
    }
    if (g_page.sel >= shown) {
        Select(cpu, g_pageScene + kCursorInScene, shown - 1);
    }
}

// player rows: name, color icon
void RefreshRoom(WcCpu* cpu)
{
    const auto names = LobbyNames();
    const auto pings = LobbyPings();
    for (uint32_t i = 0; i < kRoomPills; ++i) {
        const bool visible = i < names.size();
        if (visible != g_page.nameShown[i]) {
            g_page.nameShown[i] = visible;
            SetPaneVisible(cpu, g_page.layout, s.sNamePane[i], visible);
            if (g_page.icons[i]) {
                SetRootVisible(cpu, g_page.icons[i], visible);
            }
        }
        const std::string text = visible ? names[i] : "";
        if (text != g_page.nameText[i] && g_page.names[i]) {
            g_page.nameText[i] = text;
            PutWide(s.wName[i], text.c_str());
            // shadow pane is the visible one, title holds the ping
            SetPillPane(cpu, g_page.names[i], s.sShadowN, s.wName[i]);
        }
        const int ms = i < pings.size() ? pings[i] : -1;
        const std::string ping = ms < 0 ? "" : std::to_string(std::min(ms, 999)) + "ms";
        if (ping != g_page.pingText[i] && g_page.names[i]) {
            g_page.pingText[i] = ping;
            PutWide(s.wPing[i], ping.c_str());
            SetPillPane(cpu, g_page.names[i], s.sTitleN, s.wPing[i]);
        }
    }
}

void EnterRoom(WcCpu* cpu)
{
    const uint32_t cursor = g_pageScene + kCursorInScene;
    const bool host = LobbyIsHost();
    g_self = true;
    Call(cpu, kOptionUnfocus, {PillAt(g_page.sel)});
    SetPaneVisible(cpu, g_page.layout, host ? s.sSound : s.sTheater, false);
    MovePaneScaled(cpu, g_page.layout, host ? s.sTheater : s.sSound, 0.0f, kBottomY, 1.2f);
    g_self = false;
    g_page.room = true;
    g_page.sel = 0;
    // force the first refresh to set every row
    const size_t count = LobbyNames().size();
    for (uint32_t i = 0; i < kRoomPills; ++i) {
        g_page.nameText[i] = "?";
        g_page.pingText[i] = "?";
        g_page.nameShown[i] = !(i < count);
    }
    RefreshRoom(cpu);
    Select(cpu, cursor, 0);
    MenuLog("room view open");
}

void LeaveRoom(WcCpu* cpu)
{
    if (!g_page.room) {
        return;
    }
    const uint32_t cursor = g_pageScene + kCursorInScene;
    g_self = true;
    Call(cpu, kOptionUnfocus, {PillAt(g_page.sel)});
    for (uint32_t i = 0; i < kRoomPills; ++i) {
        SetPaneVisible(cpu, g_page.layout, s.sNamePane[i], false);
        if (g_page.icons[i]) {
            SetRootVisible(cpu, g_page.icons[i], false);
        }
        g_page.nameShown[i] = false;
    }
    MovePaneScaled(cpu, g_page.layout, s.sTheater, -150.0f, 30.0f, 1.35f);
    MovePaneScaled(cpu, g_page.layout, s.sSound, 150.0f, 30.0f, 1.35f);
    SetPaneVisible(cpu, g_page.layout, s.sTheater, true);
    SetPaneVisible(cpu, g_page.layout, s.sSound, true);
    g_self = false;
    g_page.room = false;
    g_page.sel = 0;
    ResetPills(cpu);
    Select(cpu, cursor, 0);
    MenuLog("room view closed");
}

void EnterBrowse(WcCpu* cpu)
{
    const uint32_t cursor = g_pageScene + kCursorInScene;
    g_self = true;
    Call(cpu, kOptionUnfocus, {PillAt(g_page.sel)});
    SetPaneVisible(cpu, g_page.layout, s.sTheater, false);
    SetPaneVisible(cpu, g_page.layout, s.sSound, false);
    for (uint32_t i = 0; i < kRoomPills; ++i) {
        SetItemPane(cpu, cursor, kRoomItems[i], g_page.rooms[i]);
        g_page.roomText[i] = "?";
        g_page.roomShown[i] = false;
    }
    g_self = false;
    g_page.browse = true;
    g_page.sel = 0;
    RefreshRooms(cpu);
    Select(cpu, cursor, 0);
    MenuLog("room browser open");
}

void LeaveBrowse(WcCpu* cpu)
{
    if (!g_page.browse) {
        return;
    }
    const uint32_t cursor = g_pageScene + kCursorInScene;
    g_self = true;
    Call(cpu, kOptionUnfocus, {PillAt(g_page.sel)});
    for (uint32_t i = 0; i < kRoomPills; ++i) {
        SetPaneVisible(cpu, g_page.layout, s.sRoomPane[i], false);
        g_page.roomShown[i] = false;
    }
    SetPaneVisible(cpu, g_page.layout, s.sTheater, true);
    SetPaneVisible(cpu, g_page.layout, s.sSound, true);
    SetItemPane(cpu, cursor, kItemTheater, g_page.host);
    SetItemPane(cpu, cursor, kItemSound, g_page.join);
    ResetItemPane(cpu, cursor, kItemRooms, kModeRooms);
    ResetItemPane(cpu, cursor, kItemHelp, kModeHelp);
    g_self = false;
    g_page.browse = false;
    // back on join
    g_page.sel = 1;
    Call(cpu, kCursorSelectItem, {cursor, kItemSound});
    Call(cpu, kCursorSetShape, {cursor, kItemOption});
    Call(cpu, kCursorFocus, {cursor});
    Call(cpu, kOptionFocus, {g_page.join});
    MenuLog("room browser closed");
}

void ClosePage(WcCpu* cpu, uint32_t scene)
{
    const uint32_t cursor = scene + kCursorInScene;
    DropPopup(cpu);
    LeaveRoom(cpu);
    LeaveBrowse(cpu);
    LobbyLeave();
    ResetPills(cpu);
    g_self = true;
    Call(cpu, kOptionUnfocus, {PillAt(g_page.sel)});
    Call(cpu, kLayoutPlay, {g_page.layout, s.sClose});
    Call(cpu, kPanelAppear, {g_panel, 0});
    const uint32_t title = Call(cpu, kTextTitleMenu, {s.sMainTitle});
    Call(cpu, kFrameUpSetText, {scene + kFrameUpInScene, title});
    ResetItemPane(cpu, cursor, kItemTheater, kModeTheater);
    ResetItemPane(cpu, cursor, kItemSound, kModeSound);
    // back onto the online button
    Call(cpu, kCursorSelectItem, {cursor, kItemOption});
    Call(cpu, kCursorFocus, {cursor});
    Call(cpu, kOptionFocus, {g_online});
    g_self = false;
    g_page.open = false;
    MenuLog("online page closed");
}

// left/right on host/join, up/down on rooms
int PageMove(WcCpu* cpu, uint32_t cursor, uint32_t dir)
{
    const uint32_t count = SlotCount();
    uint32_t next = g_page.sel;
    const bool back = g_page.browse ? dir == kUp : dir == kLeft;
    const bool fwd = g_page.browse ? dir == kDown : dir == kRight;
    if (fwd && next + 1 < count) {
        ++next;
    } else if (back && next > 0) {
        --next;
    }
    if (next != g_page.sel) {
        Select(cpu, cursor, next);
    }
    return 0;
}

int OnCursorMove(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (g_popup != Popup::None) {
        return 0;
    }
    if (g_page.open) {
        return PageMove(cpu, call->args[0], call->args[1]);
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
    const LobbyPhase phase = LobbyCurrentPhase();
    bool ok = false;
    if (g_page.room) {
        if (LobbyIsHost() && LobbyCanStart()) {
            OpenPopup(cpu, g_pickScene, Popup::HostStart);
            Call(cpu, kSeStart, {g_pickScene + kSceneSe, kSeDecide});
        }
        return 0;
    }
    if (g_page.browse) {
        const auto& rooms = LobbyRooms();
        if (g_page.sel < rooms.size()) {
            LobbyJoinCode(rooms[g_page.sel].code);
            LeaveBrowse(cpu);
            SetPillText(cpu, g_page.join, s.wSearching);
            ok = true;
        }
        MenuLog("room %u picked, %s", g_page.sel, ok ? "ok" : "ignored");
    } else if (g_page.sel == 0) {
        if (phase == LobbyPhase::Idle) {
            ok = LobbyHost();
            if (ok) {
                g_hostLabel = 0;
                SetPillText(cpu, g_page.host, s.wWaiting);
            }
        } else if (LobbyIsHost() && LobbyCanStart()) {
            OpenPopup(cpu, g_pickScene, Popup::HostStart);
            ok = true;
        }
    } else if (phase == LobbyPhase::Idle) {
        ok = LobbyBrowse();
        if (ok) {
            EnterBrowse(cpu);
        }
    }
    if (!g_page.browse || !ok) {
        MenuLog("%s picked, %s", g_page.sel == 0 ? "host" : "join", ok ? "ok" : "ignored");
    }
    if (ok) {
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
    if (g_page.browse) {
        LobbyLeave();
        LeaveBrowse(cpu);
        ResetPills(cpu);
        return 0;
    }
    if (g_page.room) {
        LobbyLeave();
        LeaveRoom(cpu);
        return 0;
    }
    ClosePage(cpu, g_pickScene);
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
