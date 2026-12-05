// sysui_skin.cpp - Re:Fine: the console's system screens (the save data list and its dialogs) drawn by the port, in
// the "AQUA DECK" style (2026-11-23, docs/diseno_sysui.md), third take: deep and 3D like the first one the author liked,
// with room, panes of glass whose edges are smoothed inside their own pictures (gen:glass), the save's icon near its
// real size and what the save holds under it.
//
// sysui (libs/system/sysui.c, patch 0198) still owns the screens: the pad, the cursor and the answers to the game.
// With g_sysui_host set it hands the backend a clear frame and this draws instead, with RmlUi in the menu's
// context (ui/sysui.rml, ui/sysui.rcss). Every frame sysui_view says what is open; everything that moves is worked
// out here from the real clock, so it is the same at 30 and at 240 fps. REFINE_SYSUI_SKIN=0 keeps sysui's own
// plain drawing.

#include "sysui_skin.h"
#include "external/ps3recomp/libs/system/sysui.h"

#include <RmlUi/Core.h>
#include <windows.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <vector>

extern "C" volatile long g_port_overlay_active;
extern "C" const char* ppu_vfs_root;
extern "C" int pad_last_device(void);   // cellPad.c (0200): PAD_DEV_* of port_overlay.h, -1 before anything

namespace {

// cellMsgDialog's type bits (the dialog's buttons and bars), as sysui reads them.
constexpr uint32_t kBtnMask = 0x30, kBtnYesNo = 0x10, kBtnOk = 0x20;
constexpr uint32_t kBarSingle = 0x1000, kBarDouble = 0x2000;

constexpr double kExit = 0.32;            // seconds the room takes to go
constexpr double kGrace = 0.15;           // ...after waiting this long for the next screen (list -> "Load this data?")
constexpr int kBokeh = 6, kBubbles = 9;

// The panes of glass (rml_d3d12.cpp, gen_glass): size in pixels at 1080 lines, radius, fill top and bottom, border,
// border width, sheen. 2 pixels of each side are the smoothed edge, so a pane is its box plus 2 dp all round.
const char* const kCard    = "gen:glass:724:154:24:FFFFFF26:7FE8FF0A:CFFBF75C:2:26";
const char* const kCardSel = "gen:glass:724:154:24:7FE8FF4D:39C5BB21:E6FFFDEB:2:46";
const char* const kPanel   = "gen:glass:750:760:34:CFFBF721:04121C73:CFFBF766:2:20";
const char* const kFoot    = "gen:glass:624:72:34:FFFFFF21:04121C66:CFFBF759:2:22";
const char* const kMsg     = "gen:glass:1004:474:34:12465399:04121CF2:CFFBF7B3:2:30";
const char* const kBtnYes  = "gen:glass:224:68:32:46D2C8FF:1C9E96FF:E6FFFDE6:2:50";
const char* const kBtnNo   = "gen:glass:224:68:32:FFFFFF26:FFFFFF0A:CFFBF770:2:20";

Rml::ElementDocument* g_doc;
SysuiView g_v, g_in;                      // the screen drawn, and what sysui last said (about 50 KB each)
long g_gen = -1;
int g_kind;                               // what is drawn: SYSUI_VIEW_*
double g_open_t = -1, g_close_t = -1, g_kind_t, g_sel_t, g_last_t;
int g_cursor = -1, g_rows = -1;
float g_pos;                              // the wheel, eased towards the cursor
float g_bar[2];
std::vector<Rml::Element*> g_cards;
struct Light { float x, y, size, fx, fy, ax, ay, phase; Rml::Element* e; } g_bok[kBokeh];
struct Bubble { float x, speed, size, phase, sway; Rml::Element* e; } g_bub[kBubbles];
int g_clock_sec = -1;
int g_dev = -2;                           // the device the icons show
float g_ratio;                            // dp to pixels, for the size pictures are made at
bool g_icons;                             // the icon pack is next to the game (ui/icons)

// The buttons each device shows: confirm (the PS3's cross), back (circle) and the two of moving up and down. On a
// Nintendo pad the cross is the bottom button, B; the keyboard shows the default keys (cellPad.c's layout: Enter,
// Backspace and the arrows). kt: the text shown instead when the icons are not there.
struct DevIcons { const char *ok, *back, *move1, *move2, *t_ok, *t_back, *t_move; };
const DevIcons kDevIcons[5] = {
    {"T_Enter_Key_White.png", "T_BackSpace_Key_White.png", "T_Up_Key_White.png", "T_Down_Key_White.png", "Enter", "Bksp", "Up/Dn"},
    {"T_P4_Cross_Color_Light.png", "T_P4_Circle_Color_Light.png", "T_P4_Dpad_Y_Light.png", nullptr, "X", "O", "Up/Dn"},
    {"T_P5_Cross_Color_Light.png", "T_P5_Circle_Color_Light.png", "T_P5_Dpad_Y_Light.png", nullptr, "X", "O", "Up/Dn"},
    {"T_X_A_Color_Light.png", "T_X_B_Color_Light.png", "T_X_Dpad_Y_Light.png", nullptr, "A", "B", "Up/Dn"},
    {"T_S_B_Light.png", "T_S_A_Light.png", "T_S_Dpad_Y_Light.png", nullptr, "B", "A", "Up/Dn"},
};

double clamp01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
double out_cubic(double t) { t = clamp01(t); return 1 - (1 - t) * (1 - t) * (1 - t); }
double out_expo(double t) { t = clamp01(t); return t >= 1 ? 1 : 1 - std::pow(2.0, -10 * t); }
double out_back(double t) { t = clamp01(t); const double c = 1.3, u = t - 1; return 1 + (c + 1) * u * u * u + c * u * u; }
double in_cubic(double t) { t = clamp01(t); return t * t * t; }

Rml::Element* el(const char* id) { return g_doc ? g_doc->GetElementById(id) : nullptr; }
void prop(Rml::Element* e, const char* name, const char* fmt, ...)
{
    if (!e) return;
    char b[320];
    va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    e->SetProperty(name, b);
}
void prop(const char* id, const char* name, const char* fmt, ...)
{
    Rml::Element* e = el(id);
    if (!e) return;
    char b[320];
    va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    e->SetProperty(name, b);
}
void place(const char* id, double x, double y, double opacity)
{
    prop(id, "transform", "translate(%.1fdp, %.1fdp)", x, y);
    prop(id, "opacity", "%.3f", opacity);
}
void text(const char* id, const std::string& s) { if (Rml::Element* e = el(id)) e->SetInnerRML(Rml::StringUtilities::EncodeRml(s)); }
void shown(const char* id, bool on, const char* how = "block") { if (Rml::Element* e = el(id)) e->SetProperty("display", on ? how : "none"); }
void src(Rml::Element* e, const std::string& s) { if (e && e->GetAttribute<Rml::String>("src", "") != s) e->SetAttribute("src", s); }

// ---- what a save of F holds (2026-11-23, read from SECURE.BIN; docs/diseno_sysui.md has how it was found) --------
// The system data is plain on the user's disk. Found by its known values (the author's results screens): the DIVA points
// at 0x160, the last song played (PV number) at 0x168 and its difficulty at 0x16C; one block of 0x3A0 bytes per PV from
// 600 at 0x7910, in it one record of 0xD0 bytes per difficulty (Easy..Extreme) from +0x48: +0 the high score, +4 the
// max combo, +8 the grade (whole percent). The blocks are a list in pv_db's order: each ends with the number of the
// next PV at +0x324 (-1 after the last; free blocks follow, room for more songs), so the first block's is 601.
// Not found yet (so not shown): the clear rank of a record, the modules owned and the game's own percent complete.
struct SaveStats { bool ok; unsigned diva; int played, records, best_grade, best_pv, best_diff, last_pv, last_diff; };
constexpr size_t kSaveSize = 165984;
constexpr unsigned kPvBase = 0x7910, kPvStride = 0x3A0, kRecFirst = 0x48, kRecStride = 0xD0;

unsigned be32(const unsigned char* p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }

SaveStats read_stats(const std::string& icon_path)
{
    SaveStats s = {};
    const size_t cut = icon_path.find_last_of("/\\");
    if (cut == std::string::npos || icon_path.find("NPUB31241_SYSTEM") == std::string::npos) return s;   // F's system data only
    FILE* f = fopen((icon_path.substr(0, cut + 1) + "SECURE.BIN").c_str(), "rb");
    if (!f) return s;
    std::vector<unsigned char> d(kSaveSize + 1);
    const size_t n = fread(d.data(), 1, d.size(), f);
    fclose(f);
    if (n != kSaveSize || be32(&d[kPvBase + 0x324]) != 601) return s;          // not the layout read above
    s.diva = be32(&d[0x160]);
    s.last_pv = (int)be32(&d[0x168]);
    s.last_diff = (int)be32(&d[0x16C]);
    // Walk the list: block n is the PV the block before named (600 for the first). There is no PV 643, so a
    // block's number is not pv - 600 (the first take counted 642 and stopped there).
    int pv = 600;
    for (int n = 0; n < 128 && pv >= 600 && pv < 1000; n++) {
        const size_t blk = kPvBase + (size_t)n * kPvStride;
        if (blk + kPvStride > kSaveSize) break;
        const int next = (int)be32(&d[blk + 0x324]);
        bool any = false;
        for (int df = 0; df < 4; df++) {
            const unsigned char* r = &d[blk + kRecFirst + df * kRecStride];
            const unsigned score = be32(r), grade = be32(r + 8);
            if (!score) continue;
            any = true;
            s.records++;
            if ((int)grade > s.best_grade && grade <= 100) { s.best_grade = (int)grade; s.best_pv = pv; s.best_diff = df; }
        }
        if (any) s.played++;
        pv = next;                                   // -1 after the last song
    }
    s.ok = true;
    return s;
}

// The songs' names, from pv_db.txt on the user's disc (pv_NNN.song_name=...), read once.
std::map<int, std::string> g_names;
int g_pv_total;
void load_names()
{
    if (!g_names.empty() || !ppu_vfs_root) return;
    FILE* f = fopen((std::string(ppu_vfs_root) + "/PS3_GAME/USRDIR/rom/pv_db.txt").c_str(), "rb");
    if (!f) return;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        int pv = 0, used = 0;
        if (sscanf(line, "pv_%d.song_name=%n", &pv, &used) == 1 && used > 0) {
            std::string v = line + used;
            while (!v.empty() && (v.back() == '\n' || v.back() == '\r')) v.pop_back();
            if (!g_names.count(pv)) g_pv_total++;
            g_names[pv] = v;
        }
    }
    fclose(f);
}
std::string song(int pv) { auto it = g_names.find(pv); return it != g_names.end() ? it->second : "PV " + std::to_string(pv); }
const char* diff_name(int d) { static const char* const n[] = {"Easy", "Normal", "Hard", "Extreme"}; return d >= 0 && d < 4 ? n[d] : ""; }
std::string grouped(unsigned v)
{
    std::string s = std::to_string(v);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ",");
    return s;
}

// ---- the screen ------------------------------------------------------------------------------------------------
// Pictures are made the size they are drawn at (#w=, in pixels: rml_d3d12.cpp), never shrunk on the screen.
std::string px_w(double dp) { return "#w=" + std::to_string((int)(dp * (g_ratio > 0 ? g_ratio : 1.0f) + 0.5)); }
std::string icon_src(const SysuiListItem& it, double dp)
{
    return it.icon_path[0] ? std::string("save:") + it.icon_path + "#pad" + px_w(dp) : std::string();
}

void set_device_icons(int dev)
{
    const DevIcons& d = kDevIcons[dev >= 0 && dev < 5 ? dev : 0];
    auto img = [&](const char* id, const char* file) {
        if (Rml::Element* e = el(id)) {
            src(e, file ? std::string("ui:") + file + px_w(40) : std::string());
            e->SetProperty("display", file && g_icons ? "inline-block" : "none");
        }
    };
    img("ki_ok", d.ok); img("ki_yes", d.ok);
    img("ki_bk", d.back); img("ki_no", d.back);
    img("ki_m1", d.move1); img("ki_m2", d.move2);
    text("kt_ok", d.t_ok); text("kt_yes", d.t_ok);
    text("kt_bk", d.t_back); text("kt_no", d.t_back);
    text("kt_m", d.t_move);
}

bool is_new_row(int row) { return g_v.has_new && (g_v.new_at_tail ? row == g_v.count : row == 0); }
const SysuiListItem* item_of(int row)
{
    if (is_new_row(row)) return nullptr;
    const int i = row - (g_v.has_new && !g_v.new_at_tail ? 1 : 0);
    return i >= 0 && i < g_v.count && i < SYSUI_VIEW_ROWS ? &g_v.items[i] : nullptr;
}

void build_cards()
{
    Rml::Element* wheel = el("sy_wheel");
    if (!wheel) return;
    while (wheel->GetNumChildren()) wheel->RemoveChild(wheel->GetFirstChild());
    g_cards.clear();
    for (int row = 0; row < g_v.rows && row < SYSUI_VIEW_ROWS + 1; row++) {
        const SysuiListItem* it = item_of(row);
        std::string rml = std::string("<img class=\"pane\" src=\"") + kCard + "\"/>";
        if (it && it->icon_path[0]) rml += "<img class=\"ico\" src=\"" + Rml::StringUtilities::EncodeRml(icon_src(*it, 208)) + "\"/>";
        else rml += "<div class=\"icoblank\"/>";
        if (!it) rml += "<div class=\"plus\"><div class=\"pb h\"/><div class=\"pb v\"/></div>";
        auto line = [&](const char* cls, const std::string& s) {
            rml += std::string("<div class=\"") + cls + "\">" + Rml::StringUtilities::EncodeRml(s) + "</div>";
        };
        if (it) {
            line("t1", it->subtitle[0] ? it->subtitle : it->title);
            line("t2", it->date);
        } else {
            line("t1", g_v.new_title);
            line("t2", "Create a new entry");
        }
        Rml::ElementPtr card = g_doc->CreateElement("div");
        card->SetClass("card", true);
        card->SetInnerRML(rml);
        g_cards.push_back(wheel->AppendChild(std::move(card)));
    }
}

void stat(int i, const char* label, const std::string& value, const std::string& sub)
{
    char id[16];
    snprintf(id, sizeof id, "st%d_l", i); text(id, label);
    snprintf(id, sizeof id, "st%d_v", i); text(id, value);
    snprintf(id, sizeof id, "st%d_s", i); text(id, sub);
}

void fill_hero()
{
    const SysuiListItem* it = g_v.rows ? item_of(g_cursor) : nullptr;
    const std::string s = it ? icon_src(*it, 388) : std::string();
    if (Rml::Element* e = el("sy_hero_img")) { src(e, s); e->SetProperty("display", s.empty() ? "none" : "block"); }
    shown("sy_hero_plus", !it);
    if (it) {
        text("sy_info_title", it->subtitle[0] ? it->subtitle : it->title);
        text("sy_info_sub", it->title);
        text("sy_chip_date", it->date);
        text("sy_chip_size", it->size);
        shown("sy_info_chips", true);
    } else {
        text("sy_info_title", g_v.new_title);
        text("sy_info_sub", "Create a new entry");
        shown("sy_info_chips", false);
    }
    // What the save holds: F's system data only.
    const SaveStats st = it ? read_stats(it->icon_path) : SaveStats{};
    shown("sy_stats", st.ok);
    shown("sy_rule", st.ok);
    if (st.ok) {
        load_names();
        stat(0, "DIVA POINTS", grouped(st.diva), "");
        stat(1, "SONGS PLAYED", std::to_string(st.played), g_pv_total ? "of " + std::to_string(g_pv_total) + " songs, " + std::to_string(st.records) + " charts" : "");
        stat(2, "BEST GRADE", st.best_grade ? std::to_string(st.best_grade) + "%" : "-",
             st.best_grade ? song(st.best_pv) + " / " + diff_name(st.best_diff) : "");
        stat(3, "LAST PLAYED", st.last_pv >= 600 ? song(st.last_pv) : "-", st.last_pv >= 600 ? diff_name(st.last_diff) : "");
    }
    for (size_t i = 0; i < g_cards.size(); i++) {
        const bool sel = (int)i == g_cursor;
        g_cards[i]->SetClass("sel", sel);
        if (Rml::Element* p = g_cards[i]->GetFirstChild()) src(p, sel ? kCardSel : kCard);
    }
    char n[16], of[16];
    snprintf(n, sizeof n, "%02d", g_cursor + 1);
    snprintf(of, sizeof of, " / %02d", g_v.rows);
    text("sy_count_n", n);
    text("sy_count_of", of);
}

void fill_msg()
{
    // The first line is what is asked ("Load this data?"); the rest is the save it is about, one line each.
    std::string all = g_v.text, head = all, body;
    const size_t nl = all.find((char)10);
    if (nl != std::string::npos) {
        head = all.substr(0, nl);
        size_t b = nl;
        while (b < all.size() && all[b] == (char)10) b++;
        body = all.substr(b);
    }
    text("sy_msg_head", head);
    text("sy_msg_text", body);
    const uint32_t b = g_v.type & kBtnMask;
    shown("sy_msg_btns", b == kBtnYesNo || b == kBtnOk);
    shown("sy_btn_no", b == kBtnYesNo, "inline-block");
    text("sy_btn_yes_t", b == kBtnOk ? "OK" : "Yes");
    const int bars = (g_v.type & kBarSingle) ? 1 : (g_v.type & kBarDouble) ? 2 : 0;
    shown("sy_bar0", bars >= 1);
    shown("sy_bar1", bars >= 2);
    text("sy_bar0_t", g_v.bar_text[0]);
    text("sy_bar1_t", g_v.bar_text[1]);
    // Longer texts than F's (a longer "Do you want to overwrite this data?" and six lines of save, run f2nd_r09)
    // wrapped the question onto the save's lines and ran the rest under the buttons. The question stays on one line
    // (smaller type past 28 characters) and the save's lines get smaller type when they need more room than there is;
    // without bars they may go down to the buttons (174 + 180 = 354 < 358, the buttons' top).
    const size_t hl = head.size();
    prop("sy_msg_head", "font-size", "%ddp", hl > 40 ? 26 : hl > 28 ? 32 : 42);
    int lines = 0;
    for (size_t at = 0; at <= body.size() && !body.empty(); ) {
        size_t e = body.find((char)10, at);
        if (e == std::string::npos) e = body.size();
        lines += 1 + (int)((e - at) / 76);   // ~76 characters to a line at 22dp in 840dp
        at = e + 1;
    }
    const int room = bars ? 70 : 180, dense = lines * 32 > room;
    prop("sy_msg_text", "font-size", "%ddp", dense ? 18 : 22);
    prop("sy_msg_text", "line-height", "%ddp", dense ? 25 : 32);
    prop("sy_msg_text", "height", "%ddp", room);
}

// A new view from sysui: what changed starts its own motion. Closing keeps the last screen and its clocks as they are,
// so that it goes the way it is (the first takes restarted its entrance there: the author's video, 2026-11-23).
void take(double now)
{
    const int was = g_kind;
    g_kind = g_in.kind;
    if (g_kind == SYSUI_VIEW_NONE) {
        if (was != SYSUI_VIEW_NONE) g_close_t = now;
        return;
    }
    g_v = g_in;
    const bool reopen = g_close_t >= 0 && now - g_close_t < kGrace + kExit;   // the next screen of the same visit
    if (was == SYSUI_VIEW_NONE && !reopen) {
        g_open_t = now;
        for (int i = 0; i < 2; i++) g_bar[i] = 0;
    }
    g_close_t = -1;
    if (!g_doc->IsVisible()) g_doc->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
    if (g_kind != (was == SYSUI_VIEW_NONE && reopen ? -1 : was)) g_kind_t = now;
    shown("sy_msg", g_kind == SYSUI_VIEW_MSG);
    const bool list = g_kind == SYSUI_VIEW_LIST;
    for (const char* id : {"sy_wheel", "sy_head", "sy_foot"}) shown(id, list);
    shown("sy_hero", list && g_v.rows > 0);
    shown("sy_empty", list && g_v.rows == 0);
    shown("sy_count", list && g_v.rows > 0);
    shown("sy_h_ok", list && g_v.rows > 0, "inline-block");     // a row of inline blocks, centred
    shown("sy_h_move", list && g_v.rows > 1, "inline-block");
    if (list) {
        text("sy_title", g_v.header);
        if (was != SYSUI_VIEW_LIST || g_v.rows != g_rows) {
            g_rows = g_v.rows;
            g_cursor = g_v.cursor;
            g_pos = (float)g_cursor;
            build_cards();
            fill_hero();
            g_sel_t = now;
        } else if (g_v.cursor != g_cursor) {
            g_cursor = g_v.cursor;
            fill_hero();
            g_sel_t = now;
        }
    } else {
        g_rows = -1;
        if (g_kind == SYSUI_VIEW_MSG) fill_msg();
    }
}

void animate_room(double now, double in, double go)
{
    const double t = now - g_open_t;
    // Each layer fades by itself: the document's own opacity does nothing here (run cl2: the room stayed whole and
    // then went at once).
    const double keep = 1.0 - go;
    prop("sy_veil", "opacity", "%.3f", out_cubic(in * 1.4) * keep);
    prop("sy_shine", "opacity", "%.3f", out_cubic((t - 0.1) / 0.9) * (0.85 + 0.15 * std::sin(now * 0.8)) * keep);
    prop("sy_ground", "opacity", "%.3f", out_cubic((t - 0.2) / 0.9) * keep);
    for (Light& b : g_bok) {
        if (!b.e) continue;
        const double x = b.x + std::sin(now * b.fx + b.phase) * b.ax, y = b.y + std::cos(now * b.fy + b.phase) * b.ay;
        prop(b.e, "transform", "translate(%.1fdp, %.1fdp) scale(%.3f)", x, y, b.size * (1.0 + 0.06 * std::sin(now * 0.4 + b.phase)));
        prop(b.e, "opacity", "%.3f", out_cubic((t - 0.15) / 1.2) * keep);
    }
    for (Bubble& b : g_bub) {
        if (!b.e) continue;
        const double cycle = 1300.0;
        const double y = 1150.0 - std::fmod(now * b.speed + b.phase * cycle, cycle);
        const double x = b.x + std::sin(now * b.sway + b.phase * 6.283) * 30.0;
        prop(b.e, "transform", "translate(%.1fdp, %.1fdp) scale(%.3f)", x, y, b.size);
        prop(b.e, "opacity", "%.3f", 0.7 * clamp01((y + 80.0) / 300.0) * out_cubic((t - 0.3) / 1.4) * keep);
    }
    const int sec = (int)std::time(nullptr);
    if (sec != g_clock_sec) {
        g_clock_sec = sec;
        SYSTEMTIME st; GetLocalTime(&st);
        static const char* const days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
        static const char* const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
        char c[16], d[32];
        snprintf(c, sizeof c, "%02u:%02u", st.wHour, st.wMinute);
        snprintf(d, sizeof d, "%s %u %s", days[st.wDayOfWeek], st.wDay, months[st.wMonth - 1]);
        text("sy_clock", c);
        text("sy_date", d);
    }
    const double ck = out_expo((t - 0.15) / 0.8);
    place("sy_clockbox", (1 - ck) * 50.0 + go * 60.0, 0, ck * (1 - go));
}

// go: 0 while open, up to 1 as it closes; everything leaves the way it came.
void animate_list(double now, double dt, double go)
{
    const double k = now - g_kind_t;
    const double te = out_expo((k - 0.05) / 0.8);
    place("sy_title", -go * 80.0, (1 - te) * 46.0, te * (1 - go));
    prop("sy_titleline", "opacity", "%.3f", 1 - go);
    prop("sy_titleline", "width", "%.1fdp", 96.0 * out_expo((k - 0.3) / 0.7));
    const double ce = out_expo((k - 0.3) / 0.8);
    place("sy_count", -go * 80.0, (1 - ce) * 24.0, ce * (1 - go));
    const double fe = out_expo((k - 0.35) / 0.8);
    place("sy_foot", 0, (1 - fe) * 50.0 + go * 70.0, fe * (1 - go));

    if (g_v.rows == 0) {
        const double e = out_expo((k - 0.15) / 0.8);
        place("sy_empty", 0, (1 - e) * 30.0, e * (1 - go));
        return;
    }

    // The wheel: a drum that turns towards the cursor, with a spring's ease (no hard stop).
    g_pos += (float)((g_cursor - g_pos) * (1.0 - std::exp(-dt * 11.0)));
    const double step = 0.36, radius = 420.0;
    for (size_t i = 0; i < g_cards.size(); i++) {
        Rml::Element* c = g_cards[i];
        const double d = (double)i - g_pos, ad = std::fabs(d);
        if (ad > 3.4) { c->SetProperty("visibility", "hidden"); continue; }
        c->SetProperty("visibility", "visible");
        const double a = d * step, nearby = 1.0 - (ad < 1 ? ad : 1.0);
        const double in = out_expo((k - 0.12 - 0.07 * std::fabs((double)i - g_cursor)) / 0.85);
        const double y = std::sin(a) * radius;
        const double z = (std::cos(a) - 1.0) * radius - (1 - in) * 700.0;
        const double x = 40.0 * nearby - (1 - in) * 220.0 - go * (260.0 + 60.0 * ad);
        // No scale (scaled text blurs) and whole pixels where it rests: the chosen card is told by its glass and its place.
        auto snap = [](double dp) { const double r = g_ratio > 0 ? g_ratio : 1.0; return std::floor(dp * r + 0.5) / r; };
        if (ad < 0.001 && in > 0.999 && go <= 0) prop(c, "transform", "translateX(%.3fdp)", snap(x));
        else prop(c, "transform", "translate3d(%.1fdp, %.1fdp, %.1fdp) rotateX(%.2fdeg)", x, y, z, -a * 57.2958);
        prop(c, "opacity", "%.3f", in * clamp01(1.0 - (ad - 1.2) * 0.5) * (1 - go));
        prop(c, "z-index", "%d", 100 - (int)(ad * 10));
    }

    // The panel: turns in from the side when the screen opens, floats, and its content changes with the cursor.
    // At rest it is flat and still on whole pixels: text and thin lines that keep moving by fractions of a pixel
    // shimmer on this renderer (the author's video, 2026-11-23); it turns in from the side and then holds.
    const double enter = out_expo((k - 0.18) / 1.0);
    const double panel = out_cubic((k - 0.18) / 0.5) * (1 - go);   // what is inside multiplies by it: RmlUi does not
    if (enter < 0.999 || go > 0)
        prop("sy_hero_card", "transform", "translate3d(%.1fdp, 0, 0) rotateY(%.2fdeg)", (1 - enter) * 180.0 + go * 220.0, (1 - enter) * 28.0);
    else
        prop("sy_hero_card", "transform", "none");
    prop("sy_hero_card", "opacity", "%.3f", panel);
    const double p = now - g_sel_t;
    const double turn = out_back(p / 0.45), fade = out_cubic(p / 0.3);
    if (turn < 0.999) prop("sy_hero_img", "transform", "translateX(%.1fdp) scale(%.4f, 1)", (1 - turn) * 30.0, 0.25 + 0.75 * turn);
    else prop("sy_hero_img", "transform", "none");
    prop("sy_hero_img", "opacity", "%.3f", fade * panel);
    const double sh = (p - 0.3) / 0.9;
    prop("sy_hero_shine", "transform", "translateX(%.1fdp)", -140.0 + clamp01(sh) * 528.0);
    prop("sy_hero_shine", "opacity", "%.3f", (sh > 0 && sh < 1 ? std::sin(sh * 3.14159) : 0.0) * panel);
    const char* const info[] = {"sy_info_title", "sy_info_sub", "sy_info_chips", "st0", "st1", "st2", "st3"};
    for (int i = 0; i < 7; i++) {
        const double e = out_expo((p - 0.08 - 0.05 * i) / 0.6);
        if (e < 0.999) place(info[i], 0, (1 - e) * 16.0, e * panel);
        else { prop(info[i], "transform", "none"); prop(info[i], "opacity", "%.3f", panel); }
    }
    prop("sy_rule", "width", "%.0fdp", 662.0 * out_expo((p - 0.15) / 0.7));
    prop("sy_rule", "opacity", "%.3f", panel);
}

void animate_msg(double now, double dt, double go)
{
    const double k = now - g_kind_t;
    const double e = out_back(k / 0.5), f = out_cubic(k / 0.3);
    const double moving = 1 - out_expo(k / 0.6);
    if (moving > 0.001 || go > 0 || e < 0.999)
        prop("sy_msg_card", "transform", "translateY(%.1fdp) rotateX(%.2fdeg) scale(%.4f)",
             moving * 50.0 + go * 40.0, moving * 16.0, (0.92 + 0.08 * e) * (1 - 0.05 * go));
    else
        prop("sy_msg_card", "transform", "none");                      // still on whole pixels at rest
    const double card = f * (1 - go);
    prop("sy_msg_card", "opacity", "%.3f", card);
    prop("sy_msg_glow", "opacity", "%.3f", f * (0.85 + 0.15 * std::sin(now * 1.4)) * (1 - go));
    const double ed = out_expo((k - 0.15) / 0.6);
    prop("sy_msg_edge", "width", "%.1fdp", 60.0 * ed);
    prop("sy_msg_edge", "left", "%.1fdp", 500.0 - 30.0 * ed);
    for (int i = 0; i < 2; i++) {
        g_bar[i] += (float)((g_v.bar_percent[i] - g_bar[i]) * (1.0 - std::exp(-dt * 10.0)));
        char id[16]; snprintf(id, sizeof id, "sy_bar%d_f", i);
        prop(id, "width", "%.2f%%", g_bar[i]);
    }
    const double b = out_back((k - 0.15) / 0.55);
    if (b < 0.999) place("sy_msg_btns", 0, (1 - b) * 24.0, clamp01((k - 0.15) / 0.3) * card);
    else { prop("sy_msg_btns", "transform", "none"); prop("sy_msg_btns", "opacity", "%.3f", card); }
}

void wake(void) { InterlockedExchange(&g_port_overlay_active, 1); }

}  // namespace

bool sysui_skin_init(Rml::Context* ctx, const std::string& dir)
{
    const char* e = getenv("REFINE_SYSUI_SKIN");
    if (e && *e == '0') return false;
    g_doc = ctx->LoadDocument(dir + "ui\\sysui.rml");
    if (!g_doc) { fprintf(stderr, "[sysui-skin] ui\\sysui.rml did not load: sysui draws its own screens\n"); return false; }
    // The button icons are the user's own (copied next to the game when there, docs/diseno_sysui.md); without them
    // the screen shows the keys' names.
    g_icons = GetFileAttributesA((dir + "ui/icons/T_P4_Cross_Color_Light.png").c_str()) != INVALID_FILE_ATTRIBUTES;
    g_doc->SetClass("icons", g_icons);
    g_doc->SetClass("noicons", !g_icons);
    src(el("sy_hero_frame"), kPanel);
    src(el("sy_foot_glass"), kFoot);
    src(el("sy_msg_glass"), kMsg);
    src(el("sy_btn_yes_p"), kBtnYes);
    src(el("sy_btn_no_p"), kBtnNo);
    // The lights and the bubbles: fixed places and pace (a seed, so every run looks the same).
    unsigned seed = 0xA0E0u;
    auto rnd = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0f; };
    static const char* const kinds[kBokeh] = {"a", "w", "g", "a", "w", "a"};
    Rml::Element* box = el("sy_bokeh");
    for (int i = 0; i < kBokeh; i++) {
        Light& b = g_bok[i];
        b.x = -200.0f + rnd() * 1800.0f; b.y = -200.0f + rnd() * 1000.0f;
        b.size = 0.9f + rnd() * 1.4f;
        b.fx = 0.05f + rnd() * 0.08f; b.fy = 0.04f + rnd() * 0.07f;
        b.ax = 60.0f + rnd() * 90.0f; b.ay = 40.0f + rnd() * 60.0f;
        b.phase = rnd() * 6.283f;
        Rml::ElementPtr d = g_doc->CreateElement("div");
        d->SetClass("bokeh", true);
        d->SetClass(kinds[i], true);
        b.e = box ? box->AppendChild(std::move(d)) : nullptr;
    }
    box = el("sy_bubbles");
    for (Bubble& b : g_bub) {
        b.x = 40.0f + rnd() * 1840.0f;
        b.speed = 24.0f + rnd() * 34.0f;
        b.size = 0.35f + rnd() * rnd() * 1.4f;
        b.phase = rnd();
        b.sway = 0.4f + rnd() * 0.7f;
        Rml::ElementPtr d = g_doc->CreateElement("div");
        d->SetClass("bub", true);
        b.e = box ? box->AppendChild(std::move(d)) : nullptr;
    }
    g_sysui_host_show = wake;
    InterlockedExchange(&g_sysui_host, 1);
    fprintf(stderr, "[sysui-skin] on: the save data list and its dialogs are drawn by the port, button icons %s (REFINE_SYSUI_SKIN=0: sysui's own)\n",
            g_icons ? "from ui\\icons" : "named");
    return true;
}

bool sysui_skin_frame(double now)
{
    if (!g_doc) return false;
    const double dt = g_last_t > 0 ? (now - g_last_t < 0.1 ? now - g_last_t : 0.1) : 0.0;
    g_last_t = now;
    {   // the icons follow the device in use and the size they are drawn at
        const float ratio = g_doc->GetContext() ? g_doc->GetContext()->GetDensityIndependentPixelRatio() : 1.0f;
        const int dev = pad_last_device();
        if (dev != g_dev || std::fabs(ratio - g_ratio) > 0.01f) {
            const bool resized = std::fabs(ratio - g_ratio) > 0.01f;
            g_dev = dev; g_ratio = ratio;
            set_device_icons(dev);
            if (resized && g_kind == SYSUI_VIEW_LIST) { build_cards(); fill_hero(); }   // the saves' icons at the new size
        }
    }
    if (sysui_view(&g_in, g_gen)) { g_gen = g_in.gen; take(now); }
    if (g_kind == SYSUI_VIEW_NONE && (g_close_t < 0 || now - g_close_t >= kGrace + kExit)) {
        if (g_doc->IsVisible()) g_doc->Hide();
        g_close_t = -1;
        return false;
    }
    const double in = clamp01((now - g_open_t) / 0.45);
    const double go = g_close_t >= 0 ? out_cubic((now - g_close_t - kGrace) / kExit) : 0.0;
    animate_room(now, in, go);
    if (g_v.kind == SYSUI_VIEW_LIST) animate_list(now, dt, go);   // g_v: also the screen that is going away
    if (g_v.kind == SYSUI_VIEW_MSG) animate_msg(now, dt, go);
    return true;
}
