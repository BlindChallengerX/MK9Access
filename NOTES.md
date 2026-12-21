# MK9 Access: notes

Screen reader mod for MK9 by Lauta (fan PC recomp of Mortal Kombat Komplete Edition, Xbox 360, ReXGlue).

## Layout and commands
- Game: `..\game` (port auto-updates; build of 2026-11-16 05:43 at last check). Settings: `user_language = "1"`,
  `mk9_online_language = "en"`.
- Build: `sh build.sh` (64-bit w64devkit, `-Wall -Wextra`, builds clean) -> out/plugins/mk9access.dll (the port code
  plugin) + out/MK9Access/MK9Access.dll (the mod). Deploy: `sh deploy.sh` (copies plugins\mk9access.dll + MK9Access\,
  removes any old version.dll, writes MK9 Access launch.cmd, ensures mk9_plugins = true). With `MK9Access\devreload.txt`
  present the plugin hot-swaps a rebuilt MK9Access.dll: just copy it in.
- Release: `python package.py` (after build.sh) -> Downloads\MK9Access-<MOD_VERSION>.zip, unzipped next to mk9.exe
  (README in docs/, launch.cmd + setup.ps1 + mk9update.ps1 in dist/). 1.0.0 built 2026-11-22; 1.0.1 (first-install port download, English once) 2026-11-22.
- Tools: `tools/mk9.py` (launch, keys, click, screenshots to `$MK9_SHOTS` or `%TEMP%\mk9shots`, guest reads),
  `tools/cmd.py` (send RE commands to the mod, read `counts.txt` / log lines), `tools/snap.py` (memory snapshots,
  `track()`), `tools/ue3unpack.exe`, `tools/movelists.py`.
- RE commands (`MK9Access\cmd.txt`, see guest.c): `count arm|reset|dump`, `trace ADDR N` (logs args and the return
  value), `watch`, `poke`, `pad`, `imdump`, `menudebug on|off` (logs every Localize, Resolve, SetText, Invoke, ClipEvent).
- Keyboard in game: arrows/WASD move, J select, K back, U I J K = FP BP FK BK, Space/L block, O throw, ; flip stance,
  P tag, Enter start/pause. Port keys: F1 online, F2 options, F3, F7, F11; in Practice also F5/F6/F7 (1.4.2 opponent recording). Mod keys: F5 read port screen (not in Practice), F10 frame data (Shift: after every attack), F12 repeat, F6 health (not in Practice), F4 Krypt koffins in view, F8 hum. No opponent-position key in fights (no time to
  hear it; the hum carries it - user rule for every fighting game mod, 2026-11-18).
  F9 is the PORT's docked/handheld render switch (bind_sa2_docked, sa2_render_mode.cpp): never use it; pressing it
  mid-game was followed by guest crashes on the next Krypt load (2026-11-18; the mod used F9 until then).
- The main menu returns to the title and then an attract demo after about a minute idle: bots must move fast.

## Plugin loader (replaced version.dll), and Defender
- The mod is a ReXGlue **code plugin** since v1.3.0 (Lauta shipped the loader for issue machinebreak/mk9-lauta#8).
  `game\plugins\mk9access.dll` (from `src/plugin.c`) exports `rex_mod_init(const RexModHost*)` + `rex_mod_shutdown()`
  (rex_mod.h, api_version 1, same ABI as [[dbz3-access]]). Needs `mk9_plugins = true` in mk9.toml (deploy.sh sets it).
  The port calls rex_mod_init in `OnPostLaunchModule` (game image loaded, before its first instruction); the plugin
  stores the host and starts MK9Access.dll (hot-reload via devreload.txt kept). The mod uses `host->guest_base`
  (guest_ready prefers it, falls back to the 4 GB scan). Verified 2026-11-16 on port 1.3.0: plugin loaded, host
  api 1 / region eu / guest_base 0x100000000, all 5 hooks enabled, speech + menus working, title read.
- No more proxy version.dll, so the Bearfoos.B!ml proxy-DLL false positive surface is gone. plugin.rc still carries an
  honest VERSIONINFO as cheap insurance. Never packing or obfuscation.
- Saves and lightest graphics can't be set from the plugin (it loads after the port reads config): they moved to the
  launch step (see Saves and Lightest graphics below).
- Updating the port: the mod does it (see "Port updates" below). The port's in-game banner is OFF
  (`mk9_update_check = false`, set by deploy.sh): mouse-only, and its installer failed here (in-use DLLs).
  By hand, with the game CLOSED: `powershell -File game\MK9Access\mk9update.ps1` (no -WaitPid = install now).
  The same script updates the mod itself from its GitHub releases (see "Port updates").

## How the game's menus are read (menu.c)
Game functions (guest addresses, unchanged by port updates because the 360 code is fixed):
- `82a235b0` Localize(section, key, default) -> char * English text. Every menu text passes here.
- `82a399a0` Resolve(holder, parent holder, path): points a Scaleform value holder at a clip, e.g. `option3.text.varText`.
- `82a38648` SetText(holder, text).
- `82a38050` Invoke(holder, "clip.method", printf format, args): args are script values {type, value} at r6
  (value at +4; arrays of 8-byte values for several args). Highlights: `option3.gotoAndPlay("BuildOn")`,
  `slider4.gotoAndPlay("HighlightOn")`, slider value `slider4.slider.gotoAndStop(%d)`, move list `UpdateHighlight(%d)`.
- `82a37f08` ClipEvent(holder, name): `FocusGain` / `FocusLost` on a menu item clip (pause menu).
- Item records in script data: {label key*, desc key*, id, 0, 0}, stride 0x14 (main menu and its submenus).

Readers, in order of use:
1. Lists with descriptions (main menu, Fight, Options): on a move the script localizes the new item's desc key;
   the record holding it gives the label key. Text from Coalesced.eng (the port's patched copy in
   `game\cache\localization`, else `game_root\Localization`) or from what Localize returned earlier.
   A burst with 2+ label lookups = a list was built: push a menu stack (title = item that opened it), or pop back.
2. Lone Localize right after the player's input (character select names). Grid cell from
   `this._parent.HighlightN.Surround.gotoAndPlay("GainFocus")`, N 1-based, 4 columns.
3. Flash clip map: text per (parent holder, path) from Resolve + SetText; spoken on BuildOn / HighlightOn /
   FocusGain; list title = a text whose path contains "title"; sliders add their value.
4. Message boxes: a body key (`*Body`, `*Message`, sections with `Msg`) plus [Options] YES/NO -> "body", "Yes or No".
5. Move list (pause > Move List; J switches main / Super Moves page, K closes): the open burst localizes all
   [movelist] rows (heading, blank or a "(Uses three bars of super)" note, name/input pairs).
   Row in focus (2026-11-20 rewrite): every move sends Invoke `ScrollBarUpdate(%d)` = round(100 * row index /
   row count) (Split Decision 44/54 -> 81, Babality 52/54 -> 96, Front Punch 2/64 -> 3); the nearest move name
   to that point is the row. Replaces counting `UpdateHighlight(N)` (window slot 0..16, repeat at the edge =
   scrolled), which ran past the end on extra Downs at the bottom and lost its place on J: the game keeps the
   scroll point across pages (Back Kick on the main page -> Takedown on Super Moves). At the ends nothing scrolls,
   no ScrollBarUpdate, the last row is said again. Page open / J sends UpdateHighlight 0 then another in one
   frame: the row waits 100 ms and the new page's burst cancels it (no cut-off old row before the title).
   Finishing moves: the range tag (Touching/Close/Sweep/Jump/Far/Varies/Anywhere/Mid) is a SetText just before the
   highlight; kept per fighter+page and said as ". Distance: jump". Headings followed by a note (X-RAY ATTACK,
   ENHANCED ATTACKS) count as headings and say the note. Closing the list sends no event (pause menu not re-said).
6. Test Your Luck (Fight menu), `slot_event`: the result is decided BEFORE the spin: SetText
   slot.textAnim.text<N>.conditionText.text per reel (1 = opponent), arrowLeft/arrowRight On|Off per reel (set just
   before "slot <N>reels"; left = player 1 = "You", right = "Your opponent", both = "Both fighters" - reading of the
   arrows, not proven in play), intro, "" BuildOn = Spin button up -> "Test Your Luck. Slot machine with 4 reels ...
   Press Select to spin.", slot.triggerButton trigger -> "Spinning", slot.reels.reelAnim_<N> stopScroll ~2.5 s apart ->
   "<rule>: <description>. <who>." queued. Descriptions: [TowerIcons] SLOT_MACHINE_<kind>_MODIFIER_DESCRIPTION_<n>
   (looked up by the rule's name). The [TowerMission] SLOT_MACHINE_* burst at slot setup is NOT said (it spoiled the
   spin); other slot lines (gift messages) are.
7. Challenge Tower texts ([TowerMission]/[TowerIcons]) are said only in tower mode (`g_tower_session`: set by tower
   card events, cleared when the main menu list is built = [MainMenu] ChallengeTower; NOT on [MainMenu] LOADING,
   which every challenge load uses). Every fight load looks up a [TowerIcons] badge name (Story: DAMAGE_BOOST_NAME):
   that was the user's "Blocking Disabled / Confused" after ladder wins. In tower mode the title banner
   (UpperCenterTextAnim) is skipped: the title + objective lookups follow 50 ms later. The minigame lists (Test Your
   Might/Sight/Strike) use the tower card reader; a card whose type equals its title no longer says it twice.
   practiceHUD gotoAndPlay Success / Failure = the result, said. Lone [TowerMission] CHALLENGE_NAME is dropped.
   Speech cut-offs (user 2026-11-20): the loading screen's objective + conditions ([TowerMission] *_PAUSE_DETAILS +
   *_ADDITIONAL_DETAILS), then 0.5 s later the condition icon name alone ([TowerIcons] GROUND_POUND_NAME, which looked
   like the tower menu because the card is re-read during loading -> now icons alone never count as menu), then the
   narrator lines, each interrupted the last. The tower reader now queues behind a message still being spoken
   (~55 ms a character) unless a key was pressed since (Continue skips a narrator line). The dialogue box's name field
   (LeftTextAnim / RightTextAnim BuildOn, a bare "Jax" 30 ms before "Jax. <line>") is skipped in tower mode.
   say() drops doubled marks ("Tarkatans..", "Ambushed!."), keeps "...". Verified on challenge 9 "Ambushed!"
   (test saves; challenges 1-9 skipped there with test koins). Message boxes built from pieces around a number
   ([MsgBox] ConfirmSkipMissionStart/End) take the whole sentence from the SetText just before ("The cost to skip
   is 150 koins. Are you sure ...").
8. Ladder screen (before each Arcade Ladder fight): burst [PlayerSelect] player + 10 opponents in order, [Ladder]
   RoundsLost etc.; SetText ladderStats.statN value comes just before labelN ("ROUNDS LOST:"); "ladder_main"
   gotoAndPlay stage<N> = fight N (before fight 1 it comes after the burst: default 1). Said "Ladder, fight 2 of 10:
   Johnny Cage. Rounds lost 0, matches lost 0."
9. Minigames (src/minigame.c, see its header for all addresses and cue design): Test Your Might / Strike meter
   (meter.fill frame vs meter.pointPosition / pointCell target on the same scale; Might won at 161 and 231 with
   target 157, lost at 75) -> slot-3 tone 220 Hz empty / 440 at target / up to 880, 440 Hz pip every 0.8 s, Might:
   tremolo + ding above the marker; Strike: "Charged" on fill_loop.fill ready. Strike band fixed 2026-12-06 (see
   "Test Your Strike band"): the band is P - C .. P - 14, not around pointCell.
   [TestYour*] Material* -> "Break: Pine Boards". Test Your Sight: heads = class 0x820b4148 actors (Location +0xDC)
   at height 100.0 that lift >104 after Begin, eyeball = class 0x8249a188 at the start side of the right head,
   spotlight = class 0x82152140 made at the pick; heap scan 0x40000000-0x50000000 (16-byte stride, committed pages).
   Says "The eye is under the middle head. Follow its sound.", slot-4 tone panned with that head, then "Spotlight on
   the middle" / "left" / "right". Verified heads table, challenge 1 only (others locked on the test saves; cups /
   skulls tables unverified).

## Fights (fight.c, audio.c)
Game data from Lauta's notes (mk9-lauta `docs/online/engine-map.md`, `app/src/online/fight_state.cpp`), checked live:
- match info `0x833C6C54`, per player block `0xC8C`: `+0xB6C` "CHAR_SCORPION", `+0xDF4` fighter object.
- fighter object `+0x78C0` health float (1 full); `+8` actor: `+0xE0` position along the fight (grows rightwards),
  `+0xE4` height. Camera caps the gap at 600; standing in contact is about 89.
- game state `[0x833848D4]+4` (8 fighting, 3 main menu, 7 character select, 9 game over, 11 Finish Him + fatality, 12 ladder).
- paused: u32 `0x833DD100` = 1 while the pause menu is up (found by toggling pause).
Cues (spatial-audio-kit rules; SC2 Access synth copied, plus tremolo and a clean shutdown for hot reload):
- hum slot 0, W_SOFT: 110 Hz far to 330 Hz touching (exponential), gain 0.035..0.10, equal-power pan 0.8 to the
  opponent's side (full side unless overlapping), 7 Hz tremolo while the opponent is in the air. Silent when not
  fighting, paused, or the port overlay is up. Measured from the mod's own mix (`audiorec`): far -40 dBFS RMS,
  contact -27 dBFS RMS / -22 peak, -25.7 LUFS, 0 % in the 1-4 kHz speech band.
- health tones at 50 % and 25 %: mine two falling notes centred, the opponent's two rising notes from their side;
  peak -13.8 dBFS. Health refills (Practice, new round) make no sound.
- keys: F6 health ("Scorpion 72 percent. Sub-Zero 40 percent."), (the F9/F4 opponent-side key was removed 2026-11-18: no time to hear speech mid-fight), metres, airborne,
  F8 hum on/off, Shift+F8 health tones on/off. Round winner spoken from `[Gameplay.Fighting] Wins` ("Noob wins",
  checked in a Ladder fight). The game state stays 8 between rounds, so the hum continues through the round reset.
- Round winner as a player (forum request 2026-11-23, fight_winner_name): online 1-on-1 sessions say the username
  ("BlindChallengerX wins": own name from --mk9_online_name on the session's command line, else online_name.txt;
  rival from the session corner), local 2 Players > Versus Mode says "Player 1 wins" / "Player 2 wins"; against the
  CPU (Ladder, Team Ladder), watching, replays, King of the Hill and an even double KO keep the character. Winner =
  more health left when WINS is drawn (KO, time-out, after Finish Him). Local Versus = main menu focus Versus2Mode,
  kept through its One VS One / Two VS Two items. Tested 2026-11-23 on test saves: Scorpion mirror match with the
  port's second keyboard player (--mnk_second_player=true; NumLock is off here, so the bot sends numpad keys as
  VK_NUMPAD codes, not scancodes): "Player 2 wins", "Player 1 wins", "Player 1 wins" after Finish Him; Ladder still
  "Scorpion wins". Not tested in a real online match (needs a second player).
- RE command `audiorec SECONDS` writes MK9Access\audiorec.wav; analyse with spatial-audio-kit\analyze.py.

### Distance clicks, fight silence, PC-layout key filter (2026-11-25, forum feedback; deployed, not released)
- Forum (an old MK9 player): wanted the extra cues and the "constant humming" switchable, and no screen reader in fights.
  User's call: the distance cue becomes clicks that speed up as the opponent nears, panned to their side; no speech in fights.
- Clicks (audio.c click_set, timed in the mix thread so the rhythm stays even): damped 700 Hz body + 2.76x mode + 1 ms
  noise tap, 50 ms. Interval 450 ms (d 600) to 85 ms (contact 89), geometric in k; gain (0.075 + 0.035k) x volume;
  pan as the hum; opponent airborne (z > 40 on, < 25 off) = 935 Hz, a fourth up. Measured in a Practice fight with
  audiorec: 2.2/s far, 11.8/s contact, peak -21.5 to -18.2 dBFS, -36 LUFS, 5 % in 1-4 kHz, right-left +9.5 dB.
  Airborne pitch not heard in game (the dummy never jumped).
- F8 cycles clicks / hum / off, Ctrl+F8 volume 1-4 (x0.5, 0.71, 1, 1.41), Shift+F8 health tones, Ctrl+Shift+F8
  speech during fights (off by default). Saved in MK9Access\settings.txt (not in the zip, so updates keep it).
- Fight silence: speech.c drops every speak() while fight_quiet() (both fighters in play, not paused, no port window,
  no challenge-result hold) and logs it as "QUIET (fight)". speech_force() lets a thread through: the key loop
  (every mod key), Challenge Tower objectives/narrator/move to land, Test Your Might material, fatality names. The
  challenge result now holds the cues before it speaks. Verified: Practice "Scorpion. Sub-Zero" card held back,
  F8/Ctrl+F8 spoken mid-fight, pause menu read.
- PC layout (Shift+F12): SDL in the port folds both Shifts into kShift and both Ctrls into kControl
  (sdk/src/ui/sdl_virtual_key.cpp), so Right Shift flipped stance and Right Ctrl threw; Enter/Backspace kicked through
  the A/B binds. keys.c hooks WH_GETMESSAGE on the game window's thread (keys_poll takes the biggest visible window
  of the process) and turns those WM_KEYDOWNs into WM_NULL: right Shift (scan 0x36) and right Ctrl (extended bit)
  always, Enter/Backspace only while fight_live(). Key-ups always pass. Port layout untouched. Verified by bot in
  Practice: right Ctrl/Shift, Enter, Backspace at contact did nothing (no damage, "key N dropped" in the log), left
  Ctrl threw (12 %), Escape paused and Enter resumed.
- The title's attract demo is a fight (state 8, both fighters): cues play and speech is held during it, as the hum
  did before. "Press Start" came after it ended in the test.

### Attack height sounds (2026-11-25, user request "like MK1"; released in 1.0.10)
- Contact = the attacker's damage dealt (fighter object +0x3014, float) rises: at every hit and every blocked hit
  (MK9 chips on block, even normals), never on a whiff. A new round starts it from 0 again.
- Height = the touched fighter's +0x7D84 (u32), set at contact, projectiles included. It is kind*2 + a flag bit:
  kind 0 high, 1 low, 2 overhead, 3 throw, 4 unblockable, 5 mid. The attacker's own copy (+0x794C, current-attack
  block at +0x7920.. with the attack table pointer at +0x7934) misses projectiles, so the defender's is used.
- Hit or blocked = the touched fighter's kind (+0x1D4 bits 8-15) a few ms after the damage rose: 0x0A standing block,
  0x09 crouching block, 0x4F crouching block reaction = blocked; 0x46/0x47/0x42/0x62 = landed. A standing block shows
  0x46 for an instant mid-frame, so fight.c reads it again 4 ms later (6 more if it changed).
- Ground truth from Practice, Scorpion vs Sub-Zero, AI Options > Block Mode Always (accept with J; K backs out and
  drops the change), Movement Mode Stand / Duck (tools/hitlevel.py, data in work/hitlevel): high 0/1 = 1, 2, d2, Spear,
  Teleport (blocked standing, whiff over the ducking dummy); low 2/3 = d3, d4, b4 Sweep, f4 Shin Blast, Takedown
  (through the standing block); overhead 5 = b2 Blade Overhead, jump punch (through the crouching block), 4 =
  Takedown's slam after its grab; mid 0xB = 3, 4, d1, jump kick, string follow-ups; 6 = throw; 8 = Demon Fire, went
  through both blocks. In MK9 a jab blocks crouching at point blank: the level is the move's label, not a promise.
- Sounds data/sounds/height_<high|mid|low|over>_<hit|block>.wav from tools/gen_height_sounds.py: wooden mallet,
  low D4 / mid A4 / high E5 (fifths), overhead a falling sweep D6->D5 in 60 ms; landed bright 0.22 s, blocked
  low-passed 0.12 s and 5 dB softer; equal loudness across heights. My attacks pan to the opponent's side, theirs on
  me sit in the middle. Rate limit 70 ms per attacker. No sound for throws, unblockables and unknown levels (logged
  "fight: me/opponent <height> landed|blocked (level N, kind K)").
- Keys: Alt+F8 volume 1-4 then off (x0.5/0.71/1/1.41, default 2; settings.txt height_sounds=N), plays a mid knock
  at the new level after the words; Ctrl+Alt+F8 learn sequence (name, landed, blocked for each height).
- Measured in a Ladder fight with audiorec at volume 2: knocks peak about -12 dBFS (-10.6 to -13), clicks -18 to
  -19 at contact. Detection to sound: one 16 ms poll + 4 ms + the 60 ms output buffer at most.
- Verified by bot on test saves: every probe above logged its right height and hit/block in Practice (stand,
  duck, no block, strings), the CPU's attacks on me in a Medium Ladder fight (its low blocked by a crouch block,
  overheads landing), keys. Not heard by the user yet.

### Nightly report fixes + description options (2026-11-25; released in 1.0.10)
1.0.10 RELEASED 2026-11-25 (user: "push it"): commit 65be666, GitHub v1.0.10, zip Downloads\MK9Access-1.0.10.zip
(807 files, Defender clean); a 1.0.9 scratch folder self-updated from GitHub (settings.txt + mk9.toml kept).
From the nightly mod check of 2026-11-25 (Discord/forum, most reports were on 1.0.6 and already fixed in 1.0.8/1.0.9):
- Fatality Tutorial replayed the description on a later press (Liam): the tutorial re-sends BOTH fatalityHUD displays
  (command + yourMove) on every press (menudebug: SETTEXT command |[Towards][Down][Towards][BP]| each time), so once
  the 8 s guard ran out a press re-matched the full input. It also played when the input was right but the distance
  wrong (gap 253, no fatality). Now the tutorial uses the game's Fatality<N>CinemaPostLoadCallback like matches and
  the tower (it fires in the tutorial ~1.4 s after the display completes, only when the fatality really starts);
  fatality_input_settext only notes "tutorial on" (keeps the motion fallback out). Verified: far = silent, close =
  name + clip once, 4 presses after = nothing.
- "Fatality descriptions don't always trigger" (Liam): a fatality's own callback name is now kept in its own slot
  (g_cb_fat), so another *CinemaPostLoadCallback looked up in the same 16 ms poll can't overwrite it. No miss was
  reproduced; Johnny Cage's second fatality and Kratos have no rows (unchanged).
- Fatality Tutorial intro card (practiceHUD.messageBox) is read: [TutorialMissions] <NAME> + <NAME>_MSG, then
  FATALITY_LEFT_LABEL ([X]) / FATALITY_RIGHT_LABEL ([A]) -> "Scorpion. <tagline>. Start with Normal Timer: U, X
  button. Start with Infinite Timer: J, A button." (keys from keys_for_button, so the PC layout says its keys).
- Descriptions (user request + Liam "story dialogue much quieter than the descriptions"): Alt+F12 cycles recorded
  voice / screen reader / off for story AND fatality descriptions; Alt+Shift+F12 = voice volume 1-5 (gains 0.25 0.35
  0.5 0.71 1.0), default 3. Measured: clips about -18 LUFS, movie English tracks -23 to -28 LUFS, so the old full
  level sat 5-10 dB over the dialogue; default is now -6 dB (fatality clips too). settings.txt descriptions=,
  description_volume=. Screen reader mode queues the text (speak interrupt 0, forced past the fight silence) at the
  cue time; skipping a movie stops it. Text comes from cues.tsv column 4 (gen_story.py --index-only) and index.tsv
  column 6 (gen_fatalities.py --index-only). desc_play() in story.c; settings in fight.c. Verified in Story chapter 1
  (mk001_002_003): screen reader cues at 3.2/21.6/26.1/30.6 s, off at 35.2, voice from 39.3; keys + settings saved.
  Not heard by the user; the fatality screen-reader path was not run in game (same desc_play).
- Not done (port/other): Krypt crash (port, #19), DarkLightning's "image not supported" (needs Komplete Edition EU),
  an ISO how-to write-up (SightlessKombat), port 1.4.4 compatibility check (user folder still on 1.4.2).

### F2 options reading, tabs, two players on one PC (2026-11-25 evening; released in 1.0.11)
1.0.11 RELEASED 2026-11-25 (user: "Release 1.0.11"): commit 9832b2a, GitHub v1.0.11 (807 files, Defender clean); a 1.0.10
folder self-updated from GitHub (settings.txt + mk9.toml kept). The zip was recycled from Downloads after upload.
Forum: "Can I play with someone in the same room without online? Changing the player number removes everything but
extras and options" and "navigation on the F2 options menu is very tricky".
- 2 players: the game greys out Versus Mode, Team Ladder and Online (F1) when there is no device for player 2
  (navTextN.navTextBase gotoAndStop "disable"; the cursor skips them). The port already has local play: a second
  controller, mk9_keyboard_player = 2 with one pad, or mnk_second_player ("Two players on the same keyboard", F2 >
  Controls; P2 = arrows + numpad 7 8 4 5 6 9, plus/minus, 0 start, star back). With it ticked the three come back
  (verified). menu.c: the disable events (they arrive before the NumPlayers lookup, so they are counted by burst time)
  -> 500 ms after a switch to 2+ players: "Versus Mode, Team Ladder and Online wait for a second player..." (verified).
- Port bug (1.4.4): ticking the second keyboard player removes the arrows from player 1's lstick binds and unticking
  does not give them back (P1 = W A S D only; the bot's arrow presses stopped moving menus). keys.c
  second_player_watch: mnk_second_player true -> false adds Up/Down/Left/Right back (live SetFlagByName on the game
  thread + mk9.toml), "Player 1 has the arrow keys back." (verified). Issue for Lauta drafted, not posted.
- F2 / F1 reading (imgui.c):
  - Tabs: ImGui::BeginTabItem hooked (find_in_exe, unique) -> ItemAdd inside = a tab, return true = the open tab.
    Each item records its window's draw list (ctx+CurrentWindow 0x1470 -> +DrawList 0x2c8, read from the DLL's
    GetWindowDrawList); the tabs used are those of the window with NavId (else the one in use, else the first). Two
    guesses failed before this: "first row under the title" (F1 has "You: name, Change" above its tabs; the main
    menu's Discord/WhatsApp bar is ImGui too) and "tabs on both sides of the content" (fails when the last tab is open).
  - Ctrl+Tab / Ctrl+Shift+Tab: keys.c's message hook drops the Tab keydown (ImGui would switch windows) and im_poll
    writes NavId = target tab + sends Enter; "<Tab> tab, k of n". A focused tab: "<name> tab, k of n, open" or
    ". Enter opens it". ImGui's own nav: arrows on the tab row only move focus, Enter opens.
  - A tabbed window opening says "<title>. <tab> tab, k of n. Control Tab changes tabs, F5 reads the tab." instead of
    every line (the Graphics tab was a page of help texts); a pending dump is dropped once the window turns out tabbed.
  - Help: the plain lines under an item before the next row of items, in another colour than the item's text (F2's
    help is grey ffb3a6a6; a white line there is the next heading), same draw list. The old reading said the help
    ABOVE (lines scrolled into view were read as new): now new lines in the poll where the focus moved are skipped,
    except text from another draw list (a tooltip: the Quality presets' help), which is said alone.
  - Checkboxes: ImGui::Checkbox hooked, *v at entry -> ", checkbox, checked / not checked". Its first 64 bytes match 5
    other functions, so find_by_string: the LEA of "[~]" (only Checkbox uses it), back to the start matching the DLL.
  - Truncated tab names ("Display and langu") are completed from a list of the port's names.
  Verified by bot on the test saves: F2 open/reopen, Ctrl+Tab both ways, every Graphics row with its own help, preset
  tooltips, Controls checkboxes ticked/unticked by Space, Display/Online tabs; F1 tabs (Replays open first). Not heard
  by the user. Open: the keys table's header cells ("Action", "Controller", "Keys") are Tab stops; an unlabelled
  "text box" in that table; a dropdown's option list is only read item by item.

### Frame data: recovery instead of total (2026-11-25 night, user request; released in 1.0.11)
The port's panel has startup, advantage, total only. imgui.c fd_frame (called from pad.c's player-1 pad read, game
thread, ~120 reads/s: a pass counts only when a fighter's +0x2D4 animation frame moved) measures each attack with the
port's rules (mk9_frame_data.cpp Step): new attack = new +0x188 id, held, not hit; an id change before the recovery is
the same attack (Scorpion's 4: step then kick - my first version restarted there and missed 3 of 8); active = first
frame (+0x2F74 & 2) newly set; recovery start = first frame phase 3 (contact puts it there); free = kind without 0x40;
hit while attacking drops it. startup = active, total = free, recovery = free - recovery start. read_fd swaps the
panel's "Total N" for "Recovery R" only when the mod's startup and total equal the panel's (else it keeps Total).
Verified: 9 of 9 attacks matched (1, 2, 3, 4, d1, d4, b2, f2, f4; hits and whiffs), e.g. jab whiff "Startup 12.
Recovery 10. Whiffed", on hit "Startup 12. On hit 0. Recovery 13". Log line "framedata: p1 startup S recovery-start E
free F". Also fixed from 1.0.9: Shift+F10's automatic reading and the F5/F6/F7 recording messages were silenced by
the fight silence (QUIET (fight)); both now force speech.

## Saves in the game folder (Controlled Folder Access)
Windows Security's Controlled Folder Access blocks mk9.exe writing to `OneDrive\Documents` (Defender event 1123);
the port throws (E06D7363 on the save thread) and the game closes on its first save. The user chose (2026-11-16)
to save in the game folder: `user_data_root = "C:/Users/michm/Downloads/MK9 Access/game/saves"` in game\mk9.toml.
The port sets up folders before reading mk9.toml (main: cvar::Init, ApplyEnvironment, SetupEnvironment, LoadConfig;
mk9_installer.h confirms the toml reaches the paths only from the command line), and a plugin loads far too late to
help. So the **launch** sets it: `game\MK9 Access launch.cmd` starts mk9.exe with `--user_data_root="%~dp0saves"`
(the command line wins), and the Arcade Cabinet entry points at that .cmd. tools/mk9.py passes the same flag for
tests. Verified earlier: the save that crashed twice (Practice > Player Select, MK9PSET) lands in game\saves; shader
cache stays in game\cache.
2026-11-20: the user started mk9.exe without the flag, and opening the Challenge Tower (first MK9PSET write) crashed
the game under CFA (looked like "Defender closed the game"). Now the plugin covers every way of starting the game:
`relaunch_for_saves` in src/plugin.c runs first in rex_mod_init. If the command line has no `--user_data_root`
and mk9.toml has an uncommented `user_data_root = "..."`, it starts mk9.exe again with the same arguments plus
`--user_data_root="<toml value>"` and TerminateProcess-es itself (before the guest runs, nothing saved yet; the
bare copy lives ~2.5 s and its plugin log line is lost). Env MK9ACCESS_RELAUNCHED=1 stops a loop. With no toml line
it does nothing (saves in Documents on purpose). Verified: bare mk9.exe -> relaunched with the flag -> Challenge
Tower opened, MK9PSET written to game\saves, game alive, no 1123 event.

## Lightest graphics (persisted in mk9.toml)
The player is blind: smooth play and low input lag matter, the picture does not. The port auto-detects a
quality preset from the PC's hardware on first run (`mk9_hardware.cpp`), which on a strong GPU picks a heavy
one. The deployed mk9.toml already pins the port author's lightest preset, **"Muy baja"** (`options_ui.cpp` `Presets()`):
`renut_resolution=480p`, `renut_shadow_resolution=1x`, `renut_ambient_occlusion=Half`,
`renut_anisotropic_filtering=Game`, `renut_post_process_precision=Game`, `mk9_draw_mode=auto`,
`mk9_dynamic_resolution=false`. It also sets `mk9_preset_detected="Muy baja"` and `mk9_first_run_done=true`,
because the hardware auto-detect overrides the individual cvars unless `mk9_preset_detected` is non-empty
(`mk9_hardware.cpp:287`).
- These values plus `mk9_preset_detected = "Muy baja"` and `mk9_first_run_done = true` are written in the deployed
  mk9.toml (the old version.dll loader wrote them once; now they just live in the toml, which the updater keeps as a
  Kept file). `mk9_preset_detected` must be non-empty or the hardware auto-detect overrides the individual cvars
  (`mk9_hardware.cpp:287`). For a fresh install, put these lines in mk9.toml (or set them in the launcher); the plugin
  can't, it loads after config. `MK9Access\gfx_lightest.applied` is a leftover marker from the old loader.
- The player's own later F2 changes are kept (they just edit the toml). The renderer picks the dedicated GPU itself (`renut_gpu_adapter`
  default = most-VRAM = the 2070 Super), so no Windows GpuPreference registry change is needed; the log line
  `Renderer: D3D12 on NVIDIA GeForce RTX 2070 Super` confirms it.
- Verified 2026-11-16: from a heavy Alta/1080p toml with no marker, launch rendered at 853x480 (`Render
  resolution ... (0.667x)`) and the toml became Muy baja; with the marker present, a user Alta/1080p toml was
  left alone (rendered 1920x1080). Build clean, mod still loads and speaks.

## System dialogs (sysdialog.c)
The runtime's `XamShowMessageBoxUI` dialogs (e.g. "Profile Selection. You are not signed in... Sign in /
Continue without saving", game text `XenonSaveMsgs` `ContinueWithoutGamerProfile`) are drawn by rexruntimerd.dll's
own ImGui: mouse only, and imgui.c only reads the port's (mk9.exe) ImGui. The game waits on them, so to a blind
player the game looked frozen (2026-11-16, entering Practice).
- mk9.exe's import `__imp__XamShowMessageBoxUI` is wrapped (as pad.c wraps XamInputGetState): logs
  `sysdialog: user N asked "<title>": "<text>"` plus the buttons, speaks title, text, "<button>, 1 of N" and the keys.
- Left/Right or Up/Down (keys, D-pad, stick via XInput) choose; A, Enter, Space or J confirm. The runtime's exported
  `ImGui::ButtonEx` is hooked and returns true for the chosen label, so the dialog closes through its own path.
- menu.c's message-box reader stays quiet while one is up (`sysdialog_recent`), or it cut the choices off.
- For the profile question the mod also says what each answer does: the SDK's `XamShowSigninUI` shows nothing and
  sends the game back to the main menu; "Continue without saving" goes on but that player may not save.
- The mod never answers by itself: which answer is safe depends on which player was asked.
- Tested: forced with `--mk9_profile_every_controller=false --mk9_profile_prompt_auto=false` and a scripted pad 2
  (`--mk9_input_script=32 BACK+Y 0.3;35 START;43 A;47 P2:RIGHT;49 P2:A;52 P2:A`): spoken in full, Right + Enter
  answered, game went on to character select. Real XInput controller presses not tested (no physical pad here).

### Open: why the port asked at all (2026-11-16)
The port signs every controller into the PC profile (`xam_signin_every_user`, log `[profile] every controller signed
in ... yes`) and its `sub_829D62E8` hook auto-answers players 2-4, so this question should never appear. In the
user's session it did, entering Training > Practice; the profile manager then read state 1, request
`[0x834261A0]` = 16 (0 in every clean run), user 0 flags +3152=1 +3156=0. Not reproduced with: keyboard, scripted
pad 1, idle return to the title, Challenge Tower. Not caused by the graphics change. The next occurrence logs the
asked user in MK9Access.log (`sysdialog: user N`); then make the mod skip it for that case.

## Port 1.4.0 + self-updater (2026-11-17)
- Updated the port 1.3.0 -> 1.4.0 (King of the Hill, 2v2, frame data in Practice, localization). The mod loads
  and works unchanged on 1.4.0 (pattern/GFx hooks survived): plugin + 5 hooks, menus, movelist, Practice/AI options,
  Challenge Tower all verified. mk9.exe 134033920 -> 134349824 bytes.
- (Superseded 2026-11-18, see "Port updates".) NB on 1.4.x the main menu is advanced from "Press Start" with the
  SELECT button (J / A), not Start/Enter.

## Port updates (2026-11-18)
- Why it changed: the first updater ran only from "MK9 Access launch.cmd"; the user started mk9.exe directly, so it
  never ran, and the port's banner they got instead is mouse-only (NoFocusOnAppearing) and fails to install here.
- Now src/update.c starts `MK9Access\mk9update.ps1` hidden at EVERY game start (CreateProcess powershell,
  CREATE_NO_WINDOW, breakaway from job if allowed) with `-GameDir <game> -WaitPid <pid> -Installed <host port_version>`.
  The script: GitHub latest (generic UA) -> if newer, downloads + unpacks to MK9Access\pending\<ver>\ while the game
  runs -> `update_status.txt` = "ready X" (mod: "Game update X is ready. It installs when you close the game.") ->
  waits for every mk9.exe from the folder to exit -> copies (mk9.exe first, backup + restore on failure, keeps
  mk9.toml) -> "applied X" (mod at next start, after "MK9 Access loaded": "Game updated to version X.") or "failed X".
  One instance at a time (MK9Access\update.lock). Log: MK9Access\update.log (one line per check). MK9A_NOUPDATE=1 skips.
- First install (1.0.1): the launch .cmd runs mk9update.ps1 in its own console when the folder has no mk9.exe (mod
  zip unzipped into an empty folder): Installed = 0.0.0, progress lines printed for the screen reader, the port's
  mk9.toml copied (kept only when one exists), no update_status. Failure prints the reason, pauses, exits 1.
  Tested 2026-11-22 in a scratch folder: 1.4.2 downloaded (74 MB, ~5 s) and installed, setup wrote English etc.;
  404 path tested with a bad repo name.
- Mod self-update (2026-11-23, for 1.0.6): the same script also checks BlindChallengerX/MK9Access releases/latest
  (asset `MK9Access-*.zip`, marker `plugins\mk9access.dll`) against `-ModVersion` (update.c passes MOD_VERSION; by
  hand it reads plugins\mk9access.dll's ProductVersion - build.sh fails if plugin.rc and MOD_VERSION differ).
  Pending zips in `MK9Access\pending\port|mod\<ver>`; mod status in `MK9Access\mod_update_status.txt`, same
  words; speech "MK9 Access update X is ready. It installs when you close the game." / "MK9 Access updated to
  version X." On close the port installs first, then the mod (each with its own backup/restore); the new zip
  replaces mk9update.ps1 itself (safe: PowerShell has read the script). First install (no mk9.exe) skips the mod.
  Releases must keep the zip asset name `MK9Access-<ver>.zip` and tag `v<ver>`. 1.0.5 and older only update the
  port, so players move to 1.0.6 by hand once. Test without publishing: MK9A_MOD_FEED = local JSON shaped like
  releases/latest with a local zip path. Verified 2026-11-23: scratch folder 1.0.4 -> real 1.0.5 (798 files,
  mk9.toml + user file kept), current check, first-install port download; in game with a local 1.0.6 feed:
  "ready" spoken while playing, installed 6 s after close, "MK9 Access updated to 1.0.6" logged at next start.
  Released as 1.0.6 (2026-11-23); verified from GitHub: a 1.0.5 folder pulled 1.0.6 (798 files). Known: run by hand,
  the port version is unknown (1.4.x logs no "this program X.Y.Z", mk9.exe has no VERSIONINFO), so a hand run only
  updates the mod; in-game runs get -Installed from the host.
- The launch .cmd no longer runs the updater (it was a silent 30 s wait); it only passes --user_data_root.
- Verified 2026-11-18 on the user's folder: bare mk9.exe start on 1.4.0 -> download 3 s, "ready 1.4.1" spoken; game
  closed -> 53 files installed 2 s later, mk9.toml kept; relaunch -> port 1.4.1, 5 hooks, "Game updated to version
  1.4.1", menus read. No Defender detection.
- The port's Online window opens by itself at every start until a username is saved (game\online_name.txt) and
  takes the keyboard (keys go to its text box). The mod now adds "Type a username and press Enter to save it, or press
  F1 to hide this window and play." (after "MK9 Access loaded", and whenever it reopens) and "Online window hidden. F1
  shows it again." (imgui.c im_name_prompt_open). Verified by bot.
- The bread-and-butter combo reference ships in the package: deploy.sh copies docs/"MK9 BnB Combos.html" to the game root.

## Krypt - started (2026-11-18)
The Krypt (Extras > Krypt) is a 3D graveyard; moving (stick / arrows) carries the camera from koffin to koffin.
The 2026-11-17 note that it fires no GFx events was wrong (that pass never locked onto a koffin). What it sends:
- Lock-on: `navAnim` gotoAndPlay `On_2LockedIn` (released: `LockedIn_2On`); label in
  `navAnim.purchaseInfo.label`: zone code + number - DL Deadlands, BM Bloodmarsh, MD Meadow of Despair (verified),
  HI Hollow of Infestation (assumed, initials like MD); "Nekropolis" at the Nekropolis gate.
- ~1.4 s later price markers `koin0`..`koin4` build (gotoAndPlay BuildOn, SetX/SetY/SetXScale as doubles - a `%f`
  script value is a big-endian double AT the arg pointer, see the menudebug `%f raw` line); price in
  `koinN.price.amount`. `koin0` is always the koffin locked on (scale 75; the others 45 / 21). koin1-4 = nearby koffins
  with screen positions: the raw material for panned beacons.
- Balance: Invoke `walletAnim.PlayNewAmount` ("%s" "1250") on entry (and presumably after a purchase).
- Zone name: SetText on `locationAnim.location.locationLabel` on arrival.
- Map (I): fast travel. `mapAnim.map` gotoAndPlay `Zone_N_BuildOn`; `info.info1/2/3.text` = name, "1 / 121", "0.83%".
  Zones 1 Nekropolis, 2 Hollow of Infestation (40), 3 Meadow of Despair (55), 4 Bloodmarsh (83), 5 Deadlands (121).
- Prize names are game text: [Krypt] SHORT1.. ("Reptile Primary Costume Concept"); which koffin holds what is hidden
  until bought (sighted players only see the price too).
Camera position: see "Krypt 2026-11-19" below (the 525-unit grid seen first was one run's moves). Purchase with too
few koins does nothing on screen.
2026-11-18 later: koin1-4 screen X/scale are captured from Invoke SetX/SetXScale (doubles); after the price, one soft
W_SOFT ping per other koffin in view, left to right 90 ms apart: pan = side of view (equal power, 0.8), pitch step
660 Hz near (scale >= 35) / 440 Hz far; measured -19 dBFS peak, 1 % speech band. F4 lists them ("left, near, 1140
koins. ... You have 0 koins"), Shift+F4 pings on/off. Select on an unaffordable koffin: "Not enough koins. It costs
1100, you have 0." (Back or any message box clears the koffin lock so the exit question's Select doesn't trigger it).
[Krypt] SHORT<n> within 15 s of Select = "Unlocked: <prize>"; NavClaim / NavEnter add "Claim prize" / "Enter"; the
welcome text is read with "Close" - these three are untested (no koins, welcome already seen).
Built (menu.c "Krypt"): entry "Deadlands" + "0 koins"; lock-on "Deadlands 6" then "800 koins"; map "Bloodmarsh. 0 of 83
koffins opened, 0 percent"; travel arrival says the first koffin (zone label skipped when the koffin names it).
Holders resolve once on Krypt entry, so after a hot reload re-enter the Krypt before testing.
Entering asks for a profile ("requires that you sign into a profile", read) but continues.

### Krypt 2026-11-19 (finished: purchase, prize, walking sounds)
- Test saves: `work\testsaves` is a copy of game\saves; every purchase test runs there (tools/drive.py launch_test,
  `--user_data_root`). Koin balance in guest memory: **0x833d1d8c** (and a copy at 0x833d1d90); 0x833cb020 is a separate
  running total (lifetime earned). Found by a Ladder win (100 -> 105 -> 206). `poke 833d1d8c 50000` + `poke 833d1d90
  50000` on the test session gave koins, and the game autosaved it into the test save (now ~49900 koins there).
- Purchase verified: lock-on "Deadlands 3", "1100 koins"; Select -> BuyAnim, then the prize view
  (`UnlockAnim.gotoAndPlay BuildOn`, art loadMovie `img://#KryptArt5...`, [Krypt] SHORT317) -> "Unlocked: Cage Fatality
  Sketch. Select closes it." Closing -> walletAnim.PlayNewAmount 49902 -> "49902 koins". A bought koffin is no longer a
  lock target (no "opened" state needed). The map then says "2 of 121 koffins opened, 1.65 percent".
- Walking: the camera's TARGET position is two floats at +0x1F4 in an object whose first word is its class pointer
  0x820228a0 (one such object; at 0x40e2cb70 in every run so far, so x = 0x40e2cd64, y = 0x40e2cd68). It jumps within one
  frame of the press (the visible glide takes ~1 s); distances vary (~300-600). Not a 525 grid (that note was one
  run's moves). menu.c krypt_motion(): a position change = footsteps (Kenney CC0 footstep_grass 000-003 =
  MK9Access\sounds\krypt_step1-4.wav, 2 steps or 3 for >= 450 units, 310 ms apart, alternating pan +-0.12, rate
  0.94-1.02, gain 0.17 = about -19 dBFS like the pings); a direction press (arrows, WASD, d-pad, left stick) with no
  move, no speech and no map/prize view within 350 ms = bump (Kenney impactSoft_heavy_000 = krypt_bump.wav, gain 0.2,
  about -16 dBFS). Presses within 1.2 s of a move are ignored (the game ignores them during the glide). Fast travel
  (> 3000 units) makes no steps. If the class pointer is not at 0x40e2cb70, the heap 0x40000000-0x50000000 is scanned
  for it (every 3 s while missing). The map flags itself with mapAnim BuildOn_Zone / BuildOff_Zone, the prize view with
  UnlockAnim BuildOn (cleared by the wallet update when it closes).
- audio.c gained sample voices (sfx_load / sfx_play: 16 samples, 12 voices, delay/gain/pan/rate), mixed before the
  clip duck. data/sounds/ ships via deploy.sh (data/. -> MK9Access/), with Kenney's licence.
- Koins outside the Krypt: after a fight win the game shows the old balance and counts up ("0 koins", "100 koins" were
  both spoken). wallet_poll now says only the settled new total (1.5 s after the last update) and nothing when unchanged;
  in the Krypt it is said at once (entry: after the zone name). The wallet no longer marks "in the Krypt".
- Still not done: the welcome dialog (seen already on both saves), Nekropolis contents, a description of each prize's art
  (only its name is read; hundreds of prizes).

## Krypt-load crash (port bug, 2026-11-19)
Entering the Krypt sometimes kills the game a few seconds after "Loading" ("Unhandled guest access violation" in
logs\mk9_*.log; no crash dumps were found). Seen on 1.4.0 and 1.4.1: 12:24 and 23:52 (write of guest 0x820E0858 at
mk9.exe+0x263AFB4), 12:27 (write 0x8210DA68 at +0x3097648), 00:41 (write 0x78780000 at +0x27592FF), 00:59 (READ of
0x4B525054 = ASCII "KRPT" at +0x3C98C5C: Krypt data used as a pointer). tools/krypt_crashrate.py alternates fresh
starts with the mod on / unloaded just before Select (rename MK9Access.dll with devreload.txt -> "stopped for
reload"): off 1 crash of 5, on 0 of 5. So it happens with no mod code in the game: the port (or the game under it), not
the mod. About 4 crashes in ~17 Krypt loads today. Reported 2026-11-19 as
https://github.com/machinebreak/mk9-lauta/issues/19 (5 crash signatures, repro, logs offered). The F9 explanation of 2026-11-18 was a coincidence.

## Described fatalities - DONE in the Fatality Tutorial (2026-11-17)
In Training > Fatality Tutorial, each fatality is described. Flow: the arena loads and the game localizes the fatality
name; menu.c's on_group passes it to fatality_try() (src/fatality.c), which (in game state 11, the fatality state)
speaks "<Name>. <input in words>." through the screen reader and remembers the fatality's clip. When the player
PERFORMS it, a recorded Kokoro clip describes it. Execution is detected via the tutorial's fatalityHUD: it has two
bracket-input displays (the required command and the player's "yourMove" progress, e.g. "[Towards][Down][Towards][BP]");
menu.c's SetText hook feeds every bracket string to fatality_input_settext(); when two displays hold the same full
input, the fatality fired -> clip_play of the current clip. Verified: Scorpion Split Decision (read + clip on perform)
and Ermac Mind Over Splatter (read, incl. Hold/Release Block).

Audio: audio.c gained a voice-clip channel (load_wav + clip_play/clip_stop/clip_playing): loads a 16-bit WAV (the
24 kHz mono Kokoro clips), resamples into the 44.1 kHz mix, and ducks the mod's own tones/hums under it (s_duck).
Voice: Kokoro **af_heart** (the Tekken 3 AD voice), the gen_ad.py pipeline, speed 1.12; the clips are DESCRIPTION ONLY
(name + input go through the screen reader). Content: data/fatalities.tsv (31 chars x 2 = 62, from a cross-checked
guide); tools/gen_fatalities.py makes out/MK9Access/fatalities/<key>.wav + index.tsv (<name><TAB><input words><TAB>
<clip>); deploy.sh ships the folder. Names are matched normalized (letters+digits, lower case).
Live matches: see the next section. Tutorial RETRY needs a profile and pops the "sign in / Continue without saving"
dialog (sysdialog reads it; choose Continue without saving). Some descriptions were the research agent's
best-recollection (Johnny Cage Heads Up!, Jax Smash and Grab, Smoke x2, Sektor Scarecrow, Noob As One, Baraka Take a
Spin, Raiden Transplant, Skarlet x2) - names/inputs solid, a visual detail may want a video check. The tutorial shows
one fatality per character pick; re-enter / Select a New Fighter for others. See [[kokoro-ad-voice]].

## Fatalities named by the game, either side (2026-11-22, primary; motion matching below is the fallback)
The CPU's fatality on the player is now named and described too. The game names the fatality itself: the MKO
script VM looks up functions by name with `82a10380(script, name, ...)` (Lauta's engine-map: `sub_82A10380`), and
when a fatality cinematic loads it looks up `Fatality1CinemaPostLoadCallback` or `Fatality2CinemaPostLoadCallback`
(then `GenericFatalityPostloadCallback`, `Fatality<N>CinemaPostActivatedCallback`), ~1.4 s before the actors snap
together. No fatality: `VictoryCinemaPostLoadCallback`; fight start: `IntroCinemaPostLoadCallback`. fatality.c hooks
82a10380 (called many times a second: ai_entry, p_attack, process_game_event...; the hook only copies names ending in
`CinemaPostLoadCallback`), and fatality_poll, in state 11 outside the tutorial, takes the winner (higher health) as
the attacker and their N-th row in index.tsv (Fatality1 = the first finishing move in the game's move list; all 31
characters' rows are in move-list order, checked against data/movelists - Johnny Cage's list lacks his second, his
first matches). Player 1's own: "<Name>"; player 2's (the CPU on the user): "<Character>: <Name>", clip 1.7 s later.
Verified in Ladder fights (opponent health poked low on the test saves, fatality inputs by injected pad):
Fatality1 -> "Split Decision" + clip, Fatality2 -> "Nether-Gate" + clip (7.8 s). A CPU fatality was NOT seen: 8
Expert fights and 3 Medium ones, the CPU never chose one (it sweeps you or walks to the Victory cinema), so the
player-2 wording is unheard; the callback is part of the cinematic, not of who triggered it. Babality / stage /
klassic fatalities: the Klassic Fatality (Sub-Zero Spine Rip, Scorpion Toasty!, Reptile Yummy!) is
`Fatality3CinemaPostLoadCallback` (strings in cache/costumes/Asset/CHAR_*.xxx list Fatality1-3 callbacks); added
2026-11-25 as each character's third row in data/fatalities.tsv (rows are appended at the END of the file, so the
per-character order 1/2/3 holds), with Kratos's two. Babality = `BabalityCinemaPostLoadCallback` (NPC_*_Baby.xxx),
said as "Babality" / "<Character>: Babality", no clip. Stage fatality callback still unknown. Reported from a stream:
an online Sub-Zero fatality went undescribed (the Spine Rip). Descriptions of the five new rows are from general
knowledge (no source describes the scenes). VERIFIED 2026-11-25 in Ladder on test saves (opponent health poked):
Sub-Zero Spine Rip x2 -> "Fatality3CinemaPostLoadCallback" -> "Spine Rip" + clip; Scorpion Toasty! -> "Toasty!" + clip
(Up presses need hold 0.04 / gap 0.02 or Scorpion jumps); Sub-Zero Babality -> "Babality". Frames checked by
frame-describer: Spine Rip matches; Toasty! ends with a burnt body on the floor (no skeleton) - description fixed.
Yummy! and Kratos's two not seen. After a Babality the game shows no "WINS!" banner, so no winner line (expected).
- STAGE FATALITIES (2026-11-25, user report): the stage's script looks up `BgndFatality1CinemaPostLoadCallbackWithAttacker`
  (the hook drops "WithAttacker"; it only took names ending in CinemaPostLoadCallback before, so stage fatalities were
  never seen). Stages with one (strings in the BGND_*.xxx packages, unpacked with tools/ue3unpack.exe): Pit, PitDay,
  DeadPool, LivingForest, Subway, Street, Hell. The stage: story.c's NtCreateFile hook logs "stage: <X>" when the port
  opens game_root\Asset\BGND_<X>.xxx (PitBottom ignored; a Rematch/Retry keeps the loaded stage, no new open).
  Said "Stage Fatality, <game's arena name>" (The Pit, The Dead Pool, The Living Forest, Subway, The Street, Hell), then
  the clip from data/stage_fatalities.tsv (stage_<key>.wav + stages.tsv via gen_fatalities.py). Descriptions written
  from frame-describer reports of in-game frames. VERIFIED all six named (Sub-Zero, F D B BP close) + Street clip played.
  Choosing a stage for tests: Versus with `--mnk_second_player=true` on the command line (mk9.toml untouched), main menu
  Up = player header, Right = 2 players, Versus Mode > One VS One, P2 joins with numpad 0 (NumLock ON, else the numpad
  sends arrows/Insert), P1 presses I = Arena Select (read), Left/Right (A/D) through arenas, J accept; P2 selects with
  numpad 4. The Versus Continue menu answers player 2's keys (arrows, numpad 4), not J. Ladder stages are random per
  fight (no stage list found in memory; renaming the 0x44534930 stage-name table did nothing).
- ROUND END SPEECH (2026-11-25, user report "options aren't read such as rematch"): since 1.0.9 fight_quiet() held
  back everything while both fighters were in the fight state, which includes the round end and the result menu after
  the last round. menu.c's "<X> WINS!" now calls fight_round_over(): speech free until both are back at full health
  (next round) or the fight state ends. VERIFIED: winner + Flawless Victory every round, Ladder "Continue? Retry",
  Versus "Continue? Rematch / Select A New Fighter / Quit To The Main Menu". The koins tick between rounds stays quiet
  (round 2 has started). Online result menu not seen (same path). Not read: Versus select's "Press Start" for P2 and
  the "I Arena Select" hint.
`gen_fatalities.py --missing` records only new clips.
Driving tip: the main menu ignores injected pad input while the game is in the background (pause menu, Continue and
fights take it); `trace 82a10380 600` around a fatality lists the callbacks.
- Also 2026-11-22: [SocialMessages] templates ("%s just performed their first Fatality...", read after the first
  fatality) and the combo counter labels ([Gameplay.Fighting] Hit/Hits/Damage, said "Damage. Hits" on every combo)
  are quiet. Still spoken mid-fight: [Gameplay.Messages] pop-ups "Wakeup Attack", "Recovery" (open question for the
  user). The Fatality Tutorial's intro card (character, tagline, "U Normal Timer / J Infinite Timer") is not read.

## Fatalities in live matches (2026-11-18, replaces the 2026-11-17 id approach)
Measured in Ladder fights: state 8 -> 11 happens at FINISH HIM (not when a fatality fires) and stays 11 through the
fatality. The actor's +0x2c is a spawn counter (3/4, 5/6, 7/8 in successive fights), NOT a move id - the old
fatality_ids.tsv map was junk and is gone. When the fatality starts, the cinematic puts both actors at exactly the same
+0xE0 position (never happens while they can move). fatality.c: in state 11 after 8, both x equal for 3 polls =
cinematic -> match_fatality(): pad.c records each controller's directions (L R U D, diagonals only separate) and
attack buttons (X Y A B = 1 2 3 4) per frame; sides become F/B from the attacker's facing (tracked while they can move);
scored against the attacker's two fatalities (index.tsv now has character + raw input columns; gen_fatalities.py
--index-only rewrites it without re-recording). Exact suffix of directions wins (+ button match, longer motion
first: Stryker D F D F vs F D F). Speaks the name, then the description clip 1.1 s later. A CPU fatality (no motion),
stage fatalities and babalities stay unnamed. fight.c keeps the distance hum on through Finish Him (range matters)
and stops it when the cinematic starts. Verified: Scorpion Split Decision (cinematic seen) and Nether-Gate
("B F B 3" exact -> name + clip), a CPU Liu Kang fatality detected and left silent. Not verified: player on the
right side, hold-block fatalities, controller (keyboard tested).
- Fix - Finish Him pause read the stats panel / button icons ("[A]", "Difficulty Level:"): clip holders are reused
  across menus and stale children lingered in g_clip; clip_text's item fallback now takes the NEWEST text (g_clip seq).
- Fix - Super Moves List garbled in state 11: fatality_try was firing inside the move list (it localizes fatality names
  in Finishing Moves) and hijacked rows with "...at sweep range". Now gated to mlcount<4 (not when the move list is open).
- Fix - Finishing Moves read a lone range word ("Varies"/"Jump"): those are [Movelist.Details] tags (keyed by the word);
  quiet_key now drops the range words (Touching/Close/Sweep/Jump/Far/Varies/Anywhere/Mid) but keeps notes like
  "Can be done in the air". Verified: all five Scorpion finishing moves read name+input cleanly, in order.

## Status (2026-11-18)
Tested in game with the bot (speech checked in the log, screens checked by screenshot):
- Loads and speaks; port ImGui found by byte pattern after the port update; online name prompt read.
- Title "Press Start"; main menu ("Main menu. Fight", descriptions); Fight submenu ("Fight. Ladder"); Options menu.
- Character select: "Choose your fighter", names with row/column; Difficulty list ("Difficulty. Easy", moves).
- Quit and exit dialogs; Audio/Video sliders ("Effects, 17", new value on Left/Right).
- Pause menu ("Pause. Resume", items); in-game move list with sections and inputs in words, through scrolling.
- Super Moves list (press Select in the move list) now says "<Fighter> super moves" (was a bare "move list"); the
  main list says "<Fighter> move list". Told apart by the first heading ("SPECIAL ATTACKS" -> super moves).
- Practice/AI Options (pause menu, Training > Practice) now read each row as "<Label>, <Value>" on focus
  ("Damage Info, On"; "Super Meter, Normal"; "Block Mode, Off"), and the new value on Left/Right. These are
  optionN row clips (containers mc_selections.frame.optionN) that gain focus via Invoke gotoAndPlay HighlightOn with
  an EMPTY sub-path; label = optionLabel.label, value = optionText.valueTxt (on_focus_event handles the empty-target case).
- Challenge Tower (menu.c, on_focus_event "challengeInfo"): on open / scroll the card at the nameplate slot fires
  Invoke "containers.containerN.challengeInfo.gotoAndPlay" focusOn -> speaks "Challenge <n>, <title>[, locked], reward
  <k> koins". Fields: numberTextClip.numberText, titleTextClipTop.titleText, reward.group.rewardCoins.text, and a
  lockStatus clip (gotoAndPlay locked/unlocked, tracked per container). Details (I) = InfoOn flip -> infoText.text
  (objective) + skipAnim.skipCost.text. The open/fast-scroll passes every card through the slot, so the announce is
  debounced 500 ms (speak only the resting card; g_tower_pending in menu_poll). Titles are [TowerMission] *_TITLE,
  objectives [TowerMission] *_DETAILS; [ChallengeTower] section is all chrome (quiet_key). The exit confirm ([MsgBox]
  ConfirmQuitChallengeTower) and the "Profile Selection / not signed in" dialog (XamShowMessageBoxUI, choose "Continue
  without saving" to play) already read via sysdialog. Tower RE: parent holder 40e6b820; "[-]" bullet stripped in tidy.
  At a fresh profile only challenge 1 is unlocked so manual up/down does not scroll; the open auto-scrolls to current.
- Challenge Tower 2026-11-18: the card also says the fighter and opponents and the challenge type ("Challenge 1,
  Training: Special Tech. Sonya Blade against Jax. Reward 100 koins"): from `.image.loadMovie` Invokes (now queued as
  focus events, stop 3): `playerModule.playerCharacter1` (img://char_sonya), per card `opponents.characterN` + the
  `opponents` frame "CharsN" (count), `challengeIcon` (icon_Vs = fight, icon_TestYourMight/Strike/Sight,
  icon_SlotMachine = Test Your Luck). Names via [PlayerSelect] lower-case keys, aliases for zombie/cyberninja/etc.
- In a challenge (on_group, before the generic reader): any [TowerMission] / [TowerIcons] group outside the tower menu
  (no card event for 3 s and < 3 *_TITLE keys) is spoken in full: intro "Training: Special Tech. Land each special
  attack within 25 seconds." (TITLE + INITIAL_DETAILS - was title only, the intro comes 3+ s after input), narrator
  lines, the training move to land + its [TutorialMissions] input ("Energy Ring Blast: back, forward, back punch"),
  pause-screen rules, condition badges. Lone TutorialMissions refreshes are dropped. tidy: `
` and `[-]` end a
  sentence; [RT]/[LT]/[RB]/[LB] in words. Verified: intro, narrator, move to land. Not verified (needs later
  challenges): [TowerIcons] badges, *_PAUSE_DETAILS / ADDITIONAL_DETAILS pause screen, minigame HELP/DIRECTIONS, the
  next training move after landing one, the 0/5 progress counter and the timer (not read).
- Message boxes: an ALL-CAPS [MsgBox] label ("QUIT TO THE MAIN MENU") was taken as the body and read after
  "Continue? Retry"; a body now needs a lower-case letter.
- Leaving the tower raised the "not signed in" XamShowMessageBoxUI for USER 0 (logged) although the port said every
  controller was signed in - so it is the game re-checking user 0, not a second pad.
Not done / known gaps:
- (Fixed 2026-11-23, see "Online play": keyboard navigation in F1/F2.) Port F2 overlay language: English via mk9_online_language. Check its
  "Pantalla e idioma" tab for an English option; find how keyboard/pad navigation works there.
- Pause stats panel (time, difficulty, rounds lost) and fight HUD (health, timer, round results) not read.
- Header switch DONE 2026-11-19: Up from Fight lands on it ([MainMenu] NumPLayersToggleDesc alone) -> "1 player. Change
  the number of players with Left and Right."; Left/Right ([MainMenu] NumPlayers1/2 + the rebuilt menu) -> "2 players".
- Message-box choices: a legend redrawn in the same batch (King of the Hill "Invite Friends", 8 times, [Options]) was read
  as 8 choices; choices that repeat in the batch are now skipped (fix not re-seen in game: the dialog only comes after
  changing the button configuration).
- Krypt-load crashes: see "Krypt-load crash" below.
- Not yet visited: Story, Nekropolis, Tag Ladder, Test Your games, the A/V screen titles ("Audio settings").
- Challenge Tower manual scrolling (fast-scroll shoulder buttons, browsing locked challenges) and the "completed"
  card state are untested - a fresh profile has only challenge 1 unlocked, so only the open auto-scroll was exercised.
- Fights: distance hum, health tones and F6/F8 done (tested in Practice). Not done: round timer, attack/
  projectile cues, which player is the user in 2-player, controller shortcuts for F6. Selecting "Online (F1)" in the game menu after hiding the port panel froze menu input once (bot, 2026-11-18).
- Practice character select says the P1 pick and P2 cursor together ("Scorpion. Sub-Zero"): make it
  "Scorpion chosen. Opponent: Sub-Zero".
- Hot reload after `count arm` can leave threads returning into the old DLL: core_stop now pins the old copy when
  threads are still inside; restarting the game is still the safest after count arm.
- The data/movelists files (from packages) are now only a fallback; the in-game move list is read directly.

## Release 1.0.0 on port 1.4.2 (2026-11-22)
- Port 1.4.2 (Vita costumes, practice recording, two players on one keyboard, portable.txt): installed with the mod's
  updater; the mod loads unchanged (plugin api 1, 6 hooks, ImGui found by pattern). Bot-verified on test saves: title,
  main menu, Training, Practice character select, Ladder screen, fatality named by callback (Split Decision + clip),
  F6 health in Ladder.
- Practice panels (imgui.c "Practice panels"): the frame data window (since 1.4.0) and the recording window (1.4.2)
  are always drawn in Practice fights. Before, they counted as "a port screen is open" (im_menu_on), which MUTED THE HUM
  in Practice since 1.4.0, and their text was read as screens. Now split_panels takes their lines out of the generic
  view (titles "FRAME DATA" / "RECORD THE OPPONENT", known line prefixes, bare numbers beside the frame data rows; the
  auto-sized windows' first frames draw lines away from the title, so lines are matched anywhere), im_menu_on only
  counts the rest. Recording: mode changes spoken (record start with a one-time Human hint, "Recorded 8.2 seconds",
  "Playing back[, in a loop]", "Playback stopped", "Loop on/off"). Frame data: F10, Shift+F10 auto (new result
  detected by the value's white flash, col >= FCFCFC). In Practice the mod leaves F5/F6 to the port (F6 with nothing
  recorded says so). Note: while recording, player 1's pad goes to the dummy, so the pause menu doesn't move until F5
  ends it (port behaviour). All verified by bot; hum measured in Practice with audiorec (-28 dBFS RMS).
- setup.ps1 (run by "MK9 Access launch.cmd" before mk9.exe; the cmd also passes --mk9_plugins=true so even a first
  start loads the plugin): forces mk9_plugins = true and mk9_update_check = false; adds user_data_root (game\saves),
  user_language "1" + mk9_online_language "en" when missing (1.0.1: forced ONCE per install even over a saved
  Spanish - the port's built-in default is user_language 5 and its first-start window saves Spanish if accepted;
  MK9Access\english_set.txt marks it done, so a later F2/toml choice is kept); when mk9_preset_detected is missing (fresh toml, before
  the port's hardware detect) writes the Muy baja preset + mk9_first_run_done = true (skips the port's 4-step
  first-start window: language/name/graphics/controller). Tested on the 1.4.2 shipped toml, the user's toml
  (unchanged) and no toml; idempotent; UTF-8 without BOM. Fresh install from the port zip + ISO not run end to end
  (7 GB extraction); the installer is a native Win32 window (buttons, progress bar).

## Options screens and keyboard layouts (2026-11-23, 1.0.2)
- `82a393e0` SetVariable(holder, path, char *text): Options > Gameplay values
  (`gameplay.optionN.optionText.var_valueTxt` "MEDIUM", "90") and the Button Configuration preset
  (`btnConfig.presetSlider.preset.var_GamepadPresetToggle`) are set this way, not with SetText. h_setvar stores them in
  the clip map and queues stop-5 focus events (value said after Left/Right on the row in focus, not on open).
- Gameplay Options: rows `gameplay.optionN` HighlightOn, label `.optionLabel.varLabel`; header
  `gameplay.header.var_titletxt` said when its SetText is new ("Gameplay Options. Controller Vibration, On").
  Was silent on Up/Down before (forum report 2026-11-23: "the menu where you configure subtitles").
- Button Configuration (Options > Controller), btncfg_event: rows `btnConfig.btnN` (label.var_text,
  buttonAnim.var_valueBtn "[X]" -> the key from mk9.toml's keybind_x + "X button"). Down from the preset enters the rows;
  pressing a button on a row gives it to that action (`btnN.selectionFlash` Trigger, the other action takes the old
  button, all values re-SetText, focus moves on) -> "Front Punch, G, A button. Front Kick, T, X button". Exit dialog no
  longer lists [Options] KOTHCONTROLS_* legend words as choices.
- keys.c, Shift+F12: port layout <-> original PC Komplete Edition keys (W A S D/arrows, T U G J, Ctrl throw, Space
  block, Shift flip, Tab tag, 1/Escape start, 4 back; G/Enter accept, J/Backspace back). Sources: VGTimes 2013 guide +
  shortcutposters.com (GameFAQs and the Steam guide refused automated fetches). The SDK's binds match modifiers exactly
  and a bare Shift/Control bind never fires (mnk_input_driver.cpp), so every key is written with Shift+/Ctrl+/Ctrl+Shift+
  variants and Shift/Ctrl as "Shift+Shift" / "Ctrl+Control" (SDL maps both sides to one VK). Applied live with
  rexruntimerd `rex::cvar::SetFlagByName` (string_views passed by pointer) on the game thread in h_get_state, and saved
  to mk9.toml; the previous binds go to MK9Access\keys_saved.txt (its presence = PC layout on). Bot-verified: live
  switch both ways, G accepts, Shift and Ctrl press LT / RB, Shift/Ctrl+Right still change a value. Not tried in a
  fight (X-Ray with Shift+Space follows from the same modifier variants).

## Game language (2026-11-23, 1.0.3)
- Ctrl+F12 / Ctrl+Shift+F12 (keys.c lang_cycle): user_language 1 en, 5 es, 9 pt, 4 fr, 3 de, 6 it, written to mk9.toml
  with mk9_online_language (es/en/pt; others en); the game reads it at its next start. The language in use is read at
  mod start with rexruntimerd `rex::cvar::GetFlagByName` (MSVC std::string returned through a hidden pointer: 32 bytes,
  data inline when capacity <= 15), so a `--user_language=5` command line counts too (handy for tests: the user's
  mk9.toml stays as it is).
- The game's 8-bit texts are Windows-1252 (Spanish accents garbled in speech before): game_text_utf8() converts
  Localize results, SetText, SetVariable and Coalesced values. load_coalesced reads Coalesced.<eng|spa|por|fra|ger|ita>.
  tidy() title-cases accented capitals (UTF-8 C3 80-9E). Ladder stats match [Ladder] RoundsLost/MatchesLost by key.
  Message-box choices joined with lang_or() ("Sí o No").
- Verified in Spanish by bot (test saves): title, main menu + descriptions, Fight menu, character select, difficulty,
  Ladder screen, pause menu, move list (English in the game too), quit dialogs, Options > Gameplay, Button
  Configuration; the switch both ways across a real restart. Still English: the mod's own phrases, fatality clips, the
  Fatality Tutorial name match (fatality_try compares English names). Other languages not tried.

## Story Mode audio description (2026-11-23, story.c)
- Story cutscenes are 64 pre-rendered movies, `game_root\Movies\mk*.wmv` (WMV3 720p 30 fps, 103 minutes; audio tracks
  ger, spa, ita, fre, eng - English is track 4). The game's own subtitle script with timings is `MK9Story.eng` inside
  Coalesced.eng: sections `[mk004]` named like the movie files, rows `n=startframe,endframe,text` at 30 fps (1441 lines;
  `[NIS_*]` sections are the short in-engine pre/post-fight scenes, not described).
- Data: `data/story/<movie>.txt`, one description per line `SECONDS<TAB>text`, placed in silences between subtitle
  lines. `tools/story/prep.py` writes `work/story/<movie>/lines.txt` (dialogue + gaps) and contact sheets (1 picture/s
  in and before gaps, 1/2 s otherwise) for writing; `tools/story/gen_story.py [movie...]` records Kokoro af_heart clips
  to out/MK9Access/story/<movie>_<n>.wav (speeds up to 1.45x to fit before the next spoken line, reports overruns) and
  rewrites cues.tsv; deploy.sh and package.py copy that folder. 638 clips, ~86 MB WAV. BRIEF.md in work/story holds the
  writing rules (major moments, looks with footwear on first appearance, no meta, 2.8 words/s).
- Runtime: the movie's name from the host open of `...\Movies\<name>.wmv` (MinHook on ntdll NtCreateFile; the port's
  file system opens it just before the codec starts - the port uses the same signal for its .bik pictures); the time
  from the XMV codec's GetOutput `82D25390` (the port's FFmpeg replacement; *r8 = picture time in ms, big-endian; time
  of the first picture = 0); Init `82D255C0` = new movie; Close `82D25280` = ended or skipped (clip stopped). A cue plays
  when the picture time passes it; it waits while the previous story clip still speaks (dropped after 2.5 s late).
  Verified 2026-11-23: start-up logos detected by name with a test cue at exactly 1000 ms; Story chapter 1 opening
  movie mk001_002_003 named and described from 3.2 s.
- Timing measured by loopback (tools/story/synccheck.py) over all of mk001_002_003: every clip landed 0.18-0.22 s
  early (the codec hands out pictures ahead of display), so story.c waits LAG_MS 200 after the cue time.
- The fight is loaded behind each Story movie (game state 8 with both fighters from ~3 s in), so the distance hum and
  health tones ran through the movies (user report 2026-11-23); fight_poll is off while story_playing().
  Not yet checked: whether the hum runs during the short in-engine NIS scenes before/after story fights.
- Names (user 2026-11-23): Raiden = RAY-den (ɹˈeɪdən), Liu Kang = Loo Kang, Kang as in bang (lˈuː kˈæŋ); fixed in
  gen_story.py and gen_fatalities.py LEXICON, all affected story clips and all fatality clips re-recorded.
- Writing was done by subagents from the contact sheets; fast fight beats can be misread from 1-2 s sampling
  (mk117's Sindel kills were wrong and were fixed from 0.5 s frames). mk109's subtitle row "You. You are not worthy"
  starts at 77.0 in the game's data but is spoken at 107.0.
- Other game languages: the movie plays that language's track; cues stay on the English timings (dubs mostly follow
  the same lip timing; not checked).

## Online play (2026-11-23, imgui.c + fight.c; released in 1.0.5)
How the port's online works (mk9-lauta docs/online/guia-jugadores.md): F1 window (tabs Rooms, Global chat, Profile,
Replays; Room once in one). Quick match / public / private room (6-letter code). Both press "I'm ready" -> the game
restarts itself as a session (--mk9_net_room, --mk9_net_role=host|guest); then the game's own 2 PLAYERS > Versus menus,
both pads drive the menus (lockstep), no pause in fights, CONTINUE? after the match. Username in game\online_name.txt
(BlindChallengerX saved 2026-11-23).
Fixed:
- Keyboard could not reach F1/F2 at all (the port only sets NavEnableGamepad; the name box could not be focused
  without a mouse). The mod sets ImGuiConfigFlags_NavEnableKeyboard (io at ctx+0x28 from rexruntimerd GetIO) every
  poll: arrows, Tab/Shift+Tab (in order), Enter/Space choose, Escape out. While a port window is open the port keeps
  all input from the game (GameMayRead), so keys don't move the menu behind.
- Unlabelled items: "text box. Enter to type in it" (wide, empty box), "list. Enter goes into it" (scrolling tables
  and chats are child windows: Enter goes in, then arrows), "picture button" (square). Item boxes come from ItemAdd.
- A focused button that disappears (Create private room -> the room opens) left Tab dead until an arrow press: after
  300 ms the mod moves NavId to the window's first button below the title bar.
- Table rows: a focused button gets the plain text of its row before it ("Sala de X, X, about 191 ms, playing, 7 min,
  Watch"), from the last "Label:" on the row. "· 7 min" dot dropped, "~191 ms" -> "about 191 ms", avatar letters
  (alpha 0xEB, one char) dropped, half-scrolled lines (middle outside ImDrawList._CmdHeader.ClipRect, +96) dropped.
- Screen changes: lines compared with digits folded (ping, online count, countdowns never re-read); a mostly-same
  screen speaks only its new lines with their row (chat messages, rooms appearing, status changes, tooltips) after the
  focused item; a new screen is said after 150 ms of settling (chats scroll to the bottom on frame 2: read once).
- Session corner (DrawSessionBadge, "vs <rival>", "<ping> ms - delay N", warnings): taken out of the generic reading
  (it muted the hum all session and re-spoke at every ping change). "Connected to <rival>. F5 reads the connection."
  once; Unstable connection / Waiting for X / Slow connection / desync said once (again only after 10 s gone);
  F5 with no port window reads the corner. Text-only windows (corner, toast) no longer count as "port window open".
- Guest = player 2 (netplay.h: host pad player 1, guest player 2): fight.c me_slot() from --mk9_net_role=guest or
  --mk9_net_join. Hum pan, health tones (mine/theirs), F6 order follow it.
Tested 2026-11-23: real lobby (name typed by keyboard, all four tabs, room list entered, private room made + left).
Local direct session (two copies, --mk9_net_host=7777 / --mk9_net_join=127.0.0.1:7777, --mk9_lobby_url=off, guest
scripted by --mk9_input_script_file): guest's mod read the synced menus, F6 "Sub-Zero 100. Scorpion 100" (own
first). A direct session has no corner (needs a lobby room): corner reading checked offline only (scratch harness
feeding frames to imgui.c). Windows Firewall asked about mk9.exe when the direct host listened (left for the user).
Open: King of the Hill / 2v2 four-PC sides (me_slot assumes guest = P2; KOTH LocalSide differs); checkbox state not
spoken (the text above it usually says it); typed characters not echoed by the mod (InputText text is not drawn via
the hooked AddText); attract-mode "Loading" from the title screen interrupts lobby reading.
1.0.5 also: the room code is spelled ("Room R V A U J K"; "Sala" too) and the port's own "Copy code" button (it copies
silently) is confirmed from the clipboard sequence number: "Code copied: R V A U J K. Paste it to the other player;
they choose Join with a code." ("Copy diagnostics" -> "Diagnostics copied."). F2 options also move by keyboard now.

## 1.0.8: forum report of 2026-11-24 (played on 1.0.6)
- First install: the port's installer window (mk9_installer.cpp) has BS_PUSHBUTTONs without WS_TABSTOP and no initial
  focus, so Tab reaches nothing (the player needed ViewPoint to click "Choose the ISO"). dist/install.ps1, run by
  launch.cmd in its console after setup.ps1: if no game files (toml game_data_root, game_root / assets\game_root /
  .nxpack here or in a parent, as mk9_app.h OnConfigurePaths), lists Mortal Kombat .iso files >= 6 GB (Downloads
  depth 3, Desktop, Documents, game folder, its parent), or B = WinForms OpenFileDialog, or a typed/pasted path
  (.iso or folder with default.xex); starts mk9.exe with MK9_TEST_INSTALL = that path (the installer's WM_TIMER starts
  copying by itself), pulls the console back to the front (AttachThreadInput + SetForegroundWindow), prints
  "Copied X GB of about 7 GB" every 15 s from game_root.partial and "[installer]" warnings from logs\mk9_*.log, exits 3
  when game_root\default.xex exists (launch.cmd then does not start a second copy). Tested end to end in workresh
  (port download + ISO install ~40 s + game start + mod speech); input piped, so the console-front step is untested.
- Hum "in the menu after minigames": (1) after a challenge's Success/Failure the game stays in state 8 with both
  fighters behind "Continue? Retry", so fight.c kept the hum on. fight_hold() on practiceHUD Success/Failure, released
  on [*] LOADING (Retry, Return To Tower), when the fight state ends or both fighters are back at full health.
  (2) minigame tones only stopped on lockIn/buildOff/Select/result: Quit from the pause menu left the meter tone or
  the Test Your Sight head tone on in the tower menu. Meter: silent when no meter frame for 1 s (paused), off after
  20 s; Sight: off when a head actor's class word changes or after 90 s, silent while paused; mg_reset() on tower
  card events and the main menu list. Verified: tone off 1 s after pausing Test Your Might, stays off in the tower.
- Pause menu > Controller Preset (tower and fights): Select opens mc_option_N.SubToggle.PresetSelector (value by
  SetVariable optionText.var_valueTxt "1".."3", arrows' BuildOn/BuildOff with target "PresetSelector.arrowLeft"
  relative to the SubToggle holder). menu.c preset_event: open "Controller preset 1. Left and Right change it, Select
  keeps it, Back cancels.", change "Preset 2" (80 ms wait so open/close replace it), close "Controller preset N"
  (Back restores the old value first). Verified both ways.
- Fatalities in the tower (challenge 5 "Training: Finishing Techniques"): its HUD shows the input as bracket strings
  like the Fatality Tutorial, so fatality_input_settext set g_tut_t and g_play_t (with no clip) and the callback name
  was skipped as "tutorial". Now only a played clip sets g_play_t, the callback is skipped only within 8 s of a clip,
  and g_cur_clip is cleared when a fight state starts. Verified: "Scissor Split" named + clip in challenge 5. In that
  challenge round 1 is a normal KO; Finish Him comes when Baraka's health is poked low and he is hit (bot:
  tools/tower_fatality.py, side-aware, walks to ~230 units = jump range).
- Online "the app unfocuses and becomes unresponsive", "could not get out of the room": tested with two copies on
  this PC (tools/duo.py: host = game\ on test saves, guest = workresh with name MKATest; post_key sends keys to the
  window not in front). Found and fixed:
  1. session.cpp Back() (end of session -> lobby) restarts the game without --user_data_root; the plugin's
     relaunch_for_saves then restarted it AGAIN, and that second copy (started by a windowless process) could open
     without the keyboard focus. MK9ACCESS_RELAUNCHED was also inherited by later children. Now every copy sets
     REX_USER_DATA_ROOT (toml value; the port applies REX_<CVAR> env before plugins, the command line outranks it), so
     the port's own restarts inherit the saves folder and no relaunch happens; the loop marker is cleared in the new
     copy; a bare-start relaunch calls AllowSetForegroundWindow(ASFW_ANY). Verified: session -> Back = one restart per
     copy, mod logs "saves: user_data_root = .../game/saves" in the Back copy.
  2. Escape at the top of a port window leaves NavId 0: Tab does nothing until an arrow. tab_revive (imgui.c): Tab
     edge with nothing focused in an open port window sends one Down. Verified.
  3. Tab into a text box activates it (ImGui); the hint said "Enter to type", and that Enter closed the box. Hint now
     reads ActiveId (offset from rexruntimerd IsItemActive, +14e4): "text box, typing. Type, then press Enter."
  4. Focus lost when the focused button disappears now goes to a labelled item at exactly the old position (I'm
     ready -> Not ready keeps the focus there), else the first button; a merely overlapping item (the rooms table
     header under a vanished "Leave the room") was in a child window where Tab is dead.
  Session corner message adds "To leave, press F1 and choose End the session." Leaving a room, ending a session from
  the host (guest hears "Session over... Back to the lobby in 6 s") and the room events (join, ready, leave) all
  worked by keyboard. Not reproduced: the foreground actually moving away on a single-copy PC (two copies on one PC
  share the foreground, so this test cannot show it).
- Krypt crash: port bug, machinebreak/mk9-lauta#19 (Lauta could not reproduce on 1.4.2 and asked for dumps, CPU, disk,
  whether the plugin writes game memory).
- Krypt crash rerun 2026-11-24 on port 1.4.2 (tools/krypt_crashrate.py 4): mod unloaded 2 crashes of 4 (write 0x8210DA68
  at mk9.exe+0x263AFB4 sub_8280F3D8+0x11E4; writes 0x78780080/0x78780000 at +0x2F99091 sub_8294B270+0xD51), mod loaded
  0 of 4. crash_*.dmp were 0 bytes (the script kills the game 30 s after Select). Comment for #19 drafted in
  work\drafts\lauta-issue19-comment.md (posted 2026-11-24). Installer Tab bug filed as machinebreak/mk9-lauta#24.

## 1.0.12 released 2026-11-25
Stage fatalities (6 stages) + Klassic Fatalities + Kratos + Babality named/described; round winner and result menu
read again. GitHub v1.0.12, commit 8776e96, zip 820 files, Defender clean; a 1.0.11 scratch folder self-updated from
GitHub (settings.txt + mk9.toml kept). Zip recycled from Downloads after upload.

## Nightly report bugs of 2026-11-26 (worked 2026-11-27; deployed, not committed or released)
- Fatality Tutorial "hangs after Continue" (Liam, Quan Chi Beat Down / Freddy's first): reproduced ONCE in 17 tries
  with the mod (Freddy, test saves): the port opened FreddyKrueger_Fatality1.xxx, read 0.2 MB and never finished; no
  cinematic, no Fatality1CinemaPostLoadCallback, the game timed out to "Continue? Retry" ~32 s later and Retry then sat
  on the loading dragon forever (game still at 60 fps). Port log difference: XGIUserWriteAchievements 44/4/43 came, id 24
  (2.5 s later in every good run) never did. 10 later rounds (Freddy x5, Quan Chi x5) + Select A New Fighter, an empty
  profile, and one run without the mod (--mk9_plugins=false) all worked. Looks like the port's package loading (same
  family as the Krypt-load crash, #19), not the mod: the hooks around it only read. Before 1.0.10 the mod described on
  the tutorial's input display, so a player heard the description even when the cinematic never loaded.
- Fixed: the Continue? menu after a tutorial fatality was held back as fight speech ("QUIET (fight): Continue? Retry"):
  Freddy's cinematic never puts both actors on one position until the Continue menu, so Finish Him never ended. Now a
  Fatality*/BgndFatality*/Babality callback in state 11 ends Finish Him ("fatality: cinematic loading"). Verified.
- Fixed: character select row 7 is a strip that scrolls left past the grid with its own Highlight1-5 (Cyber Sub-Zero,
  Skarlet, Kenshi, Rain, Freddy/Kratos share slot 5), read as "row 1/2, column N". Now "row 7, column 1" (Cyber
  Sub-Zero) and "row 7, N left of column 1" by the fixed order. Verified.
- Tower ending clicks (TheUnseeing): the game looks up [<Char>_ladder] / [ui_e_<Char>] (timed ending subtitles),
  [Endings] and [Kredits]; menu.c ending_section() -> fight_ending(): cues held and speech free until the fight state
  ends (health refills don't release it); those sections are quiet (the ending is narrated). NOT verified: no Ladder
  played to the end yet. menudebug.txt in MK9Access turns text logging on from the start for that run.
- Stage fatality in the Challenge Tower: Foul Ball = challenge 25 (Nightwolf vs Sonya, The Dead Pool; Master of Ice is
  in TowerBlock44). Skipped to it on the test saves (koins 74061 left); the bot's Down Down Down Block never landed the
  stage fatality (3 tries, gap 89 and ~170, then the challenge failed), so the tower path is unverified. The report was
  most likely from 1.0.11, which had no stage fatalities at all.
- Controller dead after an online drop: a session's end always restarts the game (session.cpp Back) with
  --mk9_online_show=true; that copy opens F1 itself, and while it is open the port gives the game a neutral pad and no
  keys (mk9_overlay_input.cpp GameMayRead). If the new window opens behind another one, SDL drops gamepad events
  (SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS unset), so even Back+Y can't close F1. Mod: keys.c online_return_poll
  raises the window for 20 s if it is not in front and says "Online session over. The online window is open ... press
  F1, or Back and Y"; plugin.c sets SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1 for every copy started from a copy (session
  restarts, back to the lobby, saves relaunch) and launch.cmd sets it for the first. Message verified by starting with
  --mk9_online_show=true; the raise path (window behind) and the pad in the background not tested.
- RE: `hook off|on ADDR` switches one of the mod's guest hooks; fight.c logs every game state change.
- Bots: stop pressing keys when the fight state ends (a hammering loop cycled the tower Failure menu for 30 s and the
  user closed the game).

## Joining rooms by code (2026-11-27, user request; deployed, not committed or released)
- Text boxes: ImGui::InputText in mk9.exe matches the DLL's copy for 10 bytes only (other stack frame) and
  InputTextEx's prologue matches 5 functions, so InputText is found through the port's "##code" label: the first call
  after its LEA (exe+471c380 on 1.4.2). Hooked; its buffer pointer is tagged on the box's ItemAdd (ImItem.buf) and read
  with ReadProcessMemory. Typed text is not drawn through the hooked AddText (inlined), so this is the only way in.
- Said: the box's contents when it's reached ("text box, has A B C" / "empty", kept out of the compared item text so
  typing doesn't re-read it); a room-code box mentions a 4-8 letter/digit code on the clipboard ("Control V pastes
  it", or "Control A ... then Control V replaces it" when the box isn't empty; the clipboard is only opened when the
  item is spoken, never per frame). While typing: each character, "<c> deleted", "Box empty", "Box has ..." after a
  replace, and a paste after earlier text: "Added to what was there. The box had X Y, now it has X Y 3 V 5 T B 2.
  Control A then Control V replaces it all." The Join button reads the box: "Join with a code: 3 V 5 T B 2, Join".
  Enter in a box doesn't re-read it.
- Join result (status lines from room.cpp/i18n.cpp, English/Spanish/Portuguese): guest "In X's room" or host
  "Opponent in the room" = rising chime (523/659/784 Hz soft); does not answer / already has two players / already
  full / code must have 4 to 8 = low falling pair. Only on a change in a window already showing; 3 s apart. Then,
  queued after the screen's own reading: "Joined X's room" (guest) / "Could not join. Room Z Q 7 X K 2 does not
  answer" (the failure status was not read before: the tab change swallowed it). A wrong code fails after the port's
  10 s (kJoinFor).
- Tested on the real lobby: a made-up code ZQ7XK2 (paste after ABC, Ctrl+A replace, Backspace, failure sound + words
  after 10 s), then two copies (host = game on test saves, guest = a temporary work\fresh with game_root and costumes
  as junctions, own saves, name MKATest; removed after): host made a private room, Copy code, guest pasted after "XY",
  replaced, joined: chime both sides, "Joined BlindChallengerX's room"; left and joined again. Sounds not heard by
  the user. A cheap guest copy for duo.py: junctions instead of install.ps1 (remove them with rmdir before deleting).

## 1.0.13 released 2026-11-27
Room joining (text boxes read, paste warning, clipboard code, join chime / fail pair + spoken result), online drop
recovery (F1 explained, window raised, SDL background pad events), tutorial Continue menu, row 7 strip, Ladder ending
hold (unverified in game), README online section. Commit c03281f, GitHub v1.0.13 (820 files, Defender clean); a 1.0.12
scratch folder self-updated from GitHub (settings.txt + mk9.toml kept). Zip recycled from Downloads after upload.
Note for update tests: a scratch folder without mk9.exe takes the first-install path (port download) first.

## Settings menu and combo readout (2026-11-27, after TBlaze's MKX Access; deployed, not committed or released)
- Reference: TBlaze's MKX Access (github.com/ItsTBlaze/MKX-accessibility, MIT), cloned to Downloads\MKX-accessibility
  (TBlaze). Its ideas taken: an accessibility menu with every setting and per-sound previews, a combo readout, a 75 %
  health warning. Still open from it: X-ray / meter sounds, a wall (corner) cue, a "plus and minus only" frame data
  mode, a mute key, Extras (bios, stats).
- Menu (src/a11ymenu.c): F4 (Insert was tried first: NVDA and JAWS swallow Insert, it never reaches the game), or
  Back + A on a controller (port: Back + Y F1, Back + Start F2, Practice Back + LB / RB / X / left / right). 13 items:
  distance cue, its volume, health tones (off / 50+25 / 75+50+25), attack height sounds (Enter = learn), combo readout
  (off / in Practice / in every fight), speech during fights, descriptions, voice volume, frame data in Practice,
  keyboard layout (keys_toggle), game language (lang_cycle), overall volume (0-100 in tens, g_master = 1.2 x %), close.
  Up / Down (W / S), Left / Right (A / D) change + preview (distance cue 1.3 s at middle distance, a health tone, a
  knock, 3 s of a fatality clip), Enter / Space / J plays, Home / End, Escape / Backspace / K / B closes. Settings in
  fight.c's settings.txt (combo_readout=, volume=, frame_data_auto= added). While open: keys.c's message hook drops
  every key-down (queued to the menu), pad.c gives the game an idle pad until every button is released after closing,
  and a held Back hides A from the game; fight cues hushed except previews (s_preview_until).
- Krypt keys moved: Shift+F4 koffins in view, Ctrl+F4 pings (were F4, Shift+F4).
- Practice on port 1.4.4: plain F8 is the port's (mk9_practice_record.cpp: mk9_practice_record_guard stand / crouch /
  none); the mod steps aside and says "While recording, your fighter blocks standing" etc. (keys.c practice_guard_say
  reads the cvar 150 ms later). Shift / Ctrl / Alt + F8 key-downs are dropped before ImGui so they stay the mod's.
- Combo readout (fight.c): the combo counter's numbers don't pass the text hooks; a landed contact while the victim
  reels (action kind 0x40-0x5F except 0x4F: 0x46 hit, also through a launcher's air time and knockdown; 0x62 getting
  up; 0x00 free) adds to the combo; damage = victim health before the first hit minus now; said when they are free
  for 2 polls and 150 ms after the last hit. Verified on the dummy: 2 jabs "2 hits, 8 percent", jab "3 percent", two
  jabs apart two readouts, uppercut "12 percent". Not tried: juggles with several hits, the opponent's combos ("Took").
- Fixed while testing: fight.c used -1 in s_dealt as "not known", but the dealt value goes negative in Practice after
  the dummy's health refills (-0.13 rising), so every hit after a refill went unheard (no knock, no combo). Now
  s_dealt_ok. tools/mk9.py reads the guest base from the log (port 1.4.4 moved it to 0x200000000); snap.py follows.

## 1.0.14 released 2026-11-27
Settings menu (F4 / Back + A), combo readout, 75 % health tone, Krypt keys Shift+F4 / Ctrl+F4, Practice F8 left to the
port, Practice refill bug fixed. Commit a73bf09, GitHub v1.0.14 (820 files, Defender clean); a 1.0.13 scratch folder
self-updated from GitHub (settings.txt + mk9.toml kept). Zip recycled from Downloads after upload.

## Controller button: "View", not "Back" (2026-11-27, user)
"Hold Back and press A" read like holding back (away from the opponent). Everything the player hears or reads calls the
button the View button (README explains it once: Back on a 360 pad, Share / Create on PlayStation): the online-return
message, the button-config name ([Select] / [BACK] tokens), and the port's own Practice panel text ("BACK +" swapped to
"View +" in imgui.c add_text, same length). Release notes of 1.0.13 and 1.0.14 edited. Deployed, not committed or
released (the 1.0.14 zip's README and online message still say Back). Not done (user chose rename only): ignoring
View + A during live fights.

## Spanish audio descriptions (2026-11-27, promised on Discord after a Spanish forum request; deployed, not committed or released)
In a Spanish game (user_language 5) the mod loads `MK9Access\story_es\` and `MK9Access\fatalities_es\` instead of
`story\` and `fatalities\` (story.c g_sdir, fatality.c g_fdir; falls back to English when the folder is missing). Screen
reader mode (Alt+F12) says the Spanish text from the same files. Fatality names stay English (the Spanish game shows
its move list in English, and the tutorial match compares them); the inputs are said in the game's Spanish words
("Adelante, Abajo, Adelante, Puñetazo posterior, corto alcance"), stage fatalities as "Fatality de escenario, El Foso"
with the game's Spanish arena names. Babality and the mod's other phrases are unchanged.
- Voice: Kokoro ef_dora, espeak "es" (Castilian, like the game's own Spanish text and dub: the text uses vosotros;
  movie tracks are ger/spa/ita/fre/eng). tools/es_voice.py holds the voice, a name lexicon (Johnny Cage = "Yoni
  Keich", Sub-Zero = "Sab Ziro", Raiden = "Réiden" after the user's RAY-den, Liu Kang = espeak's "Li-ú Kang"; espeak
  alone says "Xoni Caje", "Sub-cero") and the Spanish input words. Spanish is never sped past 1.3x (at 1.45x Whisper
  heard "Liu Kang le da la espalda" as "No, no, no") and keeps 40 ms before the first sound (soft K/T were trimmed).
  LANG = "es-419" there switches to Latin American pronunciation.
- Fatalities: data/fatalities_es.tsv + data/stage_fatalities_es.tsv (translated 2026-11-27) ->
  `python -I tools/gen_fatalities.py --es` -> out/MK9Access/fatalities_es (index.tsv keeps the English raw input in
  column 5 for motion matching).
- Story: the Spanish dub has its own timing (869 of 946 subtitle rows differ from English, mostly by tenths of a second,
  some by seconds). tools/story/voice_track.py finds where a dub's voice speaks from the movie itself: every movie
  carries five dubs over the same music and effects, so the quietest of (Spanish minus each other dub) is loud only
  while the Spanish voice speaks (-18 to -30 dBFS vs -50 to -120 in silence; matches MK9Story.spa rows). Cached in
  work/story_spa/voice/. tools/story/es_sheets.py keeps that voice only inside Spanish subtitle rows (+-0.6 s; voice
  outside rows is fight grunts, which the English cues also talk over), re-fits each cue (keeps the English time unless
  it falls in Spanish speech, then moves up to 3 s to whichever side has more room) and writes worksheets with room and
  a word budget (3 words/s) to work/story_spa/sheets/. Translated by four subagents with work/story_spa/BRIEF_ES.md
  (game's own Spanish terms: la Tierra, el Mundo Exterior, el Infierno, los Dioses Antiguos...) into data/story_es/
  (631 cues; 6 English cues sat inside Spanish speech and 1 more had no room: 5 folded into a neighbour, 2 dropped,
  marked with comments). `python -I tools/story/gen_story.py --es` records out/MK9Access/story_es (+ cues.tsv), fitting
  each clip before the next Spanish spoken line; 7 short lines that still ran over were moved into the silence just
  before them (mk001 322.5, mk004 31.0, mk010 0.05, mk040 267.7, mk117 177.05, mk122 66.1, mk126 8.4). mk021 107.6
  runs 0.2 s onto a breath.
- Check: `python -I tools/whisper_check_es.py fatalities|story` (faster-whisper base, Spanish, scored letter by letter
  after folding sound-alike spellings: base glues short words, "Jade Lopatea"). Fatalities 74 clips mean 0.98, none
  under 0.75; story 631 clips mean 0.96, 5 under 0.75, all names Whisper turns into Spanish words ("Quan Chi y Noob
  Saibot" -> "cuando sí, no se ha ido").
- VERIFIED 2026-11-27 in game on the test saves with `--user_language=5`: log "story: 631 described moments
  (story_es)", "fatality: 67 entries (fatalities_es)"; Story chapter 1 movie mk001_002_003 recorded by loopback
  (`synccheck.py --es`, fixed for cues.tsv's text column): all 38 Spanish clips heard within 0.03 s of their cue,
  none over the Spanish voice. Fatality Tutorial (Scorpion): "Split Decision. Adelante, Abajo, Adelante, Puñetazo
  posterior, corto alcance."; performed -> "Split Decision" + the Spanish clip (189391 frames); screen reader mode said
  the Spanish text; descriptions setting put back to voice. Not heard by anyone: voice quality, name pronunciation,
  the stage-fatality phrase.

## X-ray sounds, Nekropolis, fighter looks (2026-11-27; deployed, not committed or released)
- Super meter: float 0-1 at GAMEINFO + p * 0xC8C + 0xE1C (mk9-lauta's "info +0xC14"; the info block is our player
  block +0x208, name at info +2404). Bars at 1/3, 2/3, 1 (0.333 = one bar, 1.0 = X-ray icon lit). A write does not
  stick (the game keeps its own copy). fight.c xray_poll: three rising notes when it reaches 1.0 (mine 784 Hz in the
  middle, the opponent's an octave lower from their side); full when first seen = no sound. Verified with Practice >
  Super Meter: Full (Accept with J; Back throws the change away). F6 adds "1 bar" / "X-ray ready". Menu item X-ray
  ready sounds (settings xray_sounds=).
- Combo readout damage now rounded down (the game's counter said 7 % where lroundf said 8).
- Extras > Nekropolis: statue row (Left / Right, names read), Select = menu (View Stats / View Character Bio / View
  Alt Character Bio: optionN gotoAndPlay "Focus", now a focus verb), stats page = SetVariable
  charViewer.stats.Stat_Group.statsN.title / .masterInfo + iconN NoMastery, read as one page (menu.c stats_say; "-alities"
  -> "finishing moves", HH:MM:SS -> hours and minutes). Bios were cut at 511 bytes (LocCall.val[512]): now 1024 (bios up
  to 736). clip_title skipped "stat_group" (the stats rows were taken as the statue row's title: "Victories - 0.
  Raiden"). Gallery (I): Character Art / Environment Art / Music / Design, items read by name; "1/2" counts not read.
  Kredits stay quiet (ending_section).
- Fighter looks (data/fighter_descriptions.tsv -> MK9Access, packaged): 31 characters photographed in the Nekropolis
  viewer (zoom out = W/S held, camera down = right stick: `pad rsdown`, rotate = `pad rsright 1200`; shots in
  work\charshots), described by frame-describer agents, Kratos from his select portrait (his lower body from his
  usual look, not seen). Default costumes only. Said after resting 2.5 s on a fighter (not on the pick line) and on F6
  at character select (game state 7); menu item "Fighter looks at character select" (F6 only / also after resting).
  Verified in Practice's select: Sheeva after resting, a quick pass skipped, F6 repeats.
- Spanish audio descriptions: a separate session works on them in this folder at the same time (story.c, fatality.c,
  tools/story, data/*_es); its changes are uncommitted too.

## 1.0.15 released 2026-11-27
Spanish audio descriptions (story + fatalities), X-ray ready sounds, fighter looks at character select, Nekropolis
bios/menu/stats, "View" button naming, combo damage rounded down. Commit 42580a0, GitHub v1.0.15 (1529 files, 198 MB,
Defender clean); a 1.0.14 scratch folder self-updated from GitHub (settings.txt + mk9.toml kept, story_es 632 and
fatalities_es 76 files arrived). Zip recycled from Downloads after upload.

## Forum reports 2026-11-27 evening (released as 1.0.16)
- "F4 closes the game when started with the .cmd" + "keys don't work at first start until I switch away and back":
  reproduced with the real launch.cmd: Windows has the game window in front with the focus, but SDL missed its focus
  and drops every key (Press Start ignored J / Enter, the attract demo ran). Posting WM_KILLFOCUS / WM_ACTIVATE
  inactive, then WM_ACTIVATE active / WM_SETFOCUS cures it. A kick 1 s after the window is in front is not enough (SDL
  lost it again before the title; kicks at 3 s and 15 s failed, the title came at 29 s), so keys.c keys_focus_kick also
  runs when the title localizes [PlayerSelect] PressStartXbox (at most every 10 s). Verified: launch.cmd start, J at
  Press Start opens the main menu. The F4 close was not reproduced; likely SDL's Alt+F4 with its Alt state stuck after
  the player's Alt+Tab around the dead-keys start: F4 key-downs never reach the game now unless Alt is really held
  (keys.c hook), so a real Alt+F4 still closes it.
- Kombat Kodes (forum question): versus screen KodeContainer "Showing", KodeContainer.KodeEntry.KodeBox0-5
  gotoAndStop(frame), frame 1 = icon 0; boxes 0-2 player 1 (U / I / J = front punch / back punch / front kick), 3-5
  player 2 (numpad 7 / 8 / 4 with the second keyboard player). menu.c kode_event says "Player 1: 4 6 6" after each change.
  The versus screen lasts about 3 s; whether the game's kode name ([KombatKodes]) is read once a kode works was not
  seen (100-100 showed nothing; 466-466 did not fit in time).

## Moved game folder split the saves (forum report 2026-11-27, "0 koins in the Krypt"; released as 1.0.17)
setup.ps1 wrote the full "<game>/saves" path into mk9.toml once (Add-Key) and never again. After a player moved or
renamed the game folder, launch.cmd saved in the new folder (`%~dp0saves`) but a bare mk9.exe start (and the
REX_USER_DATA_ROOT the plugin hands to port-started copies) used the old path: an empty profile, 0 koins.
Fix (released in 1.0.17): plugin.c `stale_root_fix` and setup.ps1 use <game>\saves when the toml value ends in
`saves` and its parent folder holds no mk9.exe; a hand-picked folder (other name, or next to an mk9.exe) is kept.
Tested: setup.ps1 in scratch folders (stale -> fixed, same and custom kept); real bare start with a stale line ->
log "names a folder without the game (moved?)", relaunched with game\saves. The reporter's actual cause is not
confirmed: other candidates are "Continue without saving" at the profile question, or a game folder Windows won't let
the game write to. MK9Access\MK9Access.log line "saves: user_data_root = ..." shows the folder each start used.

## 1.0.17 released 2026-11-27
Moved game folder no longer splits the saves (section above). Commit d26577c, GitHub v1.0.17 (1529 files, Defender
clean); a 1.0.16 scratch folder self-updated from GitHub (settings.txt + mk9.toml kept). Zip recycled after upload.

## Challenge Tower 29 "Ancestral Light": light cue (2026-11-28, forum request; released in 1.0.18)
Request: "challenge 29 or 30 with Nightwolf and Scorpion, you must hit the opponent in a lit place; I can't do it,
the place is visual". It is challenge 29 (TowerBlock5, tower.mko): "Opponent only takes damage within the cone of
light." Tools: work\tower_unpack (ue3unpack of TowerBlock*.xxx; TowerBlock5 holds p_cone_mover,
ancestral_light_mission(_intro, _damage_callback)).
- What did NOT work: the cone actor (class vtable 820bba20, in the world actor list TArray at 0x83422D0C {ptr,
  count, max}; Location at actor +0xDC depth / +0xE0 x / +0xE4 height, Rotator +0xE8/+0xEC) is a searchlight that
  sways and often sits on Nightwolf; neither its x nor its aimed point predicted which hits did damage (62 bot hits).
  The beam on screen does not sit at its x either. Don't redo that.
- What works: the script's static data. Script object = r3 of the by-name lookup 82A10380 (any "ancestral_light_*"
  or "p_cone_mover"); [script + 0x84] = static data; + 0x27C = the light spot's X (float, same units as fighter
  actor +0xE0); + 0x284 = 7.47 while it shines, 0 for about a second when it moves. Every 10-15 s the spot becomes
  the opponent's (sometimes Nightwolf's) position at that moment. A hit does damage when the opponent is within
  about 133 of the spot: all 18 damaging hits were <= 137 away, all 44 others >= 129 (two edge cases). Script VM
  notes that got there: handler words in the bytecode are 82A12118 native call (native address follows), 82A17200
  call a script function, 82A11430 float subtract, 82A11C38 less-than, 82A120C0 jump if false, 82A120F0 jump;
  operands 0x8000000N = imports (table [script+0xA0], entry idx*16-8 -> storage), 0x40000000|off = static data,
  else a local. Hit outcome: a non-damaging hit still shows the hit reaction (kind 0x46) but the attacker's +0x3014
  dealt does not rise, so the height knocks only play for hits that count.
- towerlight.c: shimmer tone (slot 5, sine 784-1568 Hz, tremolo 0.25) panned by spot - my x (width 200), pitch by
  the opponent's distance to the spot; in at < 115, out at > 130, held 150 ms, chimes at most every 0.6 s; three
  notes when the spot moves; quieter while it moves; one spoken explanation per game start 7 s after the load.
  Reset on tower card / main menu (mg_reset). Verified by bot on the test saves (see the file header); unheard.
- Test saves: tower skips were NOT kept after the game was closed (back at challenge 7): skip with U then J on
  each card (150-600 test koins each). The bot loop must stop when the player is down (health poke otherwise kept
  it pressing keys on the Continue menu).

## 1.0.18 released 2026-11-28
Ancestral Light cue (section above). Commit b6d05c3, GitHub v1.0.18 (1529 files, Defender clean); a 1.0.17 scratch
folder self-updated from GitHub (port downloaded first: an empty scratch folder takes the first-install path). Zip
recycled after upload.

## First install could not get the port (forum report 2026-11-28, ROG Ally; released in 1.0.19)
Report: launch.cmd said "MK9 by Lauta could not be downloaded" on the player's PC and ROG Ally, and still said it after
they downloaded the port by hand. Exact console text not seen. Found and fixed, all tested in scratch folders:
- A folder name with [ ] broke every PowerShell step: Resolve-Path, -Path, Invoke-WebRequest -OutFile, Expand-Archive
  and Start-Process all read [ ] as a wildcard. mk9update.ps1 now uses -LiteralPath, [IO.Path]::GetFullPath,
  Net.WebClient.DownloadFile and IO.Compression.ZipFile; install.ps1 starts mk9.exe with Diagnostics.Process.
- PowerShell in Constrained Language mode (Smart App Control, AppLocker, security programs) made mk9update.ps1 exit 0
  without a word (the [IO.File]::Open lock threw and was caught). launch.cmd now says the language mode when it is not
  FullLanguage, and the lock failure is printed on a first install.
- Downloading by hand: Windows' Extract All puts the port in a "mk9-lauta-v1.4.4-windows-x64" folder inside the game
  folder, so mk9.exe was never next to launch.cmd. launch.cmd now moves a mk9-lauta* subfolder up (robocopy /MOVE; only
  that name, never other folders) or unpacks a mk9-lauta-*windows-x64*.zip from the game folder or Downloads (tar.exe;
  handles the port zip's backslash paths).
- Fallback when PowerShell cannot download at all: curl.exe (tag from the releases/latest redirect) + tar.exe.
- TLS 1.2 forced in mk9update.ps1 (harmless where it is already the default).
launch.cmd is now goto/call based with CRLF line endings (labels need CRLF). Tested: plain folder, "[Ally]" folder
(fresh install + port 1.4.3 -> 1.4.4 and mod 1.0.17 -> 1.0.18 self-update), port unzipped in "mk9-lauta-... (1)",
port zip in the folder, no PowerShell on PATH (curl path). Constrained Language mode itself could not be simulated for a
child powershell (__PSLockdownPolicy had no effect here); the in-session CLM run showed the silent exit.

## 1.0.19 released 2026-11-28
First-install fixes (section above) + README install text. Commit 675f9bf, GitHub v1.0.19 (1529 files, Defender clean);
a fresh "[Ally]" folder from the published zip installed the port through launch.cmd, and a 1.0.18 folder self-updated
to 1.0.19 from GitHub (new launch.cmd arrived). Zip recycled after upload.

## Challenge Tower audit (2026-11-29, user: "challenge 33 is not read" + "look for more like it")
Guide used for the list of special challenges: accessiblegaming.wiki MortalKombat/MK9ChallengeTowerGuide (all 300).
- RE tool: with menudebug on, every script function the game looks up by name in a tower session is logged once as
  `SCRIPT <name>` (menu.c menu_lookup_name, from fatality.c's lookup hook 82A10380). The challenge's entry function is
  looked up right after `mission_init` (`pulling_my_strings`, `healing_light_mission`, `ancestral_light_mission`):
  that is the clean way to know which challenge runs. Its helpers (p_cone_mover, p_pulling_my_strings_qte) are mostly
  called directly, not by name. Script names per tower block: python over work\tower_unpack (lowercase identifiers).
- 33 Pulling My Strings (Kano vs Quan Chi, "Perform 5 of the displayed commands"): one button at a time on the practice
  HUD: SetText practiceHUD InfoBar text "[FK]" + InfoBar On, then a lone [TutorialMissions] "[FK]" Localize; a new one
  every 2 s, shown about 1 s; a right press plays `TaskSuccess` on the prompt clip (and the next comes 2.5 s after), a
  wrong one just closes the prompt; about 10 prompts, then Failure if fewer than 5. The mod dropped lone
  [TutorialMissions] lookups (training display refresh). Now, when the entry function was `pulling_my_strings` or
  `puppet_master*` (towerlight.c tower_qte), the button is said at once ("front kick", "flip stance" = [L2], "tag",
  "throw", "block") past the fight silence, and TaskSuccess plays a two-note chime climbing C6 D6 E6 G6 C7.
  Verified by bot (tools/tower_qte.py): 5 of 5 answered from speech alone -> Success, 200 koins; --wrong -> Failure.
- 40 Healing Light: light cue now follows the player (kind 2 in towerlight.c), spot at data + 0x160. Bot saw
  "me in the light (47 from it)" / "out (165)". Heal radius measured (tools/tower_heal.py, health poked to 0.6): health
  rose at 1-142 from the spot, so 29's 115 in / 130 out margins hold.
- `poke ADDR VALUE` reads VALUE with strtoul base 0: hex needs 0x (`poke 833d1d8c 0x7a120`). Without it "3f19999a"
  writes 3 (a dead fighter) and "7a120" writes 7 koins. tower_heal.py / tower_fatality.py fixed 2026-11-29.
- 278 Seek The Warmth (kind 3, `seek_the_warmth*`): spot at data + 0x154 (shine + 0x15C); bot healed at 0-130, never
  at 144+; cue in/out verified in the log. Its hint adds "Outside it you lose health."
- tools: tower_skip.py N [--here] [--noplay] skips with test koins (poke 833d1d8c/833d1d90 for more); after a mod
  hot-reload g_tower_session is 0 until a tower card is shown again (Return To Tower, move the card).
- Task lists (Puppet Master "Hit Goro 0/10", Low High "Leg Hits 0/5" + "Jump Kicks Landed 0/8" + "Defeat Opponent",
  and every challenge with a checklist): SetVariable `listHUD.listN.task.varText`; a finished item loses its count and
  plays `listHUD.listN.gotoAndPlay check`. Before, only the names ([TowerMission] *_TASK_ITEM) were said, never the
  targets or progress. Now (menu.c stop 6): the built list is said once as "Tasks: Leg Hits 0 of 5. Jump Kicks Landed 0
  of 8. Defeat Opponent." (the *_TASK_ITEM lookups are dropped), and each count rise as "Hit Goro 3 of 10", past the
  fight silence. Verified: 286 counts 1-9, then "Mind Control: back, forward, front kick", the bot did the motion from
  speech -> Success (tools/tower_puppet.py); 277 list read (the bot landed no leg hits, so its counts are unseen).
- 287 Mirror Realm: "Your controls have been mirrored" is read in the objective; nothing more needed.
- Still to check (visual-only by the guide; not run yet): falling hazards 51 Rain Of Ice, 100 Meteor Kombat, 212 Total
  Chaos, 242 Shokan Inquisition, 262 Brother On Brother, 297 Lock On (missile marks), 92 Storm Front, 117 Power Up
  (items to catch); floors 141 Magnetic, 154 Home Team (exploding), 176 Floor Of Flame; colour states 152 Together
  Forever (Smoke red), 209 Orange You Glad (blue/orange Shao Kahn), 219 Red Light Green Light, 221 Lord Of The
  Netherrealm (red zombies explode), 281 Rock Your World (eyes glow); bucket throws 61 Carnage Carnival, 265 Grenade
  Toss; darkness 143; Test Your Sight cups/skulls tables (42, 102, 192, 246, 270...). Script names per challenge are in
  work\tower_unpack (e.g. orange_you_glad_i_came_proc, p_carnage_carnival_bucket_manager, p_lightning_storm).

## 1.0.20 released 2026-11-29
Challenge Tower audit work (33 prompts + chime, 40/278 light cue on the player, task lists with counts, 286 motions)
plus README text. Commit d77a784, GitHub v1.0.20 (1529 files, Defender clean); a 1.0.19 scratch folder (dummy mk9.exe,
so no port download) self-updated from GitHub by a hand run (settings.txt + mk9.toml kept). Zip recycled after upload.

## Update "could not be installed" (report 2026-11-29, 1.0.21, deployed, unreleased)
A player heard "The MK9 Access update to version 1.0.19 could not be installed. It will try again when you close the
game." No log came with it. Reproduced in a scratch 1.0.18 folder (dummy mk9.exe = PING.EXE): the old install copied
all 1529 files with backups after the close (about 6 s on this SSD, longer on slow drives); starting the game again
during that time (which "It installs when you close the game" invites) locks the mod's DLLs -> "being used by another
process" -> failed. Worse, the rollback could not put back a DLL the new game had open (mixed 1.0.18/1.0.20 files; the
plugin/core interface is unchanged since 1.0.17, so it still starts). Other possible causes stay possible (security
program, Program Files/Documents rights, full disk): the player's update.log line would say.
Fixed in mk9update.ps1 + mod:
- only changed files are copied (same size + LastWriteTimeUtc = unchanged; zip extraction and File.Copy both keep the
  time, unchanged files keep it from build to build): 1.0.18 -> 1.0.21 copied 7 files; all 1529 hash-equal after.
- [IO.File]::Copy with 5 tries over ~3 s for a passing lock (virus scan, Windows still closing the game).
- a lock that stays while the game runs again ('inuse'): files put back, status back to "ready X", the same updater
  waits for that game to close and installs then (up to 20 rounds; the new game's updater can't take update.lock).
- the plugin is copied first again (the old sort by leaf name also matched MK9Access\MK9Access.dll).
- MK9Access\installing.lock is held (no sharing) during the copy; plugin.c wait_for_update_install holds the core load
  until it opens (max 60 s), so a game started mid-copy never loads a half-copied MK9Access.dll.
- real failures write "failed X <reason>" (inuse/denied/virus/disk/other from the HResult); update.c speaks the reason
  and points to update.log. Older cores ignore the third word.
Tested: restart mid-install (game B + DLLs held open) -> "the game was started again", status ready, installed 2.9 s
after B closed; write-denied install.ps1 -> "failed 1.0.21 denied", plugin put back; real game with installing.lock held
8 s -> core loaded 0.2 s after release. Players on 1.0.20 and older still run the old updater for the step to 1.0.21.

## 1.0.21 released 2026-11-29
The update install fix above. Commit 39ea2d4, GitHub v1.0.21 (1529 files, Defender clean); a 1.0.20 scratch folder
self-updated from GitHub (old updater, so all 1529 files copied; settings.txt kept; new mk9update.ps1 in place).
Zip recycled after upload.

## F2 Quality presets (report 2026-11-29: "can't change the quality from very low"; released in 1.0.22)
F2 > Graphics "Quality:" is a row of five ImGui buttons (options_ui.cpp DrawPresets: Very low, Low, Console, High,
Ultra). Right/Left move along them and Enter applies one; the port did save it (mk9.toml changed). But the mod read every
button as "Quality: Very low" etc., the one in use is shown only by colour, and the port's confirmation ("Quality
Console: saved", note_) is the last line under the long Graphics page: ImGui does not draw it while it is out of view,
so AddText never sees it. The player heard "Quality: Very low" at every F2 open and took it as a stuck value.
- imgui.c preset_mark: a focused preset button says ", in use" when mk9.toml's seven preset values match it (the
  port's own rule: every value as the preset has it; `k_preset_vals` copies `Presets()`), else ". Enter switches to it".
  English, Spanish and Portuguese button names. mk9.toml is re-read when its write time changes (checked every 200 ms).
- A toml write while the focus is on a preset (Enter/A, also on the preset already in use) says the button again:
  "Quality: Console, in use".
- Tried first: catching the note by its colour (green ff80e673 / red ff6673ff). Dropped: not drawn while scrolled away.
Verified by bot on the test saves: all five read, Console/High/Very low chosen and confirmed, same preset twice, Console
kept after closing the game + setup.ps1 + a new start. The user's mk9.toml put back afterwards. setup.ps1 sets Very low
only on a first start (mk9_preset_detected missing), so a player's choice stays.

## 1.0.22 released 2026-11-29
F2 Quality presets (section above) + README lines on the Quality row. Commit 8e297c5, GitHub v1.0.22 (1529 files,
Defender clean); a 1.0.21 scratch folder (dummy mk9.exe, -Installed 99.0.0) self-updated from GitHub by a hand run
(4 changed files; settings.txt + mk9.toml kept). Zip recycled after upload.

## Tag matches, Test Your Sight tables, tower colour states (report 2026-11-30, deployed, not committed or released)
Report: "tag combat messes up the distance radar" + "many tower challenges still not accessible, like Test Your Sight
with Cabal" (Kabal: challenge 42 skulls, 222 skulls - the guide calls 222 heads, the game says skulls).
- Tag: each side's block has a second fighter: partner object at P_OBJ2 = +0xE00, name at P_NAME2 = +0xC58 (first
  pick +0xDF4 / +0xB6C). The one on screen is the first entry of a 12-byte two-entry list at +0x224 (object, id, ?),
  swapped at every tag (found in Training > Tag Team Practice by diffing GAMEINFO across 4 tags; the benched fighter
  waits off screen with action 0x4208). fight.c fighter_obj()/fighter_key() (exported, used by fatality.c and the
  frame data in imgui.c) take the active one; a one-on-one has no partner and +0x224 = +0xDF4. On a swap the side's
  health tones, dealt baseline and the combo on it restart; "<Name> tags in" only with speech in fights on; F6 adds
  ", partner Scorpion 88 percent". Tag flag GAMEINFO+13436 (Lauta). Verified: click rate after tagging Liu Kang in
  = 9.0/s (his distance; old code 6.3/s from the benched Scorpion), log "fight: tag, me now Liu Kang", 209's tag.
- Test Your Sight: heads, cups and skulls are all class 0x820b4148; heads and cups rest at height 100.0, skulls at
  102.0 (each with a twin 0.2 higher). The arm now takes any 95-106 height, drops the upper twin, and marks lifted
  ones by rising 4 over their own rest. Positions named for any count ("the cup 2nd from the left", "far right",
  "middle"); pitch rises C4..C5 left to right with the pan; the tone stays 4 s into the pick (shuffle ends just before
  "Select Cup"); the spotlight is read once settled 3 polls (it spawned elsewhere: "left" was said for the middle),
  with a tick at the same pitch/pan. Noun from [TowerMission] TEST_YOUR_SIGHT_DETAILS_CUPS/HEADS/SKULLS. Log line
  "sight: the followed cup rests at <slot>" lets a bot play (scratch tys.py). Won by bot from that line: 246 (7 cups,
  twice), 222, 192, 162, 132, 102, 72, 42, 12. 270 (7 cups, fastest) not run.
- Unlock popup ([Unlocked] congrats + message + item + [UnlockMsgBox] NavAccept) was taken for a screen build and
  silent; now "CONGRATULATIONS! You have unlocked ... Test Your Sight. Select: Continue".
- RE: menudebug's "SCRIPT <name>" lines now also give the script object and its static data ([script+0x84]).
- Opponent states (towerlight.c tower_state_poll, slot 6): fighter object +0x7860 = 1 while "powered"/red: 152 Smoke
  (also speed +0xF4 1.5; red 4 s / normal 10 s; screenshot matched), 219 Cyrax (red 3 s / 8 s; by damage: 21 hits
  hurt him at 0, 9 reflected onto the bot at 1). 209: orange_you_glad_i_came_mission data +0x1B4, 0 orange (Scorpion's
  hits hurt: 37 of 38 damaging hits at 0), 1 blue (Sub-Zero); flips every 10 s, starts at 0 for ~0.3 s before blue
  (400 ms settle). Tint not visible in screenshots. Cues: red = falling square alarm + pulsing reed hum from their side,
  normal = soft rising pair; blue = high bells, orange = low reed pair, + low buzz and "Blue, tag" when the fighter in
  can't hurt him, chime after the right tag. Words the first times only.
- (51 and the other falls are solved in the next section.)
- Still visual-only after that section: see its last item.

## Falling hazards and floor fire (2026-11-30 later, user: "keep working on challenge tower"; deployed, not released)
hazard.c (new). Notes for the next round of RE are here; the module header has the design.
- Falling things are pooled effect actors of class 0x82152140 (same class as the Sight spotlight and hit sparks), not
  in the level actor list (static TArray 0x83422D0C) and not in the fighters' +0x284/+0x28C projectile slot. Found by
  screenshots (frame-describer saw a white sparkle column ~0.5 s after a drop) then tracking every 0x82152140 actor.
  Heights: ice 400-500 up, meteors 300-470, rocks ~300, missiles ~630; ~300/s down. Meteors slant steadily (14-24
  sideways per 25 down), 212's background meteors sit at depth 125-160, flames at 35, real drops land at depth 0-20.
  The heap scan for the class takes ~15 ms in C (2 s in Python).
- Landings logged by the mod: "hazard: landed at X, me Y (D away), health a -> b [HIT]" (HIT = my health fell within
  400 ms). Ice hit at 1, not at 39-68 -> radius 50; meteors 34-64 -> 80; missiles 12, 17 -> 60; rocks guess 70.
- rain_of_ice_start_proc data +0x478 (new value at each drop) is NOT the landing place in any frame tried; not used.
- Enabled by entry script name (k_haz in hazard.c). Test switch: MK9Access\hazard_any.txt turns the falling detector
  on in every tower challenge (at mission_init) to try new ones; removed from the game folder after testing.
- Floor fire: three spots per round = groups of 0x82152140 actors at depth ~35, height 0; ~0.7 s later they rise to
  ~45 for ~2.5 s. floor_of_flame_start_proc data +0x154.. = on/off timers (7.3 / 0) and handles, no places.
  154 Home Team Advantage reuses it (looks up floor_of_flame_invulnerable_player). Fire radius 70 is a guess.
- Verified by bot (detector log + audiorec): 51, 100, 212, 242, 262, 297 detections; 297 whistle in the mix at
  1400 Hz falling to ~480; 176/154 fire spots found, "burning" when they rise. Not heard by a person.
- menudebug SCRIPT lines now repeat when a name comes back in a new script object (Retry gives new data addresses).
- 281 Rock Your World, 52 Psychosis, 113, 208, 260: only the camera tilts/flips - nothing to add for blind play.
- Still open: 92 Storm Front (lightning: short falls from ~120, filtered out; no strike place found), 141 Magnetic
  Floor (no 5 s "stuck" field found; my fighter diff in NOTES output not conclusive), 117 Power Up items (not found;
  the falling detector stays quiet there, so 212's items don't trigger false warnings), 61/265 buckets (carnage_carnival
  script data static; the 30 s round ends before a 2 s Python scan pair - needs an in-mod scan), 221 red zombies
  (+0x7860 stayed 0 on three zombies; may need a red one), 11 invisible Reptile, 143 darkness, 270 Sight not run.
  Bot pitfalls this round: the CPU wins while the bot stands still (keep health topped up with WriteProcessMemory, only
  on test saves), a won/failed challenge's Continue moves the tower to the next card, and tower.goto() misreads the
  current card - scratch tryc.py's card-by-card walk was reliable.
- Also open: a "Damage Boost" ([TowerIcons]) is spoken at the start of 51 and 192 (Test Your Sight) - unknown whether
  it is a real HUD badge. 105/259 invisible Smoke need nothing (the distance cue tracks him).

## 1.0.23 released 2026-11-30
Tag radar, every Test Your Sight table, unlock popups, 152/219/209 colour cues, falling hazards + floor fire (sections
above). Commit 9158025, GitHub v1.0.23 (1529 files, Defender clean); a 1.0.22 scratch folder (dummy mk9.exe,
-Installed 99.0.0) self-updated from GitHub by a hand run (4 changed files; settings.txt + mk9.toml kept). Zip recycled.

## F2 options audit (2026-11-30, user: "go over everything in the F2 menu"; released in 1.0.24)
Walked every tab (Graphics, Controls, Display and language, Online, About, Support me) by bot on the test saves, changed
values (combos, presets, checkboxes, key capture, default keys) and checked mk9.toml after each; the user's mk9.toml was
backed up (work\mk9.toml.before-f2audit) and put back. Every change the port made was right; the reading had gaps:
- Help missing from "Frames drawn" down (and the last rows of other tabs): ImGui only scrolls the focus just into view,
  so the grey help under it was never drawn. h_itemadd now scrolls a newly focused item to 30 % of its window by writing
  ImGuiWindow ScrollTarget/ratio/snap (offsets parsed from the DLL's SetScrollFromPosY/SetScrollHereY; mk9.exe has no
  SetScrollHereY, the port never calls it). Also fixed a combo half under the edge reading as "text box".
- IMT_LEN 240 -> 640: Input delay's help (330 chars) was cut.
- Combos: BeginCombo and Selectable hooked; their mk9.exe prologues differ from the DLL's (one more xmm saved), found as
  the first call after the LEA of "##value" and the next call after `xor r8d,r8d`. ", combo box"; the list opens on the
  value in use (NavId moved there; the port has no SetItemDefaultFocus) and reads "480p, in use, 1 of 5".
- Change confirmation: a value is said only once it holds two frames (the frame a list closes still shows the old value:
  "The keyboard controls, Player 1" was said after choosing Player 2, and the new value never). After a change: the value
  without the help, ". Saved." when mk9.toml's write time moved, plus "It applies when you start the game again." when the
  help says so (en "opened again", es "volver a abrir", pt "abrir o jogo de novo", or PS Vita). Buttons that save without
  changing their words (Back to the default keys) say "<button>. Saved." Presets: ". Saved." too.
- A focused item that disappears (a key's Change -> Cancel, a new id; the Two players checkbox changes id) is not read
  until the 300 ms relocation; relocation to the same place counts as a change ("Front Punch (1), X, H, Change. Saved.").
- Lines a press or a scroll brings (ticking Two players adds a whole table) are not read as news for 600 / 500 ms.
- Footer ("<x>: saved" green/red, "Changes apply at once and are saved in mk9.toml.") no longer glued to each tab's last
  item. Table heading rows: "Table columns: Action, Controller, Keys" (also the empty 4th cell, was "text box"); the online
  table's heading reads "Online buttons. In online fights the game always uses..." first. "Connected controllers: Player 1:
  XInput Controller" kept in the PS Vita row's help (white lines in the middle of a help are kept, a white last line is the
  next row's heading).
- "k of n on this row" when a row has more items (Play with the keyboard + The keyboard controls combo, which Down skips;
  the presets; About's three buttons).
- Preset descriptions read from a table in the mod (the port shows them only as a mouse tooltip), en/es/pt.
- Link buttons (Support me: Ko-fi, Discord, WhatsApp, Instagram, Kick, YouTube, X; About's networks): ImGui 1.92's
  InvisibleButton is out of keyboard/pad navigation unless ImGuiButtonFlags_EnableNav (1<<3); the port's SocialButton
  ("##social") doesn't pass it, so nothing could reach them. h_invis adds the flag for "##social" only (found as the call
  after that string). Their words arrive with id 0 while focused: taken from the text inside the box. ", link: Enter opens
  it in your web browser"; About's "Support the project" opens the Support me tab.
- Notes the port doesn't give: unticking Play with the keyboard ("The keyboard does not control the game now..."); the
  update checkbox / Check now / Update now ("MK9 Access already updates the game...").
- View, not Back: "Practice's position reset (View)", "press View in Practice", keys table "View button, View button, Tab".
- Ctrl+Tab on the first F2 opening of a run (no arrow pressed yet) named the tab but its Enter did nothing: an Up arrow is
  now sent first (Ctrl+Tab then works; checked in F1 too).
- Game menu speech (menu.c say_raw) is muted while a port window is up (the title's attract demo said "Press Start",
  "Loading" over F2) and the last muted line is said when the window closes. fight.c "<Name> tags in" (attract demo tag
  matches) only with speech in fights on and no port window, as its comment always said.
Not done / known: Tab in F2 only cycles the tabs (arrows reach the settings; README says so); the Game language combo
did not switch F2's own words to Portuguese live (port behaviour). The "Can't donate?..." paragraph on Support me is only
read by F5. Not heard by the user.

## 1.0.24 released 2026-11-30
F2 options audit (section above). Commit 9c75d3c, GitHub v1.0.24 (1529 files, Defender clean); a 1.0.23 scratch folder
(dummy mk9.exe, -Installed 99.0.0) self-updated from GitHub by a hand run (4 changed files; settings.txt + mk9.toml kept).
Zip recycled. Game folder on 1.0.24.

## 1.0.25 hotfix (2026-11-30): main menu silent in 1.0.24
menu.c's new mute ("don't talk over a port window") used im_menu_on(), which is also true on the main menu: the port draws
its social links bar there (ImGui buttons, never focusable), so every main menu line was "QUIET (port window)". Now
im_window_focused(): the ImGui focused item (NavId) was drawn in the last 300 ms. The muted line is said when that focus
ends (also on the main menu, where the bar keeps ImGui text on screen). Fresh-start bot check: main menu read, F1
open/close, nothing muted. Found while starting the wall sounds work.

## Wall sounds (2026-11-30, user: "add wall sounds like in the TBlaze MKX mod", "toggleable as well"; released in 1.0.26)
TBlaze's MKX Access design and sound: wall_loop.wav (his, MIT; data/sounds + licenses/TBlaze-MKX-Access-MIT.txt), a steady
hum from the wall's side while either fighter is within 15 % of the stage length of a wall, level 0.12 -> 1 at the wall,
one hum for both fighters (the nearer decides), off at a KO, in the pause menu, port windows and the F4 menu.
- Walls: static fight line at 0x833863F8 (left wall x, y, z) and 0x83386404 (right wall), as MKX's FGConstrain; 600 camera
  separation at 0x833863E0, length at 0x83386414. Found by pushing the Practice dummy into the right wall (it stopped at
  x 1300.0) and scanning for -1300/+1300 pairs (only this block and its 0x93... mirror). Per arena: Challenge Tower stage
  +-1300, The Courtyard (Night) +-1475. A fighter walking alone stops 600 from the opponent (camera), not at a wall.
  Fighter place = A_X - left x (the line runs along x; A_Z is height).
- audio.c loop_set(id, gain, pan): one looping sfx sample with ~30 ms level / pan glides (restarts from 0 after silence).
- Setting wall_sounds=0..4 (settings.txt, default 2; gains 0.25/0.35/0.5/0.7), Alt+Shift+F8 cycles, F4 menu item "Wall
  sounds" (3rd) with a 1 s preview from the right. At the wall at level 2 the mix measured -27 dBFS RMS on that side
  (clicks alone -45 RMS / -21 peak at full screen apart; the distance hum peaks about -21).
- Verified by bot in Practice on both arenas: both corners (View + Left / Right resets), hum on near 373 from the wall,
  off mid-stage, silent while paused and back on resume, key and menu toggles. Not heard by the user.
- Test gotcha: the F4 menu opens on its last item; the bot turned X-ray sounds off once (put back).

## 1.0.26 released 2026-11-30
Wall sounds (section above). Commit 9d2a17c, GitHub v1.0.26 (1533 files, Defender clean); a 1.0.25 scratch folder (dummy
mk9.exe, -Installed 99.0.0) self-updated from GitHub by a hand run (8 changed files; settings.txt + mk9.toml kept). Zip recycled.

## Spanish mod phrases (forum post 80, 2026-11-30: "full Spanish, moves, attacks and the mod's menus")
- src/tr.c translates everything the mod says, inside speak(), when the game runs in Spanish (lang_code() 5, known
  after keys_init: lang_known()). Table: data/lang/es.tsv -> MK9Access\lang\es.tsv ("English<TAB>Spanish"; build.sh,
  deploy.sh and package.py copy it). Order: whole text (also without a final "." / ":", also any letter case), then
  patterns (%s any text, translated again; %d a number, "." -> ","; {1} {2} reorder), a pattern spanning ". " / ", "
  before the text is split there, short ones ("%s and %s") only on the pieces; then split at ". ", ", ", ": ".
  A plain row of several sentences also adds each sentence pair (same count both sides). Unmatched pieces with Latin
  letters are logged "tr miss" (the game's own Spanish shows up there too: noise, not a gap); "TR from: <English>"
  is logged before each translated SAY.
- Don't add short pattern rows that can catch move names: "Tag %s" turned "Tag Out" into "Relevo Out" (removed; the
  keyboard layout description now says "Front punch, T." with a comma so the action is a piece of its own).
- Move lists: move names stay as the game shows them (the Spanish game keeps them English; user default, 2026-12-01);
  inputs use the game's Spanish button words (Puñetazo frontal ... Bloquear, the same as the Spanish fatality clips),
  headings and the mod's "Distance:" words are translated. The Spanish game renames the [Movelist.Details] distance
  tags (Pegado, Salto, Varía, Cualquiera, Distancia corta/media/larga): ml_range_word knows them now, before only
  English ones matched, so Spanish finishing rows had no distance. Heading notes lost their doubled full stop.
- Fighter looks: data/fighter_descriptions_es.tsv (translated 2026-12-01 by a subagent; names column unchanged), used
  in a Spanish game.
- Offline check: `tools/trtest.sh < english_lines.txt` prints English<TAB>Spanish for each line, misses on stderr.
- Test in game: `--user_language=5` (the port's own windows stay English unless mk9_online_language = es, which
  Ctrl+F12 sets for players).

## 1.0.27 released 2026-12-01
Spanish mod phrases (section above). Commit c0159c7, GitHub v1.0.27 (1535 files, Defender clean); a 1.0.26 folder from
the GitHub zip (dummy mk9.exe, -Installed 99.0.0) self-updated by a hand run (lang\es.tsv + fighter_descriptions_es.tsv
arrived; settings.txt + mk9.toml kept). Zip recycled. Game folder on 1.0.27. Unheard by a Spanish speaker.

## NVDA "sleep mode needed for F4" report (2026-12-01)
Not reproduced by the user or by bot: with NVDA awake, F4, menu arrows, Shift+F4, F6, F12 all reached the mod and NVDA
spoke each reply (loopback recording, NVDA handles injected keys by default). A low-level hook holding each F4 down
150 ms (a busy screen reader) still lost no 60 ms tap of 10 (GetAsyncKeyState polling is not the problem). Likely an
old version on the reporter's side (1.0.20 and older could fail to install updates).

## Test Your Strike band (report 2026-12-06: tower 78 "not working", no beep when the strike is too hard; released in 1.0.28)
- 78 = Test Your Strike (Severed Heads) as Baraka (`test_your_strike_mission3`). The mod used meter.pointCell (P, 272)
  as the target pitch, but that frame is above the band, so following the pip always lost. Same for 18 and 48.
- The game also sends `meter.pointCell.Cell.gotoAndStop` C (band size): 18 = P 235 / C 131, 48 = 262 / 79,
  78 = 272 / 63. Measured with tools/tower_strike.py (holds the fill at a level from the menudebug Invoke log, reads
  Success/Failure at time up): band = P - C .. about P - 14. 18 won at 115/161/209, lost at 73/227/235/246;
  48 won at 188/231, lost at 264; 78 won at 230/240/248, never charged at 196 or 262.
- Charging takes ~1.5 s inside the band. After "ready" the fill stops falling, but presses still push it up, and the
  fill must be inside at the strike (trigger press, or time up). Space (right trigger) strikes at once.
  `meter.pointCell.Cell.nav.gotoAndPlay trigger` comes at the strike and at time up; Cell.midLeft/midRight/glow play
  "trigger" when charged.
- minigame.c now: band = P - C + 2 .. P - 16; tone 440 Hz at the band's middle (pip matches it), tremolo + rising
  ding inside, falling tick when dropping under it, low square buzz pair (196/175 Hz) on going over it, repeated every
  0.4 s while over; cues continue after Charged until the strike; s_target cleared at the end so a later buildOn on the
  result screen can't restart the tone (was a 1 s blip).
- Bot-verified on 78 (test saves): band 211-256 logged, "too hard" at 262/267, charged, trigger strike -> Success.
  The Fight menu's Test Your Strike and 108/138/168 not run (same Flash; values come from the game). Unheard.
- tower_strike.py LEVEL[,LEVEL...] [--notrigger] [--trig VK] [--back CARD]: a staircase of levels, 2.4 s each;
  --back returns to the card (a Success moves the tower on to another challenge).

## 1.0.28 released 2026-12-06
Test Your Strike range + too-hard buzz (section above) and README lines. Commit 308152f, GitHub v1.0.28 (1535 files,
Defender clean); a 1.0.27 folder from the GitHub zip (dummy mk9.exe, -Installed 99.0.0) self-updated by a hand run
(4 changed files, settings.txt kept). Zip recycled. Game folder on 1.0.28. Unheard.

## Minigame checks after 1.0.28 (2026-12-06, user: "start checks")
All on test saves with tools/tower_strike.py / tools/tower_sight.py:
- Test Your Strike, band from the mod's log, strike from the band's middle: 108 (P 314 / C 53, band 263-298) Success,
  138 (366 / 53, 315-350) Success, 168 (418 / 53, 367-402) Success, Fight menu Strike (= mission1, 235 / 131) Success.
  108 held just over the band (297-311): never charged, Failure, buzz on. Fight menu: charged on the way up, pushed to
  244 -> Failure with the buzz first. In 168 the bot's 12 presses/s peaked at 398 (decay grows with height), so going
  over is hard there.
- Test Your Might 264 (marker 418): the bot peaked at 351 (one key at a time) / 390 (four keys at once), so the marker
  could not be reached; the Might cue is the same code at every height (won at 157 earlier). 264 also reads
  "Blocking Disabled. Confused" badges.
- Test Your Sight 270 (7 cups, fastest): won twice from the mod's words (rest middle; rest far right, spotlight moved
  middle -> far right).
- "too hard" now logged once per try (was every re-entry); deployed, unreleased (log only, no sound change).

## From MKX Access 1.1 (2026-12-07, user: "add any missing features from TBlaze's latest MKX release"; deployed, not committed or released)
TBlaze released MKX Access 1.1 on 2026-12-07 (clone in Downloads\MKX-accessibility (TBlaze), pulled to f199d95).
Taken into MK9, all in the F4 menu (now 28 items) and settings.txt:
- Ducking sounds (fight.c duck_poll): action kind 0x00 standing / 0x0A standing block = up, 0x01 crouching / 0x09
  crouching block = down (checked in Practice 2026-12-07), height > 5 or any other kind = neither (waits). Two polls to
  count; the first state after a fight start or a pause is only learned (so the dummy set to Duck in AI Options makes
  no sound). Packs in MK9Access\sounds\Ducking sounds\<name>\duck.wav + rise.wav (TBlaze's Woodblock default, MK1);
  for both / me / opponent; order swappable; volume 0-4 (k_wgain x DUCK_G 0.6). Mine verified by bot; the opponent's
  only by code (same path; no second player to make the dummy stand up after learning).
- Enhanced move sound: meter (P_METER) drop summed while it falls, judged when it stops: 0.25-0.45 = one bar.
  Verified with Scorpion's enhanced spear (0.33 -> 0.00). Breakers / X-rays log "meter spent". TBlaze's enhanced.wav from
  the fighter's screen position (screen_pan: camera middle clamped to the walls, 330 each side). Volume per side.
- Hit sound packs: MK9Access\sounds\Hit sounds\<name>\{high,mid,low,overhead}.wav; index 0 "Wooden knocks" = the mod's
  own height_*.wav with their muffled blocked files; packs play blocked hits at half the hit gain (0.22 vs 0.45: TBlaze's
  files are 5-8 dB hotter than the knocks). TBlaze's MK1, Drum kit, Notes ship with it. Saved by folder name.
- Distance cue types: + tick and tone / sonar blip / woodblock (TBlaze's proximity*.wav) played by the sample-accurate
  clicker (audio.c click_sample; gain x 1.3 = the built-in clicks' level, measured -18 dB peak vs -19). F8 cycles all 6.
  Distance cue position: follows the opponent (default) or always in the middle.
- Health tones for and X-ray ready sounds: both / mine / opponent's (xray_sounds 0-3; old 1 = both).
- Combo readout: in Practice my hits name their heights ("2 hits, 7 percent, high, mid"; one hit "mid, 5 percent");
  anything that starts with a throw is one throw ("throw, 12 percent": Scorpion's throw is 3 throw contacts + 2
  overhead slams); Combo damage numbers off drops the percent. The readout and Practice frame data now QUEUE (both
  used to interrupt; frame data cut the combo off 17 ms in).
- Frame data in Practice: on F10 only / after every attack / plus and minus only ("On hit plus 4", the row before the
  signed number). Shift+F10 cycles the three.
- Overall volume up to 200 %. Menu sounds on/off.
- Updates: install when the game closes / check and tell me (mk9update.ps1 -CheckOnly writes "available X", nothing
  downloaded; tested in a scratch folder) / off (no script). update.c speaks "available".
- audio.c NSAMPLES 16 -> 64 (packs load on first use). package.py now walks subfolders (sound packs).
Not taken: MKX's Krypt navigation (different Krypt), Steam friends/invites, JAWS key passthrough, a mute key, the
feedback sender, screen reader choice (Prism picks; possible follow-up).
TBlaze's "MK1" packs don't say where the sounds come from (not made by his make_sounds.py); user decided 2026-12-07 to
keep them in the release.

## 1.0.29 released 2026-12-07
The MKX Access 1.1 features (section above). Commit dbd205a, GitHub v1.0.29 (1555 files, Defender clean); a 1.0.28
folder from the GitHub zip (dummy mk9.exe, -Installed 99.0.0) self-updated by a hand run (26 changed files, settings.txt
kept, sound packs arrived). Zip recycled. Game folder on 1.0.29. Unheard.

## Challenge 101 "Back To Back" (report 2026-12-20: "challenge 101 isn't accessible"; released in 1.0.30)
Baraka and Mileena against 15 Tarkatans, one at a time, from the left (Mileena) or right (Baraka), by air or ground, one
button each: FP left air, BP right air, FK left ground, BK right ground. One getting through = lost. src/backtoback.c.
- The attacker is always the opponent's fighter: put at x 441 / -784 (action 0x460F, depth 0), runs in; a killed one
  flies off with depth < -2, x still changing. Jumpers: action kind 0x20 from 0.87 s after they appear (x ~153 / -495),
  landing 0.62 s later = lost. Runners reach you at 2.08 s.
- An aerial answer must hit before the landing: pressed later than ~0.25 s after the jump is too late, so a cue at the
  jump is no use. The script decides at 0.28 s (run of ~172): a jumper then has a script process of the challenge's own
  script (back_to_back's, TowerBlock19) in function 0x14F, a runner has none. Right for every attacker seen (15 of 15
  sampled, then every cue in 5 bot runs). Press windows: air 0.6-1.05 s after they appear, ground 0.5-1.6 s.
- Script processes (useful for other challenges): pool of 0xE0-byte records, +0 stack (0 = free), +0x14 class word
  0x82003CB0, +0x18 script object (the by-name lookup's r3), +0x24 function code address, +0x28 function number, +0x30
  current code address. Script object +8 / +0x14 = its file name ("MKScript\\Tower.mko"). Found by mg_scan_class + the
  record running the challenge's script with the most neighbours (single stray copies elsewhere).
- Cues: air 880 -> 1760 Hz, ground 330 -> 196 Hz (triangle, 0.15 s, pan 0.9), about -14 dB peak against the clicks'
  -21. Distance cue silent from a kill until the next attacker and during the help prompts. Prompts are read as "Baraka's
  ground attack: back kick. ..." with their sound twice (the game's 4th sentence wrongly says "aerial").
- Horde counter (practiceHUD NewCornerScore.Text / Total.Text): F6 says "5 of 15 defeated"; also with the lost menu.
- A lost 101 never sends Failure (9 Ambushed! does, checked): "Continue? Retry" was silent (held as fight speech) with the cues running
  under it. on_focus_event now holds the fight on that menu's title ([MsgBox] DoContinue, any language).
- Bot from the cue log alone (no positions), pressing 0.30-0.50, 0.55-0.75 and 0.40-0.65 s after the cue: Success each
  time; a skipped 6th attacker: "5 of 15 defeated. Continue? Retry". Not heard by a person.
- Test saves now have the tower open to 297. A win returns to the tower by itself; Down/Up take ~0.4 s a card.

## 1.0.30 released 2026-12-20
Challenge 101 (section above). Commit 9aa4b45, GitHub v1.0.30 (1555 files, Defender clean); a 1.0.29 folder from the
GitHub zip (dummy mk9.exe, -Installed 99.0.0) self-updated from GitHub (5 changed files, settings.txt kept). Zip recycled.
Game folder on 1.0.30, port 1.4.4 (starts, speaks). Unheard. The port is at 1.4.8 (2026-12-16); the mod is not tested on 1.4.5+.
