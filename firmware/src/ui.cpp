#include "ui.h"
#include "splash.h"
#include "charge_anim.h"
#include <lvgl.h>
#include <math.h>
#include <time.h>
#include "logo.h"
#include "icons.h"
#include "theme.h"
#include "hal/board_caps.h"

// Custom fonts (scaled for 314 PPI, ~1.9x from original 165 PPI)
LV_FONT_DECLARE(font_tiempos_56);
LV_FONT_DECLARE(font_tiempos_34);
LV_FONT_DECLARE(font_styrene_48);
LV_FONT_DECLARE(font_styrene_28);
LV_FONT_DECLARE(font_styrene_24);
LV_FONT_DECLARE(font_styrene_20);
LV_FONT_DECLARE(font_styrene_16);
LV_FONT_DECLARE(font_styrene_14);
LV_FONT_DECLARE(font_styrene_12);
LV_FONT_DECLARE(font_mono_32);
LV_FONT_DECLARE(font_mono_18);

// Layout values computed from the active board's geometry. Populated once
// in ui_init() and treated as const for the rest of the program. Adding a
// new display size means extending compute_layout() with another
// breakpoint — never editing the screen-builder functions below.
struct Layout {
    int16_t scr_w, scr_h;
    int16_t margin;
    int16_t title_y;
    int16_t content_y;
    int16_t content_w;

    // Usage screen
    int16_t usage_panel_h;
    int16_t usage_panel_gap;
    int16_t usage_bar_y;
    int16_t usage_reset_y;
    int16_t bar_h;
    int16_t panel_pad_x, panel_pad_y;
    int16_t pill_pad_x, pill_pad_y;
    const lv_font_t* title_font;     // screen title / clock
    const lv_font_t* pct_font;       // big percentage number
    const lv_font_t* ent_pct_font;   // enterprise spending number
    const lv_font_t* pill_font;      // "Current" / "Weekly" pill
    const lv_font_t* reset_font;     // "Resets in ..." line
    const lv_font_t* pace_font;      // enterprise "Under/On/Over pace" line
    const lv_font_t* anim_font;      // animated status line
    int16_t anim_y;                  // status line offset from bottom
    bool    show_logo;               // corner logo; off on round panels, where no corner is visible
    bool    small_icons;             // 40px logo + 24px battery (vs 80/48) on small screens
    int16_t title_nudge;             // title x-shift balancing the corner logo
    int16_t logo_y;                  // logo top edge
    int16_t batt_y;                  // battery icon top edge
    int16_t batt_w;                  // battery icon width, for position math

    // Round panels: two ring gauges (session outside, weekly inside) replace
    // the bar panels; the numbers stack in the middle. The r_* values are
    // label offsets from the screen centre.
    bool    round;
    int16_t ring_d;                  // outer ring diameter
    int16_t ring_w;                  // stroke width
    int16_t ring_gap;                // space between the two rings
    int16_t ring_start, ring_end;    // sweep in LVGL degrees (0 = 3 o'clock, clockwise)
    int16_t ring_tick_w;             // quarter-mark notch width (0 = none)
    int16_t ring_label_r;            // radius of the quarter-mark labels, inside the rings
    const lv_font_t* ring_label_font;

    // Gauge colours: track, and fill (bars: below the 50 / 80 % warning
    // levels; rings: always)
    lv_color_t gauge_track;
    lv_color_t gauge_ok;
    const lv_font_t* week_pct_font;  // weekly number, one step below the session number
    int16_t r_s_label_y, r_s_pct_y, r_s_reset_y;
    int16_t r_w_row_y, r_w_reset_y;

    // Pairing hint / idle screen
    int16_t pair_y1, pair_y2, pair_y3;
    int16_t idle_px;                 // sleeping-creature size on the idle screen

    // Bluetooth screen
    int16_t bt_info_panel_h;
    int16_t bt_reset_zone_h;
    const lv_font_t* bt_title_font;
    const lv_font_t* bt_status_font;
    const lv_font_t* bt_device_font;
    const lv_font_t* bt_credit_1_font;
    const lv_font_t* bt_credit_2_font;
};
static Layout L = {};

// Pick layout values from the active board's pixel dimensions. The two
// existing boards happen to land on the two breakpoints below; new ports
// inherit the closer one — visually OK, may need a polish pass for
// pixel-perfect alignment but never blocks the port from booting.
static void compute_layout(const BoardCaps& c) {
    L.scr_w = c.width;
    L.scr_h = c.height;
    L.margin = 20;
    L.title_y = 30;

    // Values shared by the two original breakpoints; the small branch below
    // overrides them wholesale.
    L.bar_h = 24;
    L.panel_pad_x = 16;
    L.panel_pad_y = 12;
    L.pill_pad_x = 18;
    L.pill_pad_y = 6;
    L.title_font   = &font_tiempos_56;
    L.pct_font     = &font_styrene_48;
    L.ent_pct_font = &font_tiempos_56;
    L.pill_font    = &font_styrene_28;
    L.reset_font   = &font_styrene_28;
    L.pace_font    = &font_styrene_16;
    L.anim_font    = &font_mono_32;
    L.anim_y = -15;
    L.show_logo = true;
    L.round = false;
    L.gauge_track = THEME_BAR_BG;
    L.gauge_ok    = THEME_GREEN;
    L.small_icons = false;
    L.title_nudge = 16;
    L.logo_y = L.title_y - 10;
    L.batt_y = L.title_y;
    L.batt_w = ICON_BATTERY_W;
    L.pair_y1 = 40;
    L.pair_y2 = 120;
    L.pair_y3 = 160;
    L.idle_px = 160;

    if (c.height >= 460) {
        // Large layout — tuned for 480x480 (AMOLED-2.16).
        L.content_y = 100;
        L.usage_panel_h = 150;
        L.usage_panel_gap = 16;
        L.usage_bar_y = 56;
        L.usage_reset_y = 94;
        L.bt_info_panel_h = 160;
        L.bt_reset_zone_h = 110;
        L.bt_title_font    = &font_tiempos_56;
        L.bt_status_font   = &font_styrene_48;
        L.bt_device_font   = &font_styrene_28;
        L.bt_credit_1_font = &font_styrene_24;
        L.bt_credit_2_font = &font_styrene_20;
    } else if (c.height >= 300) {
        // Compact layout — tuned for 368x448 (AMOLED-1.8).
        L.content_y = 85;
        L.usage_panel_h = 130;
        L.usage_panel_gap = 12;
        L.usage_bar_y = 48;
        L.usage_reset_y = 78;
        L.bt_info_panel_h = 140;
        L.bt_reset_zone_h = 90;
        L.bt_title_font    = &font_tiempos_34;
        L.bt_status_font   = &font_styrene_28;
        L.bt_device_font   = &font_styrene_20;
        L.bt_credit_1_font = &font_styrene_16;
        L.bt_credit_2_font = &font_styrene_14;
    } else {
        // Small layout — tuned for 240x240 (LCD-1.54 and similar square TFTs).
        // Everything shrinks: fonts two steps down, panels ~half height, and
        // the corner logo/battery switch to the 40px/24px small assets.
        L.margin = 8;
        L.title_y = 4;
        L.content_y = 44;
        L.usage_panel_h = 74;
        L.usage_panel_gap = 6;
        L.usage_bar_y = 30;
        L.usage_reset_y = 46;
        L.bar_h = 12;
        L.panel_pad_x = 10;
        L.panel_pad_y = 6;
        L.pill_pad_x = 8;
        L.pill_pad_y = 2;
        L.title_font   = &font_tiempos_34;
        L.pct_font     = &font_styrene_24;
        L.ent_pct_font = &font_tiempos_34;
        L.pill_font    = &font_styrene_14;
        L.reset_font   = &font_styrene_14;
        L.pace_font    = &font_styrene_12;
        L.anim_font    = &font_mono_18;
        // Center the status line in the strip below the weekly panel; flush
        // against the bottom edge it reads as unevenly spaced.
        L.anim_y = -10;
        L.small_icons = true;
        L.title_nudge = 8;
        L.logo_y = 2;
        L.batt_y = 10;
        L.batt_w = ICON_BATTERY_SMALL_W;
        L.pair_y1 = 12;
        L.pair_y2 = 56;
        L.pair_y3 = 80;
        L.idle_px = 96;
        L.bt_info_panel_h = 90;
        L.bt_reset_zone_h = 60;
        L.bt_title_font    = &font_tiempos_34;
        L.bt_status_font   = &font_styrene_20;
        L.bt_device_font   = &font_styrene_14;
        L.bt_credit_1_font = &font_styrene_12;
        L.bt_credit_2_font = &font_styrene_12;
    }

    if (c.is_round) {
        // Round layout — tuned for 360x360 (Knob-1.8). Applied on top of the
        // size breakpoint above; only what the circle changes is overridden.
        // Rings: 6 px off the bezel, 270° sweep with the gap at the bottom,
        // where the status line sits. Everything else stays inside the inner
        // ring (inner edge ~140 px from the centre).
        const int16_t mind = c.width < c.height ? c.width : c.height;
        L.round = true;
        L.show_logo = false;
        L.ring_d = mind - 12;
        L.ring_w = 14;
        L.ring_gap = 6;
        L.ring_start = 135;
        L.ring_end = 45;
        L.ring_tick_w = 3;
        L.ring_label_r = 128;
        L.ring_label_font = &font_styrene_12;
        // Always-orange fill (set_gauge doesn't recolour rings) on a lighter
        // track, so the unfilled part of the scale is visible too.
        L.gauge_track = THEME_RING_BG;
        L.gauge_ok    = THEME_ACCENT;
        L.title_font   = &font_tiempos_34;
        L.title_y = 62;
        L.title_nudge = 0;
        L.pct_font      = &font_styrene_48;
        L.ent_pct_font  = &font_tiempos_56;
        L.week_pct_font = &font_styrene_28;
        L.pill_font     = &font_styrene_16;
        L.reset_font    = &font_styrene_16;
        L.pace_font     = &font_styrene_14;
        L.anim_font     = &font_mono_18;
        L.anim_y = -36;
        L.r_s_label_y = -60;
        L.r_s_pct_y   = -26;
        L.r_s_reset_y = 12;
        L.r_w_row_y   = 50;
        L.r_w_reset_y = 80;
        // Pairing hint and idle creature: the rings are hidden there, so the
        // full circle is available below the title.
        L.content_y = 118;
        L.pair_y1 = 4;
        L.pair_y2 = 62;
        L.pair_y3 = 92;
        L.idle_px = 160;
        L.bt_status_font = &font_styrene_28;
        L.bt_device_font = &font_styrene_20;
    }

    L.content_w = L.scr_w - 2 * L.margin;
}

// Anthropic brand palette — design tokens live in theme.h
#define COL_BG        THEME_BG
#define COL_PANEL     THEME_PANEL
#define COL_TEXT      THEME_TEXT
#define COL_DIM       THEME_DIM
#define COL_ACCENT    THEME_ACCENT
#define COL_GREEN     THEME_GREEN
#define COL_AMBER     THEME_AMBER
#define COL_RED       THEME_RED
#define COL_BAR_BG    THEME_BAR_BG

// ---- Usage screen widgets (single non-splash view) ----
static lv_obj_t* usage_container;
static lv_obj_t* lbl_title;
// Clock fed by the daemon: base epoch (local wall-clock seconds) + the lv_tick at
// which it landed, so the title ticks forward locally between 60s payloads.
static long     clock_base_epoch = 0;
static uint32_t clock_base_ms = 0;
static int      clock_fmt = 24;   // 12 or 24, set from the daemon payload
static int      clock_last_min = -1;   // last rendered minute; avoids redrawing the title every tick
static lv_obj_t* usage_group;   // the two usage panels — shown when connected
static lv_obj_t* pair_group;    // pairing hint — shown when disconnected
static lv_obj_t* pair_l1;       // its three lines; the wording swaps when a host
static lv_obj_t* pair_l2;       // keeps failing the handshake (ui_set_pairing_rejected)
static lv_obj_t* pair_l3;
static bool      pair_rejected = false;
static lv_obj_t* bar_session;
static lv_obj_t* lbl_session_pct;
static lv_obj_t* lbl_session_label;
static lv_obj_t* lbl_session_reset;
static lv_obj_t* bar_weekly;
static lv_obj_t* lbl_weekly_pct;
static lv_obj_t* lbl_weekly_label;
static lv_obj_t* lbl_weekly_reset;
static lv_obj_t* panel_session = nullptr;
static lv_obj_t* panel_weekly = nullptr;
// Enterprise-only widgets inside panel_session
static lv_obj_t* lbl_session_pct_sym = nullptr;  // "%" in smaller font
static lv_obj_t* lbl_spending_desc = nullptr;     // "of your monthly budget"
static lv_obj_t* lbl_spending_status = nullptr;   // "Under pace" / "On pace" / "Over pace"
static lv_obj_t* lbl_anim;      // status line: connection state + whimsical idle

// ---- Battery indicator (shared, on top) ----
static lv_obj_t* battery_img;
static lv_obj_t* logo_img;
static lv_image_dsc_t battery_dscs[5];  // empty, low, medium, full, charging

// ---- Live-data freshness → which usage sub-view to show ----
// usage panels when data is flowing, an idle "Zzz" screen when the host is
// connected but no usage update landed within DATA_FRESH_MS, the pairing hint
// when BLE is down. Re-evaluated every loop in ui_tick_anim().
static lv_obj_t* idle_group;            // the "Zzz" idle screen
static uint32_t  last_data_ms = 0;      // lv_tick when the last valid usage update landed
static bool      data_received = false; // any valid update since boot
static int       view_state = -1;       // -1 unknown / 0 pair / 1 idle / 2 usage
static const uint32_t DATA_FRESH_MS = 90000;  // usage counts as "live" within this window (daemon sends ~60s)
static uint32_t  demo_until_ms = 0;     // `demo` serial command: show the panels even with no host until then

// ---- Shared ----
static lv_image_dsc_t logo_dsc;
static screen_t current_screen = SCREEN_USAGE;
static bool     s_ble_connected = false;   // cached BLE connection state
static uint32_t connected_at_ms = 0;       // when we last entered CONNECTED ("Connected" dwell)

// Animation state
static uint32_t anim_last_ms = 0;
static uint8_t anim_spinner_idx = 0;
static uint8_t anim_phase = 0;
static uint8_t anim_msg_idx = 0;
static uint32_t anim_msg_start = 0;
#define ANIM_MSG_MS     4000

static const char* const spinner_frames[] = {
    "\xC2\xB7", "\xE2\x9C\xBB", "\xE2\x9C\xBD",
    "\xE2\x9C\xB6", "\xE2\x9C\xB3", "\xE2\x9C\xA2",
};
#define SPINNER_COUNT 6
#define SPINNER_PHASES (2 * (SPINNER_COUNT - 1))  // 10: ping-pong 0..5..0

static const uint16_t spinner_ms[SPINNER_COUNT] = {
    260, 130, 130, 130, 130, 260,
};

static const char* const anim_messages[] = {
    "Accomplishing", "Elucidating", "Perusing",
    "Actioning", "Enchanting", "Philosophising",
    "Actualizing", "Envisioning", "Pondering",
    "Baking", "Finagling", "Pontificating",
    "Booping", "Flibbertigibbeting", "Processing",
    "Brewing", "Forging", "Puttering",
    "Calculating", "Forming", "Puzzling",
    "Cerebrating", "Frolicking", "Reticulating",
    "Channelling", "Generating", "Ruminating",
    "Churning", "Germinating", "Scheming",
    "Clauding", "Hatching", "Schlepping",
    "Coalescing", "Herding", "Shimmying",
    "Cogitating", "Honking", "Shucking",
    "Combobulating", "Hustling", "Simmering",
    "Computing", "Ideating", "Smooshing",
    "Concocting", "Imagining", "Spelunking",
    "Conjuring", "Incubating", "Spinning",
    "Considering", "Inferring", "Stewing",
    "Contemplating", "Jiving", "Sussing",
    "Cooking", "Manifesting", "Synthesizing",
    "Crafting", "Marinating", "Thinking",
    "Creating", "Meandering", "Tinkering",
    "Crunching", "Moseying", "Transmuting",
    "Deciphering", "Mulling", "Unfurling",
    "Deliberating", "Mustering", "Unravelling",
    "Determining", "Musing", "Vibing",
    "Discombobulating", "Noodling", "Wandering",
    "Divining", "Percolating", "Whirring",
    "Doing", "Wibbling",
    "Effecting", "Wizarding",
    "Working", "Wrangling",
};
#define ANIM_MSG_COUNT (sizeof(anim_messages) / sizeof(anim_messages[0]))

static lv_color_t pct_color(float pct) {
    if (pct >= 80.0f) return COL_RED;
    if (pct >= 50.0f) return COL_AMBER;
    return L.gauge_ok;
}

static void format_reset_time(int mins, char* buf, size_t len) {
    if (mins < 0) {
        snprintf(buf, len, "---");
    } else if (mins < 60) {
        snprintf(buf, len, "Resets in %dm", mins);
    } else if (mins < 1440) {
        snprintf(buf, len, "Resets in %dh %dm", mins / 60, mins % 60);
    } else {
        snprintf(buf, len, "Resets in %dd %dh", mins / 1440, (mins % 1440) / 60);
    }
}

// Compact countdown for the single-limit pace line: "4d 3h left".
static void format_time_left(int mins, char* buf, size_t len) {
    if (mins < 60) {
        snprintf(buf, len, "%dm left", mins);
    } else if (mins < 1440) {
        snprintf(buf, len, "%dh %dm left", mins / 60, mins % 60);
    } else {
        snprintf(buf, len, "%dd %dh left", mins / 1440, (mins % 1440) / 60);
    }
}

// Forward decls — callbacks defined near ui_show_screen below
static void global_click_cb(lv_event_t* e);

// ---- Touch as keys (BoardCaps.touch_keys) ----
// Boards whose keys can't be reached map them onto the screen:
//   tap        → toggle splash <-> usage, as everywhere
//   double tap → touch_keys->double_tap
//   hold       → touch_keys->hold_start at LVGL's long-press time, then
//                touch_keys->hold_end(held_ms) on release
// A single tap only acts once the double-tap window has passed, so a double
// tap never flips the screen on its first half. A hold never counts as a tap
// (SHORT_CLICKED isn't sent after a long press).
#define DOUBLE_TAP_MS 300

static const UiTouchKeys* touch_keys = nullptr;
static lv_timer_t*        tap_timer = nullptr;
static uint32_t           press_start_ms = 0;
static bool               holding = false;

void ui_set_touch_keys(const UiTouchKeys* keys) { touch_keys = keys; }

static void tap_timer_cb(lv_timer_t* t) {
    (void)t;
    tap_timer = nullptr;   // one-shot; LVGL deletes it after this call
    ui_toggle_splash();
}

static void touch_key_cb(lv_event_t* e) {
    switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED:
        press_start_ms = lv_tick_get();
        break;
    case LV_EVENT_SHORT_CLICKED:
        if (tap_timer) {                       // second tap inside the window
            lv_timer_delete(tap_timer);
            tap_timer = nullptr;
            if (touch_keys && touch_keys->double_tap) touch_keys->double_tap();
        } else {
            tap_timer = lv_timer_create(tap_timer_cb, DOUBLE_TAP_MS, NULL);
            lv_timer_set_repeat_count(tap_timer, 1);
        }
        break;
    case LV_EVENT_LONG_PRESSED:
        holding = true;
        if (touch_keys && touch_keys->hold_start) touch_keys->hold_start();
        break;
    case LV_EVENT_LONG_PRESSED_REPEAT:
        // Lets the pairing gesture report its progress while the finger is
        // still down — hold_end alone comes too late to say "release now".
        if (holding && touch_keys && touch_keys->hold_tick)
            touch_keys->hold_tick(lv_tick_get() - press_start_ms);
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
        if (holding) {
            holding = false;
            if (touch_keys && touch_keys->hold_end)
                touch_keys->hold_end(lv_tick_get() - press_start_ms);
        }
        break;
    default:
        break;
    }
}

static void attach_touch_actions(lv_obj_t* obj) {
    if (board_caps().touch_keys) {
        lv_obj_add_event_cb(obj, touch_key_cb, LV_EVENT_ALL, NULL);
    } else {
        lv_obj_add_event_cb(obj, global_click_cb, LV_EVENT_CLICKED, NULL);
    }
}

static lv_obj_t* make_panel(lv_obj_t* parent, int x, int y, int w, int h) {
    lv_obj_t* panel = lv_obj_create(parent);
    lv_obj_set_pos(panel, x, y);
    lv_obj_set_size(panel, w, h);
    lv_obj_set_style_bg_color(panel, COL_PANEL, 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(panel, 8, 0);
    lv_obj_set_style_border_width(panel, 0, 0);
    lv_obj_set_style_pad_left(panel, L.panel_pad_x, 0);
    lv_obj_set_style_pad_right(panel, L.panel_pad_x, 0);
    lv_obj_set_style_pad_top(panel, L.panel_pad_y, 0);
    lv_obj_set_style_pad_bottom(panel, L.panel_pad_y, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_EVENT_BUBBLE);
    return panel;
}

static lv_obj_t* make_bar(lv_obj_t* parent, int x, int y, int w, int h) {
    lv_obj_t* bar = lv_bar_create(parent);
    lv_obj_set_pos(bar, x, y);
    lv_obj_set_size(bar, w, h);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, COL_BAR_BG, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 6, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, COL_GREEN, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 6, LV_PART_INDICATOR);
    return bar;
}

// Ring gauge for round panels — the counterpart of make_bar(). Not clickable,
// so a tap on it still reaches the screen-toggle handler instead of dragging
// the value.
static lv_obj_t* make_ring(lv_obj_t* parent, int diameter) {
    lv_obj_t* arc = lv_arc_create(parent);
    lv_obj_set_size(arc, diameter, diameter);
    lv_obj_align(arc, LV_ALIGN_CENTER, 0, 0);
    lv_arc_set_rotation(arc, 0);
    lv_arc_set_bg_angles(arc, L.ring_start, L.ring_end);
    lv_arc_set_range(arc, 0, 100);
    lv_arc_set_value(arc, 0);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(arc, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_pad_all(arc, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, L.ring_w, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, L.ring_w, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, L.gauge_track, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, L.gauge_ok, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    return arc;
}

// Quarter marks for the ring gauges: notches in the background colour cut
// through both rings at 25 / 50 / 75 %, so a small fill can be read against
// the scale (the sweep is 270°, which makes 12 % look shorter than a clock
// face would suggest). 0 and 100 % are the ring ends. lv_line keeps a pointer
// to its points, hence the static array.
static lv_point_precise_t ring_tick_pts[3][2];

static void add_ring_ticks(lv_obj_t* parent) {
    if (L.ring_tick_w <= 0) return;
    const float c     = L.scr_w / 2.0f;   // round panels are square
    const float r_out = L.ring_d / 2.0f + 1;
    const float r_in  = L.ring_d / 2.0f - 2 * L.ring_w - L.ring_gap - 1;
    const int   sweep = (L.ring_end - L.ring_start + 360) % 360;
    for (int i = 0; i < 3; i++) {
        const float rad = (L.ring_start + sweep * (i + 1) / 4.0f) * (float)M_PI / 180.0f;
        ring_tick_pts[i][0].x = (lv_value_precise_t)lroundf(c + r_in  * cosf(rad));
        ring_tick_pts[i][0].y = (lv_value_precise_t)lroundf(c + r_in  * sinf(rad));
        ring_tick_pts[i][1].x = (lv_value_precise_t)lroundf(c + r_out * cosf(rad));
        ring_tick_pts[i][1].y = (lv_value_precise_t)lroundf(c + r_out * sinf(rad));
        lv_obj_t* tick = lv_line_create(parent);
        lv_line_set_points(tick, ring_tick_pts[i], 2);
        lv_obj_set_pos(tick, 0, 0);
        lv_obj_set_style_line_width(tick, L.ring_tick_w, 0);
        lv_obj_set_style_line_color(tick, COL_BG, 0);
        lv_obj_clear_flag(tick, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(tick, LV_OBJ_FLAG_EVENT_BUBBLE);

        // The mark's value, small and just inside the inner ring.
        lv_obj_t* lbl = lv_label_create(parent);
        lv_label_set_text_fmt(lbl, "%d", 25 * (i + 1));
        lv_obj_set_style_text_font(lbl, L.ring_label_font, 0);
        lv_obj_set_style_text_color(lbl, COL_DIM, 0);
        lv_obj_align(lbl, LV_ALIGN_CENTER,
                     (int32_t)lroundf(L.ring_label_r * cosf(rad)),
                     (int32_t)lroundf(L.ring_label_r * sinf(rad)));
    }
}

// Fill level + colour of a usage gauge — a bar on rectangular panels, a ring
// on round ones. Rings keep the single fill colour make_ring() gave them
// (the level is read off the scale marks and the number in the middle), so
// `color` only applies to bars.
static void set_gauge(lv_obj_t* gauge, int value, lv_color_t color) {
    if (L.round) {
        lv_arc_set_value(gauge, value);
    } else {
        lv_bar_set_value(gauge, value, LV_ANIM_ON);
        lv_obj_set_style_bg_color(gauge, color, LV_PART_INDICATOR);
    }
}

static void init_icon_dsc_rgb565a8(lv_image_dsc_t* dsc, int w, int h, const uint8_t* data) {
    dsc->header.w = w;
    dsc->header.h = h;
    dsc->header.cf = LV_COLOR_FORMAT_RGB565A8;
    dsc->header.stride = w * 2;
    dsc->data = data;
    dsc->data_size = w * h * 3;
}

static lv_obj_t* make_pill(lv_obj_t* parent, const char* text) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, L.pill_font, 0);
    lv_obj_set_style_text_color(lbl, COL_TEXT, 0);
    lv_obj_set_style_bg_color(lbl, COL_BAR_BG, 0);
    lv_obj_set_style_bg_opa(lbl, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(lbl, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_left(lbl, L.pill_pad_x, 0);
    lv_obj_set_style_pad_right(lbl, L.pill_pad_x, 0);
    lv_obj_set_style_pad_top(lbl, L.pill_pad_y, 0);
    lv_obj_set_style_pad_bottom(lbl, L.pill_pad_y, 0);
    return lbl;
}

static void init_battery_icons(void) {
    if (L.small_icons) {
        init_icon_dsc_rgb565a8(&battery_dscs[0], ICON_BATTERY_SMALL_W, ICON_BATTERY_SMALL_H, icon_battery_small_data);
        init_icon_dsc_rgb565a8(&battery_dscs[1], ICON_BATTERY_LOW_SMALL_W, ICON_BATTERY_LOW_SMALL_H, icon_battery_low_small_data);
        init_icon_dsc_rgb565a8(&battery_dscs[2], ICON_BATTERY_MEDIUM_SMALL_W, ICON_BATTERY_MEDIUM_SMALL_H, icon_battery_medium_small_data);
        init_icon_dsc_rgb565a8(&battery_dscs[3], ICON_BATTERY_FULL_SMALL_W, ICON_BATTERY_FULL_SMALL_H, icon_battery_full_small_data);
        init_icon_dsc_rgb565a8(&battery_dscs[4], ICON_BATTERY_CHARGING_SMALL_W, ICON_BATTERY_CHARGING_SMALL_H, icon_battery_charging_small_data);
        return;
    }
    init_icon_dsc_rgb565a8(&battery_dscs[0], ICON_BATTERY_W, ICON_BATTERY_H, icon_battery_data);
    init_icon_dsc_rgb565a8(&battery_dscs[1], ICON_BATTERY_LOW_W, ICON_BATTERY_LOW_H, icon_battery_low_data);
    init_icon_dsc_rgb565a8(&battery_dscs[2], ICON_BATTERY_MEDIUM_W, ICON_BATTERY_MEDIUM_H, icon_battery_medium_data);
    init_icon_dsc_rgb565a8(&battery_dscs[3], ICON_BATTERY_FULL_W, ICON_BATTERY_FULL_H, icon_battery_full_data);
    init_icon_dsc_rgb565a8(&battery_dscs[4], ICON_BATTERY_CHARGING_W, ICON_BATTERY_CHARGING_H, icon_battery_charging_data);
}

// ======== Usage Screen ========

static lv_obj_t* make_usage_panel(lv_obj_t* parent, int y, const char* pill_text,
                                  lv_obj_t** out_pct, lv_obj_t** out_pill,
                                  lv_obj_t** out_bar, lv_obj_t** out_reset) {
    lv_obj_t* panel = make_panel(parent, L.margin, y, L.content_w, L.usage_panel_h);

    *out_pct = lv_label_create(panel);
    lv_label_set_text(*out_pct, "---%");
    lv_obj_set_style_text_font(*out_pct, L.pct_font, 0);
    lv_obj_set_style_text_color(*out_pct, COL_TEXT, 0);
    lv_obj_set_pos(*out_pct, 0, 0);

    *out_pill = make_pill(panel, pill_text);
    lv_obj_align(*out_pill, LV_ALIGN_TOP_RIGHT, 0, 1);

    *out_bar = make_bar(panel, 0, L.usage_bar_y,
                        L.content_w - 2 * L.panel_pad_x, L.bar_h);

    *out_reset = lv_label_create(panel);
    lv_label_set_text(*out_reset, "---");
    lv_obj_set_style_text_font(*out_reset, L.reset_font, 0);
    lv_obj_set_style_text_color(*out_reset, COL_DIM, 0);
    lv_obj_set_pos(*out_reset, 0, L.usage_reset_y);

    return panel;
}

// Transparent full-screen layer, so the round widgets can be shown / hidden
// as a unit exactly like the bar panels they replace.
static lv_obj_t* make_layer(lv_obj_t* parent) {
    lv_obj_t* layer = lv_obj_create(parent);
    lv_obj_set_size(layer, L.scr_w, L.scr_h);
    lv_obj_set_pos(layer, 0, 0);
    lv_obj_set_style_bg_opa(layer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(layer, 0, 0);
    lv_obj_set_style_pad_all(layer, 0, 0);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(layer, LV_OBJ_FLAG_EVENT_BUBBLE);
    return layer;
}

static lv_obj_t* make_centered_label(lv_obj_t* parent, const char* text,
                                     const lv_font_t* font, lv_color_t color, int y) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_set_style_text_color(lbl, color, 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, y);
    return lbl;
}

// Round counterpart of the two usage panels. Fills the same widget pointers
// the bar layout does, so ui_update() drives both without knowing which is
// on screen: panel_session / panel_weekly become transparent layers, the bars
// become rings, the pills become plain captions.
static void build_round_usage(lv_obj_t* parent) {
    panel_session = make_layer(parent);
    panel_weekly  = make_layer(parent);

    bar_session = make_ring(panel_session, L.ring_d);
    bar_weekly  = make_ring(panel_weekly, L.ring_d - 2 * (L.ring_w + L.ring_gap));
    add_ring_ticks(panel_weekly);   // last layer, so the notches cut both rings

    lbl_session_label = make_centered_label(panel_session, "Current", L.pill_font, COL_DIM, L.r_s_label_y);
    lbl_session_pct   = make_centered_label(panel_session, "---%", L.pct_font, COL_TEXT, L.r_s_pct_y);
    lbl_session_reset = make_centered_label(panel_session, "---", L.reset_font, COL_DIM, L.r_s_reset_y);

    // Enterprise-only overlays — hidden until enterprise data arrives.
    lbl_session_pct_sym = lv_label_create(panel_session);
    lv_label_set_text(lbl_session_pct_sym, "%");
    lv_obj_set_style_text_font(lbl_session_pct_sym, L.reset_font, 0);
    lv_obj_set_style_text_color(lbl_session_pct_sym, COL_TEXT, 0);
    lv_obj_add_flag(lbl_session_pct_sym, LV_OBJ_FLAG_HIDDEN);

    lbl_spending_desc = make_centered_label(panel_session, "of your monthly budget",
                                            L.reset_font, COL_DIM, L.r_s_reset_y);
    lv_obj_add_flag(lbl_spending_desc, LV_OBJ_FLAG_HIDDEN);

    lbl_spending_status = make_centered_label(panel_session, "", L.pace_font, COL_DIM,
                                              L.r_s_reset_y + 20);
    lv_obj_add_flag(lbl_spending_status, LV_OBJ_FLAG_HIDDEN);

    // Weekly caption and number share one row, bottom-aligned so the two
    // font sizes read as one line.
    lv_obj_t* row = lv_obj_create(panel_weekly);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_align(row, LV_ALIGN_CENTER, 0, L.r_w_row_y);

    lbl_weekly_label = lv_label_create(row);
    lv_label_set_text(lbl_weekly_label, "Weekly");
    lv_obj_set_style_text_font(lbl_weekly_label, L.pill_font, 0);
    lv_obj_set_style_text_color(lbl_weekly_label, COL_DIM, 0);
    lv_obj_set_style_pad_bottom(lbl_weekly_label, 3, 0);   // baseline, not bottom edge

    lbl_weekly_pct = lv_label_create(row);
    lv_label_set_text(lbl_weekly_pct, "---%");
    lv_obj_set_style_text_font(lbl_weekly_pct, L.week_pct_font, 0);
    lv_obj_set_style_text_color(lbl_weekly_pct, COL_TEXT, 0);

    lbl_weekly_reset = make_centered_label(panel_weekly, "---", L.reset_font, COL_DIM, L.r_w_reset_y);
}

// Pairing hint — shown when disconnected so the screen isn't empty and the
// user knows how to (re)pair. Wording matches the 3-second release gesture.
static void build_pair_group(lv_obj_t* parent) {
    pair_group = lv_obj_create(parent);
    lv_obj_set_size(pair_group, L.scr_w, L.scr_h - L.content_y);
    lv_obj_set_pos(pair_group, 0, L.content_y);
    lv_obj_set_style_bg_opa(pair_group, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(pair_group, 0, 0);
    lv_obj_set_style_pad_all(pair_group, 0, 0);
    lv_obj_clear_flag(pair_group, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(pair_group, LV_OBJ_FLAG_EVENT_BUBBLE);

    pair_l1 = lv_label_create(pair_group);
    lv_label_set_text(pair_l1, "To pair");
    lv_obj_set_style_text_font(pair_l1, L.bt_status_font, 0);
    lv_obj_set_style_text_color(pair_l1, COL_TEXT, 0);
    lv_obj_align(pair_l1, LV_ALIGN_TOP_MID, 0, L.pair_y1);

    pair_l2 = lv_label_create(pair_group);
    const char* key = board_caps().pair_key ? board_caps().pair_key : "the power button";
    lv_label_set_text_fmt(pair_l2, "hold %s", key);
    lv_obj_set_style_text_font(pair_l2, L.bt_device_font, 0);
    lv_obj_set_style_text_color(pair_l2, COL_DIM, 0);
    lv_obj_align(pair_l2, LV_ALIGN_TOP_MID, 0, L.pair_y2);

    pair_l3 = lv_label_create(pair_group);
    lv_label_set_text(pair_l3, "for 3 seconds, then release");
    lv_obj_set_style_text_font(pair_l3, L.bt_device_font, 0);
    lv_obj_set_style_text_color(pair_l3, COL_DIM, 0);
    lv_obj_align(pair_l3, LV_ALIGN_TOP_MID, 0, L.pair_y3);

    lv_obj_add_flag(pair_group, LV_OBJ_FLAG_HIDDEN);  // ui_update_ble_status decides
}

// ---- Hold-to-pair overlay ----
// Lives on the shared screen above both the usage view and the splash, because
// the gesture works from either. Only the pair_group hint below is tied to the
// usage view; this one floats.
static lv_obj_t*   pair_toast = nullptr;
static lv_obj_t*   pair_toast_lbl = nullptr;
static lv_timer_t* pair_toast_timer = nullptr;
static pair_ui_t   pair_ui_state = PAIR_UI_NONE;

static void pair_toast_dismiss(lv_timer_t* t) {
    if (t) lv_timer_pause(t);
    if (!pair_toast) return;
    lv_obj_add_flag(pair_toast, LV_OBJ_FLAG_HIDDEN);
    pair_ui_state = PAIR_UI_NONE;
    // Same reason the charge overlay does it: the splash repaints only cells
    // that changed, so whatever this covered would stay black until the
    // creature happens to move through it.
    splash_request_full_redraw();
}

static void build_pair_toast(lv_obj_t* parent) {
    pair_toast = lv_obj_create(parent);
    // Narrower than the content column on purpose: the longer states then wrap
    // to two lines instead of running edge to edge, which on the 240 px board
    // is the difference between a message and a stripe.
    lv_obj_set_width(pair_toast, L.scr_w - 4 * L.margin);
    lv_obj_set_height(pair_toast, LV_SIZE_CONTENT);
    lv_obj_align(pair_toast, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(pair_toast, COL_PANEL, 0);
    lv_obj_set_style_bg_opa(pair_toast, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(pair_toast, L.margin / 2, 0);
    lv_obj_set_style_border_width(pair_toast, 2, 0);
    lv_obj_set_style_border_color(pair_toast, COL_ACCENT, 0);
    lv_obj_set_style_pad_all(pair_toast, L.margin, 0);
    lv_obj_clear_flag(pair_toast, LV_OBJ_FLAG_SCROLLABLE);
    // Transparent to touch, like the charge overlay: it sits above the screen
    // that owns the gestures, and on the Knob-1.8 the screen *is* the keyboard
    // — a lingering "Ready to connect" would otherwise swallow the next tap.
    lv_obj_clear_flag(pair_toast, LV_OBJ_FLAG_CLICKABLE);

    pair_toast_lbl = lv_label_create(pair_toast);
    lv_label_set_long_mode(pair_toast_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(pair_toast_lbl, lv_pct(100));
    lv_obj_set_style_text_align(pair_toast_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(pair_toast_lbl, L.bt_device_font, 0);
    lv_label_set_text(pair_toast_lbl, "");

    lv_obj_add_flag(pair_toast, LV_OBJ_FLAG_HIDDEN);
}

// Idle "Zzz" screen — shown when the host is connected but no usage update has
// landed recently (token expired, daemon down, host asleep…). Full-screen, like
// the pairing hint, so we never render hours-old numbers as if they were live.
static void build_idle_group(lv_obj_t* parent) {
    idle_group = lv_obj_create(parent);
    lv_obj_set_size(idle_group, L.scr_w, L.scr_h - L.content_y);
    lv_obj_set_pos(idle_group, 0, L.content_y);
    lv_obj_set_style_bg_opa(idle_group, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(idle_group, 0, 0);
    lv_obj_set_style_pad_all(idle_group, 0, 0);
    lv_obj_clear_flag(idle_group, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(idle_group, LV_OBJ_FLAG_EVENT_BUBBLE);

    // A shrunk-down sleeping creature (reused claudepix "expression sleep" art)
    // sits between the header and the status line; the animated "Listening…"
    // status line carries the words, so no extra text is needed here.
    lv_obj_t* creature = splash_mini_create(idle_group, "expression sleep", L.idle_px);
    if (creature) lv_obj_align(creature, LV_ALIGN_CENTER, 0, -20);

    lv_obj_add_flag(idle_group, LV_OBJ_FLAG_HIDDEN);  // update_view_state decides
}

static void init_usage_screen(lv_obj_t* scr) {
    usage_container = lv_obj_create(scr);
    lv_obj_set_size(usage_container, L.scr_w, L.scr_h);
    lv_obj_set_pos(usage_container, 0, 0);
    lv_obj_set_style_bg_opa(usage_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(usage_container, 0, 0);
    lv_obj_set_style_pad_all(usage_container, 0, 0);
    lv_obj_clear_flag(usage_container, LV_OBJ_FLAG_SCROLLABLE);
    attach_touch_actions(usage_container);

    lbl_title = lv_label_create(usage_container);
    lv_label_set_text(lbl_title, "Usage");
    lv_obj_set_style_text_font(lbl_title, L.title_font, 0);
    lv_obj_set_style_text_color(lbl_title, COL_TEXT, 0);
    // The nudge balances the corner logo on the left; smaller on small
    // screens where the logo is 40px and the battery icon sits closer.
    lv_obj_align(lbl_title, LV_ALIGN_TOP_MID, L.title_nudge, L.title_y);

    // Usage panels (shown when connected) live in a transparent full-size group
    // so they can be toggled against the pairing hint as one unit.
    usage_group = lv_obj_create(usage_container);
    lv_obj_set_size(usage_group, L.scr_w, L.scr_h);
    lv_obj_set_pos(usage_group, 0, 0);
    lv_obj_set_style_bg_opa(usage_group, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(usage_group, 0, 0);
    lv_obj_set_style_pad_all(usage_group, 0, 0);
    lv_obj_clear_flag(usage_group, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(usage_group, LV_OBJ_FLAG_EVENT_BUBBLE);

    if (L.round) {
        build_round_usage(usage_group);
    } else {
        panel_session = make_usage_panel(usage_group, L.content_y, "Current",
                         &lbl_session_pct, &lbl_session_label,
                         &bar_session, &lbl_session_reset);

        // Enterprise-only overlays inside panel_session — hidden until enterprise data arrives
        lbl_session_pct_sym = lv_label_create(panel_session);
        lv_label_set_text(lbl_session_pct_sym, "%");
        lv_obj_set_style_text_font(lbl_session_pct_sym, L.reset_font, 0);
        lv_obj_set_style_text_color(lbl_session_pct_sym, COL_TEXT, 0);
        lv_obj_add_flag(lbl_session_pct_sym, LV_OBJ_FLAG_HIDDEN);

        lbl_spending_desc = lv_label_create(panel_session);
        lv_label_set_text(lbl_spending_desc, "of your monthly budget");
        lv_obj_set_style_text_font(lbl_spending_desc, L.reset_font, 0);
        lv_obj_set_style_text_color(lbl_spending_desc, COL_DIM, 0);
        lv_obj_set_pos(lbl_spending_desc, 0, L.usage_reset_y);
        lv_obj_add_flag(lbl_spending_desc, LV_OBJ_FLAG_HIDDEN);

        lbl_spending_status = lv_label_create(panel_session);
        lv_label_set_text(lbl_spending_status, "");
        lv_obj_set_style_text_font(lbl_spending_status, L.pace_font, 0);
        lv_obj_set_pos(lbl_spending_status, 0, L.usage_reset_y + 20);
        lv_obj_add_flag(lbl_spending_status, LV_OBJ_FLAG_HIDDEN);

        panel_weekly = make_usage_panel(usage_group,
                         L.content_y + L.usage_panel_h + L.usage_panel_gap, "Weekly",
                         &lbl_weekly_pct, &lbl_weekly_label,
                         &bar_weekly, &lbl_weekly_reset);
    }
    // Recolor enabled so enterprise period box can color pace and reset separately
    lv_label_set_recolor(lbl_weekly_reset, true);

    build_pair_group(usage_container);
    build_idle_group(usage_container);

    // Status line — always visible on the usage view. Driven by ui_tick_anim().
    lbl_anim = lv_label_create(usage_container);
    lv_label_set_text(lbl_anim, "");
    lv_obj_set_style_text_font(lbl_anim, L.anim_font, 0);
    lv_obj_set_style_text_color(lbl_anim, COL_ACCENT, 0);
    lv_obj_align(lbl_anim, LV_ALIGN_BOTTOM_MID, 0, L.anim_y);
}

// ======== Public API ========

void ui_init(void) {
    compute_layout(board_caps());

    lv_obj_t* scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, COL_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    if (L.small_icons) init_icon_dsc_rgb565a8(&logo_dsc, LOGO_SMALL_WIDTH, LOGO_SMALL_HEIGHT, logo_small_data);
    else               init_icon_dsc_rgb565a8(&logo_dsc, LOGO_WIDTH, LOGO_HEIGHT, logo_data);
    init_battery_icons();

    init_usage_screen(scr);
    splash_init(scr);

    if (splash_get_root()) {
        attach_touch_actions(splash_get_root());
    }

    if (L.show_logo) {
        logo_img = lv_image_create(scr);
        lv_image_set_src(logo_img, &logo_dsc);
        lv_obj_set_pos(logo_img, L.margin, L.logo_y);
    }

    battery_img = lv_image_create(scr);
    lv_image_set_src(battery_img, &battery_dscs[0]);
    lv_obj_set_pos(battery_img, L.scr_w - L.batt_w - L.margin, L.batt_y);
    // Boards without battery telemetry never show the indicator (per the HAL
    // contract; previously every board drew the empty-battery glyph).
    if (!board_caps().has_battery) {
        lv_obj_del(battery_img);
        battery_img = nullptr;
    }

    // Above the usage view and the splash, below the charge overlay — the
    // pairing gesture can be started from either screen.
    build_pair_toast(scr);

    // Last, so the charge overlay covers everything else when it plays.
    charge_anim_init(scr);
}

void ui_update(const UsageData* data) {
    if (!data->valid) return;
    last_data_ms = lv_tick_get();   // a valid usage update just landed → dot goes green
    data_received = true;

    if (data->clock_epoch > 0) {    // daemon supplied wall-clock time → drive the title clock
        clock_base_epoch = data->clock_epoch;
        clock_base_ms = last_data_ms;
        clock_fmt = data->clock_fmt;
    } else if (clock_base_epoch != 0) {   // clock turned off daemon-side → revert title to "Usage"
        clock_base_epoch = 0;
        clock_last_min = -1;
        lv_label_set_text(lbl_title, "Usage");
    }

    // Three layouts share the two panels:
    //   dual        — 5-hour + weekly, a bar each (the classic Pro/Max view)
    //   single      — the account has only ONE of those windows. The top panel
    //                 shows it big, the bottom one shows how far through the
    //                 window we are, coloured by pace (used% vs elapsed%).
    //   enterprise  — spending % on top, billing period below. Same widget
    //                 arrangement as "single", which is modelled on it.
    const bool ent    = data->enterprise;
    const bool single = !ent && (data->has_session != data->has_weekly);
    const bool weekly_only = single && data->has_weekly;
    const bool big    = ent || single;      // one big number in the top panel

    // The number the top panel shows, and its reset countdown.
    const float top_pct  = weekly_only ? data->weekly_pct : data->session_pct;
    const int   top_mins = weekly_only ? data->weekly_reset_mins
                                       : data->session_reset_mins;
    const int   s_pct    = (int)(top_pct + 0.5f);

    // Elapsed share of the window/period — the yardstick for pace.
    int time_pct = data->time_pct;
    if (single) {
        const int window_mins = weekly_only ? 7 * 24 * 60 : 5 * 60;
        time_pct = (top_mins < 0) ? 0 : 100 - (top_mins * 100) / window_mins;
        if (time_pct < 0)   time_pct = 0;
        if (time_pct > 100) time_pct = 100;
    }

    const bool limited = strcmp(data->status, "rejected") == 0 || top_pct >= 100.0f;

    if (big) {
        // Big number-only label + small "%" symbol + a line saying of what
        lv_obj_set_style_text_font(lbl_session_pct, L.ent_pct_font, 0);
        lv_label_set_text(lbl_session_label,
                          ent ? "Spending" : weekly_only ? "Weekly" : "Current");
        lv_obj_add_flag(lbl_session_reset, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(lbl_session_pct_sym, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(lbl_spending_desc,   LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(lbl_spending_status,   LV_OBJ_FLAG_HIDDEN);
        if (single && limited) {
            lv_label_set_text(lbl_spending_desc, "Limit reached");
            lv_obj_set_style_text_color(lbl_spending_desc, COL_RED, 0);
        } else {
            lv_label_set_text(lbl_spending_desc,
                              ent         ? "of your monthly budget" :
                              weekly_only ? "of your weekly limit"
                                          : "of your 5-hour limit");
            lv_obj_set_style_text_color(lbl_spending_desc, COL_DIM, 0);
        }
    } else {
        lv_obj_set_style_text_font(lbl_session_pct, L.pct_font, 0);
        lv_label_set_text(lbl_session_label, "Current");
        lv_obj_clear_flag(lbl_session_reset, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(lbl_session_pct_sym, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(lbl_spending_desc,   LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(lbl_spending_status, LV_OBJ_FLAG_HIDDEN);
    }
    if (panel_weekly) lv_obj_clear_flag(panel_weekly, LV_OBJ_FLAG_HIDDEN);

    char buf[64];

    // Pace: how the used share compares with the elapsed share (big layouts)
    const char* pace_text = "Under pace";
    const char* pace_hex  = "788c5d";   // matches THEME_GREEN
    if (top_pct > (float)time_pct + 15.0f) {
        pace_text = "Over pace";  pace_hex = "c0392b";
    } else if (top_pct > (float)time_pct - 15.0f) {
        pace_text = "On pace";    pace_hex = "d97757";
    }

    if (big) {
        lv_label_set_text_fmt(lbl_session_pct, "%d", s_pct);
        lv_obj_align_to(lbl_session_pct_sym, lbl_session_pct,
                        LV_ALIGN_OUT_RIGHT_TOP, 4, 12);
    } else {
        lv_label_set_text_fmt(lbl_session_pct, "%d%%", s_pct);
        format_reset_time(data->session_reset_mins, buf, sizeof(buf));
        lv_label_set_text(lbl_session_reset, buf);
    }

    set_gauge(bar_session, s_pct, pct_color(top_pct));

    if (big) {
        // Time box: elapsed % + pace-coloured bar + "<pace> - <when it resets>"
        lv_label_set_text(lbl_weekly_label,
                          ent ? "Period" : "Elapsed");
        lv_label_set_text_fmt(lbl_weekly_pct, "%d%%", time_pct);
        lv_color_t bar_pace = (single && limited) ? COL_RED :
                              (top_pct <= (float)time_pct) ? L.gauge_ok :
                              (top_pct <= (float)time_pct + 15.0f) ? COL_AMBER :
                              COL_RED;
        set_gauge(bar_weekly, time_pct, bar_pace);
        if (ent) {
            snprintf(buf, sizeof(buf), "#%s %s# - #faf9f5 Resets %s#",
                     pace_hex, pace_text, data->reset_date);
        } else if (top_mins < 0) {
            snprintf(buf, sizeof(buf), "---");           // host sent no reset time
        } else {
            char left[20];
            format_time_left(top_mins, left, sizeof(left));
            // Out of quota: pace is moot, when it comes back is the news.
            if (limited) snprintf(buf, sizeof(buf), "#c0392b Limited# - #faf9f5 %s#", left);
            else         snprintf(buf, sizeof(buf), "#%s %s# - #faf9f5 %s#",
                                  pace_hex, pace_text, left);
        }
        lv_label_set_text(lbl_weekly_reset, buf);
    } else {
        int w_pct = (int)(data->weekly_pct + 0.5f);
        lv_label_set_text(lbl_weekly_label, "Weekly");
        lv_label_set_text_fmt(lbl_weekly_pct, "%d%%", w_pct);
        set_gauge(bar_weekly, w_pct, pct_color(data->weekly_pct));
        format_reset_time(data->weekly_reset_mins, buf, sizeof(buf));
        lv_label_set_text(lbl_weekly_reset, buf);
    }
}

// Pick the usage-view sub-screen: pairing hint (BLE down), the idle "Zzz" screen
// (connected but data has gone stale), or the live usage panels. Only re-lays-out
// on an actual change. The animated status line stays visible everywhere — it
// reads "Listening…" on the idle screen, keeping it alive rather than frozen.
static void update_view_state(void) {
    if (!usage_group || !pair_group || !idle_group) return;
    int v;
    if (demo_until_ms && (int32_t)(demo_until_ms - lv_tick_get()) > 0) {
        v = 2;  // demo payload on screen — no host needed
    } else if (!s_ble_connected) {
        v = 0;  // pairing hint
    } else if (data_received && (lv_tick_get() - last_data_ms) < DATA_FRESH_MS) {
        v = 2;  // live usage
    } else {
        v = 1;  // idle / Zzz
    }
    if (v == view_state) return;
    view_state = v;
    lv_obj_add_flag(pair_group, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(idle_group, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(usage_group, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(v == 0 ? pair_group : v == 1 ? idle_group : usage_group,
                      LV_OBJ_FLAG_HIDDEN);
}

void ui_tick_anim(void) {
    if (current_screen != SCREEN_USAGE) return;
    update_view_state();
    if (view_state == 1) splash_mini_tick();   // animate the sleeping creature on the idle screen

    uint32_t now = lv_tick_get();

    // Title clock: once the daemon has sent wall-clock time, replace "Usage" with
    // the live time, advanced locally so it ticks every minute between payloads.
    if (clock_base_epoch > 0) {
        time_t cur = (time_t)(clock_base_epoch + (now - clock_base_ms) / 1000);
        struct tm tmv;
        gmtime_r(&cur, &tmv);   // epoch is already local wall-clock → gmtime keeps it as-is
        if (tmv.tm_min != clock_last_min) {   // only rewrite the title when the minute changes
            clock_last_min = tmv.tm_min;
            char tbuf[12];
            if (clock_fmt == 12) {
                int h12 = tmv.tm_hour % 12;
                if (h12 == 0) h12 = 12;
                snprintf(tbuf, sizeof(tbuf), "%d:%02d %s", h12, tmv.tm_min,
                         tmv.tm_hour < 12 ? "AM" : "PM");
            } else {
                snprintf(tbuf, sizeof(tbuf), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
            }
            lv_label_set_text(lbl_title, tbuf);
        }
    }

    if (now - anim_msg_start >= ANIM_MSG_MS) {
        anim_msg_idx = (anim_msg_idx + 1) % ANIM_MSG_COUNT;
        anim_msg_start = now;
    }

    if (now - anim_last_ms < spinner_ms[anim_spinner_idx]) return;
    anim_last_ms = now;
    anim_phase = (anim_phase + 1) % SPINNER_PHASES;
    anim_spinner_idx = (anim_phase < SPINNER_COUNT) ? anim_phase
                                                    : (SPINNER_PHASES - anim_phase);

    // Status text by priority. Whimsical messages only when connected & settled.
    const char* text;
    if (!s_ble_connected) {
        text = "Waiting";              // advertising / waiting for a host connection
    } else if (view_state == 1) {      // idle — alternate so it reads as alive AND data-less
        text = (anim_msg_idx & 1) ? "No data" : "Listening";
    } else if (now - connected_at_ms < 5000) {
        text = "Connected";
    } else {
        text = anim_messages[anim_msg_idx];
    }

    // All states share the whimsical style: "<glyph> <Title-case word>…"
    static char buf[80];
    snprintf(buf, sizeof(buf), "%s %s\xE2\x80\xA6",
             spinner_frames[anim_spinner_idx], text);
    lv_label_set_text(lbl_anim, buf);
}

void ui_demo_hold(void) {
    demo_until_ms = lv_tick_get() + 60000;
    if (demo_until_ms == 0) demo_until_ms = 1;
    update_view_state();
}

static screen_t prev_non_splash_screen = SCREEN_USAGE;
static void apply_battery_visibility(void) {
    if (!battery_img) return;
    if (current_screen == SCREEN_SPLASH) lv_obj_add_flag(battery_img, LV_OBJ_FLAG_HIDDEN);
    else                                  lv_obj_clear_flag(battery_img, LV_OBJ_FLAG_HIDDEN);
}

static void global_click_cb(lv_event_t* e) {
    (void)e;
    if (current_screen == SCREEN_SPLASH) ui_show_screen(prev_non_splash_screen);
    else                                  ui_show_screen(SCREEN_SPLASH);
}

void ui_show_screen(screen_t screen) {
    lv_obj_add_flag(usage_container, LV_OBJ_FLAG_HIDDEN);
    splash_hide();

    switch (screen) {
    case SCREEN_SPLASH:  splash_show(); break;
    case SCREEN_USAGE:   lv_obj_clear_flag(usage_container, LV_OBJ_FLAG_HIDDEN); break;
    default: break;
    }

    if (logo_img) {
        if (screen == SCREEN_SPLASH) lv_obj_add_flag(logo_img, LV_OBJ_FLAG_HIDDEN);
        else                          lv_obj_clear_flag(logo_img, LV_OBJ_FLAG_HIDDEN);
    }

    if (screen != SCREEN_SPLASH) prev_non_splash_screen = screen;
    current_screen = screen;
    apply_battery_visibility();
}

void ui_toggle_splash(void) {
    if (current_screen == SCREEN_SPLASH) ui_show_screen(prev_non_splash_screen);
    else                                  ui_show_screen(SCREEN_SPLASH);
}

screen_t ui_get_current_screen(void) {
    return current_screen;
}

void ui_update_ble_status(ble_state_t state, const char* name, const char* mac) {
    (void)name; (void)mac;
    bool was_connected = s_ble_connected;
    s_ble_connected = (state == BLE_STATE_CONNECTED);

    if (s_ble_connected && !was_connected) connected_at_ms = lv_tick_get();
    // pair / idle / usage — picked from connection + data freshness.
    update_view_state();
}

// How long the overlay outlives the last state report. One watchdog covers
// every ending: the finger lifting mid-gesture (no release event is guaranteed
// — LVGL can send PRESS_LOST instead), and DONE, which nothing else clears.
#define PAIR_TOAST_MS 2000

void ui_set_pair_state(pair_ui_t state) {
    if (!pair_toast) return;
    const bool changed = (state != pair_ui_state);
    pair_ui_state = state;

    if (state == PAIR_UI_NONE) {
        if (changed) pair_toast_dismiss(pair_toast_timer);
        return;
    }

    if (changed) {
        const char* text;
        lv_color_t  color;
        switch (state) {
        case PAIR_UI_ARMED:    text = "Release now to pair";        color = COL_ACCENT; break;
        case PAIR_UI_TOO_LONG: text = "Release and retry";          color = COL_RED;    break;
        case PAIR_UI_NOT_YET:  text = "Not yet - link just dropped"; color = COL_DIM;   break;
        case PAIR_UI_DONE:     text = "Pairing - ready to connect"; color = COL_GREEN;  break;
        default:               text = "Keep holding";               color = COL_DIM;    break;
        }
        lv_label_set_text(pair_toast_lbl, text);
        lv_obj_set_style_text_color(pair_toast_lbl, color, 0);
        lv_obj_set_style_border_color(pair_toast, color, 0);
        lv_obj_clear_flag(pair_toast, LV_OBJ_FLAG_HIDDEN);
        lv_obj_align(pair_toast, LV_ALIGN_CENTER, 0, 0);   // the text changed the height
    }

    // Every call feeds the watchdog, so a gesture that keeps reporting keeps
    // the overlay, and one that stops gets two seconds of reading time.
    if (!pair_toast_timer)
        pair_toast_timer = lv_timer_create(pair_toast_dismiss, PAIR_TOAST_MS, nullptr);
    lv_timer_set_period(pair_toast_timer, PAIR_TOAST_MS);
    lv_timer_reset(pair_toast_timer);
    lv_timer_resume(pair_toast_timer);
}

bool ui_pair_overlay_active(void) { return pair_ui_state != PAIR_UI_NONE; }

void ui_set_pairing_rejected(bool rejected) {
    if (!pair_l1 || rejected == pair_rejected) return;
    pair_rejected = rejected;

    if (rejected) {
        // "To pair" is true but useless here: the host says the two ARE paired,
        // so the user needs to hear that the host's key is the stale one and
        // that clearing it there is the half that this board cannot do.
        lv_label_set_text(pair_l1, "Pairing failed");
        lv_label_set_text(pair_l2, "the host has a stale key");
        lv_label_set_text(pair_l3, "remove it there, then retry");
        lv_obj_set_style_text_color(pair_l1, COL_RED, 0);
    } else {
        const char* key = board_caps().pair_key ? board_caps().pair_key : "the power button";
        lv_label_set_text(pair_l1, "To pair");
        lv_label_set_text_fmt(pair_l2, "hold %s", key);
        lv_label_set_text(pair_l3, "for 3 seconds, then release");
        lv_obj_set_style_text_color(pair_l1, COL_TEXT, 0);
    }
    lv_obj_align(pair_l1, LV_ALIGN_TOP_MID, 0, L.pair_y1);
    lv_obj_align(pair_l2, LV_ALIGN_TOP_MID, 0, L.pair_y2);
    lv_obj_align(pair_l3, LV_ALIGN_TOP_MID, 0, L.pair_y3);
}

void ui_update_battery(int percent, bool charging) {
    if (!battery_img) return;
    int idx;
    if (charging) {
        idx = 4;
    } else if (percent < 0) {
        idx = 0;
    } else if (percent <= 10) {
        idx = 0;
    } else if (percent <= 35) {
        idx = 1;
    } else if (percent <= 75) {
        idx = 2;
    } else {
        idx = 3;
    }
    lv_image_set_src(battery_img, &battery_dscs[idx]);
    apply_battery_visibility();
}
