/* The Extras' rows of the settings menu (extras.h): the level select and
   the model viewer, drawn with Dear ImGui as a group of the menu's
   (src/platform/overlay.h). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <stdio.h>

#include "imgui.h"

#include "../platform/overlay.h"
#include "extras.h"

/* The level select's choices: the mission, the level (0 EASY, 1 NORMAL,
   2 HARD) and the aircraft (-1: the one the game's selection starts on). */
static int extras_mission = 1;
static int extras_level = 1;
static int extras_aircraft = -1;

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
static void extras_menu(void)
{
    static const char *const levels[] = { "easy", "normal", "hard" };
    static const char *const level_items[] = { "extras easy", "extras normal", "extras hard" };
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
    alphaville_overlay_item("extras mission-", help_level);
    ImGui::SameLine();
    if (ImGui::ArrowButton("mission+", ImGuiDir_Right))
        extras_mission = extras_next_mission(extras_mission, 1);
    alphaville_overlay_item("extras mission+", help_level);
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
    alphaville_overlay_item("extras mission", help_level);

    /* the level */
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("level");
    for (m = 0; m < 3; m++)
    {
        ImGui::SameLine(m == 0 ? column : 0.0f);
        if (ImGui::RadioButton(levels[m], extras_level == m))
            extras_level = m;
        alphaville_overlay_item(level_items[m], help_level);
    }

    /* the aircraft */
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("aircraft");
    ImGui::SameLine(column);
    if (ImGui::ArrowButton("aircraft-", ImGuiDir_Left))
        extras_aircraft = extras_aircraft <= -1 ? ALPHAVILLE_EXTRAS_AIRCRAFT - 1 : extras_aircraft - 1;
    alphaville_overlay_item("extras aircraft-", help_level);
    ImGui::SameLine();
    if (ImGui::ArrowButton("aircraft+", ImGuiDir_Right))
        extras_aircraft = extras_aircraft >= ALPHAVILLE_EXTRAS_AIRCRAFT - 1 ? -1 : extras_aircraft + 1;
    alphaville_overlay_item("extras aircraft+", help_level);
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
    alphaville_overlay_item("extras aircraft", help_level);

    /* the starts, from the title's menu */
    ImGui::Dummy(ImVec2(column - ImGui::GetStyle().ItemSpacing.x, 0.0f));
    ImGui::SameLine(column);
    ImGui::BeginDisabled(!at_title);
    if (ImGui::Button("Fly"))
        started = 1;
    alphaville_overlay_item("extras fly", help_level);
    ImGui::SameLine();
    if (ImGui::Button("Briefing"))
        started = 0;
    alphaville_overlay_item("extras briefing", help_level);
    ImGui::SameLine();
    if (ImGui::Button("Model viewer"))
        started = 2;
    alphaville_overlay_item("extras viewer", help_viewer);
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

void alphaville_extras_menu_register(void)
{
    alphaville_overlay_group("Extras", extras_menu);
    alphaville_overlay_events(alphaville_extras_event);
}
