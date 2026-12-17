/* The Cheats tab. Only a confirmed editor write changes a card file.
   Session switches stay out of the settings and presets. */
#include <stdio.h>
#include <string.h>

#include "imgui.h"
#include "cheats.h"
#include "extras.h"
#include "release.h"

AlphavilleCheats alphaville_cheats;

static AlphavilleSaveEdit draft, original;
static int slot;
static bool editing;
static const char *message;
static const char saved[] = "Saved. Use LOAD to play an edited slot. Backup in card1 beside the save.";
static const char *cheat_help;

static void cheat(const char *label, int *value, const char *detail)
{
    bool on = *value != 0;

    if (ImGui::Checkbox(label, &on))
    {
        *value = on;
        printf("alphaville: cheats: %s %s\n", label, on ? "on" : "off");
    }
    if (ImGui::IsItemHovered() || ImGui::IsItemFocused())
        cheat_help = detail;
}

static void number(const char *label, int *value, int maximum, const char *action, int target)
{
    ImGui::PushID(label);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    if (ImGui::GetContentRegionAvail().x >= ImGui::GetFontSize() * 21)
        ImGui::SameLine(ImGui::GetFontSize() * 8);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
    ImGui::SliderInt("##value", value, 0, maximum, "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine();
    if (ImGui::Button(action))
        *value = target;
    ImGui::PopID();
}

/* Already earned items stay earned. An unchecked item may be granted
   and unselected again until the player writes the draft. */
static void grant(const char *label, unsigned int *mask, unsigned int saved, unsigned int bit)
{
    ImGui::BeginDisabled((saved & bit) != 0);
    ImGui::CheckboxFlags(label, mask, bit);
    ImGui::EndDisabled();
}

static void campaign()
{
    char labels[8][64];

    ImGui::SeparatorText("Campaign");
    for (int i = 0; i < 8; i++)
    {
        const AlphavilleCampaign &c = draft.slots[i];

        if (c.occupied)
            snprintf(labels[i], sizeof labels[i], "Slot %d   /   Stage %d   /   %s", i + 1, c.stage + 1,
                     c.extra ? "EXTRA" : "NORMAL");
        else
            snprintf(labels[i], sizeof labels[i], "Slot %d   /   Empty", i + 1);
    }
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##slot", labels[slot]))
    {
        for (int i = 0; i < 8; i++)
        {
            if (ImGui::Selectable(labels[i], i == slot))
                slot = i;
            if (i == slot)
                ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    AlphavilleCampaign &s = draft.slots[slot];
    if (!s.occupied)
    {
        ImGui::TextDisabled("Save a campaign here first.");
        return;
    }

    number("Credits", &s.money, ALPHAVILLE_MAX_MONEY, "Max", ALPHAVILLE_MAX_MONEY);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Difficulty");
    if (ImGui::GetContentRegionAvail().x >= ImGui::GetFontSize() * 17)
        ImGui::SameLine(ImGui::GetFontSize() * 8);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
    ImGui::Combo("##level", &s.level, "Easy\0Normal\0Hard\0");
    if (ImGui::Button("Grant all aircraft"))
        s.owned = 0xffff;
    if (ImGui::GetContentRegionAvail().x >= ImGui::GetFontSize() * 20)
    {
        ImGui::SameLine();
        ImGui::TextDisabled("This slot only");
    }
    int columns = ImGui::GetContentRegionAvail().x >= ImGui::GetFontSize() * 32 ? 4 : 2;
    if (ImGui::BeginTable("aircraft", columns))
    {
        for (int j = 0; j < 16; j++)
        {
            ImGui::TableNextColumn();
            grant(alphaville_extras_aircraft_name(s.aircraft[j]), &s.owned, original.slots[slot].owned, 1u << j);
        }
        ImGui::EndTable();
    }
}

static void records()
{
    ImGui::SeparatorText("Shared records");
    number("Destroyed", &draft.kills, ALPHAVILLE_MAX_RECORD, "Max", ALPHAVILLE_MAX_RECORD);
    number("Hits suffered", &draft.losses, ALPHAVILLE_MAX_RECORD, "Zero", 0);
    number("Best rank", &draft.best_rank, 20, "Max", 20);
    ImGui::TextWrapped("Ctrl-click a value to type it.");
    ImGui::SeparatorText("Unlocks");
    if (ImGui::BeginTable("unlocks", ImGui::GetContentRegionAvail().x < ImGui::GetFontSize() * 20 ? 1 : 2))
    {
        ImGui::TableNextColumn();
        grant("Extra lineup", &draft.unlocks, original.unlocks, 1);
        ImGui::TableNextColumn();
        grant("Music player", &draft.unlocks, original.unlocks, 4);
        ImGui::TableNextColumn();
        grant("Model display", &draft.unlocks, original.unlocks, 8);
        ImGui::EndTable();
    }
    bool missions = draft.all_missions, aircraft = draft.all_aircraft;
    ImGui::BeginDisabled(original.all_missions);
    if (ImGui::Checkbox("All 30 missions", &missions))
        draft.all_missions = missions;
    ImGui::EndDisabled();
    ImGui::BeginDisabled(original.all_aircraft);
    if (ImGui::Checkbox("All 24 aircraft", &aircraft))
        draft.all_aircraft = aircraft;
    ImGui::EndDisabled();
    ImGui::TextWrapped("Missions unlock Free Mission. Aircraft unlock the Extra lineup and make every plane available in Free Mission.");
}

static void editor()
{
    bool changed = memcmp(&original, &draft, sizeof draft) != 0;
    if (changed && message == saved)
        message = NULL;

    ImGui::SeparatorText("Save editor");
    ImGui::BeginDisabled(!changed);
    if (ImGui::Button("Save changes..."))
        ImGui::OpenPopup("Write to card 1?");
    ImGui::EndDisabled();
    if (ImGui::GetContentRegionAvail().x >= ImGui::GetFontSize() * 21)
        ImGui::SameLine();
    if (ImGui::Button(changed ? "Discard changes" : "Back"))
    {
        editing = false;
        message = NULL;
        return;
    }
    if (ImGui::GetContentRegionAvail().x >= ImGui::GetFontSize() * 30)
        ImGui::SameLine();
    ImGui::TextDisabled("%s / Card 1", alphaville_release->name);
    if (ImGui::BeginPopupModal("Write to card 1?", NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        float width = ImGui::GetMainViewport()->WorkSize.x * 0.85f;
        ImGui::PushTextWrapPos(width < ImGui::GetFontSize() * 24 ? width : ImGui::GetFontSize() * 24);
        ImGui::TextWrapped("Save all edits to the %s file? The previous file will replace its .bak backup.",
                           alphaville_release->name);
        for (int i = 0; i < 8; i++)
            if (memcmp(&original.slots[i], &draft.slots[i], sizeof draft.slots[i]))
                ImGui::Text("Campaign slot %d", i + 1);
        if (draft.kills != original.kills || draft.losses != original.losses ||
            draft.best_rank != original.best_rank || draft.unlocks != original.unlocks ||
            draft.all_aircraft != original.all_aircraft || draft.all_missions != original.all_missions)
            ImGui::TextUnformatted("Shared records or unlocks");
        ImGui::PopTextWrapPos();
        if (ImGui::Button("Cancel"))
            ImGui::CloseCurrentPopup();
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button("Back up and save"))
        {
            message = alphaville_save_edit(&draft, 1);
            if (!message)
            {
                original = draft;
                message = saved;
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (message)
        ImGui::TextWrapped("%s", message);
    campaign();
    records();
}

void alphaville_cheats_menu(void)
{
    bool title = alphaville_extras_title() != 0;

    if (editing && title)
    {
        editor();
        return;
    }
    editing = false;
    ImGui::SeparatorText("Session cheats");
    ImGui::TextWrapped("Switches reset on exit. Campaign money and records can carry over when you save.");
    cheat_help = NULL;
    cheat("Unlimited missiles", &alphaville_cheats.missiles, "Keep your missile supply when firing.");
    cheat("Rapid fire", &alphaville_cheats.rapid, "Hold the missile button to keep firing while slots are free.");
    cheat("Unlimited fuel", &alphaville_cheats.fuel, "Stops fuel use. Mission timers still run.");
    cheat("Infinite health", &alphaville_cheats.health, "Ignore gun and missile damage. Crashes are separate.");
    cheat("Crash protection", &alphaville_cheats.ground, "Survive terrain and building collisions during flight.");
    cheat("Never fail", &alphaville_cheats.never_fail, "Keep flying through damage, crashes, altitude limits, timeouts and failed objectives. Landings are separate.");
    cheat("Infinite money", &alphaville_cheats.money, "Keep campaign credits at 9,999,990 in mission menus.");
    if (ImGui::Button("Disable all"))
        alphaville_cheats = {};
    ImGui::TextWrapped("%s", cheat_help ? cheat_help : "Pause the game first to change cheats during a flight.");
    ImGui::SeparatorText("Save editor");
    ImGui::BeginDisabled(!title);
    if (ImGui::Button("Edit card 1"))
    {
        message = alphaville_save_edit(&draft, 0);
        if (!message)
        {
            original = draft;
            slot = draft.last_slot;
            editing = true;
        }
    }
    ImGui::EndDisabled();
    if (!title)
        ImGui::TextWrapped("Return to the title screen to edit an existing save.");
    else if (message)
        ImGui::TextWrapped("%s", message);
    else
        ImGui::TextWrapped("Edit campaign slots, aircraft, records and unlocks for %s. A backup is made before writing.",
                           alphaville_release->name);
}
