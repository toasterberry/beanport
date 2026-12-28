#include "global.h"
#include "menu/debug_menu.h"
#include "menu/file_select.h"
#include "menu/options_menu.h"
#include "menu/title_screen.h"
#include "minigame/old_cart_game.h"
#include "platform/extras.h"
#include "platform/view.h"
#include "struct/cart_mode.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_printer.h"
#include "struct/title_screen.h"
#include "gfx/sprite_alloc.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "text/text_printer.h"

#define LINE_TILES 32
#define LINE_FIRST 6
#define LINE_STEP  3
#define TEXT_X     11
#define TEXT_LINES 3
#define TEXT_COLOUR 5
#define TEXT_WHITE 14 /* palettes */
#define TEXT_GREY  13
#define TEXT_SIZE  (TEXT_LINES * 2 * LINE_TILES * TILE_SIZE_4BPP)

struct ExtraTask
{
    struct Task task;
    u8 extra;
    struct Task *screen; /* what runs now */
};

extern const u8 gHeapTagDebugFileSelect[];
extern const u8 gHeapTagPaletteTest[];

static const u8 sTag[] = "EXTR";
static const u8 sScreenTag[] = "EXSC";

static void extra_run(struct ExtraTask *self);

static const struct TaskDesc sExtraClass = {{0, 0, NULL}, {0, 0, (void (*)(void *))extra_run}};

static struct Task *find_task(const u8 *tag)
{
    struct Task *task;

    for (task = gSys.listHead; task != NULL; task = task->next)
        if (task->tag[0] == tag[0] && task->tag[1] == tag[1] && task->tag[2] == tag[2] && task->tag[3] == tag[3])
            return task;
    return NULL;
}

static void clear_screen(void)
{
    REG_BUF_DISPCNT = DISPCNT_FORCED_BLANK;
    REG_BUF_BLDCNT = 0;
    REG_BUF_BLDY = 0;
    REG_BUF_BG0CNT = 0;
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;
    CpuFastFill(0, (void *)VRAM, 0x10000);
}

static void open_title(struct ExtraTask *self, u32 mode)
{
    clear_screen();
    REG_BUF_DISPCNT = 0;
    task_remove(&self->task, 1);
    title_init(heap_new(sizeof(struct TitleScreen), 0, gHeapTagTitleScreen, 0), 8, gHeapTagTitleScreen, mode);
}

/* ==========================================================================
 * The debug menu. It draws nothing itself.
 * ========================================================================== */

static void draw_debug_texts(void)
{
    static const char *const texts[TEXT_LINES] = {"Start", "Palettes", "Save Files"};
    struct TextPrinter *printer = heap_new(sizeof(struct TextPrinter), 0, gHeapTagPrinter, 1);
    u8 *buffer = heap_new_array(TEXT_SIZE + 31, 1, gHeapTagTextTiles, 1);
    u8 *tiles = (u8 *)ALIGN_UP(buffer, 32);
    u32 i;

    text_printer_init(NULL, gFonts);
    for (i = 0; i < TEXT_LINES; i++)
    {
        text_printer_setup(printer, tiles, LINE_TILES, 0, 0, 0, 1, 2, TEXT_COLOUR, 0);
        text_set_string(printer, 0, i * 16 + 2, (void *)texts[i]);
        TEXT_PRINT_ALL(printer);
    }
    CpuFastCopy(tiles, BG_TILES(0, 32), TEXT_SIZE);
    heap_delete_array(buffer);
    heap_delete(printer);

    for (i = 0; i < 16; i++)
    {
        BG_PALETTE(TEXT_WHITE)[i] = i == TEXT_COLOUR ? RGB_WHITE : RGB_BLACK;
        BG_PALETTE(TEXT_GREY)[i] = i == TEXT_COLOUR ? RGB_WHITE / 2 & 0x3DEF : RGB_BLACK;
    }
    BG_PALETTE(0)[0] = RGB_BLACK;
    gSys.bgPalDirty = ALL_PALETTES;
}

static void open_debug_menu(struct ExtraTask *self)
{
    clear_screen();
    draw_debug_texts();
    self->screen = (struct Task *)debug_menu_init(heap_new(debug_menu_size(), 0, sScreenTag, 1), 8, sScreenTag);
    REG_BUF_BG0CNT = BGCNT_SCREENBASE(24);
}

static void show_cursor(u32 cursor)
{
    u32 line;
    u32 row;
    u32 i;

    for (line = 0; line < TEXT_LINES; line++)
        for (row = 0; row < 2; row++)
            for (i = 0; i < 30 - TEXT_X; i++)
                ((vu16 *)BG_MAP(24))[(LINE_FIRST + line * LINE_STEP + row) * 32 + TEXT_X + i] =
                    (32 + (line * 2 + row) * LINE_TILES + i) |
                    TILEMAP_PALETTE(line == cursor ? TEXT_WHITE : TEXT_GREY);
}

static void run_debug(struct ExtraTask *self)
{
    if (find_task(gHeapTagPaletteTest) != NULL)
    {
        self->screen = NULL;
        REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
    }
    else if (self->screen == NULL)
    {
        open_debug_menu(self);
    }
    else if (find_task(sScreenTag) != NULL)
    {
        show_cursor(debug_menu_cursor((struct DebugMenu *)self->screen));
        if (gSys.keys[0].pressed & B_BUTTON)
        {
            debug_menu_destroy((struct DebugMenu *)self->screen, 3);
            open_title(self, TITLE_AT_ENTRY(TITLE_MENU_OPTIONS));
        }
    }
    else if (find_task(gHeapTagDebugFileSelect) != NULL)
    {
        task_remove(&self->task, 1);
    }
    else
    {
        open_title(self, TITLE_WITH_INTRO);
    }
}

/* ==========================================================================
 * The old mine cart game
 * ========================================================================== */

static void open_old_cart(struct ExtraTask *self)
{
    view_forget_room();
    sprites_init(0, 0, 0, 191);
    gCartMode.level = 0;
    gCartMode.bg2On = 1;
    gCartMode.lightMoves = 1;
    gCartMode.shade = 0;
    gCartMode.alpha = 8;
    gCartMode.keepBlend = 0;
    self->screen = &old_cart_game_init(heap_new(sizeof(struct OldCartGame), 1, sScreenTag, 0), 8, sScreenTag)->task;
    self->screen->parent = &self->task;
}

static void run_old_cart(struct ExtraTask *self)
{
    if (find_task(sScreenTag) != NULL)
    {
        if (!(gSys.keys[0].pressed & START_BUTTON))
            return;
        unpack_queue_run();
        old_cart_game_destroy((struct OldCartGame *)self->screen, 3);
    }
    open_title(self, TITLE_AT_ENTRY(TITLE_MENU_OPTIONS));
}

static void extra_run(struct ExtraTask *self)
{
    if (self->extra == EXTRA_OLD_CART)
        run_old_cart(self);
    else
        run_debug(self);
}

void extra_open(u32 extra)
{
    struct ExtraTask *self = heap_new(sizeof(struct ExtraTask), 0, sTag, 1);

    task_insert(&self->task, 9, sTag);
    self->task.vtable = &sExtraClass;
    self->extra = extra;
    session_alloc(0);
    REG_BUF_DISPCNT = 0;
    if (extra == EXTRA_OLD_CART)
        open_old_cart(self);
}
