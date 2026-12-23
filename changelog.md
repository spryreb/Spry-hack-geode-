# v1.7.1
- Close buttons (the green X) work again and still play the exit effect
- Record asks for a name first: the bar is filled with the level name, you can edit it and press Enter
- Settings window fits the screen- Layout Mode checkbox in GD's level options window (under Low Detail Mode / Enable CBS) - shows while "Enable Layout Button" is on in the Levels tab
- Layout Mode: default background, no decoration objects (no-hitbox objects), no effect triggers (colour, pulse, alpha, shake, bg effects, camera effects), hidden objects are shown
- All buttons red, safer clicking

# v1.7.0
- Menus: random enter and exit effects (buttons fly, spin, drop, burst, implode and sometimes explode), can be switched off in Settings
- Bot: can't be killed while it plays (no spikes, no walls) and is put back on the recorded line at every physics step (the line is now saved every 2 steps, in its own file)
- Settings: Custom Click Sounds (a first-click sound and a release sound, any .ogg / .mp3 / .wav / .m4a / .mp4)
- Settings: Performance Boost (more FPS, lighter particles) with an FPS gear
- Levels: Frame Extrapolation

# v1.6.0
- New Levels tab with 17 level hacks: All Platformer Modes, Anti Level Kick, Auto Disable Shake, Auto Kill At % (gear = percent), Auto Low Detail, Auto Pick Up Coins, Auto Song Download, Auto Clicker (gear = clicks per second), Cheat Indicator, Duel Clicks, Force Platformer, Instant Complete, Jump Hack, Enable Layout Button, Pause During Complete, Practice Fix, Respawn Lag Fix
- Layout button in the pause menu: LDM box + Layout Mode box (decoration hidden, saws stop, orbs don't pulse)

# v1.5.0
- Player Cosmetics: new "Second Duel Icon" menu (cube, ball, ship, ufo, spider, swing, wave) for player 2 in duels - same PNG picker, remove, crop, drag, hitbox and background colour as the normal icons
- Cosmetics editor: drag the image to move it, hitboxes are outlines only, background colour can be any colour
- Cosmetics: the PNG spins while a dash orb is held
- New Creator tab: Verify Hack, No Zoom Limit, Smooth Editor Trail
- Hacks: Auto Safe Mode (shows "Auto Safe Mode is on" + the hack names when you enter a level, and turns the hacks off when you complete a level)

# v1.4.0
- Bot: a bar with all your replays - every recording is saved, pick one to play, delete the ones you don't want
- Bot: the line you drew while recording is saved and drawn in the level while the bot plays (orange dots = clicks), and shown as a small picture in the Bot tab
- Hacks: Unlock All Icons

# v1.3.0
- Player Cosmetics: the picked PNG is shown in a preview card (category name above the image)
- Player Cosmetics: pencil button opens an editor - scale, crop (left / right / top / bottom), and layer (Default, L1-L4), with the hitbox shown
- Fixed: ship / ufo / robot / swing / spider PNG now flips when gravity flips (upside down)
- All text in the mod now floats up and down
- Menu background blur fixed (it was coming out black)
- New Settings button: menu transparency bar, Keystrokes on/off, and drag-to-place P1 / P2 key squares
- Keystrokes: two outlined squares (P1, P2); glow white with a black outline when that player clicks
- Bot: clicks land on the exact physics tick they were recorded on (more accurate replays)
- Bot: your real clicks are ignored while a replay is running, until the level ends

# v1.2.1
- S button is smaller and its touch area is now a real circle
- Spry menu has a new entry animation (panel flips in, title fades, buttons pop / slide in)
- Player Cosmetics: a custom PNG now only changes its own gamemode, the other gamemodes are no longer left invisible
- Player Cosmetics: added Spider
- Frame counter HUD restyled: 1 at the top down to 9-12, tighter rows, colored label + count, hollow orange ding rings
- Spry menu: the background blurs when it opens
- Spry menu redesigned to match the video: wide panel, gradient inside, square X, title under the panel, small flat buttons

# v1.2.0
- Round movable red S button replaces the Spry Hacks text button; opacity setting in Cosmic
- New frame counter list (1, 2, 3, 4, 5-6, 7-8, 9-12) with click counts and ding circles
- Player Cosmetics: custom PNG for icon, ship, UFO, ball, wave, robot, swing
- Auto Decorate rewritten: follows block edges, grows crystals, fills empty space, adds particle emitters
- Developer name is now Spryrebyt

# v1.1.1
- Ported to Geode v6 / GD 2.2091

# v1.1.0
- Added Hacks (Noclip, Speedhack), Bot (Record / Done / Play), Cosmic (No Particles, Rainbow Icons)

# v1.0.0
- Initial release
