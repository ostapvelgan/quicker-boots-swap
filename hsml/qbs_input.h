/* Quicker Boots Swap: the D-pad Down state machine and the pure helpers around it (qbs_input.c, qbs_hsml.c, tests/test_input.c).
   The machine is based on Hyrule Masquerade (PixelSage, MIT) lichii/hm_input.h at b22cceb, names prefixed qbs_, moved from D-pad Up to Down.
   Bits of the game's held word (sead::Controller pad indices; Masquerade's trace for A, B, R, Up, the sticks; Down measured in brief 01):
   A 0, B 1, Y 4, R 14, D-pad Up 16, D-pad Down 17, left stick 20-23, right stick 24-27. */
#pragma once
#include <stdint.h>

#define QBS_A      (1u << 0)
#define QBS_B      (1u << 1)
#define QBS_Y      (1u << 4)            /* Nintendo Y = PlayStation Square = Xbox X (positional mapping) */
#define QBS_R      (1u << 14)
#define QBS_UP     (1u << 16)
#define QBS_DOWN   (1u << 17)
#define QBS_STICKS 0x0FF00000u          /* left and right stick directions */

#define QBS_TAP_FRAMES 6                /* a real tap lasts about 100 ms */

enum { QBS_IDLE, QBS_PASS, QBS_PENDING, QBS_OPEN, QBS_CANCELLED, QBS_TAP, QBS_DONE, QBS_SETTLE };
#define QBS_TAP_WAIT_FRAMES 180         /* updates the release's tap waits for the gameplay gate before it is given up */
#define QBS_SETTLE_FRAMES 6             /* frames between the drawer's close and the replayed Down the release asks for */

typedef struct {
    uint32_t phase, frames;
    uint64_t t0;
    uint32_t equip_ok;                 /* latched when the drawer closes: 1 = wear the aimed pair, 0 = change nothing (B) */
    uint32_t hide_a, hide_y;           /* a press made while the drawer was up stays hidden until the button is released */
    uint32_t opens, taps, cancels, closes;   /* counters for the log */
    uint32_t a_old;                    /* A was held in the previous update of the open drawer (an A already held at the open counts as old) */
    uint32_t a_presses;                /* new A presses made in the open drawer, in all (the module reads the difference) */
    uint32_t tap_wait, rtaps, giveups; /* updates waited for the gate; requested taps replayed; requests given up */
    uint32_t tap_req;                  /* the module asks for the game's own Down tap once the drawer is closed (Unequip of the worn pair) */
} QbsInput;

/* held: the game's new held word; now/hold in timer ticks (hold = 200 ms); gate: 1 when a drawer may open now.
   D-pad Down: a press shorter than hold is replayed to the game as a tap; a hold opens the boots drawer (R is faked held, which opens
   the game's equipment drawer); a new A press and Y are hidden while it is up (an A already held at the open reaches the game); D-pad Up and the rest pass untouched. */
uint32_t qbs_input_step(QbsInput *s, uint32_t held, uint64_t now, uint64_t hold, int gate);
/* 1 when Down is held now and was held in this controller's previous update, and no press is tracked: not a new press (the game derives
   about three controllers from the main one an update later; they carry its Down). The module leaves such an update untouched. */
int qbs_down_not_new(const QbsInput *s, uint32_t held, uint32_t prev);

/* The boots pairs, by the worn-slot names Armor_Adult_HeavyBoot (Iron) and Armor_Adult_HoverBoot (Hover). */
#define QBS_BOOTS_IRON  1
#define QBS_BOOTS_HOVER 2
/* The drawer's tiles: the owned pairs (an OWNED_COUNT of 1 or more), Iron then Hover. out has room for 2. Returns the count. */
int qbs_plan_boots(int iron_count, int hover_count, uint8_t *out);
/* The tile the cursor starts on: the slot's pair (cur, 0 = unknown) if listed, else the first. */
int qbs_cursor_tile(int cur, const uint8_t *tile, int n);
/* The tile the name label shows: at the open's own refresh (open_site) the tile the cursor starts on (open_tile), whose index the game's refresh
   does not know (it uses 0); at any other refresh, or with no valid open tile, the game's own index (sel). */
int qbs_caption_tile(int sel, int open_site, int open_tile, int n);
/* The pair a release means: the tile the game's own selection is on (the slide's index, sel) when it is a listed tile, else the fallback
   (the caption's pair, which the game leaves on tile 0 at open). */
int qbs_release_item(int sel, const uint8_t *tile, int n, int fallback);
/* Hiding a layout pane we do not own: hide only a pane that is visible now (visible bit 1), so "we hid it" is only ever true when we changed it. */
int qbs_pane_hide(int visible_now);
/* Putting it back: only a pane we hid (we_hid) and that is still hidden (visible_now 0); one another drawer hid or recorded since stays as it is. */
int qbs_pane_restore(int we_hid, int visible_now);
/* The prompt apply is due once per open of our drawer, when the game's open method has passed a layout in since this open's list build
   (fresh, with a screen) and that layout is from this very open (sc_opens == opens). The array call's screen is NOT compared: it is another object. */
int qbs_prompt_due(int open, int mine, int fresh, int have_screen, uint32_t sc_opens, uint32_t opens, uint32_t applied);
/* The per-frame read-back of what we wrote: only while open, ours, on the layout the apply wrote to, in this open. */
int qbs_prompt_keep_due(int open, int mine, int fresh, int applied_this_open, int same_layout);
/* Right after the game's sort-panes call for a drawer that is not ours: put back what we hid, now, before another drawer (Sync's L) records the panes. */
int qbs_sort_restore_due(int written, int mine, int outer_ok, int same_layout);
/* A pane's scale (x, y read back) that is not the wanted one: the game rewrote it, set it again. Tolerance 0.001. */
int qbs_scale_stale(float x, float y, float want);
/* What the release does: equip_ok = the drawer was closed by a release (0 after B); item = the pair under the cursor; cur = the slot's pair (0 = unknown). */
enum { QBS_REL_NOTHING = 0, QBS_REL_EQUIP };
int qbs_release_outcome(int equip_ok, int item, int cur);
/* May the drawer open: adult Link (1; child 0; unreadable -1), a gameplay state (the game's tap would act), at least one pair owned
   (owned bit 0 = Iron, bit 1 = Hover). Otherwise the press is the game's own. */
int qbs_open_gate(int adult, int gameplay, uint32_t owned);
/* the open gate's age from the list filter's latch: 1 adult, 0 child, -1 not seen yet (taken as adult; the filter still lists nothing for a child) */
int qbs_age_arg(int latch);
/* The age latch after a gameplay-gate change: it re-arms to -1 (unknown, taken as adult) when the gate rises, so time travel or a loaded
   save is re-read by the list filter on the next hold; otherwise it keeps. */
int qbs_age_rearm(int latch, int gate_was, int gate_now);
/* May our drawer take D-pad Down: not while R or Up is held, nor while another Quick Select (Sync's L drawer, the mask drawer) is open. */
int qbs_guard_ok(uint32_t held, int other_open);
/* The other_open flag, valid while an opening button of ANOTHER drawer (L, R, ZL, ZR, D-pad Up = the mask drawer; never D-pad Down, that is ours)
   was seen on any pad within `window` (ns) of `now`; `last` remembers when. Feed it every pad call: not every pad's held word carries the button. */
int qbs_other_open(int flag, uint32_t held, uint64_t now, uint64_t *last, uint64_t window);

/* The A step and the mark (Masquerade's hm_input.c a_step, first_choice, label_choice). Choices: Equip or Unequip. */
enum { QBS_CH_EQUIP = 0, QBS_CH_UNEQUIP = 1 };
/* The action a first A on a tile offers: Unequip when it is the slot's pair and worn, else Equip. */
int qbs_first_choice(int is_current, int worn);
/* An A press on the tile item: the mark moves to it (a new mark takes its first action) or, when it is already marked, the action flips. */
void qbs_a_step(int mark, int choice, int item, int first, int *new_mark, int *new_choice);
/* The action the prompt names for the tile under the cursor: its mark's, else its first. */
int qbs_label_choice(int mark, int choice, int item, int first);   /* the choice the label shows with the cursor on item: what the next A would make of it (qbs_a_step's new choice) */
/* What the release does with the mark. item = the pair under the cursor, cur = the slot's pair, worn = its worn flag (1/0, -1 unknown).
   A mark counts only when it is on the tile under the cursor; otherwise this is the plain release. */
enum { QBS_REL_WEAR = 2, QBS_REL_UNEQUIP_CUR, QBS_REL_UNEQUIP_OTHER };
int qbs_release_final(int equip_ok, int mark, int choice, int item, int cur, int worn);
/* The pair and its worn flag once the outcome is carried out. */
void qbs_release_result(int outcome, int item, int cur, int worn, int *pair, int *worn_after);
/* After the name and event writes the worn flag may not be the wanted one: 1 when the flag is known (0 or 1) and differs, so the game's tap flips it. */
int qbs_need_tap(int want_worn, int flag);
/* The calls an outcome makes itself (the Equipment screen's own two presses: the first on an unselected pair selects AND wears it, the second takes it off).
   SELECT = EQUIP_NAME + EQUIP_EVENT(wear); TAKEOFF = the place-10 flag setter(0) + EQUIP_EVENT(0), the game's toggle without the D-pad gate. The game's Down tap
   stays for the same-pair outcomes (WEAR, UNEQUIP_CUR) and as the fallback when the flag reads other than wanted afterwards. */
enum { QBS_STEP_SELECT = 1, QBS_STEP_TAKEOFF = 2 };
int qbs_release_steps(int outcome);
/* The take-off step runs right after the select step only for UNEQUIP_OTHER and only when the flag reads worn (1) then: never a wear, never on an unreadable flag. */
int qbs_takeoff_now(int outcome, int flag);
/* The tile colours: the open drawer's view (the mark, if any, shows what the release would do) and the look the tile keeps at the close. */
enum { QBS_LOOK_NORMAL = 0, QBS_LOOK_BROWN = 1, QBS_LOOK_BLUE = 2 };
int qbs_look_open(int item, int cur, int worn, int mark, int choice);
int qbs_look_close(int item, int pair, int worn_after);
/* the Select prompt's label: the game's own text, " / Equip  " or " / Unequip  " (two plain spaces) and a zero; its length without the zero, -1 when the text is empty, over 64 bytes, or the zero does not fit */
#define QBS_PR_TEXT_MAX 64
#define QBS_PR_LABEL_CAP 96
int qbs_prompt_label(const uint8_t *game, uint32_t len, int choice, uint8_t *out, uint32_t cap);
int qbs_box_holds(uint64_t ptr, uint32_t len, uint64_t want_ptr, uint32_t want_len);   /* a text box holds our text: same pointer and byte length */
int qbs_text_outside(uint64_t text, uint64_t lo, uint64_t hi);   /* a text the game keeps must not live in scratch [lo, hi) */

/* The poll after a release's requested tap (the game has its own cooldown after any boots change, so one tap can be ignored). Every ~10 updates
   the worn flag is read right before deciding. Bounded by time since the release, not by a retry count. */
#define QBS_POLL_LIMIT_MS 3000
#define QBS_POLL_EVERY 10               /* updates between a replay's end and the next read */
enum { QBS_POLL_WAIT, QBS_POLL_REPLAY, QBS_POLL_DONE, QBS_POLL_TIMEOUT, QBS_POLL_CANCEL };
/* cancel: the user's input wins. flag = the worn flag just read (-1 unreadable). DONE when flag == want (never a replay then). */
int qbs_poll_decide(int want, int flag, uint64_t elapsed_ms, uint64_t limit_ms, int cancel);
/* 1 when the poll must stop at once: the user's Down (phase PASS, PENDING, OPEN or CANCELLED), another drawer open, the gate down for more than
   the settle after a replay was made, or the age changed between two known values. */
int qbs_poll_cancel(uint32_t phase, int other_open, uint32_t gate_low_frames, int replayed, int age_a, int age_b);

/* ---- the Equipment sounds and the HUD bounce (slice 05) ----
   The game's pause screen plays "button_decide_EquipmentMenu_Impl" with two properties on its emitter: the tile's kind and the state before the press
   (1 = unequipped, the press equips; 2 = equipped, the press unequips). Masks are kind 12 and Lens 22 (measured); the boots have no kinds of their own that we know:
   QBS_SND_GENERIC_A / _B (9, 10) play the generic item equip/unequip sound, the same for both pairs; the user accepted it (the heel-click hop after the close
   plays the boots' own sounds). They are NOT the boots' Equipment-screen kinds. */
#define QBS_SND_GENERIC_A  9
#define QBS_SND_GENERIC_B 10
#define QBS_SND_BEFORE_UNEQUIPPED 1
#define QBS_SND_BEFORE_EQUIPPED   2
enum { QBS_RS_PLAIN = 0, QBS_RS_SOUND = 1 };
/* the kind for a pair (0 = unknown pair) */
int qbs_sound_kind(int pair);
/* the sound of an A press's step: the pair's kind and the state before. 0 when the pair is unknown (no sound). */
int qbs_step_sound(int pair, int choice, int *kind, int *before);
/* the release's sound: QBS_RS_PLAIN (the plain close: nothing changed, or the A press already sounded the outcome) or QBS_RS_SOUND (the pair's own
   sound instead of the drawer's close sound). The sound's pair and state come back in *kind / *before. */
int qbs_release_sound(int outcome, int item, int cur, int a_done, int *kind, int *before);
/* the bounce: a release bounces the slot when what the D-pad Down slot shows changes (another pair, or worn <-> not worn) */
int qbs_slot_changed(int cur, int worn, int fin_pair, int fin_worn);
#define QBS_HOP_HOLD_NS  2000000000LL
#define QBS_HOP_DELAY_SAME_NS  25000000LL    /* the bounce after a change on the same pair (A: worn <-> not worn): a little earlier than the 80 ms of 976edac */
#define QBS_HOP_DELAY_OTHER_NS 210000000LL   /* the bounce after switching to the other pair: a little later (Masquerade waits 150 ms) */
/* the bounce's delay: SAME when the release leaves the slot on the pair it showed (cur, known), else OTHER */
int64_t qbs_hop_delay_ns(int cur, int fin_pair);
/* The icon of a pair in its tile: a size in percent of the tile size (ICON_SCALE) and the Y offset added to the base translate. Hover's body is narrower and sits higher
   in its picture than Iron's, so each pair has its own. pair 1 = Iron, 2 = Hover; anything else gets Iron's. The numbers are estimates from a recording (see qbs_input.c). */
int qbs_icon_pct(int pair);
float qbs_icon_dy(int pair);
enum { QBS_HOP_IDLE = 0, QBS_HOP_WAIT, QBS_HOP_FIRE, QBS_HOP_DROP };
/* a pending hop is taken by the first SetUsing call of the HUD guide that is for the part it shows, when no more than the hold old */
int qbs_hop_hold(int64_t pending_ns, int64_t now_ns, int part_match);
/* when due: WAIT before, DROP when more than the hold late, FIRE when the guide is back (x0 == G) */
int qbs_hop_step(int64_t due_ns, int64_t now_ns, int back);
