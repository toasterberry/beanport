/* The menu of the HOME button, over the game's last picture, with the game's own window and font */

#include <string.h>

#include "global.h"
#include "minigame/dialog_window.h"
#include "platform/draw_routines.h"
#include "platform/home_menu.h"
#include "platform/system.h"
#include "platform/view.h"
#include "struct/dialog_window.h"
#include "struct/reset_info.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "text/text_printer.h"

#define LANGUAGES  (LANG_SPANISH + 1)
#define LINE_TILES 32
#define WIDTH      22 /* in tiles */
#define HEIGHT     12
#define ARROW      "\002"
#define ARROW_X    12
#define TEXT_X     26
#define TEXT_Y     9
#define ITEM_LINES 16
#define NOTE_LINES 13
#define COLOUR     1 /* of gTextPalettes */
#define COLOUR_RED 14

extern u32 gWindowTileGraphics[][8];

static const char *const sItems[LANGUAGES][HOME_CHOICES] = {
    {"Continue", "Title Screen", "Exit"},
    {"Continuer", "\311cran titre", "Quitter"},
    {"Weiter", "Titelbildschirm", "Beenden"},
    {"Continua", "Schermata del titolo", "Esci"},
    {"Continuar", "Pantalla de t\355tulo", "Salir"},
};
static const char *const sNotes[LANGUAGES][2] = {
    {"Unsaved progress", "will be lost."},
    {"La progression non", "sauvegard\351e sera perdue."},
    {"Nicht Gespeichertes", "geht verloren."},
    {"I progressi non salvati", "andranno persi."},
    {"Se perder\341 lo que no", "hayas guardado."},
};

static u32 sTiles[HEIGHT * LINE_TILES][8] __attribute__((aligned(32)));
static u16 sPicture[VIEW_WIDTH_MAX * VIEW_HEIGHT_MAX];
static u32 sItem;

static void print(u32 x, u32 y, const char *text, u32 colour)
{
    const u32 *glyphs = gFonts[0][0];
    u32 size = *glyphs & 0xFF;

    for (; *text != 0; text++)
    {
        u8 ch = *text;

        if (ch == ' ')
        {
            x += 4;
            continue;
        }
        glyph_draw_8(&sTiles[y / 8 * LINE_TILES + x / 8][y % 8], GLYPH_HEIGHT(size), ALL_PIXELS(colour), x % 8 * 4,
                     (LINE_TILES - 1) * TILE_SIZE_4BPP, glyphs + GLYPH_BITMAPS + ch * (size >> 4) * (size & 0xF),
                     ALL_PIXELS(1));
        x += GLYPH_ADVANCE(glyphs, ch);
    }
}

static void draw_window(void)
{
    static u32 frameTiles[9][8] __attribute__((aligned(32)));
    static struct DialogWindow window;

    window.frame.frameTiles = frameTiles;
    window.frame.tiles = (u8 *)sTiles;
    window.frame.width = WIDTH;
    window.frame.height = HEIGHT;
    dialog_build_frame_tiles(&window, gWindowTileGraphics);
    dialog_frame_draw(&window.frame);
}

static void draw(void)
{
    const u16 *colours = (const u16 *)gTextPalettes + (gUsesTvColours ? 16 : 0);
    u32 lang = gMarioBrosRuns ? gResetInfo.lang : gSys.lang;
    u16 *to = sPicture + (gViewHeight - HEIGHT * 8) / 2 * gViewWidth + (gViewWidth - WIDTH * 8) / 2;
    u32 x;
    u32 y;

    if (lang >= LANGUAGES)
        lang = LANG_ENGLISH;
    draw_window();
    for (y = 0; y < HOME_CHOICES; y++)
        print(TEXT_X, TEXT_Y + y * ITEM_LINES, sItems[lang][y], y == sItem ? COLOUR_RED : COLOUR);
    print(ARROW_X, TEXT_Y + sItem * ITEM_LINES, ARROW, COLOUR_RED);
    for (y = 0; y < 2 && sItem != HOME_CONTINUE; y++)
        print(ARROW_X, TEXT_Y + HOME_CHOICES * ITEM_LINES + 3 + y * NOTE_LINES, sNotes[lang][y], COLOUR);

    for (y = 0; y < HEIGHT * 8; y++, to += gViewWidth)
        for (x = 0; x < WIDTH * 8; x++)
        {
            u32 pixel = PIXEL_WORD(sTiles[y / 8 * LINE_TILES + x / 8][y % 8]) >> x % 8 * 4 & 15;

            if (pixel != 0)
                to[x] = colours[pixel] & 0x7FFF;
        }
}

void home_menu_open(const u16 *pixels)
{
    u32 i;

    for (i = 0; i < gViewWidth * gViewHeight; i++)
        sPicture[i] = pixels[i] >> 1 & 0x3DEF;
    sItem = HOME_CONTINUE;
    draw();
}

enum HomeChoice home_menu_update(u32 pressed)
{
    if (pressed & (B_BUTTON | KEY_HOME))
        return HOME_CONTINUE;
    if (pressed & (A_BUTTON | START_BUTTON))
        return sItem;
    if (pressed & (DPAD_UP | DPAD_DOWN))
    {
        sItem = (sItem + (pressed & DPAD_DOWN ? 1 : HOME_CHOICES - 1)) % HOME_CHOICES;
        draw();
    }
    return HOME_NOTHING;
}

const u16 *home_menu_picture(void)
{
    return sPicture;
}
