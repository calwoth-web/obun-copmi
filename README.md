# ROB RUN Companion (unofficial)

## Read before enabling the overlay
ROB RUN (Kefir, Steam app 4262460) is a Unity online game using Easy Anti-Cheat.
Kefir has **not approved this app**. Its help page says Crosshair X carries no extra penalty, but that
client changes (visual ones too) are banned, and so are overlays giving unfair advantages:
https://kefirgames.helpshift.com/hc/en/14-rob-run/faq/1408-can-i-use-crosshair-x/
That is not permission for other tools. The overlay is **off by default**. Ask Kefir first; use at your own risk.

## Build (Visual Studio 2022 or later)
1. Install the "Desktop development with C++" workload (includes CMake).
2. File > Open > Folder, choose this folder.
3. Pick an x64 Release configuration, then Build > Build All.

Or in a Developer PowerShell:

    cmake -B build -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release

Output: build\Release\RobRunCompanion.exe

## Use
- Click < > in the menu to change values. Ctrl+Alt+M menu, Ctrl+Alt+X overlay, Ctrl+Alt+P practice.
- Change hotkeys (Ctrl, Alt, Shift, A-Z, 0-9, F1-F24) in companion.ini next to the exe; restart.
- Run the game in borderless/windowed mode; a normal overlay is not shown over exclusive fullscreen.
- `window_title` in the ini must match the game window's title ("ROB RUN" is an unverified assumption).
- Closing the menu exits. There is no background service, autostart, network code or admin requirement.

## Limits
FOV, sensitivity, target tracking and aim assist affect **only the built-in simulation**, not ROB RUN.
Sensitivity and FOV are not calibrated to match the game.

## Test on your PC
- [ ] Builds without errors; tests pass
- [ ] Practice: click captures mouse, Esc and Alt+Tab release it, assist and FOV visibly change
- [ ] All three hotkeys work
- [ ] Menu shows "running" when ROB RUN is started from Steam, and clears on exit
- [ ] Overlay (if you choose to use it) is centred and clicks pass through
