#include <math.h>
#include <stdlib.h>
#include <windows.h>
#include <dwmapi.h>
#include <dxgi1_5.h>

#include "platform/view.h"
#include "../host/settings.h"
#include "report.h"
#include "window.h"

#define WINDOW_WIDTH  1280 /* with "view = auto" */
#define WINDOW_LINES  720
#define VIEW_LINES    240 /* what "auto" shows at least, and at most */
#define VIEW_LINES_TOP 270
#define COLOURS       0x8000
#define FLASH_PICTURES 12
#define MOTION_NS     15000000 /* a frame of the game has 16.7 ms */

static SDL_Window *sWindow;
static SDL_Renderer *sRenderer;
static SDL_Texture *sPicture; /* as large as the view */
static SDL_Texture *sEnlarged; /* the picture at the next whole multiple of its size */
static int sFlash; /* pictures left */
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
        sColours[i] = to_byte(r) << 16 | to_byte(g) << 8 | to_byte(b);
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

void window_flash(void)
{
    sFlash = FLASH_PICTURES;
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

    SDL_SetRenderDrawColor(sRenderer, 0, 0, 0, 255);
    SDL_RenderClear(sRenderer);
    SDL_RenderTexture(sRenderer, picture, NULL, &rect);
    if (sFlash > 0)
    {
        SDL_SetRenderDrawBlendMode(sRenderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(sRenderer, 255, 255, 255, sFlash-- * 128 / FLASH_PICTURES);
        SDL_RenderFillRect(sRenderer, &rect);
    }
    SDL_RenderPresent(sRenderer);
}

Uint64 window_period(void)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(sWindow));

    return mode != NULL && mode->refresh_rate > 0 ? SDL_NS_PER_SECOND / mode->refresh_rate : 0;
}

bool window_shows_motion(void)
{
    Uint64 period = window_period();

    return settings_get(SETTING_MOTION) && period != 0 && period < MOTION_NS;
}

/* Without it, the picture can be torn when it fills the screen. A change can take a few frames. */
static void use_vsync(void)
{
    int waits = window_shows_motion() || settings_get(SETTING_WINDOW) == WINDOW_FULLSCREEN;
    int vsync;

    if (!SDL_GetRenderVSync(sRenderer, &vsync) || vsync != waits)
        SDL_SetRenderVSync(sRenderer, waits);
}

typedef HRESULT(STDMETHODCALLTYPE *PresentFunc)(IDXGISwapChain1 *, UINT, UINT, const DXGI_PRESENT_PARAMETERS *);

static PresentFunc sPresent;

static HRESULT STDMETHODCALLTYPE present_whole(IDXGISwapChain1 *chain, UINT interval, UINT flags,
                                               const DXGI_PRESENT_PARAMETERS *parameters)
{
    return sPresent(chain, interval, flags & ~DXGI_PRESENT_ALLOW_TEARING, parameters);
}

/* Without vsync, SDL allows torn pictures, also in a window. */
static void forbid_tearing(void)
{
    IDXGISwapChain1 *chain = SDL_GetPointerProperty(SDL_GetRendererProperties(sRenderer),
                                                    SDL_PROP_RENDERER_D3D11_SWAPCHAIN_POINTER, NULL);
    PresentFunc *present;
    DWORD before;

    if (chain == NULL)
        return;
    present = (PresentFunc *)&chain->lpVtbl->Present1;
    if (*present == present_whole || !VirtualProtect(present, sizeof(*present), PAGE_READWRITE, &before))
        return;
    sPresent = *present;
    *present = present_whole;
    VirtualProtect(present, sizeof(*present), before, &before);
}

bool window_next_picture(Uint64 *time, Uint64 *period)
{
    DWM_TIMING_INFO info = {.cbSize = sizeof(info)};
    Uint64 expected = window_period();
    Sint64 frequency = SDL_GetPerformanceFrequency();
    Sint64 now;

    if (FAILED(DwmGetCompositionTimingInfo(NULL, &info)))
        return false;
    now = SDL_GetPerformanceCounter();
    *time = SDL_GetTicksNS() + ((Sint64)info.qpcVBlank - now) * SDL_NS_PER_SECOND / frequency;
    *period = info.qpcRefreshPeriod * SDL_NS_PER_SECOND / frequency;
    return *period > expected - expected / 100 && *period < expected + expected / 100;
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
    if (event->type == SDL_EVENT_WINDOW_DISPLAY_CHANGED || event->type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED)
        use_vsync();
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat &&
        (event->key.scancode == SDL_SCANCODE_F11 ||
         (event->key.scancode == SDL_SCANCODE_RETURN && event->key.mod & SDL_KMOD_ALT)))
    {
        settings_step(SETTING_WINDOW, 1);
        window_use_settings();
    }
}

static void use_cursor(void)
{
    if (settings_get(SETTING_WINDOW) == WINDOW_FULLSCREEN)
        SDL_HideCursor();
    else
        SDL_ShowCursor();
}

void window_use_settings(void)
{
    bool isFull = settings_get(SETTING_WINDOW) == WINDOW_FULLSCREEN;

    if (sWindow == NULL)
        return;

    use_vsync();
    if (((SDL_GetWindowFlags(sWindow) & SDL_WINDOW_FULLSCREEN) != 0) != isFull)
        SDL_SetWindowFullscreen(sWindow, isFull);
    use_cursor();
    make_colours();
    window_choose_view();
}

/* The screens and their modes */
static u32 describe_displays(void)
{
    DISPLAY_DEVICEA device = {.cb = sizeof(device)};
    u32 sum = GetSystemMetrics(SM_CMONITORS);
    u32 i;

    for (i = 0; EnumDisplayDevicesA(NULL, i, &device, 0); i++)
    {
        DEVMODEA mode = {.dmSize = sizeof(mode)};

        if (!(device.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) ||
            !EnumDisplaySettingsA(device.DeviceName, ENUM_CURRENT_SETTINGS, &mode))
            continue;
        sum = sum * 31 + i;
        sum = sum * 31 + mode.dmPosition.x;
        sum = sum * 31 + mode.dmPosition.y;
        sum = sum * 31 + mode.dmPelsWidth;
        sum = sum * 31 + mode.dmPelsHeight;
        sum = sum * 31 + mode.dmDisplayFrequency;
        sum = sum * 31 + mode.dmDisplayOrientation;
    }
    return sum;
}

static WNDPROC sProcedure; /* SDL's */
static u32 sDisplays;

/* SDL looks at all screens again when Windows says that they have changed, which can take several frames, and some
 * programs make it say so all the time. */
static LRESULT CALLBACK handle_message(HWND window, UINT message, WPARAM first, LPARAM second)
{
    Uint64 start = SDL_GetTicksNS();
    LRESULT result;

    if (message == WM_DISPLAYCHANGE)
    {
        u32 displays = describe_displays();

        if (displays == sDisplays)
            return DefWindowProcW(window, message, first, second);
        sDisplays = displays;
    }
    result = CallWindowProcW(sProcedure, window, message, first, second);
    report_message(message, SDL_GetTicksNS() - start);
    return result;
}

static void watch_messages(void)
{
    HWND window = SDL_GetPointerProperty(SDL_GetWindowProperties(sWindow), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);

    sDisplays = describe_displays();
    sProcedure = (WNDPROC)SetWindowLongPtrW(window, GWLP_WNDPROC, (LONG_PTR)handle_message);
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
    if (!SDL_CreateWindowAndRenderer("Beanport", width, height, flags, &sWindow, &sRenderer))
        return false;

    if (!isTest)
    {
        watch_messages();
        forbid_tearing();
        use_vsync();
        use_cursor();
    }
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
