/* The port's overlay (overlay.h): the settings' notes and menu, drawn with
   Dear ImGui after the game's frame, before it is shown (PsyCross's
   g_cfg_overlay), from SDL's events as PsyCross reads them
   (g_cfg_eventHook). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <stdio.h>
#include <string.h>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"

#include "PsyX/PsyX_public.h"

#include "extras.h"
#include "input.h"
#include "overlay.h"
#include "settings.h"

/* How long a note is shown, and the last part of it over which it fades,
   in ms. */
#define NOTE_MS 2000
#define NOTE_FADE_MS 400

static int overlay_ready; /* ImGui started */
static int menu_open;
static char note_text[128];
static Uint32 note_until;
static int style_height; /* the window's height the style was scaled for */

/* The setting the menu last had under the cursor or the keys' focus: its
   help is shown below the list. */
static int menu_focus = -1;
static int menu_focus_value = -1;
static int menu_opening; /* its first frame: the window given the focus */

/* The menu's focus on the Extras' level select or model viewer, in place
   of a setting's index. */
enum
{
    FOCUS_LEVEL = -2,
    FOCUS_VIEWER = -3
};

/* The level select's choices: the mission, the level (0 EASY, 1 NORMAL,
   2 HARD) and the aircraft (-1: the one the game's selection starts on). */
static int extras_mission = 1;
static int extras_level = 1;
static int extras_aircraft = -1;

/* The enhancement kinds, in the roadmap's order (docs/roadmap.md). */
static const char *const menu_kinds[] = { "Graphics", "Sound", "Quality of life", "Fixes", "Gameplay", "Extras" };

static void overlay_start(void)
{
    SDL_Window *window = SDL_GL_GetCurrentWindow();
    ImGuiIO *io;

    if (overlay_ready || !window)
        return;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    io = &ImGui::GetIO();
    /* Nothing written beside the program: the settings are alphaville.cfg. */
    io->IniFilename = NULL;
    io->LogFilename = NULL;
    io->Fonts->AddFontDefaultVector();
    ImGui_ImplSDL2_InitForOpenGL(window, SDL_GL_GetCurrentContext());
    ImGui_ImplOpenGL3_Init(NULL);
    overlay_ready = 1;
}

/* The style at the window's size: its text some 1/30 of the window's
   height, and never smaller than ImGui's own. */
static void overlay_scale(void)
{
    int w, h;
    float scale;
    ImGuiStyle *style;

    SDL_GetWindowSize(SDL_GL_GetCurrentWindow(), &w, &h);
    if (h == style_height)
        return;
    style_height = h;
    scale = h / 540.0f;
    if (scale < 1.0f)
        scale = 1.0f;
    style = &ImGui::GetStyle();
    *style = ImGuiStyle();
    ImGui::StyleColorsDark(style);
    style->WindowRounding = 4.0f;
    style->FrameRounding = 3.0f;
    style->ScaleAllSizes(scale);
    style->FontSizeBase = 16.0f;
    style->FontScaleMain = scale;
}

void alphaville_overlay_note(const char *text)
{
    snprintf(note_text, sizeof note_text, "%s", text);
    note_until = SDL_GetTicks() + NOTE_MS;
    printf("alphaville: note: %s\n", text);
}

void alphaville_overlay_menu(int open)
{
    open = open != 0;
    if (open == menu_open)
        return;
    menu_open = open;
    menu_opening = open;
    alphaville_input_block(open);
    /* ImGui sees nothing while the menu is closed: what it had held is let
       go, so that the key that closed it is not held at the next opening. */
    if (overlay_ready && !open)
    {
        ImGui::GetIO().ClearEventsQueue();
        ImGui::GetIO().ClearInputKeys();
        ImGui::GetIO().ClearInputMouse();
    }
    /* PsyCross hides the pointer in its window; the menu takes the mouse
       too. */
    SDL_ShowCursor(open ? SDL_ENABLE : SDL_DISABLE);
    printf("alphaville: menu: %s\n", open ? "opened" : "closed");
}

int alphaville_overlay_menu_open(void)
{
    return menu_open;
}

/* A setting changed by its key: changed, and noted. */
static void overlay_hotkey(const char *key)
{
    const AlphavilleSettingInfo *s = alphaville_settings_find(key);
    const char *value = alphaville_setting_cycle(key);
    char text[128];

    if (!s || !value)
        return;
    snprintf(text, sizeof text, "%s: %s%s", key, value,
             s->when == ALPHAVILLE_SETTING_RESTART ? " (after a restart)" : "");
    alphaville_overlay_note(text);
}

/* PsyCross's event hook: the menu's key opens and closes it, the settings'
   keys change them while it is closed, and while it is open ImGui has the
   keys, the mouse and the text, which go no further. */
static int overlay_event(const void *event)
{
    const SDL_Event *e = (const SDL_Event *)event;

    if (alphaville_input_menu_event(e))
    {
        alphaville_overlay_menu(!menu_open);
        return 1;
    }
    if (!menu_open)
    {
        /* the mouse turns the game's model viewer */
        if (alphaville_extras_event(e))
            return 1;
        if (e->type == SDL_KEYDOWN && !e->key.repeat)
        {
            const char *key = alphaville_input_hotkey(e->key.keysym.scancode);

            if (key)
            {
                overlay_hotkey(key);
                return 1;
            }
        }
        return 0;
    }
    if (overlay_ready)
        ImGui_ImplSDL2_ProcessEvent(e);
    return 1;
}

static void overlay_note_draw(Uint32 now)
{
    const ImGuiViewport *view = ImGui::GetMainViewport();
    int left = (int)(note_until - now);
    float alpha = left < NOTE_FADE_MS ? (float)left / NOTE_FADE_MS : 1.0f;

    ImGui::SetNextWindowPos(ImVec2(view->WorkPos.x + view->WorkSize.x * 0.5f,
                                   view->WorkPos.y + view->WorkSize.y * 0.06f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.7f * alpha);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
    ImGui::Begin("##note", NULL,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextUnformatted(note_text);
    ImGui::End();
    ImGui::PopStyleVar();
}

/* A setting's row: its name, then a button for each of its values, the
   one saved chosen; and what a change waits for. */
static void menu_setting(int i)
{
    const AlphavilleSettingInfo *s = alphaville_settings_info(i);
    const char *saved = alphaville_setting_saved(s);
    int v;

    ImGui::PushID(i);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(s->key);
    for (v = 0; v < ALPHAVILLE_SETTING_VALUES && s->values[v]; v++)
    {
        ImGui::SameLine(v == 0 ? ImGui::GetFontSize() * 7.0f : 0.0f);
        if (ImGui::RadioButton(s->values[v], s->values[v] == saved))
            alphaville_setting_change(s->key, s->values[v]);
        if (ImGui::IsItemFocused() && (menu_focus != i || menu_focus_value != v))
        {
            /* the keys' or the controller's place in the menu, for a test */
            printf("alphaville: menu: at %s %s\n", s->key, s->values[v]);
            menu_focus_value = v;
            menu_focus = i;
        }
        else if (ImGui::IsItemHovered())
            menu_focus = i;
    }
    if (s->when == ALPHAVILLE_SETTING_RESTART)
    {
        ImGui::SameLine();
        ImGui::TextDisabled(alphaville_setting_waits(s) ? "(after a restart: now %s)" : "(after a restart)",
                            alphaville_setting_applied(s));
    }
    ImGui::PopID();
}

/* An Extras' widget under the keys' focus or the pointer: its help shown,
   and its place said for a test. */
static void menu_extras_focus(int focus, const char *what)
{
    static const char *said;

    if (ImGui::IsItemFocused())
    {
        if (said != what)
            printf("alphaville: menu: at extras %s\n", what);
        said = what;
        menu_focus = focus;
    }
    else if (ImGui::IsItemHovered())
        menu_focus = focus;
}

/* The next mission after m, by step (1 or -1), the numbers that are not
   missions passed. */
static int extras_next_mission(int m, int step)
{
    do
    {
        m += step;
        if (m > ALPHAVILLE_EXTRAS_MISSIONS)
            m = 1;
        if (m < 1)
            m = ALPHAVILLE_EXTRAS_MISSIONS;
    } while (!alphaville_extras_mission_name(m));
    return m;
}

static void extras_mission_label(int m, char *text, size_t size)
{
    snprintf(text, size, "%d: %s%s", m, alphaville_extras_mission_name(m),
             alphaville_extras_mission_reached(m) ? "" : " (not reached)");
}

static void extras_aircraft_label(int a, char *text, size_t size)
{
    if (a < 0)
        snprintf(text, size, "the selection's first");
    else
        snprintf(text, size, "%s%s", alphaville_extras_aircraft_name(a),
                 alphaville_extras_aircraft_offered(a) ? "" : " (not offered)");
}

/* The Extras' level select and model viewer, after the Extras' settings. */
static void menu_extras(void)
{
    static const char *const levels[] = { "easy", "normal", "hard" };
    int at_title = alphaville_extras_title();
    float column = ImGui::GetFontSize() * 7.0f;
    char text[160];
    int started = -1;
    int m, a;

    /* the mission */
    ImGui::PushID("extras");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("mission");
    ImGui::SameLine(column);
    if (ImGui::ArrowButton("mission-", ImGuiDir_Left))
        extras_mission = extras_next_mission(extras_mission, -1);
    menu_extras_focus(FOCUS_LEVEL, "mission-");
    ImGui::SameLine();
    if (ImGui::ArrowButton("mission+", ImGuiDir_Right))
        extras_mission = extras_next_mission(extras_mission, 1);
    menu_extras_focus(FOCUS_LEVEL, "mission+");
    ImGui::SameLine();
    extras_mission_label(extras_mission, text, sizeof text);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##mission", text))
    {
        for (m = 1; m <= ALPHAVILLE_EXTRAS_MISSIONS; m++)
        {
            if (!alphaville_extras_mission_name(m))
                continue;
            extras_mission_label(m, text, sizeof text);
            if (ImGui::Selectable(text, m == extras_mission))
                extras_mission = m;
        }
        ImGui::EndCombo();
    }
    menu_extras_focus(FOCUS_LEVEL, "mission");

    /* the level */
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("level");
    for (m = 0; m < 3; m++)
    {
        ImGui::SameLine(m == 0 ? column : 0.0f);
        if (ImGui::RadioButton(levels[m], extras_level == m))
            extras_level = m;
        menu_extras_focus(FOCUS_LEVEL, levels[m]);
    }

    /* the aircraft */
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("aircraft");
    ImGui::SameLine(column);
    if (ImGui::ArrowButton("aircraft-", ImGuiDir_Left))
        extras_aircraft = extras_aircraft <= -1 ? ALPHAVILLE_EXTRAS_AIRCRAFT - 1 : extras_aircraft - 1;
    menu_extras_focus(FOCUS_LEVEL, "aircraft-");
    ImGui::SameLine();
    if (ImGui::ArrowButton("aircraft+", ImGuiDir_Right))
        extras_aircraft = extras_aircraft >= ALPHAVILLE_EXTRAS_AIRCRAFT - 1 ? -1 : extras_aircraft + 1;
    menu_extras_focus(FOCUS_LEVEL, "aircraft+");
    ImGui::SameLine();
    extras_aircraft_label(extras_aircraft, text, sizeof text);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##aircraft", text))
    {
        for (a = -1; a < ALPHAVILLE_EXTRAS_AIRCRAFT; a++)
        {
            extras_aircraft_label(a, text, sizeof text);
            if (ImGui::Selectable(text, a == extras_aircraft))
                extras_aircraft = a;
        }
        ImGui::EndCombo();
    }
    menu_extras_focus(FOCUS_LEVEL, "aircraft");

    /* the starts, from the title's menu */
    ImGui::Dummy(ImVec2(column - ImGui::GetStyle().ItemSpacing.x, 0.0f));
    ImGui::SameLine(column);
    ImGui::BeginDisabled(!at_title);
    if (ImGui::Button("Fly"))
        started = 1;
    menu_extras_focus(FOCUS_LEVEL, "fly");
    ImGui::SameLine();
    if (ImGui::Button("Briefing"))
        started = 0;
    menu_extras_focus(FOCUS_LEVEL, "briefing");
    ImGui::SameLine();
    if (ImGui::Button("Model viewer"))
        started = 2;
    menu_extras_focus(FOCUS_VIEWER, "viewer");
    ImGui::EndDisabled();
    if (!at_title)
    {
        ImGui::SameLine();
        ImGui::TextDisabled("(from the title's menu)");
    }
    ImGui::PopID();

    if (started == 2 && alphaville_extras_viewer())
    {
        alphaville_overlay_note("Model viewer");
        alphaville_overlay_menu(0);
    }
    else if (started >= 0 && alphaville_extras_start(extras_mission, extras_level, extras_aircraft, started))
    {
        snprintf(text, sizeof text, "Mission %d: %s", extras_mission, alphaville_extras_mission_name(extras_mission));
        alphaville_overlay_note(text);
        alphaville_overlay_menu(0);
    }
}

/* The help of the Extras' level select and model viewer. */
static const char *const help_level =
    "level select: any mission at any level, in any aircraft the player can fly, whether the save "
    "has reached it or not. Fly starts the flight at once, Briefing through the mission's briefing "
    "and aircraft selection. A mission the save has reached in an aircraft it offers is played as "
    "FREE MISSION, its records kept; any other leaves the save's progress as it was. From the "
    "title's menu.";
static const char *const help_viewer =
    "model viewer: the game's own MODEL DISPLAY, whether the save has opened it or not: its list of "
    "models, each turned with the d-pad, the look's stick or keys or the mouse dragged, nearer with R1 "
    "or the wheel, the next with X; triangle goes back. From the title's menu.";

static void menu_draw(void)
{
    const ImGuiViewport *view = ImGui::GetMainViewport();
    const AlphavilleSettingInfo *focus;
    bool open = true;
    size_t k;
    int i;

    ImGui::SetNextWindowPos(ImVec2(view->WorkPos.x + view->WorkSize.x * 0.5f,
                                   view->WorkPos.y + view->WorkSize.y * 0.5f),
                            ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(view->WorkSize.x * 0.8f, view->WorkSize.y * 0.85f), ImGuiCond_Appearing);
    if (menu_opening)
        ImGui::SetNextWindowFocus();
    menu_opening = 0;
    ImGui::Begin("Alphaville: settings", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

    ImGui::BeginChild("list", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 4.5f), ImGuiChildFlags_NavFlattened);
    for (k = 0; k < sizeof menu_kinds / sizeof menu_kinds[0]; k++)
    {
        int shown = 0;

        for (i = 0; i < alphaville_settings_count(); i++)
        {
            if (strcmp(alphaville_settings_info(i)->kind, menu_kinds[k]) != 0)
                continue;
            if (!shown++)
                ImGui::SeparatorText(menu_kinds[k]);
            menu_setting(i);
        }
        if (strcmp(menu_kinds[k], "Extras") == 0)
        {
            if (!shown)
                ImGui::SeparatorText(menu_kinds[k]);
            menu_extras();
        }
    }
    ImGui::EndChild();

    /* The help of the setting under the cursor or the keys' focus. */
    ImGui::Separator();
    focus = alphaville_settings_info(menu_focus);
    ImGui::BeginChild("help", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 1.2f));
    if (menu_focus == FOCUS_LEVEL)
        ImGui::TextWrapped("%s", help_level);
    else if (menu_focus == FOCUS_VIEWER)
        ImGui::TextWrapped("%s", help_viewer);
    else if (focus)
        ImGui::TextWrapped("%s: %s", focus->key, focus->help);
    else
        ImGui::TextWrapped("Changes are saved to alphaville.cfg and take effect at once, but for those "
                           "marked after a restart.");
    ImGui::EndChild();
    if (ImGui::Button("Close"))
        open = false;

    /* Escape, or the controller's back button (B on Xbox's), closes it
       where ImGui has nothing of its own to close. */
    if (!ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen(NULL, ImGuiPopupFlags_AnyPopupId) &&
        (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))
        open = false;
    ImGui::End();

    if (!open)
        alphaville_overlay_menu(0);
}

/* PsyCross's overlay: after each frame, before it is shown. */
static void overlay_draw(void)
{
    Uint32 now = SDL_GetTicks();
    int note = note_text[0] && (int)(note_until - now) > 0;
    ImGuiIO *io;

    if (!menu_open && !note)
        return;
    overlay_start();
    if (!overlay_ready)
        return;
    overlay_scale();
    io = &ImGui::GetIO();
    /* The keys and the controller move about the menu; with it closed, the
       overlay takes neither, nor the pointer. */
    if (menu_open)
        io->ConfigFlags = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    else
        io->ConfigFlags = ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();
    if (note)
        overlay_note_draw(now);
    if (menu_open)
        menu_draw();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void alphaville_overlay_init(void)
{
    g_cfg_eventHook = overlay_event;
    g_cfg_overlay = overlay_draw;
}
