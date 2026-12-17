# Cheats and save editor

Open the [menu](settings.md#changed-during-play) with F1 or the controller's
guide button and choose **Cheats**. From the first setting, press Up, Right,
then Space or the controller's bottom button to select the tab. Press Down
to reach the switches. Pause with Start first if you need time during a flight.

## Session cheats

| Switch | Effect |
|---|---|
| Unlimited missiles | Keeps your missile supply when you fire. If you're empty, it gives you a set to launch. |
| Rapid fire | Hold the missile button to fire while the game has room for more missiles. The player and enemies share 16 missile slots. |
| Unlimited fuel | Keeps the gauge full. Mission time limits still apply. |
| Infinite health | Prevents damage from gunfire and missiles. |
| Crash protection | Survive collisions with terrain and buildings during flight. |
| Never fail | Keep flying through damage, collisions, altitude restrictions, timeouts and scripted mission failures. Includes unlimited fuel. |
| Infinite money | Keeps campaign credits at 9,999,990 in mission menus. |

**Never fail** keeps you inside the map at its edge. It does not complete
objectives or bring back lost targets. If an objective becomes impossible,
restart the mission. Optional landings still play normally.

Use **Disable all** to turn off every switch. All switches reset when you
quit. Money, purchases and records can still carry over in a campaign save.

## Edit an existing save

1. At the title menu, open **Cheats → Edit card 1**. The editor reads the
   save for the current disc release. If you have no save yet, save a
   campaign in the game first.
2. Choose an occupied slot to change credits, difficulty or aircraft. Each
   slot has its own Normal or Extra lineup. Already acquired aircraft stay
   checked. Ctrl-click a number to type an exact value.
3. **Shared records** and **Unlocks** apply to the whole file. You can
   change the destroyed count, hits suffered and best rank, unlock the
   Extra lineup, music player and model display, or open all 30 missions
   and 24 aircraft in Free Mission.
4. **Save changes…** lists every edited slot and any shared changes.
   **Cancel** keeps the draft. **Discard changes** drops the whole draft.
   Choose **Back up and save** to write all your edits together.
5. Close the menu and use the game's **LOAD** to play an edited slot.

The editor checks the file size, header and checksums. If the file changed
since you opened it, discard your draft and reopen the editor. If the
backup fails, the editor leaves the save alone.

## Restore the previous save

Each confirmed write replaces the previous `.bak` in `card1` with a copy of
the file as it was just before that edit. Keep a separate copy if you want
to go back further.

On desktop, quit the game and open `card1` in the
[settings folder](../README.md). Copy the backup over the matching filename
without the `.bak` suffix. For the US release, copy
`BASLUS-00404ACECMBT2.bak` over `BASLUS-00404ACECMBT2`.
Start the game again and choose **LOAD**.
