/* The TV picture. The graphics chip makes the pixels wider; lines are never blended. */

#include <gccore.h>
#include <malloc.h>
#include <string.h>

#include "platform/system.h"
#include "platform/view.h"
#include "../host/settings.h"
#include "screen.h"
#include "timer.h"

#define LINES     240 /* of every mode, once or twice */
#define FIFO_SIZE 0x40000
#define LATE_MAX  4 /* pictures */
#define BLOCK     4 /* the chip keeps textures in blocks of 4x4 pixels */

/* By the console's own TV format and enum TvMode */
static GXRModeObj *const sModes[][TV_MODES] = {
    [VI_NTSC] = {NULL, &TVNtsc240Ds, &TVNtsc480Int, &TVNtsc480Prog},
    [VI_PAL] = {NULL, &TVPal264Ds, &TVPal528Int, &TVEurgb60Hz480Prog},
    [VI_MPAL] = {NULL, &TVMpal240Ds, &TVMpal480Int, &TVMpal480Prog},
    [VI_EURGB60] = {NULL, &TVEurgb60Hz240Ds, &TVEurgb60Hz480Int, &TVEurgb60Hz480Prog},
};

static u32 *sFramebuffers[2];
static u32 sShown;
static GXRModeObj *sMode;
static volatile u32 sPictures; /* that the TV has shown */
static u16 sTexture[VIEW_WIDTH_MAX * (VIEW_HEIGHT_MAX + BLOCK)] ATTRIBUTE_ALIGN(32);

bool screen_is_wide(void)
{
    return CONF_GetAspectRatio() == CONF_ASPECT_16_9;
}

bool screen_can_show(enum TvMode mode)
{
    return mode != TV_480P || VIDEO_HaveComponentCable();
}

static GXRModeObj *choose_mode(void)
{
    u32 format = VIDEO_GetCurrentTvMode();
    enum TvMode mode = settings_get(SETTING_TV);

    if (format >= sizeof(sModes) / sizeof(sModes[0]) || sModes[format][TV_240P] == NULL)
        format = VI_NTSC;
    if (format == VI_PAL && CONF_GetEuRGB60() > 0)
        format = VI_EURGB60;
    if (mode == TV_AUTO)
    {
        if (VIDEO_HaveComponentCable() && CONF_GetProgressiveScan() > 0)
            mode = TV_480P;
        else
            mode = screen_is_wide() ? TV_480I : TV_240P;
    }
    if (!screen_can_show(mode))
        mode = TV_480I;
    return sModes[format][mode];
}

static void set_mode(GXRModeObj *mode)
{
    if (mode == sMode)
        return;

    sMode = mode;
    VIDEO_SetBlack(true);
    VIDEO_Configure(mode);
    VIDEO_ClearFrameBuffer(mode, sFramebuffers[0], COLOR_BLACK);
    VIDEO_ClearFrameBuffer(mode, sFramebuffers[1], COLOR_BLACK);
    VIDEO_SetNextFramebuffer(sFramebuffers[sShown]);
    VIDEO_SetBlack(false);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (mode->viTVMode & VI_NON_INTERLACE)
        VIDEO_WaitVSync();
}

static void set_up_chip(void)
{
    static const GXColor black = {0, 0, 0, 255};
    void *fifo = memalign(32, FIFO_SIZE);
    Mtx place;

    memset(fifo, 0, FIFO_SIZE);
    GX_Init(fifo, FIFO_SIZE);
    GX_SetCopyClear(black, GX_MAX_Z24);
    GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    GX_SetCopyFilter(GX_FALSE, NULL, GX_FALSE, NULL);
    GX_SetDispCopyGamma(GX_GM_1_0);
    GX_SetCullMode(GX_CULL_NONE);
    GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GX_SetNumChans(0);
    GX_SetNumTexGens(1);
    GX_SetNumTevStages(1);
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLORNULL);
    GX_SetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    guMtxIdentity(place);
    GX_LoadPosMtxImm(place, GX_PNMTX0);
}

static void count_picture(u32 unused)
{
    sPictures++;
}

void screen_open(void)
{
    u32 i;

    VIDEO_Init();
    VIDEO_SetPostRetraceCallback(count_picture);
    for (i = 0; i < 2; i++)
        sFramebuffers[i] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(&TVPal576IntDfScale));
    set_mode(VIDEO_GetPreferredMode(NULL));
    set_up_chip();
}

void screen_use_settings(void)
{
    u32 width;
    u32 height;

    settings_size(SETTING_VIEW, &width, &height);
    if (settings_get(SETTING_VIEW) == VIEW_AUTO || height > LINES)
    {
        width = screen_is_wide() ? 427 : 320;
        height = LINES;
    }
    view_set_size(width, height);
    set_mode(choose_mode());
}

GXRModeObj *screen_mode(void)
{
    return sMode;
}

u32 *screen_framebuffer(void)
{
    return sFramebuffers[sShown];
}

static u32 texture_height(u32 height)
{
    return ((height + BLOCK - 1) & ~(BLOCK - 1)) + BLOCK;
}

/* Digits of 3x5 pixels, a row in each octal digit */
static void draw_times(const char *text, u32 stride)
{
    static const u16 digits[] = {075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717};
    u32 left = gViewWidth / 10;
    u32 top = gViewHeight / 10;
    u32 x;
    u32 y;

    for (; *text != 0; text++, left += 8)
        for (y = 0; y < 14; y++)
            for (x = 0; x < 8; x++)
            {
                u32 shape = *text == '.' ? 2 : *text == ' ' ? 0 : digits[*text - '0'];
                bool isLit = x < 6 && y >= 2 && y < 12 && shape >> ((11 - y) / 2 * 3 + 2 - x / 2) & 1;
                u32 atX = left + x;
                u32 atY = top + y;

                sTexture[(atY & ~3) * stride + (atX & ~3) * 4 + (atY & 3) * 4 + (atX & 3)] = isLit ? 0xFFFF : 0x8000;
            }
}

/* The row of blocks below the picture is never seen, but differs in each frame: Dolphin compares only samples
 * of a texture and would miss small changes. */
static void fill_texture(const u16 *pixels, u32 width, u32 height)
{
    u32 stride = (width + 3) & ~3;
    u32 *to = (u32 *)sTexture;
    u32 x;
    u32 y;
    u32 i;
    static u32 count;

    for (y = 0; y < height; y += 4)
        for (x = 0; x < stride; x += 4)
            for (i = 0; i < 4; i++)
            {
                const u16 *from = pixels + (y + i < height ? y + i : height - 1) * width + x;
                u32 a = from[0] << 16 | from[x + 1 < width ? 1 : 0];
                u32 b = x + 3 < width ? from[2] << 16 | from[3] : from[x + 2 < width ? 2 : 0] * 0x10001u;

                *to++ = (a & 0x001F001F) << 10 | (a & 0x03E003E0) | (a >> 10 & 0x001F001F) | 0x80008000;
                *to++ = (b & 0x001F001F) << 10 | (b & 0x03E003E0) | (b >> 10 & 0x001F001F) | 0x80008000;
            }
    if (settings_get(SETTING_TIMER))
        draw_times(timer_text(), stride);
    count++;
    for (i = 0; i < stride * BLOCK / 2; i++)
        *to++ = count;
    DCFlushRange(sTexture, stride * texture_height(height) * sizeof(u16));
}

static void draw(u32 width, u32 height)
{
    u32 stride = (width + 3) & ~3;
    f32 pixelWidth = (f32)sMode->fbWidth / (screen_is_wide() ? 427 : 320);
    u32 lineHeight = sMode->efbHeight / LINES;
    f32 left;
    f32 right;
    f32 top = (sMode->efbHeight - height * lineHeight) / 2;
    GXTexObj texture;
    Mtx44 projection;
    u32 i;

    if (width * pixelWidth > sMode->fbWidth)
        pixelWidth = (f32)sMode->fbWidth / width;
    left = (sMode->fbWidth - width * pixelWidth) / 2;
    right = left + width * pixelWidth;

    GX_SetViewport(0, 0, sMode->fbWidth, sMode->efbHeight, 0, 1);
    GX_SetScissor(0, 0, sMode->fbWidth, sMode->efbHeight);
    GX_SetDispCopySrc(0, 0, sMode->fbWidth, sMode->efbHeight);
    GX_SetDispCopyDst(sMode->fbWidth, sMode->xfbHeight);
    GX_SetDispCopyYScale(GX_GetYScaleFactor(sMode->efbHeight, sMode->xfbHeight));
    guOrtho(projection, 0, sMode->efbHeight, 0, sMode->fbWidth, 0, 1);
    GX_LoadProjectionMtx(projection, GX_ORTHOGRAPHIC);

    GX_InitTexObj(&texture, sTexture, stride, texture_height(height), GX_TF_RGB5A3, GX_CLAMP, GX_CLAMP, GX_FALSE);
    if (pixelWidth == (u32)pixelWidth)
        GX_InitTexObjFilterMode(&texture, GX_NEAR, GX_NEAR);
    GX_InvalidateTexAll();
    GX_LoadTexObj(&texture, GX_TEXMAP0);

    GX_Begin(GX_QUADS, GX_VTXFMT0, height * 4);
    for (i = 0; i < height; i++)
    {
        f32 row = (i + 0.5f) / texture_height(height);
        f32 end = (f32)width / stride;

        GX_Position2f32(left, top + i * lineHeight);
        GX_TexCoord2f32(0, row);
        GX_Position2f32(right, top + i * lineHeight);
        GX_TexCoord2f32(end, row);
        GX_Position2f32(right, top + (i + 1) * lineHeight);
        GX_TexCoord2f32(end, row);
        GX_Position2f32(left, top + (i + 1) * lineHeight);
        GX_TexCoord2f32(0, row);
    }
    GX_End();
}

void screen_show(const u16 *pixels)
{
    static u32 count;
    static u32 due; /* the TV's picture that this frame belongs to */
    static bool isLate;
    bool isLeftOut = gLeavesOutPicture;

    /* 60 frames of the game in 50 pictures */
    if (screen_rate() == 60 || ++count % 6 != 0)
        due++;

    /* What is far behind, after loading, isn't caught up on. */
    if (sPictures - due > LATE_MAX && due - sPictures > LATE_MAX)
        due = sPictures;

    gLeavesOutPicture = false;
    if (isLeftOut)
    {
        timer_stop(false, isLate);
        timer_start();
        return;
    }

    timer_drawn();
    fill_texture(pixels, gViewWidth, gViewHeight);
    draw(gViewWidth, gViewHeight);
    sShown ^= 1;
    GX_CopyDisp(sFramebuffers[sShown], GX_TRUE);
    GX_DrawDone();
    timer_stop(true, false);
    VIDEO_SetNextFramebuffer(sFramebuffers[sShown]);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    timer_start();
    isLate = sPictures - due - 1 < LATE_MAX;
    gLeavesOutPicture = isLate || (screen_rate() == 50 && count % 6 == 5);
}

u32 screen_rate(void)
{
    return sMode->viTVMode >> 2 == VI_PAL ? 50 : 60;
}
