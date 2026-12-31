#include "global.h"
#include "menu/options_menu.h"
#include "platform/extras.h"
#include "platform/options.h"
#include "platform/system.h"
#include "struct/menu_sound.h"
#include "struct/reset_info.h"
#include "struct/sys.h"
#include "struct/text_printer.h"
#include "system/dma_queue.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "text/text_printer.h"

#define LANGUAGES    5
#define VALUES_MAX   4
#define LINE_TILES   32 /* the items lie 32 tiles apart, two rows each */
#define FONT         0
#define COLOUR       5
#define VALUE_CENTRE 136
#define NUMBER_ROW   1 /* the page number, in tiles, right of the menu's title */
#define NUMBER_X     11
#define NUMBER_WIDTH 8

/* In the order of gSys.lang */
typedef const char *Text[LANGUAGES];

struct OptionText
{
    Text name;
    Text values[VALUES_MAX]; /* those without a text show their name in the settings file */
};

static const struct OptionText sTexts[PORT_OPTION_COUNT] = {
    [PORT_OPTION_VIEW] = {{"View", "Vue", "Ansicht", "Vista", "Vista"}},
    [PORT_OPTION_WINDOW] = {{"Display", "Affichage", "Anzeige", "Schermo", "Pantalla"},
                            {{"Window", "Fen\352tre", "Fenster", "Finestra", "Ventana"},
                             {"Full Screen", "Plein \351cran", "Vollbild", "Intero", "Completa"}}},
    [PORT_OPTION_SCALING] = {{"Scaling", "\311chelle", "Skalierung", "Scala", "Escala"},
                             {{"Whole", "Enti\350re", "Ganzzahlig", "Intera", "Entera"},
                              {"Sharp", "Nette", "Scharf", "Nitida", "N\355tida"},
                              {"Smooth", "Douce", "Weich", "Morbida", "Suave"}}},
    [PORT_OPTION_TV] = {{"TV Mode", "Mode TV", "TV-Modus", "Modo TV", "Modo TV"}},
    [PORT_OPTION_COLOURS] = {{"Colors", "Couleurs", "Farben", "Colori", "Colores"},
                             {{"TV", "T\351l\351", "TV", "TV", "TV"},
                              {"Handheld", "Portable", "Handheld", "Portatile", "Port\341til"},
                              {"LCD", "LCD", "LCD", "LCD", "LCD"}}},
    [PORT_OPTION_MOTION] = {{"Motion", "Mouvement", "Bewegung", "Movimento", "Movimiento"},
                            {{"60 fps", "60 fps", "60 fps", "60 fps", "60 fps"},
                             {"Smooth", "Fluide", "Fl\374ssig", "Fluido", "Fluido"}}},
    [PORT_OPTION_FAST_ACTIONS] = {{"Fast Actions", "Actions rapides", "Schnelle Abl\344ufe", "Azioni rapide", "Acciones r\341pidas"},
                                  {{"Off", "Non", "Aus", "No", "No"}, {"On", "Oui", "Ein", "S\354", "S\355"}}},
    [PORT_OPTION_AUTOSAVE] = {{"Autosave", "Sauvegarde auto", "Autospeichern", "Autosalvataggio", "Autoguardado"},
                              {{"Off", "Non", "Aus", "No", "No"}, {"On", "Oui", "Ein", "S\354", "S\355"}}},
    [PORT_OPTION_BUG_FIXES] = {{"Bug Fixes", "Corrections", "Bugfixes", "Correzioni", "Correcciones"},
                               {{"Off", "Non", "Aus", "No", "No"}, {"On", "Oui", "Ein", "S\354", "S\355"}}},
    [PORT_OPTION_SAFE_AREA] = {{"TV Margin", "Marge TV", "TV-Rand", "Margine TV", "Margen TV"}},
    [PORT_OPTION_BONUS_HINT] = {{"Level Bonus Hint", "Conseil niveau", "Levelbonus-Tipp", "Consiglio livello", "Consejo de nivel"},
                                {{"Off", "Non", "Aus", "No", "No"}, {"On", "Oui", "Ein", "S\354", "S\355"}}},
    [PORT_OPTION_QUALITY_OF_LIFE] = {{"Quality of Life", "Petits plus", "Kleine Extras", "Piccoli extra", "Peque\361os extras"},
                                     {{"Off", "Non", "Aus", "No", "No"}, {"On", "Oui", "Ein", "S\354", "S\355"}}},
    [PORT_OPTION_MUSIC_VOLUME] = {{"Music", "Musique", "Musik", "Musica", "M\372sica"}},
    [PORT_OPTION_EFFECTS_VOLUME] = {{"Effects", "Bruitages", "Effekte", "Effetti", "Efectos"}},
    [PORT_OPTION_SOUND_MIXING] = {{"Mixer", "Mixage", "Mixer", "Mixer", "Mezcla"},
                                  {{"Original", "Original", "Original", "Originale", "Original"},
                                   {"Clean", "Net", "Klar", "Pulito", "Limpio"}}},
    [PORT_OPTION_SOUND_INTERPOLATION] = {{"Instruments", "Instruments", "Instrumente", "Strumenti", "Instrumentos"},
                                         {{"Raw", "Bruts", "Roh", "Grezzi", "Puros"},
                                          {"Linear", "Lin\351aires", "Linear", "Lineari", "Lineales"},
                                          {"Sinc", "Sinc", "Sinc", "Sinc", "Sinc"}}},
    [PORT_OPTION_MUSIC] = {{"Music Test", "Test musique", "Musiktest", "Prova musica", "Prueba m\372sica"}},
    [PORT_OPTION_SOUND] = {{"Effects Test", "Test bruitages", "Effekttest", "Prova effetti", "Prueba efectos"}},
    [PORT_OPTION_OLD_CART] = {{"Old Mine Cart", "Ancien wagonnet", "Alte Lorenfahrt", "Vecchio carrello", "Vagoneta vieja"},
                              {{"Play", "Jouer", "Starten", "Gioca", "Jugar"}}},
    [PORT_OPTION_DEBUG] = {{"Debug Menu", "Menu debug", "Debug-Men\374", "Menu debug", "Men\372 debug"},
                           {{"Open", "Ouvrir", "\326ffnen", "Apri", "Abrir"}}},
};

/* Those a platform does not have are left out, and so is a page without any. No platform has more than
 * OPTION_ITEMS of a page. */
static const u8 sPages[][OPTION_ITEMS + 1] = {
    {PORT_OPTION_VIEW, PORT_OPTION_TV, PORT_OPTION_WINDOW, PORT_OPTION_SCALING, PORT_OPTION_COUNT},
    {PORT_OPTION_COLOURS, PORT_OPTION_MOTION, PORT_OPTION_SAFE_AREA, PORT_OPTION_QUALITY_OF_LIFE, PORT_OPTION_COUNT},
    {PORT_OPTION_FAST_ACTIONS, PORT_OPTION_AUTOSAVE, PORT_OPTION_BUG_FIXES, PORT_OPTION_BONUS_HINT, PORT_OPTION_COUNT},
    {PORT_OPTION_MUSIC_VOLUME, PORT_OPTION_EFFECTS_VOLUME, PORT_OPTION_SOUND_MIXING, PORT_OPTION_SOUND_INTERPOLATION,
     PORT_OPTION_COUNT},
    {PORT_OPTION_MUSIC, PORT_OPTION_SOUND, PORT_OPTION_OLD_CART, PORT_OPTION_DEBUG, PORT_OPTION_COUNT},
};

static const u8 sTvColours[] = {TRUE, FALSE, FALSE};
static const u16 sSongCounts[] = {50, 354}; /* of gMusicTable and gSoundTable, without their entry 0 */

static u8 sPage; /* 0: the game's own */
static u8 sExtra;
static u16 sPlayedSong; /* 0: none */
static u16 sSongs[] = {1, 1};

/* The option in a line of a page, or PORT_OPTION_COUNT */
static u32 find_option(u32 page, u32 line)
{
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sPages[page]); i++)
    {
        u32 option = sPages[page][i];

        if ((option >= PORT_OPTION_SETTINGS || platform_has_option(option)) && line-- == 0)
            return option;
    }
    return PORT_OPTION_COUNT;
}

/* The same for the page that is open */
static u32 option_at(u32 line)
{
    u32 pages = sPage;
    u32 page;

    for (page = 0; page < ARRAY_COUNT(sPages); page++)
        if (find_option(page, 0) != PORT_OPTION_COUNT && --pages == 0)
            break;
    return find_option(page, line);
}

static u32 count_pages(void)
{
    u32 pages = 1;
    u32 page;

    for (page = 0; page < ARRAY_COUNT(sPages); page++)
        if (find_option(page, 0) != PORT_OPTION_COUNT)
            pages++;
    return pages;
}

static u32 count_lines(void)
{
    u32 lines = 0;

    while (lines < OPTION_ITEMS && option_at(lines) != PORT_OPTION_COUNT)
        lines++;
    return lines;
}

bool32 option_pages_are_open(void)
{
    return sPage != 0;
}

void option_pages_reset(void)
{
    sPage = 0;
    sExtra = EXTRA_NONE;
}

u32 option_pages_extra(void)
{
    return sExtra;
}

u32 option_pages_song(u32 song)
{
    return sPlayedSong != 0 ? sPlayedSong : song;
}

bool32 option_pages_play_song(void)
{
    return sPlayedSong != 0;
}

void option_pages_end_song(void)
{
    sPlayedSong = 0;
}

static void print(struct OptionsMenu *menu, u32 x, u32 y, const char *text)
{
    text_printer_setup(menu->printer, menu->itemTiles, LINE_TILES, x, 0, 0, 1, 2, COLOUR, FONT);
    text_set_string(menu->printer, 0, y, (void *)text);
    TEXT_PRINT_ALL(menu->printer);
}

static u32 measure(struct OptionsMenu *menu, const char *text)
{
    text_printer_setup(menu->printer, menu->itemTiles, LINE_TILES, 0, 0, 0, 1, 2, COLOUR, FONT);
    text_set_string(menu->printer, 0, 0, (void *)text);
    return TEXT_WIDTH(text_measure_line(*menu->printer));
}

static void draw_option(struct OptionsMenu *menu, u32 line, u32 option)
{
    const struct OptionText *texts = &sTexts[option];
    u32 value = option < PORT_OPTION_SETTINGS ? platform_option_value(option) : 0;
    const char *text = value < VALUES_MAX ? texts->values[value][menu->lang] : NULL;
    u32 y = line * 16 + 2;
    char number[4];

    if (option == PORT_OPTION_MUSIC || option == PORT_OPTION_SOUND)
    {
        u32 song = sSongs[option - PORT_OPTION_MUSIC];

        number[0] = '0' + song / 100;
        number[1] = '0' + song / 10 % 10;
        number[2] = '0' + song % 10;
        number[3] = 0;
        text = number;
    }
    if (text == NULL)
        text = platform_option_name(option);
    if (text[0] == 'a')
        text = "Auto";
    print(menu, 4, y, texts->name[menu->lang]);
    print(menu, VALUE_CENTRE - measure(menu, text) / 2, y, text);
}

static void draw_page_number(struct OptionsMenu *menu, u32 pages)
{
    char text[] = "\x18\x19 1/1 \x1A\x1B";
    u32 row;
    u32 i;

    text[3] = '1' + sPage;
    text[5] = '0' + pages;
    print(menu, (NUMBER_WIDTH * 8 - measure(menu, text)) / 2, OPTION_ITEMS * 16 + 2, text);
    for (row = 0; row < 2; row++)
        for (i = 0; i < NUMBER_WIDTH; i++)
            ((vu16 *)BG_MAP(26))[(NUMBER_ROW + row) * 32 + NUMBER_X + i] =
                (128 + (OPTION_ITEMS * 2 + row) * LINE_TILES + i) | TILEMAP_PALETTE(14);
}

void option_pages_draw(struct OptionsMenu *menu)
{
    u32 pages = count_pages();
    u32 line;
    u32 lines;

    if (menu->languageOnly || pages == 1)
        return;

    if (sPage != 0)
    {
        MEM_FILL(0, menu->itemTiles, OPTION_ITEM_TILES);
        for (line = 0, lines = count_lines(); line < lines; line++)
            draw_option(menu, line, option_at(line));
    }
    MEM_FILL(0, menu->itemTiles + OPTION_ITEM_TILES, 2 * LINE_TILES * TILE_SIZE_4BPP);
    draw_page_number(menu, pages);
}

/* The colours are the game's own for the TV or the GBA. */
static void take_colours(void)
{
    u32 value = platform_option_value(PORT_OPTION_COLOURS);

    gUsesTvColours = sTvColours[value];
    gSys.gbPlayer = gResetInfo.gbPlayer = gUsesTvColours;
    options_menu_load_palettes();
}

static void turn_page(struct OptionsMenu *menu, s32 step)
{
    u32 pages = count_pages();

    sPage = (sPage + pages + step) % pages;
    menu->item = 0;
    play_sound(SE_MENU_MOVE, -1);
    options_menu_draw_items(menu, 1);
}

static void change_option(struct OptionsMenu *menu, u32 option, s32 step)
{
    platform_option_step(option, step);
    if (option == PORT_OPTION_COLOURS)
        take_colours();
    play_sound(SE_MENU_MOVE, -1);
    options_menu_draw_items(menu, 1);
}

static void use_song(struct OptionsMenu *menu, u32 list, s32 step)
{
    if (step != 0)
    {
        sSongs[list] = (sSongs[list] - 1 + sSongCounts[list] + step) % sSongCounts[list] + 1;
        options_menu_draw_items(menu, 1);
    }
    else if (list == 0)
    {
        music_play(0, sSongs[0], -1);
        sPlayedSong = sSongs[0];
    }
    else
    {
        play_sound(sSongs[1], -1);
    }
}

bool32 option_pages_update(struct OptionsMenu *menu)
{
    u16 fired = gSys.keys[0].fired;
    u16 pressed = gSys.keys[0].pressed;

    if (pressed & (L_BUTTON | R_BUTTON) && count_pages() > 1)
        turn_page(menu, pressed & R_BUTTON ? 1 : -1);
    else if (sPage == 0 || pressed & B_BUTTON)
        return FALSE;

    if (sPage != 0)
    {
        s32 lines = count_lines();

        if (fired & (DPAD_UP | DPAD_DOWN))
        {
            menu->item = (menu->item + lines + (fired & DPAD_DOWN ? 1 : -1)) % lines;
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (fired & (DPAD_LEFT | DPAD_RIGHT) || pressed & A_BUTTON)
        {
            u32 option = option_at(menu->item);
            s32 step = fired & DPAD_LEFT ? -1 : fired & DPAD_RIGHT ? 1 : 0;

            if (option < PORT_OPTION_SETTINGS)
            {
                change_option(menu, option, step != 0 ? step : 1);
            }
            else if (option == PORT_OPTION_MUSIC || option == PORT_OPTION_SOUND)
            {
                use_song(menu, option - PORT_OPTION_MUSIC, step);
            }
            else if (step == 0)
            {
                sExtra = option == PORT_OPTION_OLD_CART ? EXTRA_OLD_CART : EXTRA_DEBUG;
                play_sound(SE_MENU_CONFIRM, -1);
                return FALSE;
            }
        }
    }
    menu->cursor->y = menu->item * 24 + 47;
    return TRUE;
}
