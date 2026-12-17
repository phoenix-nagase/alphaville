/* --frame-report SECONDS, in every build (frame_report.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "PsyX/PsyX_public.h"

#include "../platform/log.h"
#include "../platform/settings.h"

#include "frame_report.h"
#include "view.h"

/* the most frames a report holds: a second of 1,000 frames for each of its
   seconds, up to a minute */
#define REPORT_MOST 60000

static double report_every; /* seconds; 0 off */
static double *report_wall, *report_cpu, *report_gpu, *report_draws, *report_vertices;
static int report_wall_n, report_cpu_n, report_gpu_n, report_counts_n;

/* a frame's parts on the main thread, in milliseconds (PsyX_FrameCost and
   the game's drawing), named as in the line */
enum
{
    PART_GAME, PART_PARSE, PART_FAR, PART_UPLOAD, PART_DRAW, PART_VRAM, PART_READBACK, PART_SWAP, PARTS
};
static const char *const part_names[PARTS] = { "game", "parse", "far", "upload", "draw", "vram", "readback", "swap" };
static double *report_parts[PARTS];

/* the game's drawing in the frame being drawn, and in the last shown */
static double game_ms, game_from, game_last;
static unsigned int report_far, report_menus;
static Uint64 report_start, report_before;
static double report_cpu_before;

/* the preset, and the settings that change what a frame costs, as
   alphaville.cfg names them: their values in effect */
static const char *const report_settings[] = {
    "preset", "resolution", "upscale", "drawdistance", "mipmapping", "msaa", "vertices", "bilinear", "pixellighting", "depthbuffer",
    "framerate", "widescreen",
    "trace",
};

int alphaville_frame_report_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++)
    {
        char *end;

        if (strcmp(argv[i], "--frame-report") != 0)
            continue;
        report_every = i + 1 < argc ? strtod(argv[i + 1], &end) : 0;
        if (i + 1 >= argc || *end || report_every < 1 || report_every > 60)
        {
            alphaville_error("--frame-report takes the seconds each line of the report covers, 1 to 60");
            return 0;
        }
        report_wall = (double *)malloc(REPORT_MOST * sizeof(double));
        report_cpu = (double *)malloc(REPORT_MOST * sizeof(double));
        report_gpu = (double *)malloc(REPORT_MOST * sizeof(double));
        report_draws = (double *)malloc(REPORT_MOST * sizeof(double));
        report_vertices = (double *)malloc(REPORT_MOST * sizeof(double));
        if (!report_wall || !report_cpu || !report_gpu || !report_draws || !report_vertices)
        {
            report_every = 0;
            return 0;
        }
        {
            int k;

            for (k = 0; k < PARTS; k++)
                if (!(report_parts[k] = (double *)malloc(REPORT_MOST * sizeof(double))))
                {
                    report_every = 0;
                    return 0;
                }
        }
    }
    return 1;
}

int alphaville_frame_report_on(void)
{
    return report_every > 0;
}

static int report_compare(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;

    return x < y ? -1 : x > y;
}

/* " NAME median M 90% P" of n values, sorted here, in milliseconds or a count */
static int report_values(char *out, size_t size, const char *name, double *t, int n, const char *format)
{
    char median[32], high[32];

    if (!n)
        return snprintf(out, size, " %s none;", name);
    qsort(t, (size_t)n, sizeof *t, report_compare);
    snprintf(median, sizeof median, format, t[n / 2]);
    snprintf(high, sizeof high, format, t[n * 9 / 10]);
    return snprintf(out, size, " %s median %s 90%% %s;", name, median, high);
}

static void report_line(double seconds)
{
    char line[2048];
    size_t at = 0;
    int w = 0, h = 0;
    unsigned int i;
    SDL_Window *window = SDL_GL_GetCurrentWindow();

    int tw = 0, th = 0;

    if (window)
        SDL_GL_GetDrawableSize(window, &w, &h);
    /* the window's pixels, and the screen's render target's (the setting
       resolution) */
    PsyX_GetScreenTargetSize(&tw, &th);
    at += (size_t)snprintf(line + at, sizeof line - at, "frame report: %dx%d drawn at %dx%d,", w, h, tw, th);
    for (i = 0; i < sizeof report_settings / sizeof report_settings[0] && at < sizeof line; i++)
    {
        const AlphavilleSettingInfo *s = alphaville_settings_find(report_settings[i]);
        const char *value = s ? alphaville_setting_applied(s) : NULL;

        at += (size_t)snprintf(line + at, sizeof line - at, " %s=%s", report_settings[i], value ? value : "?");
    }
    if (at < sizeof line)
        at += (size_t)snprintf(line + at, sizeof line - at, "; %d frames in %.1f s, %.1f a second, %u in the menus;",
                               report_wall_n, seconds, report_wall_n / seconds, report_menus);
    if (at < sizeof line)
        at += (size_t)report_values(line + at, sizeof line - at, "frame", report_wall, report_wall_n, "%.2f");
    if (at < sizeof line)
        at += (size_t)report_values(line + at, sizeof line - at, "cpu", report_cpu, report_cpu_n, "%.2f");
    if (at < sizeof line)
        at += (size_t)report_values(line + at, sizeof line - at, "gpu", report_gpu, report_gpu_n, "%.2f");
    for (i = 0; i < PARTS && at < sizeof line; i++)
        at += (size_t)report_values(line + at, sizeof line - at, part_names[i], report_parts[i], report_counts_n,
                                    "%.2f");
    if (at < sizeof line)
        at += (size_t)report_values(line + at, sizeof line - at, "draws", report_draws, report_counts_n, "%.0f");
    if (at < sizeof line)
        at += (size_t)report_values(line + at, sizeof line - at, "vertices", report_vertices, report_counts_n, "%.0f");
    if (at < sizeof line)
        snprintf(line + at, sizeof line - at, " farcopies %u", report_far);
    alphaville_error("%s", line);
}

void alphaville_frame_cost_game(int begin)
{
    double now = (double)SDL_GetPerformanceCounter() * 1000 / SDL_GetPerformanceFrequency();

    if (begin)
        game_from = now;
    else if (game_from > 0)
    {
        game_ms += now - game_from;
        game_from = 0;
    }
}

double alphaville_frame_cost_game_last(void)
{
    return game_last;
}

void alphaville_frame_report_frame(void)
{
    Uint64 now;
    double cpu_now, gpu, seconds;
    PsyX_FrameCost cost;

    game_last = game_ms;
    game_ms = 0;
    if (report_every <= 0)
        return;
    now = SDL_GetPerformanceCounter();
    cpu_now = PsyX_ThreadSeconds();
    if (!report_start)
    {
        PsyX_FrameTimes_Enable(1);
        report_start = report_before = now;
        report_cpu_before = cpu_now;
        return;
    }
    PsyX_FrameCost_Last(&cost);
    if (report_wall_n < REPORT_MOST)
    {
        report_wall[report_wall_n++] = (double)(now - report_before) * 1000 / SDL_GetPerformanceFrequency();
        report_cpu[report_cpu_n++] = (cpu_now - report_cpu_before) * 1000;
        report_parts[PART_GAME][report_counts_n] = game_last;
        report_parts[PART_PARSE][report_counts_n] = cost.parseMs;
        report_parts[PART_FAR][report_counts_n] = cost.farMs;
        report_parts[PART_UPLOAD][report_counts_n] = cost.uploadMs;
        report_parts[PART_DRAW][report_counts_n] = cost.drawMs;
        report_parts[PART_VRAM][report_counts_n] = cost.vramMs;
        report_parts[PART_READBACK][report_counts_n] = cost.readbackMs;
        report_parts[PART_SWAP][report_counts_n] = cost.swapMs;
        report_draws[report_counts_n] = cost.draws;
        report_vertices[report_counts_n++] = cost.vertices;
    }
    report_far += cost.farCopies;
    report_menus += alphaville_view_in_menus() != 0;
    /* the GPU's times come a few frames late */
    while (PsyX_FrameTimes_Gpu(&gpu))
    {
        if (report_gpu_n < REPORT_MOST)
            report_gpu[report_gpu_n++] = gpu;
    }
    report_before = now;
    report_cpu_before = cpu_now;

    seconds = (double)(now - report_start) / SDL_GetPerformanceFrequency();
    if (seconds < report_every)
        return;
    report_line(seconds);
    report_start = now;
    report_wall_n = report_cpu_n = report_gpu_n = report_counts_n = 0;
    report_far = report_menus = 0;
}
