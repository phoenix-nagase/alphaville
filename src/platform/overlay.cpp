/* The port's overlay (overlay.h): the settings' notes and menu, drawn with
   Dear ImGui after the game's frame, before it is shown (PsyCross's
   g_cfg_overlay), from SDL's events as PsyCross reads them
   (g_cfg_eventHook). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <float.h>
#include <stdio.h>
#include <string.h>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"

#include "PsyX/PsyX_public.h"

#include "input.h"
#include "log.h"
#include "overlay.h"
#include "settings.h"
#include "touch.h"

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
/* The keys' or the controller's place the log last said (menu: at): its
   own, not menu_focus, which the pointer moves too; a row under the pointer
   and another under the keys' focus took menu_focus from each other at
   every frame, and the focused one said its place again each time. */
static int menu_said = -1;
static int menu_said_value = -1;
static const char *menu_said_item; /* a group's item's (alphaville_overlay_item) */
static int menu_opening; /* its first frame: the window given the focus */
/* Opened: the game controller is ImGui's once nothing on it is held
   (alphaville_input_pad_idle), so that what opened the menu (a chord, the
   guide button, a button the game had held) does nothing in it. */
static int menu_pad_wait;

/* The menu's focus on an item of a group's (alphaville_overlay_item), in
   place of a setting's index: its help. */
#define FOCUS_ITEM (-2)
static const char *menu_focus_help;

/* The menu's kinds (alphaville_overlay_kinds). */
static const char *const *menu_kinds;
static int menu_kind_count;

/* The game's groups (alphaville_overlay_group). */
#define MENU_GROUPS 8

static struct
{
    const char *kind;
    void (*draw)(void);
} menu_groups[MENU_GROUPS];
static int menu_group_count;
static const char *tab_name;
static void (*tab_draw)(void);

void alphaville_overlay_tab(const char *name, void (*draw)(void))
{
    tab_name = name;
    tab_draw = draw;
}

/* The game's hook for events while the menu is closed. */
static int (*overlay_hook)(const void *event);

void alphaville_overlay_kinds(const char *const *kinds, int count)
{
    menu_kinds = kinds;
    menu_kind_count = count;
}

void alphaville_overlay_group(const char *kind, void (*draw)(void))
{
    if (menu_group_count < MENU_GROUPS)
    {
        menu_groups[menu_group_count].kind = kind;
        menu_groups[menu_group_count].draw = draw;
        menu_group_count++;
    }
}

void alphaville_overlay_events(int (*hook)(const void *event))
{
    overlay_hook = hook;
}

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

static int pointer_scripted;
static float pointer_x, pointer_y;

void alphaville_overlay_pointer(float x, float y)
{
    pointer_scripted = 1;
    pointer_x = x;
    pointer_y = y;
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
    menu_pad_wait = open;
    /* each opening says where the focus is */
    menu_said = menu_said_value = -1;
    menu_said_item = NULL;
    alphaville_input_block(open);
    alphaville_touch_menu(open);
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
    alphaville_log("menu: %s", open ? "opened" : "closed");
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
        /* the touch controls' fingers, and their button for the menu; the
           mouse's moves SDL makes of the fingers go no further while they
           are shown (the model viewer turns with the mouse) */
        switch (alphaville_touch_event(e))
        {
        case 2:
            alphaville_overlay_menu(1);
            return 1;
        case 1:
            return 1;
        }
        if (alphaville_touch_shown() &&
            ((e->type == SDL_MOUSEMOTION && e->motion.which == SDL_TOUCH_MOUSEID) ||
             ((e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP) && e->button.which == SDL_TOUCH_MOUSEID) ||
             (e->type == SDL_MOUSEWHEEL && e->wheel.which == SDL_TOUCH_MOUSEID)))
            return 1;
        /* the game's own (the mouse turns the model viewer) */
        if (overlay_hook && overlay_hook(e))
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
        if (!i && !v)
            ImGui::SetItemDefaultFocus();
        if (ImGui::IsItemFocused())
        {
            /* the keys' or the controller's place in the menu, for a test,
               said once each time it comes to a value */
            if (menu_said != i || menu_said_value != v)
                printf("alphaville: menu: at %s %s\n", s->key, s->values[v]);
            menu_said = i;
            menu_said_value = v;
            menu_said_item = NULL;
            menu_focus = i;
        }
        else if (ImGui::IsItemHovered())
            menu_focus = i;
    }
    /* a value shown, never chosen: the preset's custom, the settings
       changed from any preset's */
    for (v = 0; v < ALPHAVILLE_SETTING_VALUES && s->values[v] && s->values[v] != saved; v++)
        ;
    if (v == ALPHAVILLE_SETTING_VALUES || !s->values[v])
    {
        ImGui::SameLine();
        ImGui::BeginDisabled();
        ImGui::RadioButton(saved, true);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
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

void alphaville_overlay_item(const char *name, const char *help)
{
    if (ImGui::IsItemFocused())
    {
        /* the keys' or the controller's place in the menu, for a test */
        if (!menu_said_item || strcmp(menu_said_item, name) != 0)
            printf("alphaville: menu: at %s\n", name);
        menu_said_item = name;
        menu_said = menu_said_value = -1;
        menu_focus = FOCUS_ITEM;
        menu_focus_help = help;
    }
    else if (ImGui::IsItemHovered())
    {
        menu_focus = FOCUS_ITEM;
        menu_focus_help = help;
    }
}

/* The menu's kinds: the game's, or with none the settings' kinds in the
   table's order, then the groups'. */
static int menu_kind_list(const char **kinds, int max)
{
    int settings = alphaville_settings_count();
    int n = 0;
    int i, k;

    if (menu_kinds)
    {
        for (i = 0; i < menu_kind_count && n < max; i++)
            kinds[n++] = menu_kinds[i];
        return n;
    }
    for (i = 0; i < settings + menu_group_count; i++)
    {
        const char *kind = i < settings ? alphaville_settings_info(i)->kind : menu_groups[i - settings].kind;

        for (k = 0; k < n && strcmp(kinds[k], kind) != 0; k++)
            ;
        if (k == n && n < max)
            kinds[n++] = kind;
    }
    return n;
}

static void menu_settings(void)
{
    const AlphavilleSettingInfo *focus;
    const char *kinds[32];
    int kind_count = menu_kind_list(kinds, 32);
    int i, k;

    ImGui::BeginChild("list", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 4.5f), ImGuiChildFlags_NavFlattened);
    for (k = 0; k < kind_count; k++)
    {
        int shown = 0;

        for (i = 0; i < alphaville_settings_count(); i++)
        {
            if (strcmp(alphaville_settings_info(i)->kind, kinds[k]) != 0)
                continue;
            if (!shown++)
                ImGui::SeparatorText(kinds[k]);
            menu_setting(i);
        }
        /* the game's groups of the kind, after its settings */
        for (i = 0; i < menu_group_count; i++)
        {
            if (strcmp(menu_groups[i].kind, kinds[k]) != 0)
                continue;
            if (!shown++)
                ImGui::SeparatorText(kinds[k]);
            menu_groups[i].draw();
        }
    }
    ImGui::EndChild();

    /* The help of the setting under the cursor or the keys' focus. */
    ImGui::Separator();
    focus = alphaville_settings_info(menu_focus);
    ImGui::BeginChild("help", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 1.2f));
    if (menu_focus == FOCUS_ITEM && menu_focus_help)
        ImGui::TextWrapped("%s", menu_focus_help);
    else if (focus && focus->help)
        ImGui::TextWrapped("%s: %s", focus->key, focus->help);
    else if (focus)
        ImGui::TextUnformatted(focus->key);
    else
        ImGui::TextWrapped("Changes are saved to alphaville.cfg and take effect at once, but for those "
                           "marked after a restart.");
    ImGui::EndChild();
}

static void menu_draw(void)
{
    const ImGuiViewport *view = ImGui::GetMainViewport();
    bool open = true;

    ImGui::SetNextWindowPos(ImVec2(view->WorkPos.x + view->WorkSize.x * 0.5f,
                                   view->WorkPos.y + view->WorkSize.y * 0.5f),
                            ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(view->WorkSize.x * 0.8f, view->WorkSize.y * 0.85f), ImGuiCond_Appearing);
    if (menu_opening)
        ImGui::SetNextWindowFocus();
    menu_opening = 0;
    ImGui::Begin("Alphaville: settings", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    if (!tab_draw)
        menu_settings();
    else if (ImGui::BeginTabBar("pages"))
    {
        if (ImGui::BeginTabItem("Settings"))
        {
            menu_settings();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tab_name))
        {
            ImGui::BeginChild("tools", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_NavFlattened);
            tab_draw();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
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

/* The touch controls (touch.h): outlines and see-through fills, brighter
   where a finger holds them, the face buttons with the console's symbols
   drawn as lines, the others with their names. */
static void touch_label(ImDrawList *list, const AlphavilleTouchControl *c, ImU32 col)
{
    const float cx = c->x + c->w * 0.5f, cy = c->y + c->h * 0.5f;
    const float s = c->w * 0.24f;           /* a symbol's half size */
    const float t = c->w * 0.05f;           /* its lines' width */
    const char *text = NULL;

    if (strcmp(c->name, "cross") == 0)
    {
        list->AddLine(ImVec2(cx - s, cy - s), ImVec2(cx + s, cy + s), col, t);
        list->AddLine(ImVec2(cx - s, cy + s), ImVec2(cx + s, cy - s), col, t);
    }
    else if (strcmp(c->name, "circle") == 0)
        list->AddCircle(ImVec2(cx, cy), s, col, 0, t);
    else if (strcmp(c->name, "triangle") == 0)
        list->AddTriangle(ImVec2(cx, cy - s * 1.05f), ImVec2(cx + s * 1.1f, cy + s * 0.75f),
                          ImVec2(cx - s * 1.1f, cy + s * 0.75f), col, t);
    else if (strcmp(c->name, "square") == 0)
        list->AddRect(ImVec2(cx - s * 0.85f, cy - s * 0.85f), ImVec2(cx + s * 0.85f, cy + s * 0.85f), col, 0, 0, t);
    else if (strcmp(c->name, "menu") == 0)
    {
        /* three lines */
        for (int i = -1; i <= 1; i++)
            list->AddLine(ImVec2(cx - s * 1.3f, cy + i * s * 0.8f), ImVec2(cx + s * 1.3f, cy + i * s * 0.8f), col,
                          t * 0.8f);
    }
    else if (strcmp(c->name, "l1") == 0)
        text = "L1";
    else if (strcmp(c->name, "l2") == 0)
        text = "L2";
    else if (strcmp(c->name, "r1") == 0)
        text = "R1";
    else if (strcmp(c->name, "r2") == 0)
        text = "R2";
    else if (strcmp(c->name, "select") == 0)
        text = "SELECT";
    else if (strcmp(c->name, "start") == 0)
        text = "START";
    if (text)
    {
        float size = c->h * 0.5f;
        ImVec2 extent = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);

        list->AddText(ImGui::GetFont(), size, ImVec2(cx - extent.x * 0.5f, cy - extent.y * 0.5f), col, text);
    }
}

static void touch_draw(void)
{
    const ImGuiViewport *view = ImGui::GetMainViewport();
    ImDrawList *list = ImGui::GetBackgroundDrawList();
    AlphavilleTouchView touch;
    int n = alphaville_touch_view(&touch, view->Size.x, view->Size.y);
    const float a = touch.opacity;
    const float line = view->Size.y / 360.0f;

    for (int i = 0; i < n; i++)
    {
        const AlphavilleTouchControl *c = &touch.controls[i];
        const int held = touch.held[i];
        const ImU32 fill = IM_COL32(255, 255, 255, (int)(255 * a * (held ? 0.45f : 0.15f)));
        const ImU32 edge = IM_COL32(255, 255, 255, (int)(255 * a * (held ? 1.0f : 0.7f)));
        const ImVec2 lo(view->Pos.x + c->x, view->Pos.y + c->y), hi(lo.x + c->w, lo.y + c->h);
        const ImVec2 mid((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f);

        switch (c->shape)
        {
        case ALPHAVILLE_TOUCH_STICK:
        {
            /* the ring where the finger came down while it is held; the
               knob where it is */
            const float r = touch.stick_radius;
            const ImVec2 at = touch.stick_held ? ImVec2(view->Pos.x + touch.stick_x, view->Pos.y + touch.stick_y) : mid;
            const ImVec2 knob =
                touch.stick_held ? ImVec2(view->Pos.x + touch.knob_x, view->Pos.y + touch.knob_y) : at;

            list->AddCircleFilled(at, r, IM_COL32(255, 255, 255, (int)(255 * a * 0.1f)));
            list->AddCircle(at, r, edge, 0, line);
            list->AddCircleFilled(knob, r * 0.42f, fill);
            list->AddCircle(knob, r * 0.42f, edge, 0, line);
            break;
        }
        case ALPHAVILLE_TOUCH_ROUND:
            list->AddCircleFilled(mid, c->w * 0.5f, fill);
            list->AddCircle(mid, c->w * 0.5f, edge, 0, line);
            touch_label(list, c, edge);
            break;
        default:
            list->AddRectFilled(lo, hi, fill, c->h * 0.5f);
            list->AddRect(lo, hi, edge, c->h * 0.5f, 0, line);
            touch_label(list, c, edge);
            break;
        }
    }
}

/* PsyCross's overlay: after each frame, before it is shown. */
static void overlay_draw(void)
{
    Uint32 now = SDL_GetTicks();
    int note = note_text[0] && (int)(note_until - now) > 0;
    int touch = alphaville_touch_shown();
    ImGuiIO *io;

    if (!menu_open && !note && !touch)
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
    /* The game controller ImGui reads is the game's (input.c), given at
       each frame: the backend's own would be the first connected when it
       started, and would miss one connected while the menu was closed
       (its events go to ImGui only while it is open). None while the menu
       is closed, nor until nothing on it is held. */
    {
        SDL_GameController *pad = (SDL_GameController *)alphaville_input_controller();

        if (menu_open && menu_pad_wait && pad && alphaville_input_pad_idle())
        {
            menu_pad_wait = 0;
            alphaville_log("pad: moves about the menu");
        }
        ImGui_ImplSDL2_SetGamepadMode(ImGui_ImplSDL2_GamepadMode_Manual, &pad,
                                      menu_open && !menu_pad_wait && pad ? 1 : 0);
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    /* a script's pointer after the backend's, which is then the one ImGui
       has */
    if (pointer_scripted)
        ImGui::GetIO().AddMousePosEvent(pointer_x, pointer_y);
    ImGui::NewFrame();
    if (touch)
        touch_draw();
    if (note)
        overlay_note_draw(now);
    if (menu_open)
        menu_draw();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void alphaville_overlay_context(int made)
{
    if (!overlay_ready)
        return;
    /* the renderer's objects, deleted before anything is made in the new
       context (which ignores their names), made again at the next frame */
    if (!made)
        ImGui_ImplOpenGL3_Shutdown();
    else
        ImGui_ImplOpenGL3_Init(NULL);
}

void alphaville_overlay_init(void)
{
    g_cfg_eventHook = overlay_event;
    g_cfg_overlay = overlay_draw;
}
