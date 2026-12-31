# Project Zomboid Survivor Manager

Copy `dist/ZomboidManager.exe` to a Windows 10 or 11 x64 computer and run it. The unsigned executable uses native Windows controls and GDI. No installer, network, game files or developer tools are needed on the player's PC.

## Windows development

Install **Visual Studio Build Tools** with the **Desktop development with C++**
workload, including the MSVC x64/x86 tools and a Windows SDK.

From PowerShell in the project directory:

```powershell
.\build.cmd          # Build the app and run automated tests
.\build.cmd build    # Build only
.\build.cmd test     # Compile and run automated tests only
.\build.cmd run      # Build and launch the app
.\build.cmd help     # List commands
```

The script locates Visual Studio automatically, so a regular PowerShell or
Command Prompt window works. It also works when invoked from another directory.
Build output goes into `dist\`; the application is `dist\ZomboidManager.exe`.
Close the running application before rebuilding it.

A failed compilation or test returns a nonzero exit code. Successful tests print
`Model and JSON checks passed` and `Windows UI checks passed`. The Windows tests
briefly open and automatically close editor dialogs, checking inheritance,
skill overrides, gender selection, and hit detection on both avatars. They use
in-memory data and a unique temporary directory for save tests; they never access your character files. Use the smoke test
below to review appearance and real save/load behavior.

## First Windows smoke test

1. Choose **Edit stats**, rename the initial survivor, choose Female, and set Dexterity to 3. Contest and Dodge should both fill with 3. Change Dexterity's Contest to 4; Dexterity and Dodge should stay at 3. Save: Contest should show +4 and the avatar should use the female silhouette.
2. Click the forearm on the right side of the screen (the survivor's left). Apply **Deep wound** and add a note. The forearm should turn red and Dexterity's Contest should show +2. Hover near +2 to see the base attribute, any positive or negative skill adjustment, and condition modifiers. The bonus area uses the question-mark help cursor. Click **Roll** to see the modifier list and a result formatted as `12 (+4) = 16`, with the final total in bold. Clicking the name or bonus does not roll; only Roll uses the hand cursor.
3. Apply **Blurred vision** under **Whole body**. Dexterity's Contest should now show +1. All active conditions count even when the list is filtered.
4. Close and reopen the app. Check the note and the modifiers. Click each condition under **All regions** and remove it. Dexterity's Contest should return to +4.
5. Create a male survivor and use **Characters** to verify that gender, stats and conditions are independent. Check that both avatars let you select each body region and highlight injuries correctly.
6. In a condition editor, change an attribute and check both related skills update. Override one skill, save, and reopen to verify the override persists. Check +8 and -8 dropdown limits.
7. Resize the main window wider, taller, and diagonally. The interface should redraw as you resize, keep its proportions, and center itself with margins when needed. Text is rendered at the current size. Check that body regions and buttons still respond in their displayed positions and margins do not activate controls.
8. Apply a **Whole body** condition and check the silhouette outline matches its severity. Apply **Beneficial** to a body part: it should turn light blue. Add a harmful condition to the same part: its top half should stay blue and its bottom half should show the most severe harmful condition. Hover over the feet and check the body-part banner appears below them.
9. Click the small arrow on an attribute row to hide or show its linked skills. Other rows should move to fill the space, and their bonus tooltips and Roll buttons should still work. Collapsing affects only the display, not calculations.

## Server rules

The six attributes, twelve skills and initial ailments are examples. Attribute dropdowns range from +8 down to -8. Changing an attribute fills all linked skills with that value. Each skill field is its complete bonus (including inheritance); editing it affects only that skill. This applies to survivors and conditions. Signed modifiers stack, including duplicate ailments. Severity controls highlighting only: Minor, Moderate, Severe, Critical, and Beneficial. Beneficial is light blue; its numeric modifiers are still set manually. Mixed beneficial/harmful body parts use blue on the top half and the worst harmful color below. Whole-body conditions outline the silhouette using the same rule. Update and remove conditions manually as game time passes.

Use **Condition library** to edit shared templates. Removing a template asks whether to also remove every applied instance from every character. Use the Add skill / Remove skill tabs under **+ Skill**; removing a custom skill asks for confirmation and deletes its values everywhere. Select **+ Custom condition** at the bottom of the template menu to create one. Applied conditions are independent copies. Creating a custom condition directly from **Apply condition** creates a one-off entry. Limits are 32 survivors, 100 templates and 100 conditions per survivor, including inactive entries.

Use the toggle switch under **Active** in a condition card to temporarily disable it. New conditions start active. Inactive entries keep their notes and settings but contribute no stat modifiers or model colors. The toggle saves automatically.

Use **+ Skill** on the right side of the skill-table header to add a shared custom skill and choose its attribute. Up to 24 custom skills are supported. New skills inherit that attribute across existing characters, templates, and applied conditions. Custom skills appear directly in the shaded attribute groups in character and condition editors. Edit their fields to override them individually; use the editor scrollbar or mouse wheel to reach additional rows. Scroll the main skill table with the mouse wheel. Collapse arrows hide all skills linked to an attribute.

## Local saves

Changes save automatically in `%LOCALAPPDATA%\ZomboidManager\survivors.json`. The previous save is kept as `survivors.bak`. Close the app before copying or restoring files. To restore, move the current JSON aside and copy the backup to survivors.json. Share only the executable to give someone a fresh installation.

Version 5 UTF-8 JSON is [version, selected profile index, custom skills, removed default skills, templates, profiles]. Each custom skill is [name, base attribute index]. A template is [name, severity 1-6, modifiers]. Severity 6 is limb loss: on an arm or leg segment it also marks all segments farther from the body and deactivates conditions assigned to those segments. Profiles are [name, gender, modifiers, injuries], where gender is 0 for male and 1 for female. Versions 1-4 load automatically. Version 1 defaults to male avatars and preserves original calculated skill totals. An injury is [region index, template snapshot, note, disabled], where disabled is 0 for active and 1 for off. Each modifiers array contains the 19 default stat slots followed by the custom skills in creation order. Skills store complete values, not offsets to attributes. The reader and skill inputs allow -198 to 198 to preserve the full range of old combined bonuses. Attributes are selected from +8 to -8; an older attribute outside that range must be selected again before saving its editor. Region indices follow the Location menu starting at zero. Use the built-in editor where possible. The reader supports this specific array layout and literal UTF-8 characters, with simple escapes for quotes, backslashes, tabs and line breaks.

## Linux development

Run `./build.sh` with Wine development headers and import libraries, winegcc, Clang and LLD installed. This cross-compiles an x64 Windows GUI executable. Run portable model and JSON tests separately.

```sh
cc -std=c11 -Wall tests/model.c -o /tmp/zm-model
/tmp/zm-model
```

The application entry point and UI are in src/main.c. Attribute names, example templates and calculations are in src/model.h. The serializer and Windows file operations are in src/json.h and src/storage.h.
