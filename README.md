# Project Zomboid Survivor Manager

Copy `dist/ZomboidManager.exe` to a Windows 10 or 11 x64 computer and run it. The unsigned executable uses native Windows controls and GDI. No installer, network, game files or developer tools are needed on the player's PC.

## First Windows smoke test

1. Choose **Edit stats**, rename the initial survivor, set Dexterity to 3 and Firearms to 1. The Firearms row should show +4.
2. Click the forearm on the right side of the screen (the survivor's left). Apply **Deep wound** and add a note. The forearm should turn red and Firearms should show +2. Click the row to roll a D20 and see the calculation.
3. Apply **Blurred vision** under **Whole body**. Firearms should now show +1. All active conditions count even when the list is filtered.
4. Close and reopen the app. Check the note and the modifiers. Click each condition under **All regions** and remove it. Firearms should return to +4.
5. Create a second survivor and use **Switch** to verify that their stats and conditions are independent.

## Server rules

The six attributes, twelve skills and initial ailments are examples. Attribute modifiers affect both skills on their row. Skill bonuses affect only that skill. Signed modifiers stack, including duplicate ailments. Severity controls highlighting only. Update and remove conditions manually as game time passes.

Use **Condition library** to edit the shared templates. Select **+ Custom condition** at the bottom of the template menu to create one. Applied conditions are independent copies. Creating a custom condition directly from **Apply condition** creates a one-off entry. Limits are 32 survivors, 100 templates and 100 active conditions per survivor.

## Local saves

Changes save automatically in `%LOCALAPPDATA%\ZomboidManager\survivors.json`. The previous save is kept as `survivors.bak`. Close the app before copying or restoring files. To restore, move the current JSON aside and copy the backup to survivors.json. Share only the executable to give someone a fresh installation.

The UTF-8 JSON layout is [version, selected profile index, templates, profiles]. A template is [name, severity 1–4, modifiers]. A profile is [name, modifiers, injuries]. An injury is [region index, template snapshot, note]. Each modifiers array has 18 integers from -99 to 99 in the order shown in the skill panel. Region indices follow the Location menu starting at zero. Use the built-in editor where possible. The reader supports this specific array layout and literal UTF-8 characters, with simple escapes for quotes, backslashes, tabs and line breaks.

## Linux development

Run `./build.sh` with Wine development headers and import libraries, winegcc, Clang and LLD installed. This cross-compiles an x64 Windows GUI executable. Run portable model and JSON tests separately.

```sh
cc -std=c11 -Wall tests/model.c -o /tmp/zm-model
/tmp/zm-model
```

The application entry point and UI are in src/main.c. Attribute names, example templates and calculations are in src/model.h. The serializer and Windows file operations are in src/json.h and src/storage.h.
