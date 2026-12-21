MK9 Access 1.0.8

A screen reader and audio mod for Mortal Kombat Komplete Edition on PC, using
MK9 by Lauta (a fan PC port of the Xbox 360 game, by Lauta / machinebreak).

- Menus, character select, move lists, the Challenge Tower, the Krypt, the
  minigames and the port's own windows are spoken through your screen reader
  using Prism. If no screen reader is running, the Windows voice is used.
- In fights, clicks tell you where the opponent is: they come from the
  opponent's side, speed up as the opponent comes closer and go higher while
  they are in the air. F8 swaps them for a soft hum or turns them off. The
  screen reader stays silent while you fight. Short tones tell you when either fighter
  drops below half and a quarter of their health.
- Attack height sounds: a short wooden knock tells you how high each attack
  was when it lands or is blocked: high, mid, low or overhead.
- Wall sounds: a steady hum from a wall's side while either fighter is near
  it, louder the closer they get, loudest in the corner (Alt+Shift+F8 sets
  its volume or turns it off).
- Every fatality is named and described, yours and the ones done to you.
- Story Mode's cutscenes are described: a narrator speaks in the pauses
  between the characters' lines. Skipping a cutscene stops her. Alt+F12
  lets your screen reader read the descriptions instead, or turns them off;
  Alt+Shift+F12 sets the narrator's volume.
- In Practice, the port's frame data and its opponent recording are read.
- Online play: the port's online window (rooms, quick match, chat, profile,
  replays) works from the keyboard and is read, and so is the connection.


CONTENTS

  1. What you need and installing
  2. Starting the game
  3. Keys
  4. Fights
  5. Fatalities
  6. Practice
  7. Challenge Tower, Krypt and minigames
  8. Online
  9. Game and mod updates
  10. Known limits
  11. Credits and licenses


1. WHAT YOU NEED AND INSTALLING

You need:
- Your own copy of Mortal Kombat Komplete Edition for Xbox 360, European
  version, as an .iso file.
- An internet connection the first time, and about 8 GB of free disk space.

MK9 by Lauta, the port, is downloaded for you. If you don't have it yet:
1. Unzip this zip into a new, empty folder, for example Documents\MK9.
2. Start "MK9 Access launch.cmd" in that folder.
3. A console window says "Getting MK9 by Lauta" and downloads the newest
   version of the port from its GitHub page (about 75 MB), unpacks it into the
   folder and says when it is done. Your screen reader reads each step. If
   PowerShell cannot download, it tries again with the download tool that
   comes with Windows. If that fails too, the window says so; press any key
   to close it and start the .cmd again. You can also download the port
   yourself from https://github.com/machinebreak/mk9-lauta/releases (the
   file that ends in windows-x64.zip): leave the zip in your Downloads
   folder or put it in this folder, and the .cmd unpacks it by itself. If
   you unzipped it already and it made a mk9-lauta folder inside this one,
   the .cmd moves it into place.
4. The first time, the game files are not there yet, and the same console
   window asks for your .iso. It lists the Mortal Kombat .iso files it finds
   in Downloads, the Desktop, Documents and the game folder: type the number
   of yours and press Enter. Or type B and press Enter to pick the file in a
   Windows Open window, or paste the full path of the .iso (or of a folder
   where it is already unpacked, the one with default.xex) and press Enter.
   Q quits. The port then checks the file and copies about 7 GB of game files
   from it, which takes a few minutes. The console reads the progress ("Copied
   2.3 GB of about 7 GB") and says when it is done; then the game starts by
   itself, and the mod starts speaking once the game has loaded.
   (The port's own "mk9-lauta - Setup" window opens behind it and copies by
   itself: you don't need to use it. Its buttons can't be reached with Tab.)
   The first start of port 1.4.2 also prepares extra costumes from your game
   files and downloads a small package for them; this takes a few seconds.

If you already have the port, unzip this zip into its folder, next to
mk9.exe, and start "MK9 Access launch.cmd".

If Windows says "Windows protected your PC", choose "More info" and then
"Run anyway".


2. STARTING THE GAME

Always start the game with "MK9 Access launch.cmd". Each time, it checks a few
port settings the mod needs, then starts mk9.exe:
- the port's plugins on (the mod is a plugin), and the port's own update
  banner off (the mod updates the port itself, see section 9);
- your saves in the "saves" folder inside the game folder. Windows'
  Controlled Folder Access can close the game when it saves in Documents;
- English game text. The mod sets English once, even if the port was set to
  Spanish (the port's own default). To play in another language, press
  Ctrl+F12 in the game (see section 3); that choice is kept;
- the first time only, the lightest graphics, for smooth play and the least
  input lag. You can change them later in the port's options (F2), and your
  changes are kept. On F2's Graphics tab, Quality is a row of five buttons:
  Very low, Low, Console, High, Ultra. Left and Right move along them, the one
  in use says "in use", and Enter switches to the one you are on. Console is
  the Xbox 360's 720p and suits most graphics cards with 2 GB or more.

When the game window opens you hear "MK9 Access loaded".

Until you pick an online username, the port opens its Online window at every
start and it takes the keyboard. Arrow keys move to the name box; press Enter,
type a username and press Enter to save it. Or press F1 to hide the window and
play. See section 8.

At "Press Start", press J (or A on a controller) to reach the main menu.


3. KEYS

Keyboard in the game (a controller works too):
  Arrows or W A S D   move, and move in menus
  J                   select in menus
  K                   back in menus
  U, I, J, K          front punch, back punch, front kick, back kick
  Space or L          block
  O                   throw
  P                   tag
  ;                   flip stance
  Enter               start, pause

Original PC keys: Shift+F12 switches the keyboard to the layout of the 2013
PC release of Mortal Kombat Komplete Edition, and Shift+F12 again brings back
the keys you had before. It works at once and is kept for the next start.
  W A S D or arrows   move, and move in menus
  T, U, G, J          front punch, back punch, front kick, back kick
  Left Ctrl           throw
  Space               block
  Left Shift          flip stance (Shift + Space is the X-Ray)
  Tab                 tag
  1 or Escape         pause
  4                   the controller's View button
As in the PC release, Right Ctrl and Right Shift do nothing, and Enter and
Backspace only accept and go back in menus (and the pause menu): in a fight
they don't kick.
  G or Enter          select in menus
  J or Backspace      back in menus
Either Ctrl and either Shift work. If Windows is set to switch keyboard
languages with Ctrl+Shift, throw and flip stance together may switch it:
remove that shortcut in the Windows language settings.

Other keys: the port's options window (F2, Controls tab) lets you give any
action another key. Options > Controller in the game is the button
configuration: each action is read with its key and button. Select starts
editing; on each action press the key you want for it. The action that had
that key takes the old one, and both are read.

The controller's View button is the small button left of the middle (called Back on
an Xbox 360 pad, Share or Create on a PlayStation pad). This README calls it View,
so it isn't confused with holding back, away from the opponent.

Mod keys:
  F4          the settings menu (on a controller: hold View and press A)
  F5          read the port's window that is open (F1 online, F2 options);
              in an online session with no window open: the connection
  F6          health and super meter of both fighters ("Scorpion 72 percent, 1 bar");
              at character select: what the fighter under the cursor looks like
  F8          distance cue: clicks, hum, tick and tone, sonar blip, woodblock, or off
  Ctrl+F8     distance cue volume, 4 steps
  Shift+F8    health tones: at 50 and 25 percent, also at 75, or off
  Ctrl+Shift+F8  speech during fights on or off (off at first)
  Alt+F8      attack height sounds volume, 4 steps, then off
  Ctrl+Alt+F8 hear the attack height sounds, each one named
  Alt+Shift+F8  wall sounds volume, 4 steps, then off
              These settings are kept for the next start, and all of them are
              also in the settings menu (F4).
  F10         Practice: the last attack's frame data
  Shift+F10   Practice: frame data read after every attack, only plus and minus, or on F10 only
  Shift+F4    Krypt: the other koffins in view
  Ctrl+F4     Krypt: koffin pings on or off
  F12         repeat the last thing said
  Alt+F12     descriptions (Story Mode, fatalities): recorded voice, your
              screen reader, or off
  Alt+Shift+F12  recorded description voice volume, 5 steps (starts at 3)
  Shift+F12   keyboard: original PC keys or the port's keys
  Ctrl+F12    game language: English, Spanish, Portuguese, French, German,
              Italian (Ctrl+Shift+F12 goes the other way, so Spanish and
              English are one press apart). Each press says the language in
              that language. The game changes language when you start it
              again. Menus, dialogs and the game's texts are then read in that
              language. In Spanish the mod's own words are Spanish too: its
              settings menu, the Challenge Tower cards, the Krypt, the key
              lists, fighter looks, and the move lists' inputs, headings and
              distances. Move names stay as the game shows them (English, in
              the Spanish game too). Story and fatality descriptions are
              recorded in English and Spanish. In the other languages the
              mod's own words are English.

Port keys:
  F1    online (rooms, quick match, chat)
  F2    options (in F1 and F2, Ctrl+Tab changes tabs: see section 8)
  F5, F6, F7   in Practice: record the opponent, play it back, loop it
  F8    in Practice: your fighter while recording (stands still, blocks
        standing, blocks crouching); the mod says the new choice
  Don't press F9: it switches the port's rendering mode, and the game has
  crashed after it.


The settings menu (F4, or on a controller hold the View button and press A) has every
setting of the mod in one list, in this order: distance cue, its position and
volume, wall sounds, health tones and who they are for, X-ray ready sounds,
your and your opponent's enhanced move sound, attack height sounds and their
sound pack, ducking sounds, their pack, who they are for and their order, combo
readout and its damage numbers, speech during fights, descriptions and their
voice volume, fighter looks, frame data in Practice, keyboard layout, game
language, menu sounds, the overall volume of the mod's sounds (up to 200
percent) and updates. Up and Down choose, Left and Right
change the value (saved at once; a sound plays at its new setting), Enter or A
plays the sound again (on Attack height sounds: each height, named), Home and
End jump to the first and last item, Escape or B closes it. While it is open
the game gets none of your keys or buttons.


Character select: each fighter is read with their row and column. Rest on a
fighter for about two seconds and you hear what they look like: build, face,
clothes from top to bottom, footwear and weapons, in their default costume.
F6 reads it again any time. The settings menu can limit it to F6 only.

Kombat Kodes (local Versus): on the versus screen before the fight each player
sets three icons, numbered 0 to 9, which make a kode such as 466-466 (unlimited
super meter). Player 1 changes them with front punch, back punch and front
kick; player 2 with theirs. After each press the mod says that player's three
numbers, for example "Player 1: 4 6 6". The screen only lasts a few seconds, so
know your kode before the fight starts.

4. FIGHTS

The distance clicks play the whole fight, like a parking sensor. They come
from the side the opponent is on and speed up as they come closer: about two
a second at full screen apart, about twelve when you touch. While the
opponent is in the air the clicks go higher. F8 switches to the soft hum
(higher as they come closer, wobbling while they are in the air), then to no
distance cue at all, then back to the clicks. The settings menu also has three
recorded ticks from TBlaze's MKX Access: tick and tone, sonar blip and
woodblock; they speed up and go higher the same way. Distance cue position in
the menu keeps it always in the middle instead of on the opponent's side.
Ctrl+F8 sets its volume. It
stops while the game is paused or a port window is open. In tag matches it
follows the fighters who are tagged in, on both sides: after a tag the new
fighter is heard running in from the edge.

The screen reader is silent while you fight. The pause menu, the port's
windows, the round winner and the menu after a match (Rematch, Continue)
speak as usual, and so do the mod keys you press
yourself (F6 for health, F8 and the others). Challenge Tower objectives and
the move a challenge asks for are still read, as are fatality names.
Ctrl+Shift+F8 turns speech during fights back on.

Wall sounds: while you or the opponent is near a wall, a steady hum plays
from that wall's side. It starts quietly when a fighter is about a seventh of
the stage from the wall and grows louder as they get closer; in the corner it
is at its loudest. When both fighters are near walls, the nearer one is heard.
It stops while the game is paused, in the port's windows and when a round is
won. Every arena has its own walls, and the hum follows them. Alt+Shift+F8 (or
the settings menu) sets its volume in 4 steps, then turns it off. The sound
and the idea come from TBlaze's MKX Access.

Health tones: two falling notes, in the middle, when you drop below half and
below a quarter of your health. Two rising notes, from the opponent's side,
when they do. F6 tells you both health values in percent; in a tag match it
also gives each partner waiting outside. Shift+F8 (or the
settings menu) adds a warning at 75 percent, or turns the tones off. Health
tones for, in the menu: both fighters, only you, or only your opponent.

X-ray ready: when a super meter fills all three bars, three quick rising notes play:
yours bright, in the middle; the opponent's lower, from their side. F6 says
how many bars each fighter has. The settings menu plays them for both
fighters, only yours, only your opponent's, or turns them off.

Enhanced moves: when a fighter spends one bar of meter on an enhanced special
move, a short sound plays from where that fighter is on screen. Breakers (two
bars) and X-rays (three) don't play it. Yours and your opponent's each have a
volume in the settings menu, 4 steps and off.

Ducking: a low sound when a fighter ducks and a higher one when they stand
up again, from where that fighter is on screen. Ducking while blocking counts
as ducking; jumps, attacks and being hit don't make the sound, and a crouching
attack that ends back in the duck stays quiet. In the settings menu: volume
(4 steps, off), sound pack (Woodblock or MK1), for both fighters, only you or
only your opponent, and the order (low when ducking, or the other way round).
The idea and the sounds come from TBlaze's MKX Access.

Combo readout: when a combo ends, the mod says how many hits and how much
damage, "3 hits, 14 percent", or just the damage for a single hit. A combo on
you is "Took 3 hits, 14 percent". A throw is "throw, 12 percent". In Practice
your own hits also say their heights: "3 hits, 14 percent, high, mid, mid",
or "mid, 7 percent" for one hit. It is on in Practice and off in other fights
at first; the settings menu turns it on everywhere or off. Combo damage
numbers off in the menu leaves out the percent: "3 hits, high, mid, mid".

Attack height sounds: every time an attack lands or is blocked, a short
wooden knock tells you its height. Low is a low note, mid a middle note,
high a high note, and an overhead is a quick sweep falling from above. A
clear, bright knock means the attack landed; a dull, muffled one means it
was blocked. Your attacks come from the opponent's side, theirs on you
from the middle. Throws and unblockable attacks have no knock. Ctrl+Alt+F8
plays all of them with their names; Alt+F8 sets the volume (4 steps) and
then turns them off. Attack height sound pack, in the settings menu, swaps
the wooden knocks for TBlaze's packs from MKX Access: MK1, Drum kit (kick,
tom, stick click, cymbal) or Notes (C, D, E, G from low to overhead). With a
pack, a blocked attack plays the same sound, quieter. Each pack is a folder in
MK9Access\sounds\Hit sounds with high.wav, mid.wav, low.wav and overhead.wav;
add your own folder and it shows up in the menu after a restart. Ducking packs
work the same way in MK9Access\sounds\Ducking sounds (duck.wav, rise.wav).

Blocking by height, as the game does it: stand and block for highs, mids
and overheads; crouch and block for lows and mids. A high attack passes
over a crouching fighter.

With speech during fights on (Ctrl+Shift+F8), the round winner is spoken,
and so are the game's fight messages. Against
the computer you hear the winning character ("Scorpion wins"). In a match
between players you hear the player: the online username of whoever won, or
"Player 1 wins" / "Player 2 wins" in 2 players Versus Mode on one PC. Combo
hit counts and damage are not spoken.


Two players on one PC:
In the main menu, go up to "1 player" and press Right for 2 players. Versus
Mode, Team Ladder and Online then need a second player connected; until there
is one, the game skips them and the mod tells you so. Three ways:
- Two controllers: controller 1 is player 1, controller 2 is player 2.
- One controller and the keyboard: F2, Controls tab, "The keyboard controls":
  choose Player 2. The controller is player 1.
- Both on the keyboard: F2, Controls tab, tick "Two players on the same
  keyboard". Player 1 keeps W A S D and the letters; player 2 uses the arrows
  and the numpad (7 and 8 punches, 4 and 5 kicks, 6 block, 9 throw, plus
  flip stance, minus tag, 0 start, star back). The keys of both are listed
  right under the checkbox. Untick it and player 1 gets the arrow keys back.
The distance cue and F6 follow player 1.


5. FATALITIES

Fatalities are named and described, yours and the ones done to you. When one
starts you hear its name, or "Fighter: name" when the opponent does one to
you. Then a recorded description tells what happens on screen. All of them
are described: two per fighter, the Klassic Fatalities (Sub-Zero's Spine Rip,
Scorpion's Toasty!, Reptile's Yummy!) and Kratos's two. Stage fatalities are
named with their stage ("Stage Fatality, The Pit") and described too, on The
Pit, The Dead Pool, The Living Forest, Subway, The Street and Hell.
Babalities are named. Alt+F12 has your screen reader read
the descriptions instead (or turns them off), here and in Story Mode, and
Alt+Shift+F12 sets the recorded voice's volume.

Training > Fatality Tutorial reads the fighter card when it opens (which key
starts with the normal timer and which with the infinite one), then the
fatality's name and input, and describes the fatality when you perform it
at the right distance.

The move lists in the pause menu also give the fatality inputs and how close
you have to stand.


6. PRACTICE

Training > Practice. The pause menu has the AI Options and Practice Options;
each row is read with its value, and the new value when you change it.

Frame data: after each attack the port measures it (startup, advantage on hit
or on block), and the mod adds its recovery: the frames from the end of the
attack's active part (or from the moment it touched) until you can act again.
F10 reads the last one, for example "Startup 12. On block minus 3. Recovery
13." A whiff says "Whiffed" at the end. Shift+F10 makes the mod read it after
every attack, also during the fight; pressed again, only the advantage is
read ("On block minus 3", nothing for a whiff); a third press goes back to F10
only. The settings menu has the same three choices. After a combo, the combo
readout comes first and the frame data right after it. (If the mod could not measure an attack
the same way as the port, you hear the port's total frames instead.)

Recording the opponent (port feature): F5 starts recording. While it records,
your controls move the opponent and your own fighter stands still. F5 again
ends it, and you hear how long the recording is. F6 makes the opponent play
it back, F6 again stops it, and F7 turns the loop on or off. The opponent only
moves if Enemy type is set to Human in the pause menu's AI Options. In
Practice, F5 and F6 belong to the port, so F6 doesn't read health there; F8
changes what your fighter does while recording (the distance cue is in the
settings menu, F4).


7. CHALLENGE TOWER, KRYPT AND MINIGAMES

Challenge Tower: each challenge card is read with its number, title, fighters,
type and reward. The Details button reads the objective and the skip cost.
In a challenge, the objective, the narrator's lines and the move to land are
read.

Nekropolis (Extras > Nekropolis): Left and Right go through the characters'
statues, each read by name. Select opens a small menu: View Stats reads the
character's stats page (victories, finishing moves, X-rays, blood spilled,
time played, each with its milestone); View Character Bio opens the character
viewer, where Select reads the full bio (some characters also have an
alternate bio). The Gallery's items (art, music) are read by name.

Krypt (Extras > Krypt): moving between koffins plays footsteps, and a bump
when you can't go that way. Each koffin is read with its zone, number and
price, and your koin balance on entry. Shift+F4 lists the other koffins in view
(side, near or far, price), and soft pings come from their direction.
Buying reads what you unlocked and your new balance. The map reads each zone
with how many koffins you have opened.

Challenge 29, Ancestral Light (Nightwolf against Scorpion): your opponent only
takes damage inside a cone of light that jumps to a new spot every 10 to 15
seconds. A soft shimmering tone plays from where the light is, to your left or
right. It rises as your opponent gets nearer to the light and stays high while
they stand in it. Two rising notes mean they just stepped into the light, two
falling notes mean they left it, and three quick high notes mean the light has
moved. Hits land while they are in the light: keep them there or wait for the
light to come to them.

Challenge 40, Healing Light, and challenge 278, Seek The Warmth: here the light
heals you (in Seek The Warmth you lose health outside it). The same shimmer
plays from where the light is, but it follows you: it rises as you get nearer,
and the two rising or falling notes mean you stepped into or out of the light.

Challenge 33, Pulling My Strings, and other challenges with button prompts:
each button is read as it appears ("front kick", "flip stance"). A short chime
answers each right press, a little higher each time.

Challenges with a task list read the whole list when it appears ("Tasks: Leg
Hits 0 of 5. Jump Kicks Landed 0 of 8. Defeat Opponent."), then each step as it
counts up ("Hit Goro 3 of 10"). In challenge 286, Puppet Master, the motion to
do is read ("Mind Control: back, forward, front kick").

Fatality challenges ("Perform the displayed Fatality Input") read the input,
and the fatality you perform is named and described as in any fight. After a
challenge's Success or Failure the distance cue stays quiet behind the
"Continue? Retry" menu.

The pause menu's Controller Preset: Select opens a number beside it; Left and
Right change it ("Preset 2"), Select keeps it and Back cancels.

Test Your Might and Test Your Strike: a rising tone follows the meter, with a
pip at the line you need. Pausing hushes the tone, and it stops if you leave
the minigame from the pause menu. In Test Your Might the tone wobbles once you
are above the line. In Test Your Strike the pip is the middle of the range to
hold: inside the range the tone wobbles and a ding plays as you enter it, a
tick when you drop under it, and a low buzz when you press too hard and go
over it (it repeats while you stay over). After "Charged" the meter stops
falling but presses still raise it, so stop pressing and pull a trigger. Test Your Sight works with heads, cups and
skulls, 3, 5 or 7 of them: after they lift you hear where the eye is ("The eye
is under the middle cup of 7"), then a tone follows that one as they shuffle.
It moves from left to right and also rises in pitch to the right. When they
stop the tone stays a moment. When you pick, the spotlight is read ("far left",
"2nd from the left", "middle") with a tick at the same pitch and side as the
tone: move it until the tick sounds like the tone. Test Your Luck: each reel is
read as it stops. Unlock messages after a challenge ("You have unlocked a new
challenge in Test Your Sight Mode!") are read, and Select continues.

Challenge 152, Together Forever: when Smoke turns red (faster, harder hits) a
falling alarm plays from his side and a low pulsing tone stays on until he is
back to normal, which gives two soft rising notes. Challenge 219, Red Light
Green Light: the same sounds while Cyrax is red, when your hits would hurt
you instead. The first times, the mod also says it in words.

Challenge 101, Back To Back: 15 Tarkatans come one at a time, from the left or
the right, and none may get through. A quick note gliding up means the attacker
will come through the air, a low note gliding down means along the ground, and
you hear it on the side they come from. Press as soon as you hear it: front
punch for left air, back punch for right air, front kick for left ground, back
kick for right ground. The four help prompts before it starts read each button
and play its sound. F6 says how many you have defeated, and if one gets through
the count is read with the "Continue? Retry" menu.

Falling hazards (51 Rain Of Ice, 100 Meteor Kombat, 212 Total Chaos, 242 The
Shokan Inquisition, 262 Brother On Brother, 297 Lock On!): when ice, a
fireball, a rock or a missile falls, a whistle plays from where it will land,
to your left or right, and falls in pitch as it comes down. You have a second
or two. A fast wobble on the whistle means it will land on you: move.

Floor fire (176 Floor of Flame, 154 Home Team Advantage, 212 Total Chaos): a
low roar comes from the nearest spot where the floor will burst, getting
louder as you get closer and while it burns. When you stand on it, the roar
goes higher and wobbles: step away.

Challenge 209, Orange You Glad I Came (Sub-Zero and Scorpion against Shao
Kahn): two high bell notes when Shao Kahn turns blue (only Sub-Zero hurts him),
two low warm notes when he turns orange (only Scorpion). If the fighter you
have in can't hurt him now, a low buzz follows and you hear "Blue, tag" or
"Orange, tag"; a chime confirms when you have tagged the right one in.

The Ladder screen reads the fight number, the next opponent and how many
rounds and matches you lost.


8. ONLINE

F1 opens and closes the port's online window (the main menu's "Online (F1)"
does too). In it, and in the options window (F2):
  Tab, Shift+Tab   every button in order
  Ctrl+Tab         the next tab (Ctrl+Shift+Tab the one before)
  Arrows           move around the window
  Enter or Space   choose
  Escape           come back out of a list or a text box
  F5               read the whole tab
When the window opens you hear its name and the open tab, for example
"Options. Graphics tab, 1 of 6", then the item in focus. In F2 the Up and Down
arrows go through the settings one by one. Each setting is read with its value
and the help text written under it, and checkboxes say checked or not
checked. A setting with a list of values says "combo box": Enter or Space opens
its list on the value in use ("480p, in use, 1 of 5"), the arrows pick
another, Enter keeps it and Escape leaves it as it was. After a change you hear
the new value and "Saved"; settings the game reads only when it starts add "It
applies when you start the game again". When a row holds more than one item
you hear where you are on it ("1 of 2 on this row"): Left and Right reach the
others. The Support me and About tabs' buttons (Ko-fi, Discord, the networks)
say "link": Enter opens the page in your web browser.
On a text box (your username, a room code, a chat line): reached with Tab,
you are already typing in it ("text box, typing"): type and press Enter.
Reached with the arrows, press Enter first, type, and press Enter again. A box
says what it already holds ("text box, has A B C" or "empty"), each letter you
type is repeated, and Backspace says the letter it deleted. If
nothing answers to Tab (after Escape at the top of the window), Tab puts the
focus back on the first item. A list (the open rooms, the chats, replays) is entered
with Enter; then the arrows move through its rows and Escape leaves it. Each
row is read whole, for example "Sala de Strato, Strato, about 228 ms, playing,
10 min, Watch". New chat messages, rooms that open and people who come in are
read as they appear. A controller works too: View + Y opens the window, the
d-pad moves, A chooses, B closes.

The Rooms tab:
- Quick match joins the waiting room with the closest player, or opens yours
  for the next one who searches.
- Create private room: the room's code is read letter by letter. "Copy code"
  puts it on the clipboard (you hear "Code copied"); paste it to your friend,
  who chooses "Join with a code".
- Join with a code: when a code is on the clipboard, the box tells you and
  Control V pastes it. If the box already had something, you hear what it
  holds now; Control A, then Control V, replaces it. The Join button reads the
  code it will use. Joining plays a rising chime and says "Joined (name)'s room";
  a code that doesn't work plays a low pair and says why (a wrong code takes
  about 10 seconds). The host hears the chime when someone comes in.
- Create public room: anyone can join it from the list.
In the room, when both press "I'm ready", the game starts again by itself,
connected to the other player. Don't press anything while it restarts.

You hear "Connected to (name)". Then it is the game's own menus: 2 players
(Up from Fight, then Right), Versus Mode, One VS One; the other player joins
with Start, and each picks a fighter. Both players move the menus. There is no
pause in online fights. The distance cue and F6 always follow your own fighter, also
when you are player 2. A bad connection is said once ("Unstable connection",
"Waiting for (name)"); F5 reads the opponent's name, the ping and the input
delay. After the match the loser chooses Rematch, another fighter or the menu.
To leave: F1, Room tab, "End the session and go back to the lobby".
When a session ends (left, or the connection dropped) the game starts again with
the online window open, and the game ignores the controller until it closes:
you hear "Online session over"; press F1, or View and Y on the controller.

Both players need the same version of MK9 by Lauta; the mod keeps yours up to
date (section 9).


9. GAME AND MOD UPDATES

The mod keeps both MK9 by Lauta and itself up to date. At each start it
checks for newer versions of both, downloads them while you play, and says
"Game update X is ready" or "MK9 Access update X is ready. It installs when
you close the game." The next time you start, you hear "Game updated to
version X" or "MK9 Access updated to version X." Your settings, saves and
keys are kept. The updater's log is MK9Access\update.log.

Installing takes a moment after the game closes. If you start the game again
before it is done, nothing breaks: the update waits and installs the next
time you close the game. If an update really cannot be installed, the mod
says why at the next start (for example a security program blocked a file)
and tries again when you close the game.

Updates, in the settings menu (F4): "install when the game closes" (the way
described above, at first), "check and tell me" (you only hear "update X is
available"; nothing is downloaded), or "off" (no checks at all). To install
an update you were told about, set it back to "install when the game closes"
and start the game again.


10. KNOWN LIMITS

- Story Mode descriptions are in English and follow the English voice
  track's timing. Only the opening chapter has been tried so far; the
  short scenes before and after each story fight are not described.
- Online: King of the Hill and the four-PC 2 vs 2 have not been tried with
  the mod; in them the distance cue may take the wrong fighter as yours. Checkboxes in
  the port's windows don't say whether they are ticked, and the letters you
  type in a text box are not read back by the mod.
- The round timer and the pause screen's match stats are not read.
- Loading the Krypt sometimes crashes the game. It is a bug in the port and
  has been reported.
- Babalities and stage fatalities are not named.
- The pause menu's Controller Preset reads the preset's number only, not
  which button does what in it (Options > Controller reads that).


11. CREDITS AND LICENSES

MK9 Access by BlindChallengerX.
MK9 by Lauta: https://github.com/machinebreak/mk9-lauta (GPL).
Speech: Prism (MPL 2.0). Hooks: MinHook (BSD 2-Clause).
Krypt footsteps: Kenney (CC0).
Wall sound, enhanced move sound, the tick and tone, sonar blip and woodblock distance ticks, and
the hit and ducking sound packs (MK1, Drum kit, Notes, Woodblock): TBlaze, from MKX Access
(https://github.com/ItsTBlaze/MKX-accessibility, MIT).
Fatality and Story Mode descriptions voiced with Kokoro.
The licenses are in the licenses folder.
