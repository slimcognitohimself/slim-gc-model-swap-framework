/* msf_cosmetics.h: the Model Swap Framework's Cosmetics Station service, by Slim Cognito (MIT).
 * Service "rac2-model-swap-framework/cosmetics", version 2 (MSF 4.0.0 on; version 1: MSF 3.7.0 to 3.9.x).
 * Ratchet & Clank 2: v1.01, v2.00 and PAL.
 *
 * Version 2 adds, at the ends of the structs (a version 1 caller is served as before):
 *   - state: the station's style (Classic, or Modern: Up Your Arsenal's Armor Vendor pod); how MSF lays out its texts
 *     (the description's box, the size it draws it at and how far it has scrolled; the right panel's recap as MSF
 *     writes it, and the look-limit note, each with its box and size); each grid version's name;
 *   - item: the icon MSF painted on the game's picture (its name and its 64 x 64 art), to draw it in your own style.
 *
 * MSF's Cosmetics Stations open the game's own Armor Vendor (request_begin_slot(5, 1, 3, 0, 0), as a real one opens),
 * and so does the ship's wrench menu (Square at the ship). While a station's picker is up (the wrench menu's too, MSF
 * 3.8.0 on), MSF hides the vendor's own pieces and draws the picker: its frames and fills (the vendor's own art, moved
 * into the picker's layout and drawn by the vendor), then, from UI slot 0 (the Menu_Extras hook point), its texts, its
 * grid and its strip of icons. The game draws the model (Ratchet, or the wrench) last, over all of it. MSF keeps the
 * input, the lists, the picking and the saving.
 *
 * This service says what the picker shows, and lets another mod draw the page itself:
 *   - state(): what is showing, to be read each frame;
 *   - claim(): "I'm drawing this page", called each frame. While it holds, MSF doesn't draw the frames and their fills
 *     (the triangle behind the model too), the texts and the button pictures, nor the grid. It still draws the strip's
 *     icons with their highlight and the ticks on them, over one colour the caller gives that fills the strip's and the
 *     model window's rectangles, and the game still draws the model over that. A frame without the call and MSF draws
 *     everything again, so the page is never left empty;
 *   - highlight() (MSF 3.8.0 on): while a claim holds, the colour inside the strip's highlight, called each frame with
 *     claim(). Check that msf_cosmetics.size reaches it before calling it (an older MSF's table is shorter).
 * Without a claim (no such mod, or it stopped asking) the station looks exactly as it does without this service.
 *
 * Use (a native mod built with OpenRAC's mod SDK 1.42 or later):
 *
 *     #include "openrac/openrac_mod.h"
 *     #include "msf_cosmetics.h"
 *     static const msf_cosmetics* msf;
 *     static void found(void* user) {  // api->on_mods_loaded(mod, found, 0): every mod has loaded by then
 *         openrac_service s = {sizeof s};
 *         if (api->service_find(mod, MSF_COSMETICS_SERVICE, 1, &s) == OPENRAC_OK) msf = (const msf_cosmetics*)s.table;
 *     }
 *     // each frame (on_frame):
 *     msf_cosmetics_state st = {sizeof st};
 *     if (msf && msf->state(&st) && st.shown && msf->claim(mod, 0x1A2B3CFFu)) { ...draw the page from st... }
 *
 *     // and, MSF 3.8.0 on, the highlight's inside:
 *     if (msf->size >= offsetof(msf_cosmetics, highlight) + sizeof msf->highlight) msf->highlight(mod, 0x2A4F7AFFu);
 *
 * Version 2's members: ask for version 2 (service_find(mod, MSF_COSMETICS_SERVICE, 2, &s)), or ask for 1 and check a
 * struct's size reaches the member (msf_cosmetics_state.size as MSF filled it is yours; msf_cosmetics.size is MSF's).
 *
 * Call it on the game's thread (load, on_frame, a hook), not from an overlay or the render thread: keep what state()
 * gives for your overlay to draw. What it hands out (strings too) is valid until the next frame. Members are only ever
 * added at the end of each struct: check `size` before reading one added later than version 1.
 *
 * Places are in the game's 2D units, the ones its own vendor art and HUD use: x 0 to 512 across, y 0 to 416 down, the
 * whole picture the game draws. On PAL (448 lines) the game and MSF scale y by 448 / 416. Widescreen doesn't change
 * them: MSF's places, like the vendor art's, are the same with it on.
 */
#ifndef MSF_COSMETICS_H
#define MSF_COSMETICS_H

#include <stdint.h>

#define MSF_COSMETICS_SERVICE "rac2-model-swap-framework/cosmetics"
#define MSF_COSMETICS_VERSION 2

/* What a station has open (msf_cosmetics.station, msf_cosmetics_state.step). 0 for a real Armor Vendor. */
enum {
    MSF_STEP_NONE = 0,       /* no station open */
    MSF_STEP_LOOK = 1,       /* the picker: a look (strip) and its version (grid); tabs */
    MSF_STEP_PROTECTION = 2, /* the picker: Protection (the strip its rows) */
    MSF_STEP_HELMET = 3,     /* the picker: a helmet (strip) and its colours (grid; MSF 3.8.0 on, before: the strip its rows) */
    MSF_STEP_FEET = 4,       /* the picker: Foot Items (the strip its rows) */
    /* The ship's wrench menu (Square at the ship). MSF 3.8.0 on, the picker: */
    MSF_STEP_WRENCH = 5,        /* a wrench (strip) and its finish (grid); tabs Wrenches and Replacers */
    MSF_STEP_WRENCH_FINISH = 6, /* MSF 3.7.0 only (its own step); never given from 3.8.0 (the finish is step 5's grid) */
    MSF_STEP_WRENCH_BUFF = 7,   /* MSF 3.7.0 only; never given from 3.8.0 (the buff is in step 8's rows) */
    MSF_STEP_WRENCH_DAMAGE = 8  /* its damage (the strip its rows: each Omniwrench, then in Gold and Platinum) */
};

/* The grid's cells (msf_cosmetics_state.cell_kind). */
enum {
    MSF_CELL_EMPTY = 0,   /* past the versions (MSF draws a faint box) */
    MSF_CELL_AS_IS = 1,   /* cell 0: the look as it is, the helmet, the wrench as it comes (MSF draws an X) */
    MSF_CELL_COLOURS = 2  /* a version: its two colours (cell_colour), split on the diagonal */
};

/* The station's style (msf_cosmetics_state.style, version 2): the installer's Cosmetics Stations question. */
enum {
    MSF_STYLE_NONE = 0,    /* the ship's wrench menu, or no station open */
    MSF_STYLE_CLASSIC = 1, /* the Megacorp vendor stations */
    MSF_STYLE_MODERN = 2   /* Up Your Arsenal's Armor Vendor pod in their place: the menu opens once the pod has closed */
};

/* How MSF draws its texts (version 2): the game's large font (FontPrintScaled with GetEffectTextureDescriptor(1) and
 * the glyph table the decomp calls g_font_glyphs_small: text_draw_window_small's), at a size of its own (a scale of the
 * font's full size), wrapped at the words to its box's width less 7 (from x0 + 4 to x1 - 3) by the glyphs' widths at
 * that size (0x01 a new line; a word too wide even at MSF_TEXT_LEAST broken), each line MSF_TEXT_LINE x the scale
 * below the last, inside the box (cut at its edges). Its first line's capitals sit 2.1 under the line's top: see each
 * text's note for where that is. */
#define MSF_TEXT_SCALE 0.8f /* the size MSF draws at, less when the widest word wouldn't fit a line whole */
#define MSF_TEXT_LEAST 0.55f
#define MSF_TEXT_LINE 16.0f /* the font's line at full size */

#define MSF_ICON_SIDE 64 /* msf_cosmetics_item.icon_art (version 2) */

#define MSF_TABS 6
#define MSF_CELLS 16        /* the grid's cells: it never scrolls */
#define MSF_GRID_COLUMNS 4

/* The description scrolls by itself, as Up Your Arsenal's Armor Vendor scrolls its text: taller than its box, it waits
 * MSF_ABOUT_WAIT frames, rises MSF_ABOUT_SPEED units a frame until it has left the box's top, starts again
 * MSF_ABOUT_RESTART units under the box's bottom, waits, and so on. A new text starts at the top. No button moves it. */
#define MSF_ABOUT_WAIT 200
#define MSF_ABOUT_SPEED 0.17333f  /* 0.0005 of the screen's height, times 5 / 6 */
#define MSF_ABOUT_RESTART 2.08f   /* 0.005 of the screen's height */

/* The picker as MSF would draw it this frame (msf_cosmetics.state). Texts are the game's: 0x01 is a new line, 0x10 to
 * 0x15 the pad's buttons (0x10 Cross, 0x12 Triangle, 0x14 L1, 0x15 R1). */
typedef struct msf_cosmetics_state {
    uint32_t size;  /* sizeof(msf_cosmetics_state), set by the caller: MSF fills what fits */
    int32_t step;   /* MSF_STEP_* */
    int32_t shown;  /* 1 while the picker has the screen (steps 1 - 4; 5 and 8 from MSF 3.8.0): a claim holds only then */
    float fade;     /* how far the screen has faded in, 0 - 1 (in as it opens, out as it closes). MSF draws its texts,
                     * grid and icons only at 1; the frames fade with the vendor */
    /* the top bar: the tab shown in the middle, its neighbours by L1 and R1 (look and wrench steps), or the step's title */
    int32_t tab;                    /* the tab shown: 0 - 5 (look step), 0 - 1 (wrench step) */
    const char* tab_current;        /* its name: Megacorp, Gadgetron, Gadgetron +, DreadZone, DreadZone + or Custom; Wrenches
                                     * or Replacers; null in the steps without tabs */
    const char* tab_prev;           /* the tab shown left of it, null at the first (MSF dims L1's button; L1 still
                                     * goes round to the last) */
    const char* tab_next;           /* the tab shown right of it, null at the last (R1 dimmed; it goes round to the first) */
    const char* tab_keys[2];        /* the buttons that change tab: "\x14" (L1), "\x15" (R1) */
    const char* title;              /* steps 2 - 4 and 8: "Protection", "Helmet", "Foot Items", "Damage" (no tabs); null in
                                     * the look and wrench steps */
    /* the left panel */
    const char* about;              /* the whole description (scrolled as MSF_ABOUT_* say); null none */
    const char* note;               /* a note MSF shows in the right panel when the imported looks are left out (an older
                                     * OpenRAC on this device); null almost always */
    /* the right panel: the grid (look, helmet and wrench steps), or the picks so far (the others) */
    int32_t grid;                   /* 1 while the player is in the grid (Up went in), 0 on the strip */
    int32_t cells;                  /* its versions, up to MSF_CELLS, in rows of MSF_GRID_COLUMNS */
    int32_t cell;                   /* the one highlighted */
    int32_t cell_worn;              /* the one in use (MSF ticks it), -1 none */
    int32_t cell_first;             /* the first shown: always 0 (the grid never scrolls) */
    int32_t cell_kind[MSF_CELLS];   /* MSF_CELL_* */
    uint32_t cell_colour[MSF_CELLS][2]; /* each version's colours, 0xRRGGBB (above its diagonal, below it); as MSF draws
                                          * them (grey while the installer hasn't measured them yet) */
    const char* picked[3];          /* steps 2 - 4: picked so far (the look's version, the protection, the helmet); step 8:
                                     * the wrench with its finish first; "" none */
    /* the name bar */
    const char* name;               /* the row highlighted, e.g. "Marauder (6668)": the look's version, the protection... */
    const char* prompt[2];          /* its buttons, as MSF draws them: "\x10 Select" and "\x12 Exit" ("\x12 Back" in the grid).
                                     * Nothing is bought (no question), nothing locked (only what is owned is listed);
                                     * what is in use: cell_worn, and item's worn */
    /* the strip */
    int32_t items;                  /* the tab's looks (look step), the helmets (helmet step), the tab's wrenches (wrench step),
                                     * the step's rows (the others): msf_cosmetics.item */
    int32_t item;                   /* the one highlighted */
    /* places (the game's 2D units, see above) */
    float strip_rect[4];            /* the icon strip: x0, y0, x1, y1 (claim's colour fills it) */
    float window_rect[4];           /* the model window: x0, y0, x1, y1 (claim's colour fills it) */
    float preview[3];               /* where MSF stands Ratchet's model in it: its middle x, y and his height (the wrench's
                                     * model stands on his middle, about as tall) */
    /* Version 2 (MSF 4.0.0 on): check `size` reaches a member before reading it. */
    int32_t style;                  /* MSF_STYLE_*: the station's (MSF_STYLE_NONE in the wrench menu) */
    float about_rect[4];            /* the description's box: x0, y0, x1, y1 */
    float about_scale;              /* the size MSF draws it at (see MSF_TEXT_*); 1 when MSF can't (the game's own window
                                     * text draws it then, at full size); 0 with no description */
    float about_scroll;             /* how far it has scrolled (MSF_ABOUT_*): 0 at the top, less as it rises. Its first
                                     * line's capitals are 0.5 under about_rect's y0 plus this */
    const char* recap;              /* the right panel in the steps without a grid (2, 4 and 8): the picks so far as MSF
                                     * writes them, e.g. "Liberator\x01\x01Protection: Infernox (85)"; null in the grid steps */
    float recap_rect[4];            /* its box */
    float recap_scale;              /* its size: as about_scale, and less again (down to MSF_TEXT_LEAST) till all of it is
                                     * in its box (it doesn't scroll). Its first line's capitals 2.1 under y0 */
    float note_rect[4];             /* the look-limit note's box (note, above), its first line's capitals 2.1 under y0 */
    float note_scale;               /* its size, as recap_scale; 0 without a note */
    const char* cell_name[MSF_CELLS]; /* each version's name in the grid steps, as the name bar shows the highlighted one */
} msf_cosmetics_state;

/* One of the strip's entries (msf_cosmetics.item). */
typedef struct msf_cosmetics_item {
    uint32_t size;    /* sizeof(msf_cosmetics_item), set by the caller */
    const char* name; /* the look's name (look step), the helmet's, the wrench's, or the row's */
    int32_t icon;     /* its icon: the game's icon number (GetIconFrame's first argument). MSF 3.8.0 on, an icon the game
                       * doesn't have (an imported look's, a helmet's, a wrench's, the X) is one of the game's inventory
                       * pictures that MSF paints over while the vendor is open: draw it by that number as any other */
    int32_t worn;     /* the look, helmet and wrench steps: 1 for the one in use (MSF ticks it) */
    /* Version 2 (MSF 4.0.0 on): check `size` reaches a member before reading it. */
    const char* icon_name;   /* the icon MSF painted on `icon`'s picture: a look's id ("uya2", "dl0"...), "h:<helmet>"
                              * ("h:carbonox", "h:dl0"...), "w0" - "w3" (the Omniwrenches, the lightsaber) or "x" (none);
                              * null when `icon` is the game's own */
    const uint8_t* icon_art; /* that icon: MSF_ICON_SIDE square, 4-bit opacity (two texels a byte, the left one in the high
                              * half), rows top first, as MSF paints it in the picture's own colour; null with icon_name */
} msf_cosmetics_item;

struct openrac_mod;

typedef struct msf_cosmetics {
    uint32_t size; /* sizeof(msf_cosmetics) as MSF built it */
    /* What a station has open now: MSF_STEP_*, 0 none (a real Armor Vendor too). */
    int32_t (*station)(void);
    /* "I'm drawing this page" (see above): call it every frame you draw it. `fill` is the colour of the strip's and the
     * model window's rectangles, 0xRRGGBBAA (AA 255 opaque, 0 none). Holds this frame and the next. Returns 1 while the
     * picker is up (the claim taken), 0 when it isn't (nothing to claim). `caller`: your mod's handle. */
    int32_t (*claim)(struct openrac_mod* caller, uint32_t fill);
    /* The picker now: fills `out` (its size set) and returns its step; 0 (nothing else filled) when none is open. */
    int32_t (*state)(msf_cosmetics_state* out);
    /* The strip's entry `index` (0 to state's items - 1): 1, or 0 past its end. */
    int32_t (*item)(int32_t index, msf_cosmetics_item* out);
    /* MSF 3.8.0 on (check `size` first). While a claim holds: the colour inside the strip's highlight, 0xRRGGBBAA, in
     * place of the game's dark blue; the pulsing rim, the icons and the ticks stay. Called each frame with claim(), and it
     * lapses the same way. Returns 1 when taken. */
    int32_t (*highlight)(struct openrac_mod* caller, uint32_t fill);
} msf_cosmetics;

#endif
