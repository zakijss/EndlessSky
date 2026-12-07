# Changelog

Port versions of Endless Sky for the Miyoo Mini Plus. Each one names the upstream version it is
built on.

## 1.7 (7 December 2026)

Built on Endless Sky 0.11.5 (upstream development branch, 5 December 2026).

- Battery warning, in Preferences under Mini Plus: the first low battery alarm comes at 10%, 15%
  (as before) or 25%, or never. The second is still at 5%.
- Upstream's last week: missions and events can open or close a planet to you, an outfit or the
  weapon that killed a ship can change its explosion, the crossfire game rules cover more than
  fighters, and a new preference lets fleet orders steer the flagship too.
- Fixes from upstream: locked fighters dock with their carriers again, NPCs that linger no longer
  chase targets outside their system's fence, and the Free Worlds refugee mission to Humanika no
  longer appears on pirate planets.

## 1.6 (28 November 2026)

Built on Endless Sky 0.11.5 (upstream development branch, 28 November 2026).

- Upstream's last week: Drak Revelations 2, Coalition Powerless missions and message buoys,
  Syndicate supply fleets to Tarazed, more choices in Riley's mission, fixes to several Free
  Worlds, Lost Racer and Timothy Radrickson missions.
- New game rules: take-off protection (no departing into a hostile fleet), captured ships
  locked by default, and a rule for what jettisoned outfits are worth.
- Fixes from upstream: the flagship obeys hold fire again, a crash in collision checks, the
  logbook's down arrow, and NPCs drop an assist request when a hostile turns up.

## 1.5 (19 November 2026)

Built on Endless Sky 0.11.5 (upstream development branch, 18 November 2026).

- Updates are signed. Every release is signed with the port's release key, and the updater
  installs a package only if its signature checks out against the key the game already has; an
  unsigned or wrongly signed package is thrown away before anything is installed. The check runs
  again just before installing, so a file changed on the card in between is refused too.
- The updater only installs a version newer than the one you have, read from inside the signed
  package, so an old release can't be offered again as a new one.
- Endless Sky is in MiniMart (Ports, Space), signed the same way.

## 1.4 (19 November 2026)

Built on Endless Sky 0.11.5 (upstream development branch, 18 November 2026).

- The game updates itself from this port's GitHub releases. When you start it, it looks for a
  newer version at most once a day, in the background; if there is one, the main menu says so
  under Port info. Port info shows the update and has a Download button (and Check again). The
  download is the small update package each release now carries (binary, data and any changed
  images, a few MB), is checked against its SHA-256, and is installed by the launcher the next
  time you start the game, before anything loads. A damaged download is thrown away and the game
  stays as it was.
- From this version every release carries `EndlessSky-Miyoo-update.tgz` and its `.sha256` beside
  the full zip.

## 1.3 (19 November 2026)

Built on Endless Sky 0.11.5 (upstream development branch, 18 November 2026).

Upstream changes:
- New optional game rules (Preferences, Gamerules, all off by default): captured ships can come
  with locked computer systems (no weapons, no passenger quarters) until a shipyard rewires them
  with the new Rewire button, and locked ships sell for scrap; friendly fire between ships of the
  same or allied governments, with its own damage multiplier.
- Jump drives list how long their jump takes. Plugins can now make inertialess engines (the
  ship flies where it faces, at a throttled speed) and jump drives with their own jump time.
- The Overcharged Pulse Laser is reworked, the Radiant Shield Shunt can no longer be removed,
  Korath raiders carry less crew, and Heliarch and Coalition boarding values are updated.
- Fixes: a ship that must stop before jumping no longer gets stuck, auto-targeting only picks
  destinations of missions you can complete, the map search finds systems and planets by their
  shown names, the Missions button on the map is the right size, parked ships are no longer
  outlined, and selling a locked ship drops its depreciation records.

Port:
- The new lock icon is shipped at the interface size.
- Sprite memory: textures the game drops are handed back to the system before it measures free
  memory, so the sprite budget no longer shrinks over a long session.

## 1.2.1 (12 November 2026)

Built on Endless Sky 0.11.5 (upstream development branch, 10 November 2026).

- On a planet, the D-pad can again reach Depart and the other screen tabs once Trading, Bank,
  Hire Crew or the Spaceport is open. Those screens pass their clicks through to the planet
  beneath them, but the D-pad had been keeping only the open screen's own buttons; it now keeps
  the planet's as well.

## 1.2 (11 November 2026)

Built on Endless Sky 0.11.5 (upstream development branch, 10 November 2026).

Handheld features (Preferences, Settings, last page "Mini Plus"):
- In menus the D-pad jumps between buttons and list rows, outlined in orange; holding repeats. The
  map keeps the free pointer.
- Button hints: hold Select or Start for a moment to see what each button does; a notice when
  Select switches between flying and the pointer.
- Rumble on hull hits, failing shields, jumps and losing the flagship (off, light, strong).
- Battery: warnings at 15% and 5%; at Onion's cut-off (4% by default) the game quits as Quit does
  (saving on a planet) and Onion shows its low-battery screen and powers off.
- Battery saver: on planets and menus, 20 frames a second and the CPU on demand.
- Start in last save: skip the main menu at launch.
- Stay awake in flight: Onion's sleep timer no longer stops a long autopilot trip.
- Waking from sleep in flight opens the main menu (the game pauses).
- Save in flight: Start+R2 saves wherever you are, and leaving in flight (Menu, a flat battery,
  Onion's sleep, Quit) saves first; loading such a save starts in flight at that spot (other
  ships are placed anew). Off in Preferences gives the PC behaviour (only landing saves).
- Menu now leaves for Onion's game switcher, saving first.
- Slow pointer: hold Start while moving the pointer for fine aim (the map).
- Dim when idle: the screen dims after a minute without a button press (30 s to 5 min, or off);
  the next press only wakes it.
- Buttons for the commands upstream leaves unbound: fleet jump (Start+Up), fleet scan
  (Start+Down), turret tracking (Start+Left); Start+B centres the map on your system.
- Saves and settings are written to a temporary file and renamed into place.

Picture quality and speed:
- Drawing uses both CPU cores: big sprites, fills, the map fog, stars and other shapes are shared
  between them in small bands of rows.
- Blending and smooth sprite sampling use the CPU's NEON vector unit (four pixels at once).
- Sprite smoothing (Preferences, Settings, Mini Plus): "auto" smooths sprites whenever the frame
  has time for it, which is always on planets and in menus and often in flight, and backs off
  in heavy scenes instead of dropping frames. "off" and "always" as before.
- Ships, planets, asteroids and effects ship at three more sizes (0.4, 0.56 and 0.8), and the
  game loads the one drawn pixel for pixel at your view zoom.
- Faster starfield; the background haze stays sharp-filtered (it is soft art).
- Sprite memory follows the memory the system has free (up to 20 MB as before), so jumping to a
  new system no longer pushes the game into swap when other apps hold memory.

## 1.1 (11 November 2026)

Built on Endless Sky 0.11.5 (upstream development branch, 10 November 2026).

- Upstream changes: the game saves right after landing, fleet cargo use and capacity in Player
  Info, custom capacities in Ship Info, NPC placement and
  spawning options for missions, "unremovable" and "nondepreciable" outfits, game data
  conditions, and fixes for new-pilot gamerules and NPC ships loaded from saves.

## 1.0 (8 November 2026)

Built on Endless Sky 0.11.5 (upstream development branch, 7 November 2026).

First release.

- The whole game on the Miyoo Mini Plus under Onion OS (Games, Ports, Space).
- Software renderer: flight at 30 frames a second, full game speed in battles and hyperspace.
- Layouts for every menu and planet screen on the 640x480 screen.
- Button controls with Select and Start layers, a pointer for menus and an on-screen keyboard.
  Help messages and tutorials name the Miyoo's buttons.
- Status bar with the time, Wi-Fi and battery, and an optional frame counter (Preferences,
  Settings, Show frame rate).
- Port info page in the main menu.
- Sound effects and ambient loops.
- Menu opens Onion's game switcher.
