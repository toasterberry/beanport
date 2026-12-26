#include <math.h>
#include <stdlib.h>

#include "platform/view.h"
#include "../host/settings.h"
#include "window.h"

#define WINDOW_WIDTH  1280 /* with "view = auto" */
#define WINDOW_LINES  720
#define VIEW_LINES    240 /* what "auto" shows at least, and at most */
#define VIEW_LINES_TOP 270
#define COLOURS       0x8000

static SDL_Window *sWindow;
static SDL_Renderer *sRenderer;
static SDL_Texture *sPicture; /* as large as the view */
static SDL_Texture *sEnlarged; /* the picture at the next whole multiple of its size */
static SDL_Texture *sTube;     /* the scanlines and stripes of a CRT, as large as the picture in the window */
static u32 sColours[COLOURS];

/* A texture of the given size: the one there is, or a new one. *isNew: its content is lost */
static SDL_Texture *fit_texture(SDL_Texture **texture, SDL_TextureAccess access, int width, int height, bool *isNew)
{
    *isNew = false;
    if (*texture != NULL && (*texture)->w == width && (*texture)->h == height)
        return *texture;

    if (*texture != NULL)
        SDL_DestroyTexture(*texture);
    *texture = SDL_CreateTexture(sRenderer, SDL_PIXELFORMAT_XRGB8888, access, width, height);
    *isNew = true;
    return *texture;
}

static u32 to_byte(double value)
{
    return value * 255 + 0.5;
}

/* The colours as they are, or as the first GBA's screen shows them: dull, and dark in the middle tones */
static void make_colours(void)
{
    bool isGba = settings_get(SETTING_COLOURS) == COLOURS_LCD;
    double gamma = settings_get(SETTING_FILTER) == FILTER_CRT ? 0.8 : 1; /* the scanlines take light away */
    u32 i;

    for (i = 0; i < COLOURS; i++)
    {
        double r = (i & 31) / 31.0;
        double g = (i >> 5 & 31) / 31.0;
        double b = (i >> 10) / 31.0;

        if (isGba)
        {
            double lr = pow(r, 4);
            double lg = pow(g, 4);
            double lb = pow(b, 4);

            r = pow((255 * lr + 50 * lg) / 255, 1 / 2.2) * 255 / 280;
            g = pow((10 * lr + 230 * lg + 30 * lb) / 255, 1 / 2.2) * 255 / 280;
            b = pow((50 * lr + 10 * lg + 220 * lb) / 255, 1 / 2.2) * 255 / 280;
        }
        sColours[i] = to_byte(pow(r, gamma)) << 16 | to_byte(pow(g, gamma)) << 8 | to_byte(pow(b, gamma));
    }
}

static void draw_tube(int width, int height)
{
    double lineHeight = (double)height / gViewHeight;
    bool hasStripes = lineHeight >= 3;
    bool isNew;
    SDL_Texture *tube = fit_texture(&sTube, SDL_TEXTUREACCESS_STATIC, width, height, &isNew);

    if (tube == NULL)
        return;
    if (isNew)
    {
        u32 *pixels = malloc(width * height * sizeof(u32));
        int x;
        int y;

        for (y = 0; y < height; y++)
        {
            double middle = lineHeight < 3 ? 0 : 0.5; /* at 2x one row is bright and one is dark */
            double light = lineHeight < 2 ? 1 : 0.78 - 0.22 * cos(2 * SDL_PI_D * (y + middle) / lineHeight);

            for (x = 0; x < width; x++)
            {
                u32 bright = to_byte(light);
                u32 dim = hasStripes ? to_byte(light * 0.82) : bright;

                pixels[y * width + x] = (x % 3 == 0 ? bright : dim) << 16 | (x % 3 == 1 ? bright : dim) << 8 |
                                        (x % 3 == 2 ? bright : dim);
            }
        }
        SDL_UpdateTexture(tube, NULL, pixels, width * sizeof(u32));
        SDL_SetTextureBlendMode(tube, SDL_BLENDMODE_MOD);
        SDL_SetTextureScaleMode(tube, SDL_SCALEMODE_NEAREST);
        free(pixels);
    }
}

/* The largest whole scale; the picture may be cut off by less than one of its pixels. */
static int whole_scale(int width, int height)
{
    int x = (width - 1) / ((int)gViewWidth - 1);
    int y = (height - 1) / ((int)gViewHeight - 1);

    return x < y ? x : y;
}

/* The place of the picture in the window */
static SDL_FRect place_picture(int width, int height)
{
    int whole = whole_scale(width, height);
    float x = (float)width / gViewWidth;
    float y = (float)height / gViewHeight;
    float scale = x < y ? x : y;
    SDL_FRect rect;

    if (whole > 0 && (settings_get(SETTING_SCALING) == SCALING_INTEGER || fabsf(scale - whole) * gViewWidth < whole))
        scale = whole;
    rect.w = roundf(gViewWidth * scale);
    rect.h = roundf(gViewHeight * scale);
    rect.x = floorf((width - rect.w) / 2);
    rect.y = floorf((height - rect.h) / 2);
    return rect;
}

void window_show(const u16 *pixels)
{
    SDL_Texture *picture;
    SDL_FRect rect;
    void *memory;
    bool isNew;
    int width;
    int height;
    int pitch;
    u32 x;
    u32 y;

    SDL_GetCurrentRenderOutputSize(sRenderer, &width, &height);
    rect = place_picture(width, height);
    picture = fit_texture(&sPicture, SDL_TEXTUREACCESS_STREAMING, gViewWidth, gViewHeight, &isNew);
    if (picture == NULL || !SDL_LockTexture(picture, NULL, &memory, &pitch))
        return;
    for (y = 0; y < gViewHeight; y++)
    {
        u32 *row = (u32 *)((u8 *)memory + y * pitch);

        for (x = 0; x < gViewWidth; x++)
            row[x] = sColours[pixels[y * gViewWidth + x] & 0x7FFF];
    }
    SDL_UnlockTexture(picture);
    SDL_SetTextureScaleMode(picture, settings_get(SETTING_SCALING) == SCALING_SMOOTH ? SDL_SCALEMODE_LINEAR
                                                                                      : SDL_SCALEMODE_NEAREST);

    /* Pixels of uneven size: made larger first, so that only their edges are blended */
    if (settings_get(SETTING_SCALING) != SCALING_SMOOTH && (int)rect.w % gViewWidth != 0)
    {
        int scale = (int)rect.w / gViewWidth + 1;
        SDL_Texture *enlarged = fit_texture(&sEnlarged, SDL_TEXTUREACCESS_TARGET, gViewWidth * scale, gViewHeight * scale, &isNew);

        if (enlarged != NULL)
        {
            SDL_SetRenderTarget(sRenderer, enlarged);
            SDL_RenderTexture(sRenderer, picture, NULL, NULL);
            SDL_SetRenderTarget(sRenderer, NULL);
            SDL_SetTextureScaleMode(enlarged, SDL_SCALEMODE_LINEAR);
            picture = enlarged;
        }
    }

    if (settings_get(SETTING_FILTER) == FILTER_CRT)
        draw_tube(rect.w, rect.h);

    SDL_SetRenderDrawColor(sRenderer, 0, 0, 0, 255);
    SDL_RenderClear(sRenderer);
    SDL_RenderTexture(sRenderer, picture, NULL, &rect);
    if (settings_get(SETTING_FILTER) == FILTER_CRT && sTube != NULL)
        SDL_RenderTexture(sRenderer, sTube, NULL, &rect);
    SDL_RenderPresent(sRenderer);
}

Uint64 window_period(void)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(sWindow));

    return mode != NULL && mode->refresh_rate > 0 ? SDL_NS_PER_SECOND / mode->refresh_rate : 0;
}

static u32 limit(u32 value, u32 lowest, u32 highest)
{
    if (value < lowest)
        return lowest;
    return value > highest ? highest : value;
}

/* At a whole scale, 240 lines or a few more, so that nothing is left empty */
void window_choose_view(void)
{
    int width;
    int height;
    int scale;
    u32 lines;

    if (settings_get(SETTING_VIEW) != VIEW_AUTO || !SDL_GetCurrentRenderOutputSize(sRenderer, &width, &height) ||
        width <= 0 || height <= 0)
        return;

    scale = height / VIEW_LINES > 0 ? height / VIEW_LINES : 1;
    lines = limit((height + scale - 1) / scale, VIEW_LINES, VIEW_LINES_TOP);
    if (lines * scale >= height)
        width = (width + scale - 1) / scale;
    else
        width = (width * lines + height - 1) / height;
    view_set_size(limit(width, 240, VIEW_WIDTH_MAX), lines);
}

void window_handle_event(const SDL_Event *event)
{
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat &&
        (event->key.scancode == SDL_SCANCODE_F11 ||
         (event->key.scancode == SDL_SCANCODE_RETURN && event->key.mod & SDL_KMOD_ALT)))
    {
        settings_step(SETTING_WINDOW, 1);
        window_use_settings();
    }
}

void window_use_settings(void)
{
    if (sWindow == NULL)
        return;

    SDL_SetRenderVSync(sRenderer, settings_get(SETTING_MOTION));
    SDL_SetWindowFullscreen(sWindow, settings_get(SETTING_WINDOW) == WINDOW_FULLSCREEN);
    make_colours();
    window_choose_view();
}

bool window_open(int width, int height)
{
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    bool isTest = width != 0;

    if (!isTest)
    {
        height = WINDOW_LINES;
        width = settings_get(SETTING_VIEW) == VIEW_AUTO ? WINDOW_WIDTH : WINDOW_LINES / gViewHeight * gViewWidth;
        if (settings_get(SETTING_WINDOW) == WINDOW_FULLSCREEN)
            flags |= SDL_WINDOW_FULLSCREEN;
    }
    if (!SDL_CreateWindowAndRenderer("Superstar Saga", width, height, flags, &sWindow, &sRenderer))
        return false;

    SDL_SetRenderVSync(sRenderer, !isTest && settings_get(SETTING_MOTION));
    make_colours();
    window_choose_view();
    return true;
}

void window_save(const char *path)
{
    SDL_Surface *surface = SDL_RenderReadPixels(sRenderer, NULL);

    if (surface != NULL)
        SDL_SaveBMP(surface, path);
    SDL_DestroySurface(surface);
}
