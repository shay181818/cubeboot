#include <math.h>
#include "picolibc.h"
#include "structs.h"

#include "util.h"
#include "reloc.h"
#include "attr.h"

#include <ogc/machine/processor.h>

#include "usbgecko.h"
#include "menu.h"
#include "grid.h"
#include "games.h"
#include "gameid.h"

#include "dolphin_dvd.h"

#include "dir_tex_bin.h"
#include "dol_tex_bin.h"
#include "font.h"
#include "boot.h"
#include "ipl.h"
#include "os.h"

#include "time.h"

// TODO: this is all zeros except for one BNRDesc, so replace it with a sparse version
#include "default_opening_bin.h"
#include "gcm.h"
#include "bnr.h"

#include "emu/tweaks.h"

// for setup
__attribute_reloc__ void (*menu_alpha_setup)();

// for custom menus
__attribute_reloc__ void (*prep_text_mode)();
__attribute_reloc__ void (*gx_draw_text)(u16 index, text_group* text, text_draw_group* text_draw, GXColor* color);
__attribute_reloc__ void (*setup_gameselect_menu)(u8 alpha_0, u8 alpha_1, u8 alpha_2);
__attribute_reloc__ GXColorS10 *(*get_save_color)(u32 color_index, s32 save_type);
__attribute_reloc__ void (*setup_gameselect_anim)();
__attribute_reloc__ void (*setup_cube_anim)();
__attribute_reloc__ model_data *save_icon;
__attribute_reloc__ model_data *save_empty;

// for audio
__attribute_reloc__ void (*Jac_PlaySe)(u32);
__attribute_reloc__ void (*Jac_StopSoundAll)();

// for model gx
__attribute_reloc__ void (*model_init)(model* m, int process);
__attribute_reloc__ void (*draw_model)(model* m);
__attribute_reloc__ void (*draw_partial)(model* m, model_part* part);
__attribute_reloc__ void (*change_model)(model* m);

// for menu elements
__attribute_reloc__ void (*draw_grid)(Mtx position, u8 alpha);
__attribute_reloc__ void (*draw_box)(u32 index, box_draw_group* header, GXColor* texa, int inside_x, int inside_y, int inside_width, int inside_height);
// __attribute_reloc__ void (*draw_start_info)(u8 alpha);
__attribute_reloc__ void (*draw_start_anim)(u8 alpha);
__attribute_reloc__ void (*draw_blob_fixed)(void *blob_ptr, void *blob_a, void *blob_b, GXColor *color);
__attribute_reloc__ void (*draw_blob_text)(u32 type, void *blob, GXColor *color, char *str, s32 len);
__attribute_reloc__ void (*draw_blob_text_long)(u32 type, void *blob, GXColor *color, char *str, s32 len);
__attribute_reloc__ void (*draw_blob_border)(u32 type, void *blob, GXColor *color);
__attribute_reloc__ void (*draw_blob_tex)(u32 type, void *blob, GXColor *color, tex_data *dat);
__attribute_reloc__ void (*setup_tex_draw)(s32 unk0, s32 unk1, s32 unk2);
__attribute_reloc__ void (*draw_named_tex)(u32 type, void *blob, GXColor *color, s16 x, s16 y);

// unknown blob (from memcard menu)
__attribute_reloc__ void **ptr_menu_blob;
__attribute_data__ void *menu_blob = NULL;

// unknown blobs (from gameselect menu)
__attribute_reloc__ void *game_blob_text;
__attribute_reloc__ void **ptr_game_blob_a;
__attribute_data__ void *game_blob_a = NULL;
__attribute_reloc__ void **ptr_game_blob_b;
__attribute_data__ void *game_blob_b = NULL;

// for camera gx
__attribute_reloc__ void (*set_obj_pos)(model* m, MtxP matrix, guVector vector);
__attribute_reloc__ void (*set_obj_cam)(model* m, MtxP matrix);
__attribute_reloc__ MtxP (*get_camera_mtx)();

// helpers
__attribute_reloc__ f32 (*fast_sin)(s16 deg);
__attribute_reloc__ f32 (*fast_cos)(s16 deg);
__attribute_reloc__ void (*apply_save_rot)(s32 x, s32 y, s32 z, Mtx matrix);
__attribute_reloc__ u32 *bs2start_ready;
__attribute_reloc__ u32 *banner_pointer;
__attribute_reloc__ u32 *banner_ready;

typedef struct {
    f32 scale;
    f32 opacity;
    Mtx m;
} position_t;

static position_t icons_positions[8];

typedef struct {
    s32 rot_diff_x;
    s32 rot_diff_y;
    s32 rot_diff_z;

    f32 move_diff_y;
    f32 move_diff_z;
} selected_mod_t;

static selected_mod_t selected_icon_mod;

// Define constants for max dimensions
void setup_icon_positions();

__attribute__((aligned(4))) static tex_data icon_texture;
__attribute__((aligned(4))) static tex_data banner_texture;
__attribute_data__ static bool fix_sampling = true;
__attribute_data__ static tex_data face_orig;

void draw_text(char *s, s16 size, u16 x, u16 y, GXColor *color) {
    static struct {
        text_group group;
        text_metadata metadata;
        char contents[255];
    } text = {
        .group = {
            .type = make_type('S','T','H','0'),
            .arr_size = 1, // arr size
        },
        .metadata = {
            .draw_metadata_index = 0,
            .text_data_offset = sizeof(text_metadata),
        },
    };

    static struct {
        text_draw_group group;
        text_draw_metadata metadata;
    } draw = {
        .group = {
            .type = make_type('G','L','H','0'),
            .metadata_offset = sizeof(text_draw_group),
        },
        .metadata = {
            .type = make_type('m','e','s','g'),
            .x = 0, // x position
            .y = 0, // y position
            .y_align = TEXT_ALIGN_CENTER,
            .x_align = TEXT_ALIGN_TOP,
            .letter_spacing = -1,
            .line_spacing = 0,
            .size = 0,
            .border_obj = 0xffff,
        }
    };

    strcpy(text.contents, s);

    draw.metadata.size = draw.metadata.line_spacing = size;
    draw.metadata.x = (x + 64) * 20;
    draw.metadata.y = (y + 64) * 10;

    gx_draw_text(0, &text.group, &draw.group, color);
}

__attribute_data__ u16 anim_step = 0;

__attribute_data__ GXColorS10 *menu_color_icon;
__attribute_data__ GXColorS10 *menu_color_icon_sel;

__attribute_data__ GXColorS10 *menu_color_empty;
__attribute_data__ GXColorS10 *menu_color_empty_sel;

__attribute_data__ model global_textured_icon = {};
__attribute_data__ model global_empty_icon = {};
// __attribute_data__ BNR global_start_banner = {};

// pointers
model *textured_icon = &global_textured_icon;
model *empty_icon = &global_empty_icon;

void set_empty_icon_selected() {
    empty_icon->data->mat[0].tev_color[0] = menu_color_empty_sel;
    empty_icon->data->mat[1].tev_color[0] = menu_color_empty_sel;
}

void set_empty_icon_unselected() {
    empty_icon->data->mat[0].tev_color[0] = menu_color_empty;
    empty_icon->data->mat[1].tev_color[0] = menu_color_empty;
}

void set_textured_icon_selected() {
    textured_icon->data->mat[0].tev_color[0] = menu_color_icon_sel;
    textured_icon->data->mat[2].tev_color[0] = menu_color_icon_sel;
}

void set_textured_icon_unselected() {
    textured_icon->data->mat[0].tev_color[0] = menu_color_icon;
    textured_icon->data->mat[2].tev_color[0] = menu_color_icon;
}

__attribute_used__ void custom_gameselect_init() {
    // default banner
    *banner_pointer = (u32)&default_opening_bin[0];
    *banner_ready = 1;

    // menu setup
    menu_blob = *ptr_menu_blob;
    game_blob_a = *ptr_game_blob_a;
    game_blob_b = *ptr_game_blob_b;


    // if (*banner_pointer) {
    //     char *names[] = {"blue", "green", "yellow", "orange", "red", "purple"};
    //     u32 colors[] = {SAVE_COLOR_BLUE, SAVE_COLOR_GREEN, SAVE_COLOR_YELLOW, SAVE_COLOR_ORANGE, SAVE_COLOR_RED, SAVE_COLOR_PURPLE};
    //     for (int i = 0; i < countof(colors); i++) {
    //         u32 color_num = colors[i];
    //         u32 color_index = 1 << (10 + 3 + color_num);
    //         GXColorS10 *color_bright = get_save_color(color_index, SAVE_ICON);
    //         GXColorS10 *color_bright_seleted = get_save_color(color_index, SAVE_ICON_SEL);
    //         GXColorS10 *color_dim = get_save_color(color_index, SAVE_EMPTY);
    //         GXColorS10 *color_dim_selected = get_save_color(color_index, SAVE_EMPTY_SEL);
    //         OSReport("color = %s\n", names[i]);

    //         DUMP_COLOR(color_bright);
    //         DUMP_COLOR(color_bright_seleted);
    //         DUMP_COLOR(color_dim);
    //         DUMP_COLOR(color_dim_selected);
    //     }

    //     while(1);
    // }

    // colors
    u32 color_num = SAVE_COLOR_PURPLE; // TODO: make a setting for this
    u32 color_index = 1 << (10 + 3 + color_num);
    menu_color_icon = get_save_color(color_index, SAVE_ICON);
    menu_color_icon_sel = get_save_color(color_index, SAVE_ICON_SEL);
    menu_color_empty = get_save_color(color_index, SAVE_EMPTY);
    menu_color_empty_sel = get_save_color(color_index, SAVE_EMPTY_SEL);

    // DUMP_COLOR(menu_color_icon);
    // DUMP_COLOR(menu_color_icon_sel);
    // DUMP_COLOR(menu_color_empty);
    // DUMP_COLOR(menu_color_empty_sel);

    // empty icon
    empty_icon->data = save_empty;
    model_init(empty_icon, 0);
    set_empty_icon_unselected();

    // textured icon
    textured_icon->data = save_icon;
    model_init(textured_icon, 0);
    set_textured_icon_unselected();

    // change the texture format (disc scans)
    tex_data *textured_icon_tex = &textured_icon->data->tex->dat[1];
    textured_icon_tex->format = GX_TF_RGB5A3;
    textured_icon_tex->width = 64;
    textured_icon_tex->height = 64;
    face_orig = *textured_icon_tex; // sampling fields as the IPL ships them (for the header)

    // icon texture
    icon_texture.format = GX_TF_RGB5A3;
    icon_texture.width = 32;
    icon_texture.height = 32;

    icon_texture.lodbias = 0; // used by GX_InitTexObjLOD
    icon_texture.index = 0x00;

    icon_texture.unk1 = 0x00;
    icon_texture.unk2 = 0x00;
    icon_texture.unk3 = 0x00;
    icon_texture.unk4 = 0x00;
    icon_texture.unk5 = 0x00;
    icon_texture.unk6 = 0x00;
    icon_texture.unk7 = 0x01; // used by GX_InitTexObjLOD
    icon_texture.unk8 = 0x01; // used by GX_InitTexObjLOD
    icon_texture.unk9 = 0x00;
    icon_texture.unk10 = 0x00;

    // banner image
    banner_texture.format = GX_TF_RGB5A3;
    banner_texture.width = 96;
    banner_texture.height = 32;

    banner_texture.lodbias = 0; // used by GX_InitTexObjLOD
    banner_texture.index = 0x00;

    banner_texture.unk1 = 0x00;
    banner_texture.unk2 = 0x00;
    banner_texture.unk3 = 0x00;
    banner_texture.unk4 = 0x00;
    banner_texture.unk5 = 0x00;
    banner_texture.unk6 = 0x00;
    banner_texture.unk7 = 0x01; // used by GX_InitTexObjLOD
    banner_texture.unk8 = 0x01; // used by GX_InitTexObjLOD
    banner_texture.unk9 = 0x00;
    banner_texture.unk10 = 0x00;

    // // init anim list
    // ????

    // icon positions
    setup_icon_positions();
}

int selected_slot = 0;
int top_line_num = 0;

__attribute_used__ void draw_save_icon(position_t *pos, u32 slot_num, u8 alpha, bool selected) {
    f32 sc = pos->scale;
    guVector scale = {sc, sc, sc};
    bool has_texture = false;

    gm_file_entry_t *entry = gm_get_game_entry(slot_num);
    if (entry != NULL) {
        if (entry->type == GM_FILE_TYPE_PROGRAM || entry->type == GM_FILE_TYPE_DIRECTORY) {
            has_texture = true;
        } else if (entry->asset.use_banner && entry->asset.banner.state == GM_LOAD_STATE_LOADED) {
            has_texture = true;
        } else if (entry->asset.icon.state == GM_LOAD_STATE_LOADED) {
            has_texture = true;
        }
    }

    model *m = NULL;
    if (has_texture) {
        m = textured_icon;
        if (selected) {
            set_textured_icon_selected();
        } else {
            set_textured_icon_unselected();
        }
    } else {
        m = empty_icon;
        if (selected) {
            set_empty_icon_selected();
        } else {
            set_empty_icon_unselected();
        }
    }

    // setup camera
    set_obj_pos(m, pos->m, scale);
    set_obj_cam(m, get_camera_mtx());
    change_model(m);

    // draw icon
    m->alpha = (u8)((f32)alpha * pos->opacity);
    if (has_texture) {
        // cube
        draw_partial(m, &m->data->parts[2]);
        draw_partial(m, &m->data->parts[10]);

        // icon
        tex_data *icon_tex = &m->data->tex->dat[1];
        if (entry->type == GM_FILE_TYPE_PROGRAM || entry->type == GM_FILE_TYPE_DIRECTORY || entry->asset.icon.state != GM_LOAD_STATE_NONE) {
            u32 target_texture_data = 0;
            if (entry->asset.icon.state == GM_LOAD_STATE_NONE) {
                const uint8_t *default_icon = entry->type == GM_FILE_TYPE_DIRECTORY ? &dir_tex_bin[0] : &dol_tex_bin[0];
                target_texture_data = (u32)default_icon;
            } else {
                target_texture_data = (u32)entry->asset.icon.buf->data;
            }

            s32 desired_offset = (s32)((u32)target_texture_data - (u32)icon_tex);
            icon_tex->offset = desired_offset;
            icon_tex->format = GX_TF_RGB5A3;
            icon_tex->width = 32;
            icon_tex->height = 32;
        } else {
            u16 *source_texture_data = (u16*)entry->asset.banner.buf->data;
            u32 target_texture_data = (u32)source_texture_data;

            s32 desired_offset = (s32)((u32)target_texture_data - (u32)icon_tex);
            icon_tex->offset = desired_offset;
            icon_tex->format = GX_TF_RGB5A3;
            icon_tex->width = 96;
            icon_tex->height = 32;
        }

        // TODO: instead set m->data->mat[1].texmap_index[0] = 0xFFFF
        draw_partial(m, &m->data->parts[6]);
    } else {
        draw_model(m);
    }

    return;
}

inline u16 get_border_index() {
    u16 border_index = 0;
    switch (get_ipl_revision()) {
    case IPL_NTSC_10_001:
    case IPL_NTSC_10_002:
    case IPL_NTSC_11_001:
    case IPL_NTSC_12_001:
    case IPL_NTSC_12_101:
        border_index = 0x28;
        break;
    case IPL_PAL_10_001:
    case IPL_PAL_10_002:
    case IPL_PAL_12_101:
        border_index = 0x4b;
        break;
    case IPL_MPAL_11:
        border_index = 0x12;
        break;
    default:
        break;
    }

    return border_index;
}

__attribute_used__ void draw_info_box(u16 width, u16 height, u16 center_x, u16 center_y, u8 alpha, GXColor *top_color, GXColor *bottom_color) {
    struct {
        box_draw_group group;
        box_draw_metadata metadata;
    } blob = {
        .group = {
            .type = make_type('G','L','H','0'),
            .metadata_offset = sizeof(box_draw_group),
        },
        .metadata = {0}, // zero out
    };

    box_draw_metadata *box = &blob.metadata;
    u16 border_index = get_border_index();
    box->border_index[0] = box->border_index[1] = box->border_index[2] = box->border_index[3] = border_index;
    box->border_unk[0] = 0x27; // unk const

    s16 border_offset = 0x80;
    box->inside_center_x = border_offset;
    box->inside_center_y = border_offset;
    box->center_x = center_x;
    box->center_y = center_y;

    box->width = width;
    box->height = height;
    box->inside_width = width - (border_offset << 1);
    box->inside_height = height - (border_offset << 1);

    copy_gx_color(top_color, &box->top_color[0]);
    copy_gx_color(top_color, &box->top_color[1]);
    copy_gx_color(bottom_color, &box->bottom_color[0]);
    copy_gx_color(bottom_color, &box->bottom_color[1]);

	int inside_x = box->center_x - (box->inside_width / 2);
	int inside_y = box->center_y - (box->inside_height / 2);

    GXColor box_color = {255, 255, 255, alpha};
	draw_box(0, &blob.group, &box_color, inside_x, inside_y, box->inside_width, box->inside_height);

    return;
}

#if 0
void patch_anim_draw() {
    prep_text_mode();

    GXColor top_color = {0x6e, 0x00, 0xb3, 0xc8};
    GXColor bottom_color = {0x80, 0x00, 0x57, 0xb4};
    draw_info_box(0x1200, 0x560, 0x1230, 0xb20, 0xff, &top_color, &bottom_color);
}
#endif

// #define WITH_SPACE 1

void setup_icon_positions() {
#if defined(WITH_SPACE) && WITH_SPACE
    const int base_x = -208;
#else
    const int base_x = -196;
#endif

    for (int col = 0; col < 8; col++) {
        position_t *pos = &icons_positions[col];
        pos->scale = 1.3;
        pos->opacity = 1.0;


        f32 pos_x = base_x + (col * DRAW_OFFSET_Y);
#if defined(WITH_SPACE) && WITH_SPACE
        if (col >= 4) pos_x += 24; // card spacing
#endif

        C_MTXIdentity(pos->m);
        pos->m[0][3] = pos_x;
        pos->m[1][3] = 0.0;
        pos->m[2][3] = 1.0;
    }
}

__attribute_used__ void update_icon_positions() {
    f32 mult = 0.7; // 1.0 is more accurate
    selected_icon_mod.rot_diff_x = fast_cos(anim_step * 70) * 350 * mult;
    selected_icon_mod.rot_diff_y = fast_cos(anim_step * 35 - 15000) * 1000 * mult;
    selected_icon_mod.rot_diff_z = fast_cos(anim_step * 35) * 1000 * mult;

    selected_icon_mod.move_diff_y = fast_sin(35 * anim_step - 0x4000) * 10.0 * mult;
    selected_icon_mod.move_diff_z = fast_sin(70 * anim_step) * 5.0 * mult;

    anim_step += 0x7; // why is this the const?
}


__attribute_data__ Mtx global_gameselect_matrix;
__attribute_data__ Mtx global_gameselect_inverse;
void set_gameselect_view(Mtx matrix, Mtx inverse) {
    C_MTXCopy(matrix, global_gameselect_matrix);
    C_MTXCopy(inverse, global_gameselect_inverse);
}

void fix_gameselect_view() {
    GX_LoadPosMtxImm(global_gameselect_matrix,0);
    GX_LoadNrmMtxImm(global_gameselect_inverse,0);
    GXSetCurrentMtx(0);
}

__attribute_data__ u32 current_gameselect_state = SUBMENU_GAMESELECT_LOADER;

// ===============================================================================
// Cover Flow view (stage 1: uses the existing icons/banners, no cover art yet)

#define FLOW_SIDE_COUNT 3          // items drawn on each side of the selection
#define FLOW_CENTER_Y 70.0f        // vertical position of the row
#define FLOW_GAP_FIRST 118.0f      // distance from center to the first side item
#define FLOW_GAP_NEXT 34.0f        // distance between the following side items (stacked)
#define FLOW_TILT 0x2400           // side tilt (s16 angle units, 0x4000 = 90 deg)

__attribute_data__ u32 gameselect_view_flow = 1; // 1 = cover flow, 0 = original grid
__attribute_data__ f32 flow_scroll = 0.0f;       // animated position that follows selected_slot

// --- game box (stage 2 test): a flat textured rectangle shaped like a GameCube case ---
// ===============================================================================
// Game cases: a drawn GameCube-style case (frame, top strip, gloss) with the banner
// or icon in the window. Each case is drawn as vertical strips so the side cases can
// get a real perspective (near edge taller than the far edge), plus a baked, faded
// reflection underneath.

#define CASE_W 128
#define CASE_H 176
#define CASE_STRIPS 8
#define STRIP_W (CASE_W / CASE_STRIPS)  // 16, tile aligned
#define REFL_H 48                       // reflection texture height (rows)
#define CASE_POOL 9

#define BODY_UNIT 34.0f    // screen units of the icon cube width per scale unit (measured)
__attribute_data__ f32 face_unit = 24.0f; // screen units of the icon face width per unit scale
#define CASE_SCREEN_W 1.0f // case width relative to the old cube width
#define PERSP_SHRINK 0.30f // far edge height loss at full tilt
#define TILT_SQUEEZE 0.62f // width loss at full tilt (steep, like the iPod)
#define REFL_GAP 3.0f

typedef struct {
    u16 strip[CASE_STRIPS][STRIP_W * CASE_H];
    u16 refl[CASE_STRIPS][STRIP_W * REFL_H];
    int slot;
    int kind;     // what was composed: 0 nothing yet, 1 banner, 2 icon, 3 empty case
    u32 last_used;
    u32 checksum; // of strip + refl, to detect if something else overwrites the picture
    u32 composed_frame;
    bool verified;
} case_tex_t;

// The case pictures live in the game list heap (memory the loader manages itself).
// The static buffers are only a fallback if the heap is full.
#include "pmalloc/pmalloc.h"
extern pmalloc_t *pm;
__attribute_aligned_data_lowmem__ static case_tex_t case_pool_static[CASE_POOL];
__attribute_data__ static case_tex_t *case_pool = NULL;
__attribute_data__ static bool case_in_heap = false;
__attribute_data__ static u32 case_corrupt_count = 0;

static inline u32 texel_hash(u32 i, u16 v) { return ((u32)v + 1u) * (i * 2654435761u + 1u); }

// hash of what is really in memory
static u32 case_checksum(case_tex_t *ct) {
    DCInvalidateRange(ct, sizeof(ct->strip) + sizeof(ct->refl));
    const u16 *t = (const u16 *)ct;
    u32 n = (sizeof(ct->strip) + sizeof(ct->refl)) / 2, sum = 0;
    for (u32 i = 0; i < n; i++) sum += texel_hash(i, t[i]);
    return sum;
}
__attribute_data__ static u32 case_verified_count = 0;
__attribute_data__ static bool case_pool_ready = false;
__attribute_data__ static u32 case_frame = 0;

typedef struct { u8 r, g, b, a; } rgba_t;

// RGB5A3 texel -> rgba
static inline rgba_t rgb5a3_decode(u16 v) {
    rgba_t c;
    if (v & 0x8000) {
        c.r = ((v >> 10) & 0x1f) << 3; c.g = ((v >> 5) & 0x1f) << 3; c.b = (v & 0x1f) << 3; c.a = 255;
    } else {
        c.a = ((v >> 12) & 0x7) << 5; c.r = ((v >> 8) & 0xf) << 4; c.g = ((v >> 4) & 0xf) << 4; c.b = (v & 0xf) << 4;
    }
    return c;
}

static inline u16 rgb5a3_encode(rgba_t c) {
    if (c.a >= 224) return 0x8000 | ((c.r >> 3) << 10) | ((c.g >> 3) << 5) | (c.b >> 3);
    return ((c.a >> 5) << 12) | ((c.r >> 4) << 8) | ((c.g >> 4) << 4) | (c.b >> 4);
}

// texel index in a 4x4 tiled 16-bit texture of the given width
static inline int tiled_index(int x, int y, int w) {
    return ((y >> 2) * (w >> 2) + (x >> 2)) * 16 + (y & 3) * 4 + (x & 3);
}

static inline rgba_t blend(rgba_t dst, rgba_t src) {
    if (src.a == 255) return src;
    if (src.a == 0) return dst;
    rgba_t o;
    o.r = (src.r * src.a + dst.r * (255 - src.a)) / 255;
    o.g = (src.g * src.a + dst.g * (255 - src.a)) / 255;
    o.b = (src.b * src.a + dst.b * (255 - src.a)) / 255;
    o.a = dst.a > src.a ? dst.a : src.a;
    return o;
}

#define WIN_X0 5
#define WIN_X1 122
#define WIN_Y0 18
#define WIN_Y1 170

// the empty case: clear plastic frame, black top strip, coloured window, gloss
static rgba_t case_template(int x, int y) {
    rgba_t c = {0, 0, 0, 0};
    // rounded corners
    const int r = 4;
    int cx = x < r ? r - x : (x > CASE_W - 1 - r ? x - (CASE_W - 1 - r) : 0);
    int cy = y < r ? r - y : (y > CASE_H - 1 - r ? y - (CASE_H - 1 - r) : 0);
    if (cx * cx + cy * cy > r * r) return c;

    if (x == 0 || y == 0 || x == CASE_W - 1 || y == CASE_H - 1 || cx * cx + cy * cy > (r - 1) * (r - 1)) {
        c = (rgba_t){150, 150, 172, 255};                          // plastic edge
    } else if (y >= 2 && y <= 15) {
        c = (rgba_t){12, 12, 18, 255};                             // top strip
        if (y >= 6 && y <= 10 && x >= 7 && x <= 50) c = (rgba_t){205, 205, 215, 255};
        if ((y == 5 || y == 12) && x >= 104 && x <= 119) c = (rgba_t){205, 205, 215, 255};
        if ((x == 104 || x == 119) && y >= 5 && y <= 12) c = (rgba_t){205, 205, 215, 255};
    } else if (x >= WIN_X0 && x <= WIN_X1 && y >= WIN_Y0 && y <= WIN_Y1) {
        int t = ((y - WIN_Y0) * 255) / (WIN_Y1 - WIN_Y0);            // window gradient
        c = (rgba_t){(u8)(74 - (34 * t) / 255), (u8)(62 - (30 * t) / 255), (u8)(176 - (72 * t) / 255), 255};
    } else {
        c = (rgba_t){30, 28, 44, 255};                             // dark plastic frame
    }

    // soft diagonal gloss over the upper-left part
    int g = CASE_W * CASE_H - (x * CASE_H + y * CASE_W * 2); // > 0 inside the gloss
    if (g > 0) {
        int a = g / 60; // fades in over a few pixels
        if (a > 26) a = 26;
        c = blend(c, (rgba_t){255, 255, 255, (u8)a});
    }
    return c;
}

// the picture shown in a case window (banner or icon), as a tiled RGB5A3 texture
typedef struct {
    const u16 *src;
    int sw, sh, scale;
    int x0, y0, dw, dh;
} case_pic_t;

static void case_pic_setup(case_pic_t *p, const u16 *src, int sw, int sh, int scale) {
    p->src = src; p->sw = sw; p->sh = sh; p->scale = scale;
    p->dw = sw * scale; p->dh = sh * scale;
    p->x0 = (CASE_W - p->dw) / 2;
    p->y0 = WIN_Y0 + ((WIN_Y1 - WIN_Y0 + 1) - p->dh) / 2;
}

static inline rgba_t case_texel(const case_pic_t *p, int x, int y) {
    rgba_t c = case_template(x, y);
    if (p->src != NULL) {
        int px = x - p->x0, py = y - p->y0;
        if (px >= 0 && py >= 0 && px < p->dw && py < p->dh) {
            c = blend(c, rgb5a3_decode(p->src[tiled_index(px / p->scale, py / p->scale, p->sw)]));
        }
    }
    return c;
}

__attribute_data__ static u32 case_compose_count = 0;
__attribute_aligned_data_lowmem__ static case_tex_t case_empty_static;
__attribute_data__ static case_tex_t *case_empty_p = NULL; // shared case shown while a picture loads
__attribute_data__ static bool case_empty_ready = false;

static void case_compose(case_tex_t *ct, gm_file_entry_t *entry, int kind) {
    case_pic_t pic = {0};
    if (kind == 1) {
        DCInvalidateRange(entry->asset.banner.buf->data, 96 * 32 * 2);
        case_pic_setup(&pic, (const u16 *)entry->asset.banner.buf->data, 96, 32, 1);
    } else if (kind == 2) {
        const u16 *icon;
        if (entry->asset.icon.state == GM_LOAD_STATE_LOADED) {
            DCInvalidateRange(entry->asset.icon.buf->data, 32 * 32 * 2);
            icon = (const u16 *)entry->asset.icon.buf->data;
        } else {
            icon = (const u16 *)(entry->type == GM_FILE_TYPE_DIRECTORY ? &dir_tex_bin[0] : &dol_tex_bin[0]);
        }
        case_pic_setup(&pic, icon, 32, 32, 2);
    }

    // Built one tile row (4 lines) at a time with interrupts off, and each piece is
    // written back to memory right away: background loading code that invalidates the
    // data cache can then never discard half-written picture data.

    // case, split into strips
    for (int ty = 0; ty < CASE_H; ty += 4) {
        u32 level = OSDisableInterrupts();
        for (int y = ty; y < ty + 4; y++) {
            for (int x = 0; x < CASE_W; x++) {
                rgba_t c = case_texel(&pic, x, y);
                if (c.a < 128) c = (rgba_t){10, 10, 24, 255}; // corners: background tone
                ct->strip[x / STRIP_W][tiled_index(x % STRIP_W, y, STRIP_W)] = (u16)(((c.r >> 3) << 11) | ((c.g >> 2) << 5) | (c.b >> 3));
            }
        }
        for (int st = 0; st < CASE_STRIPS; st++) {
            DCFlushRange(&ct->strip[st][(ty / 4) * (STRIP_W / 4) * 16], (STRIP_W / 4) * 16 * 2);
        }
        OSRestoreInterrupts(level);
    }

    // reflection: bottom of the case, mirrored and fading out
    for (int ty = 0; ty < REFL_H; ty += 4) {
        u32 level = OSDisableInterrupts();
        for (int ry = ty; ry < ty + 4; ry++) {
            int sy = CASE_H - 1 - ry;
            int fade = 90 - (90 * ry) / REFL_H; // alpha 90 -> 0
            for (int x = 0; x < CASE_W; x++) {
                rgba_t c = case_texel(&pic, x, sy);
                c.a = (u8)((c.a * fade) / 255);
                ct->refl[x / STRIP_W][tiled_index(x % STRIP_W, ry, STRIP_W)] = rgb5a3_encode(c);
            }
        }
        for (int st = 0; st < CASE_STRIPS; st++) {
            DCFlushRange(&ct->refl[st][(ty / 4) * (STRIP_W / 4) * 16], (STRIP_W / 4) * 16 * 2);
        }
        OSRestoreInterrupts(level);
    }

    DCFlushRange(ct, sizeof(case_tex_t));
    ct->kind = kind;
    ct->checksum = case_checksum(ct);
    ct->composed_frame = case_frame;
    ct->verified = false;
    case_compose_count++;

    // the GPU may still hold an old picture for this buffer in its texture cache
    extern void gx_invalidate_tex_all();
    gx_invalidate_tex_all();
}

// what the hash of a case should be, computed straight from the picture
static u32 case_expected_checksum(gm_file_entry_t *entry, int kind) {
    case_pic_t pic = {0};
    if (kind == 1) {
        DCInvalidateRange(entry->asset.banner.buf->data, 96 * 32 * 2);
        case_pic_setup(&pic, (const u16 *)entry->asset.banner.buf->data, 96, 32, 1);
    } else if (kind == 2) {
        const u16 *icon;
        if (entry->asset.icon.state == GM_LOAD_STATE_LOADED) {
            DCInvalidateRange(entry->asset.icon.buf->data, 32 * 32 * 2);
            icon = (const u16 *)entry->asset.icon.buf->data;
        } else {
            icon = (const u16 *)(entry->type == GM_FILE_TYPE_DIRECTORY ? &dir_tex_bin[0] : &dol_tex_bin[0]);
        }
        case_pic_setup(&pic, icon, 32, 32, 2);
    }
    const u32 strip_len = STRIP_W * CASE_H, refl_base = CASE_STRIPS * STRIP_W * CASE_H, refl_len = STRIP_W * REFL_H;
    u32 sum = 0;
    for (int y = 0; y < CASE_H; y++) {
        for (int x = 0; x < CASE_W; x++) {
            rgba_t c = case_texel(&pic, x, y);
            if (c.a < 128) c = (rgba_t){10, 10, 24, 255};
            u16 v = (u16)(((c.r >> 3) << 11) | ((c.g >> 2) << 5) | (c.b >> 3));
            sum += texel_hash((x / STRIP_W) * strip_len + tiled_index(x % STRIP_W, y, STRIP_W), v);
        }
    }
    for (int ry = 0; ry < REFL_H; ry++) {
        int sy = CASE_H - 1 - ry;
        int fade = 90 - (90 * ry) / REFL_H;
        for (int x = 0; x < CASE_W; x++) {
            rgba_t c = case_texel(&pic, x, sy);
            c.a = (u8)((c.a * fade) / 255);
            sum += texel_hash(refl_base + (x / STRIP_W) * refl_len + tiled_index(x % STRIP_W, ry, STRIP_W), rgb5a3_encode(c));
        }
    }
    return sum;
}

static int case_kind_for(gm_file_entry_t *entry) {
    if (entry == NULL) return 3;
    if (entry->type == GM_FILE_TYPE_PROGRAM || entry->type == GM_FILE_TYPE_DIRECTORY) {
        if (entry->asset.icon.state == GM_LOAD_STATE_LOADED || entry->asset.icon.state == GM_LOAD_STATE_NONE) return 2;
        return 3;
    }
    if (entry->asset.icon.state == GM_LOAD_STATE_LOADED && !entry->asset.use_banner) return 2;
    if (entry->asset.banner.state == GM_LOAD_STATE_LOADED) return 1;
    return 3;
}

// returns the composed case for a slot. Each buffer is written only once per slot,
// when its final picture is ready; until then the shared empty case is used.
static case_tex_t *case_get(int slot) {
    if (!case_pool_ready) {
        case_pool = (case_tex_t *)pmalloc_memalign(pm, sizeof(case_tex_t) * CASE_POOL, 32);
        case_empty_p = (case_tex_t *)pmalloc_memalign(pm, sizeof(case_tex_t), 32);
        case_in_heap = (case_pool != NULL && case_empty_p != NULL);
        if (!case_in_heap) { case_pool = case_pool_static; case_empty_p = &case_empty_static; }
        for (int i = 0; i < CASE_POOL; i++) { case_pool[i].slot = -1; case_pool[i].kind = 0; case_pool[i].last_used = 0; }
        case_pool_ready = true;
    }
    if (!case_empty_ready) {
        case_compose(case_empty_p, NULL, 3);
        case_empty_ready = true;
    }

    for (int i = 0; i < CASE_POOL; i++) {
        if (case_pool[i].slot == slot) {
            // detect (and repair) a picture that something else wrote over
            if (case_pool[i].checksum != case_checksum(&case_pool[i])) {
                case_corrupt_count++;
                gm_file_entry_t *e = gm_get_game_entry(slot);
                case_compose(&case_pool[i], e, case_kind_for(e));
            }
            case_pool[i].last_used = case_frame;
            return &case_pool[i];
        }
    }

    gm_file_entry_t *entry = gm_get_game_entry(slot);
    int kind = case_kind_for(entry);
    if (kind == 3) return case_empty_p; // picture not loaded yet

    // reuse a buffer that was not drawn in this frame or the previous one,
    // so the GPU is never reading a buffer while it is rewritten
    case_tex_t *oldest = NULL;
    for (int i = 0; i < CASE_POOL; i++) {
        if (case_pool[i].last_used + 1 >= case_frame && case_pool[i].slot != -1) continue;
        if (oldest == NULL || case_pool[i].last_used < oldest->last_used) oldest = &case_pool[i];
    }
    if (oldest == NULL) return case_empty_p; // all busy, try again next frame

    oldest->slot = slot;
    case_compose(oldest, entry, kind);
    oldest->last_used = case_frame;
    return oldest;
}

// one textured rectangle using the save-icon face, positioned in screen units
// texture sampling for case pictures: the face texture of the save-icon model
// comes with the IPL's own sampling setup (possibly mipmaps / repeat), which
// does not fit a 16x176 picture. fix_sampling sets it like cubiboot's banners.

static void draw_face_quad(u16 *tex, int tw, int th, u8 fmt, f32 cx, f32 cy, f32 z, f32 w, f32 h, u8 alpha, bool selected) {
    model *m = textured_icon;
    if (selected) set_textured_icon_selected();
    else set_textured_icon_unselected();

    Mtx mt;
    C_MTXIdentity(mt);
    mt[0][0] = w / face_unit;
    mt[1][1] = h / face_unit;
    mt[0][3] = cx;
    mt[1][3] = cy;
    mt[2][3] = z;

    guVector one = {1.0f, 1.0f, 1.0f};
    set_obj_pos(m, mt, one);
    set_obj_cam(m, get_camera_mtx());
    change_model(m);
    m->alpha = alpha;

    tex_data *face = &m->data->tex->dat[1];
    tex_data saved = *face;
    face->offset = (s32)((u32)tex - (u32)face);
    face->format = fmt;
    face->width = tw;
    face->height = th;
    if (fix_sampling) {
        face->unk1 = 0;   // wrap S: clamp
        face->unk2 = 0;   // wrap T: clamp
        face->unk3 = 0;   // no mipmaps
        face->unk4 = 0;   // no edge LOD
        face->unk5 = 0;   // no bias clamp
        face->unk6 = 0;   // no anisotropy
        face->unk7 = 1;   // min filter: linear, single level
        face->unk8 = 1;   // mag filter: linear
        face->unk9 = 0;   // min LOD 0
        face->unk10 = 0;  // max LOD 0: never read past the picture
        face->unk11 = 1;  // one image level
        face->lodbias = 0;
    }
    draw_partial(m, &m->data->parts[6]);
    *face = saved;
}

// draw a case centred at (cx, cy); tilt -1..1 turns it away (negative = left side)
__attribute_data__ static bool show_reflections = false;

static void draw_case(case_tex_t *ct, f32 cx, f32 cy, f32 z, f32 scale, f32 tilt, u8 alpha, bool selected) {
    f32 at = tilt < 0 ? -tilt : tilt;
    f32 width = BODY_UNIT * CASE_SCREEN_W * scale * (1.0f - TILT_SQUEEZE * at);
    f32 height = BODY_UNIT * CASE_SCREEN_W * scale * ((f32)CASE_H / (f32)CASE_W);
    f32 sw = width / CASE_STRIPS;
    f32 x0 = cx - width / 2.0f;

    f32 sxs[CASE_STRIPS], hs[CASE_STRIPS];
    for (int i = 0; i < CASE_STRIPS; i++) {
        f32 u = ((f32)i + 0.5f) / CASE_STRIPS;
        // the edge nearer the centre of the screen stays tall, the far edge shrinks
        f32 farness = tilt > 0 ? u : (tilt < 0 ? 1.0f - u : 0.0f);
        sxs[i] = x0 + sw * ((f32)i + 0.5f);
        hs[i] = height * (1.0f - PERSP_SHRINK * at * farness);
    }
    for (int i = 0; i < CASE_STRIPS; i++) {
        draw_face_quad(ct->strip[i], STRIP_W, CASE_H, GX_TF_RGB565, sxs[i], cy, z, sw, hs[i], alpha, selected);
    }
    // reflections switched off: every clean result so far had no reflection quads
    // drawn after the case (they change the texture size/format mid-draw)
    for (int i = 0; i < CASE_STRIPS && show_reflections; i++) {
        f32 rh = hs[i] * ((f32)REFL_H / (f32)CASE_H);
        draw_face_quad(ct->refl[i], STRIP_W, REFL_H, GX_TF_RGB5A3, sxs[i], cy - hs[i] / 2.0f - REFL_GAP - rh / 2.0f, z, sw, rh, alpha, false);
    }
}

static void draw_flow_item(int slot, f32 d, u8 alpha) {
    f32 a = d < 0 ? -d : d;
    f32 side = d < 0 ? -1.0f : 1.0f;
    f32 near = a < 1.0f ? a : 1.0f;        // 0 at center, 1 from the first side item on
    f32 far = a > 1.0f ? a - 1.0f : 0.0f;  // how far beyond the first side item

    bool selected = (slot == selected_slot) && a < 0.5f;
    f32 scale = 3.5f - near * 0.45f;
    f32 opacity = 1.0f - far * 0.12f;
    if (opacity < 0.0f) opacity = 0.0f;

    f32 cx = side * (near * FLOW_GAP_FIRST + far * FLOW_GAP_NEXT);
    f32 cy = FLOW_CENTER_Y - (selected ? selected_icon_mod.move_diff_z * 0.5f : 0.0f);
    f32 z = selected ? 2.0f : 1.0f;

    case_tex_t *ct = case_get(slot);
    draw_case(ct, cx, cy, z, scale, side * near, (u8)((f32)alpha * opacity), selected);
}

// compares one case per frame with what it should be; rebuilds it if they differ
static void case_verify_one() {
    if (!case_pool_ready) return;
    for (int i = 0; i < CASE_POOL; i++) {
        case_tex_t *ct = &case_pool[i];
        if (ct->slot < 0 || ct->verified || ct->kind == 0) continue;
        if (case_frame - ct->composed_frame < 60) continue;
        gm_file_entry_t *e = gm_get_game_entry(ct->slot);
        if (case_kind_for(e) != ct->kind) { ct->verified = true; continue; }
        u32 want = case_expected_checksum(e, ct->kind);
        u32 have = case_checksum(ct);
        ct->verified = true;
        case_verified_count++;
        if (want != have) {
            case_corrupt_count++;
            case_compose(ct, e, ct->kind);
        }
        return; // one per frame
    }
}

static void draw_cover_flow(u8 alpha) {
    case_frame++;
    case_verify_one();
    // ease the row toward the selection
    flow_scroll += ((f32)selected_slot - flow_scroll) * 0.25f;
    if ((flow_scroll - (f32)selected_slot) < 0.01f && ((f32)selected_slot - flow_scroll) < 0.01f) flow_scroll = (f32)selected_slot;

    int center = (int)(flow_scroll + 0.5f);
    // far items first, the selected item last so it sits on top
    for (int k = FLOW_SIDE_COUNT; k >= 0; k--) {
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            if (k == 0 && sgn == 1) continue;
            int slot = center + k * sgn;
            if (slot < 0 || slot >= game_backing_count) continue;
            if (slot / 8 < top_line_num - 2 || slot / 8 >= top_line_num + DRAW_TOTAL_ROWS + 2) continue; // only lines with loaded images
            draw_flow_item(slot, (f32)slot - flow_scroll, alpha);
        }
    }
}

// keep the loaded window of lines around the selection while moving sideways
static void flow_follow_selection() {
    int line = selected_slot / 8;
    if (line > top_line_num + 1 && top_line_num + DRAW_TOTAL_ROWS < number_of_lines) {
        if (gm_can_move() && grid_dispatch_navigate_down() == GRID_MOVE_SUCCESS) {
            gm_line_changed(1);
            top_line_num++;
        }
    } else if (line < top_line_num + 1 && top_line_num > 0) {
        if (gm_can_move() && grid_dispatch_navigate_up() == GRID_MOVE_SUCCESS) {
            gm_line_changed(-1);
            top_line_num--;
        }
    }
}
// ===============================================================================

__attribute_used__ void custom_gameselect_menu(u8 broken_alpha_0, u8 alpha_1, u8 broken_alpha_2) {
    // color
    u8 ui_alpha = alpha_1;
    // u8 ui_alpha = alpha_2; // correct with animation
    GXColor white = {0xFF, 0xFF, 0xFF, ui_alpha};

    // text
    if (gameselect_view_flow) {
        char dbg[64];
        sprintf(dbg, "%s  w%u%u m%u f%u/%u lod%d-%d n%u", fix_sampling ? "FIX" : "OLD",
            face_orig.unk1, face_orig.unk2, face_orig.unk3, face_orig.unk7, face_orig.unk8,
            face_orig.unk9, face_orig.unk10, face_orig.unk11);
        draw_text(dbg, 20, 20, 4, &white);
    } else {
        draw_text("cubiboot loader", 20, 20, 4, &white);
    }
    draw_text("Load Disc (Z)", 20, 320, 4, &white);

    // icons
    if (gameselect_view_flow) {
        draw_cover_flow(alpha_1);
    }
    for (int pass = 0; pass < 2 && !gameselect_view_flow; pass++) {
        for (int line_num = 0; line_num < number_of_lines; line_num++) {
            line_backing_t *line_backing = &browser_lines[line_num];

            if (line_backing->transparency > 0 && line_backing->raw_position_y >= 0 && line_backing->raw_position_y < SCREEN_BOUND_TOTAL_Y) {
                f32 real_position_y = SCREEN_BOUND_TOP - line_backing->raw_position_y;
                // OSReport("line %d: %f\n", line_num, real_position_y);
                for (int col = 0; col < 8; col++) {
                    int slot_num = (line_num * 8) + col;

                    // bool has_texture = (slot_num < game_backing_count);
                    bool selected = (slot_num == selected_slot);

                    if (selected && pass == 0) continue; // skip selected icon on first pass
                    if (!selected && pass == 1) continue; // skip unselected icons on second pass

                    position_t *pos = &icons_positions[col];
                    f32 saved_x = pos->m[0][3];

                    // modify
                    pos->opacity = line_backing->transparency;
                    if (selected) {
                        pos->scale = 2.0;

                        apply_save_rot(selected_icon_mod.rot_diff_x, selected_icon_mod.rot_diff_y, selected_icon_mod.rot_diff_z, pos->m);

                        pos->m[0][3] = saved_x + selected_icon_mod.move_diff_y;
                        pos->m[1][3] = real_position_y - selected_icon_mod.move_diff_z;
                        pos->m[2][3] = 2.0;
                    } else {
                        pos->scale = 1.3;
                        pos->m[1][3] = real_position_y;
                    }
                    draw_save_icon(pos, slot_num, alpha_1, selected);

                    C_MTXIdentity(pos->m);
                    pos->m[0][3] = saved_x; // reset x
                    pos->m[1][3] = 0.0; // reset y
                    pos->m[2][3] = 1.0; // reset z
                }
            }
        }
    }

    // arrows
    fix_gameselect_view();
    setup_tex_draw(1, 0, 0);
    if (gameselect_view_flow) {
        // no grid arrows in cover flow
    } else if (top_line_num > 0) {
        draw_named_tex(make_type('a','r','a','u'), menu_blob, &white, 0x800 - 80, 0); // TODO: y pos anim
    }
    if (!gameselect_view_flow && number_of_lines > DRAW_TOTAL_ROWS && top_line_num < (number_of_lines - DRAW_TOTAL_ROWS)) {
        draw_named_tex(make_type('a','r','a','d'), menu_blob, &white, 0x800 - 80, 0); // TODO: y pos anim
    }

    // box
    GXColor top_color = {0x6e, 0x00, 0xb3, 0xc8};
    GXColor bottom_color = {0x80, 0x00, 0x57, 0xb4};
    draw_info_box(0x20f0, 0x560, 0x1230, 0x1640, ui_alpha, &top_color, &bottom_color);

    gm_file_entry_t *entry = gm_get_game_entry(selected_slot);
    if (entry != NULL && selected_slot < game_backing_count) {
        if (entry->extra.game_id[3] == 'J') switch_lang_jpn();
        else switch_lang_eng();

        // info
        draw_blob_text(make_type('t','i','t','l'), menu_blob, &white, entry->desc.fullGameName, 0x1f);
        draw_blob_text(make_type('i','n','f','o'), menu_blob, &white, entry->desc.description, 0x1f);

        switch_lang_eng();
        if (entry->type == GM_FILE_TYPE_PROGRAM || entry->type == GM_FILE_TYPE_DIRECTORY) {
            // game source
            switch_lang_eng();
            draw_blob_border(make_type('f','r','m','c'), menu_blob, &white);

            char *type_text = entry->type == GM_FILE_TYPE_DIRECTORY ? "DIR" : "DOL";
            draw_text(type_text, 20, 125, 540, &white);

            const uint8_t *default_icon = entry->type == GM_FILE_TYPE_DIRECTORY ? &dir_tex_bin[0] : &dol_tex_bin[0];
            if (entry->asset.icon.state == GM_LOAD_STATE_NONE) {
                // icon image
                setup_tex_draw(1, 0, 1);
                icon_texture.offset = (s32)((u32)default_icon - (u32)&icon_texture);
                draw_blob_tex(make_type('i','c','0','0'), menu_blob, &white, &icon_texture);
            } else if (entry->asset.icon.state == GM_LOAD_STATE_LOADED) {
                // icon image
                setup_tex_draw(1, 0, 1);
                // TODO: handle format changes for compressed icons
                icon_texture.offset = (s32)((u32)entry->asset.icon.buf->data - (u32)&icon_texture);
                draw_blob_tex(make_type('i','c','0','0'), menu_blob, &white, &icon_texture);
            }
        } else if (entry->type == GM_FILE_TYPE_GAME) {
            // game source
            switch_lang_eng();
            draw_blob_border(make_type('f','r','m','c'), menu_blob, &white);
            draw_text("ISO", 20, 125, 540, &white);

            if (entry->asset.banner.state == GM_LOAD_STATE_LOADED) {
                // banner image
                setup_tex_draw(1, 0, 1);
                banner_texture.offset = (s32)((u32)(entry->asset.banner.buf->data) - (u32)&banner_texture);
                draw_blob_tex(make_type('b','a','n','a'), menu_blob, &white, &banner_texture);
            }
        }
        switch_lang_orig();
    }

    return;
}

__attribute_used__ void original_gameselect_menu(u8 broken_alpha_0, u8 alpha_1, u8 broken_alpha_2) {
    // menu alpha
    u8 ui_alpha = alpha_1;
    GXColor white = {0xFF, 0xFF, 0xFF, ui_alpha};

    gm_file_entry_t *entry = gm_get_game_entry(selected_slot);
    if (entry == NULL) return; // protect against transition during enum
    if (entry->extra.game_id[3] == 'J') switch_lang_jpn();
    else switch_lang_eng();

    bool can_boot = emu_can_boot(entry->type);
    if (!can_boot)
        emu_draw_boot_error(entry->type, alpha_1);

    if (entry->type == GM_FILE_TYPE_GAME && entry->asset.banner.state == GM_LOAD_STATE_LOADED) {
        // game banner
        setup_tex_draw(1, 0, 1);
        banner_texture.offset = (s32)((u32)(entry->asset.banner.buf->data) - (u32)&banner_texture);
        draw_blob_tex(make_type('b','a','n','a'), game_blob_b, &white, &banner_texture);
    }

    // game info
    prep_text_mode();
    draw_blob_text(make_type('t','i','t','l'), game_blob_b, &white, entry->desc.fullGameName, 0x40);
    if (entry->type == GM_FILE_TYPE_GAME) {
        draw_blob_text(make_type('m','a','k','r'), game_blob_b, &white, entry->desc.fullCompany, 0x40);
        draw_blob_text_long(make_type('i','n','f','o'), game_blob_b, &white, entry->desc.description, 0x80);
    } else {
        draw_blob_text(make_type('m','a','k','r'), game_blob_b, &white, entry->desc.description, 0x40);
    }

    // press start anim
    if (can_boot)
        draw_start_anim(ui_alpha); // TODO: fix alpha timing

    // fix camera again
    setup_gameselect_menu(0, 0, 0);

    // start string
    switch_lang_orig();
    if (can_boot)
        draw_blob_fixed(game_blob_text, game_blob_a, game_blob_b, &white);

    return;
}

static bool first_transition = true;
static bool in_submenu_transition = false;
static u8 custom_menu_transition_alpha = 0xFF;
static u8 original_menu_transition_alpha = 0;
__attribute_used__ void pre_menu_alpha_setup() {
    menu_alpha_setup(); // run original function

    if (*cur_menu_id == MENU_GAMESELECT_ID && *prev_menu_id == MENU_GAMESELECT_TRANSITION_ID) {
        OSReport("Resetting back to SUBMENU_GAMESELECT_LOADER\n");
        current_gameselect_state = SUBMENU_GAMESELECT_LOADER;

        if (first_transition) {
            Jac_PlaySe(SOUND_MENU_ENTER);
            first_transition = false;
        }
    }
}

__attribute_used__ void mod_gameselect_draw(u8 alpha_0, u8 alpha_1, u8 alpha_2) {
    // this is for the camera
    setup_gameselect_menu(0, 0, 0);
    draw_grid(global_gameselect_matrix, alpha_1);

    // TODO: use GXColor instead of alpha byte
    u8 custom_alpha_1 = custom_menu_transition_alpha;
    u8 original_alpha_1 = original_menu_transition_alpha;

    if (alpha_1 != 0xFF) {
        custom_alpha_1 = alpha_1;
    }

    if (custom_alpha_1 != 0) custom_gameselect_menu(alpha_0, custom_alpha_1, alpha_2);
    if (original_alpha_1 != 0) original_gameselect_menu(0, original_alpha_1, 0); // fix alpha_0 + alpha_2?

    return;
}

__attribute_used__ s32 handle_gameselect_inputs() {
    update_icon_positions();
    grid_update_icon_positions();

    // TODO: this code is so annoying haha... I should add a direction var
    // TODO: only works with numbers that do not divide into 255 (switch to floats?)
    u8 transition_step = 14;
    if (rmode->viTVMode >> 2 != VI_NTSC) transition_step = 16;
    if (in_submenu_transition) {
        if (custom_menu_transition_alpha != 0 && original_menu_transition_alpha != 0) {
            if ((255 - custom_menu_transition_alpha) < transition_step || (255 - original_menu_transition_alpha) < transition_step) {
                in_submenu_transition = false;

                custom_menu_transition_alpha = custom_menu_transition_alpha < 127 ? 0 : 255;
                original_menu_transition_alpha = original_menu_transition_alpha < 127 ? 0 : 255;
            }
        }
    }

    if (in_submenu_transition) {
        switch(current_gameselect_state) {
            case SUBMENU_GAMESELECT_LOADER:
                custom_menu_transition_alpha += transition_step;
                original_menu_transition_alpha -= transition_step;
                break;
            case SUBMENU_GAMESELECT_START:
                custom_menu_transition_alpha -= transition_step;
                original_menu_transition_alpha += transition_step;
                break;
            default:
        }
    }

    if (pad_status->buttons_down & PAD_TRIGGER_Z) {
        if (emu_has_dvd()) {
            Jac_StopSoundAll();
            Jac_PlaySe(SOUND_MENU_FINAL);

            extern u32 start_passthrough_game;
            start_passthrough_game = 1;
            *bs2start_ready = 1;
        }
        
        // add test code here
        /*load_stub(); // exit to loader again
        u32 *sig = (u32*)0x80001804;
        if ((*sig++ == 0x53545542 || *sig++ == 0x53545542) && *sig == 0x48415858) {
            static void (*reload)(void) = (void(*)(void))0x80001800;
            run(reload);
        }*/
    }

    if (current_gameselect_state == SUBMENU_GAMESELECT_LOADER && (pad_status->buttons_down & PAD_BUTTON_Y)) {
        fix_sampling = !fix_sampling; // test only: compare old and new sampling
    }

    if (pad_status->buttons_down & PAD_BUTTON_B) {
        if (current_gameselect_state == SUBMENU_GAMESELECT_START && !in_submenu_transition) {
            in_submenu_transition = true;
            current_gameselect_state = SUBMENU_GAMESELECT_LOADER;
            Jac_PlaySe(SOUND_SUBMENU_EXIT);
        } else if (!in_submenu_transition) {
            // TODO: check current path depth
            if (strcmp(game_enum_path, "/") != 0) {
                gm_deinit_thread();
                Jac_PlaySe(SOUND_MENU_EXIT);
                gm_start_thread("..");
            } else {
                anim_step = 0; // anim reset
                *banner_pointer = (u32)&default_opening_bin[0]; // banner reset
                Jac_PlaySe(SOUND_MENU_EXIT);
                return MENU_GAMESELECT_ID;
            }
        }
    }

    if (pad_status->buttons_down & PAD_BUTTON_A && current_gameselect_state == SUBMENU_GAMESELECT_LOADER) {
        if (selected_slot < game_backing_count && !in_submenu_transition) {
            gm_file_entry_t *entry = gm_get_game_entry(selected_slot);
            if (entry->type == GM_FILE_TYPE_DIRECTORY) {
                OSReport("Selected DIR slot: %d (%p)\n", selected_slot, entry);

                gm_deinit_thread();
                Jac_PlaySe(SOUND_SUBMENU_ENTER);

                char path[128];
                sprintf(path, "%s/", entry->path);
                gm_start_thread(path);
            } else {
                in_submenu_transition = true;
                current_gameselect_state = SUBMENU_GAMESELECT_START;

                Jac_PlaySe(SOUND_SUBMENU_ENTER);
                setup_gameselect_anim();
                setup_cube_anim();

                if (entry->type == GM_FILE_TYPE_GAME) {
                    mcp_set_gameid(entry);
                }

                // OSReport("Selected slot: %d (%p)\n", selected_slot, asset);
            }
        }
    }

    // if (pad_status->buttons_down & PAD_BUTTON_START && current_gameselect_state == SUBMENU_GAMESELECT_LOADER) {
    //     ...
    // }

    if (pad_status->buttons_down & PAD_BUTTON_START && current_gameselect_state == SUBMENU_GAMESELECT_START) {
        Jac_StopSoundAll();
        Jac_PlaySe(SOUND_MENU_FINAL);
        gm_file_entry_t *entry = gm_get_game_entry(selected_slot);

        if (!emu_can_boot(entry->type))
            return MENU_GAMESELECT_TRANSITION_ID;

        memcpy(&boot_entry, entry, sizeof(gm_file_entry_t));
        if (boot_entry.second != NULL) {
            memcpy(&second_boot_entry, boot_entry.second, sizeof(gm_file_entry_t));
            boot_entry.second = &second_boot_entry;
        }
        *bs2start_ready = 1;
    }

    if (current_gameselect_state == SUBMENU_GAMESELECT_LOADER && !in_submenu_transition && (pad_status->buttons_down & PAD_BUTTON_X)) {
        gameselect_view_flow = !gameselect_view_flow;
        flow_scroll = (f32)selected_slot;
        Jac_PlaySe(SOUND_SUBMENU_ENTER);
    }

    if (current_gameselect_state == SUBMENU_GAMESELECT_LOADER && gameselect_view_flow) {
        int step = 0;
        if (pad_status->analog_down & ANALOG_RIGHT) step = 1;
        if (pad_status->analog_down & ANALOG_LEFT) step = -1;
        if (pad_status->buttons_down & PAD_TRIGGER_R) step = 8;
        if (pad_status->buttons_down & PAD_TRIGGER_L) step = -8;

        if (step != 0) {
            int target = selected_slot + step;
            if (target >= game_backing_count) target = game_backing_count - 1;
            if (target < 0) target = 0;
            if (target == selected_slot) {
                Jac_PlaySe(SOUND_CARD_ERROR);
            } else {
                Jac_PlaySe(SOUND_CARD_MOVE);
                selected_slot = target;
            }
        }
        flow_follow_selection();
    }

    if (current_gameselect_state == SUBMENU_GAMESELECT_LOADER && !gameselect_view_flow) {
        if (pad_status->analog_down & ANALOG_RIGHT) {
            if ((selected_slot % 8) == (8 - 1)) {
                Jac_PlaySe(SOUND_CARD_ERROR);
            }
            else {
                Jac_PlaySe(SOUND_CARD_MOVE);
                selected_slot++;
            }
        }

        if (pad_status->analog_down & ANALOG_LEFT) {
            if ((selected_slot % 8) == 0) {
                Jac_PlaySe(SOUND_CARD_ERROR);
            }
            else {
                Jac_PlaySe(SOUND_CARD_MOVE);
                selected_slot--;
            }
        }

        if (pad_status->analog_down & ANALOG_DOWN) {
            if (number_of_lines - top_line_num == 4 && (selected_slot + 8) > (number_of_lines * 8 - 1)) {
                // OSReport("SKIP MOVE DOWN: top_line_num = %d\n", top_line_num);
                Jac_PlaySe(SOUND_CARD_ERROR);
            } else {
                Jac_PlaySe(SOUND_CARD_MOVE);
                line_backing_t *line_backing = &browser_lines[selected_slot / 8];
                if (get_position_after(line_backing) >= DRAW_BOUND_BOTTOM - DRAW_OFFSET_Y - 10) {
                    if (gm_can_move() && grid_dispatch_navigate_down() == GRID_MOVE_SUCCESS) {
                        gm_line_changed(1);
                        selected_slot += 8;
                        top_line_num++;
                    }
                } else {
                    selected_slot += 8;
                }
            }
        }

        if (pad_status->analog_down & ANALOG_UP) {
            if (top_line_num == 0 && (selected_slot - 8) < 0) {
                // OSReport("SKIP MOVE UP: top_line_num = %d\n", top_line_num);
                Jac_PlaySe(SOUND_CARD_ERROR);
            } else {
                Jac_PlaySe(SOUND_CARD_MOVE);
                line_backing_t *line_backing = &browser_lines[selected_slot / 8];
                if (top_line_num != 0 && get_position_after(line_backing) <= DRAW_BOUND_TOP + DRAW_OFFSET_Y - 10) {
                    if (gm_can_move() && grid_dispatch_navigate_up() == GRID_MOVE_SUCCESS) {
                        gm_line_changed(-1);
                        selected_slot -= 8;
                        top_line_num--;
                    }
                } else {
                    selected_slot -= 8;
                }
            }
            
            // OSReport("top_line_num = %d\n", top_line_num);
            // OSReport("selected_slot = %d\n", selected_slot);
        }
    }

    return MENU_GAMESELECT_TRANSITION_ID;
}

__attribute_data__ u8 show_watermark = 1;
void alpha_watermark(void) {
    if (!show_watermark && !is_running_dolphin) return;
    prep_text_mode();

    GXColor yellow_alpha = {0xFF, 0xFF, 0x00, 0x80};
    draw_text("BETA TEST", 24, 330, 0, &yellow_alpha);
    draw_text("cubeboot rc" CONFIG_BETA_RC, 22, 330, 28, &yellow_alpha);
}
