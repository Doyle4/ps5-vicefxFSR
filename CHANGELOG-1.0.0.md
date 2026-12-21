**ViceFX 1.0.0 changelog (since F7c)**

**Auto-launch (21 December 2026, issue #10), same file name `ps5-vicefx-1.0.0.elf`, SHA-256 `a1f9216b…`:**

* The release file is now the resident auto-launcher (native/auto) with the hotfix 3 payload inside: send it once per jailbreak and every launch of the game gets ViceFX, also after closing the game and starting it again (the plain payload hooked one launch only)

**Hotfix 3, memory (21 December 2026), same file name `ps5-vicefx-1.0.0.elf`, SHA-256 `5453aad2…`:**

* FSR3 frame generation builds again beside FSR4 (it fell back to MOTION): ViceFX's own heap no longer takes a whole new 64 MiB of system memory in mid-session, so the build has its room
* Output 4K opens with Frame gen on (it waited for ever before)

**Hotfix 2, Lossless Scaling 3.3 (21 December 2026), same file name `ps5-vicefx-1.0.0.elf`, SHA-256 `1474416a…`:**

* LSFG also takes Lossless Scaling 3.3's `Lossless.dll` (3.2.2.0 still works): the first launch with 3.3 translates its shaders once and keeps them in `lsfg-spirv.bin` beside the DLL
* WINDY NATURAL 1.0 lighting starts ON once more after the update (film and lens picks kept)
* Game graphics back on the Upscaling page (Series S / Series S low presets, a new RT BVH row on the Lighting page)
* Every ViceFX file in one folder, `/data/viceFx/` (settings, switches, `ps5-lsfg`, `ps5-fg-lens`, logs in `ps5-framegen-logs`): the first start moves what older builds left in `/data/` there; nothing is deleted. The old `/data/ps5-lsfg/` is still read

**Hotfix (21 December 2026), same file name `ps5-vicefx-1.0.0.elf`, SHA-256 `9f2f118c…`:**

* Every film and lens effect starts OFF once after the update (film, grain, halation, bloom, streak, mist, lens, depth of field, lens effects; your picks are kept, turn them back on in the menu), and WINDY NATURAL lighting starts ON. Lighter: 1080p → 4K runs about 33 fps on a base PS5
* Turning the lens OFF now also turns its vignette, chromatic aberration and softness OFF (they cost about 3 ms at 4K with nothing else on)


**Supports:** GTA VI **01.002.001** (PPSA38500) on a jailbroken PS5 or PS5 Pro, any firmware (ELF loader on port 9021, kstuff running). Checked on a base PS5, FW 10.40. Other game versions: not supported

**New ✨**

* ⚡ LSFG (Lossless Scaling frame generation) beside FSR4: LSFG 3.1 is now the third generator (Generator row: MOTION / FSR3 / LSFG)
  * Bring your own `Lossless.dll` (Lossless Scaling 3.2.2.0, from the app's Steam folder): copy it over FTP to `/data/ps5-lsfg/` on the PS5, pick LSFG, restart the game. No ViceFX file carries it ([steps](https://github.com/windystrife/ps5-vicefx#lsfg-lossless-scaling))
  * Works at Output 1440p and 4K, so render 1080p → 2160p (FSR4 or FSR4-SOLIZ) runs with it; about 1.75 ms of GPU a generated frame at 4K on a base PS5
  * Made from the picture alone (no motion vectors): the cleanest HUD and menus of the three generators
  * Tuning > LSFG flow scale: AUTO / 50% / 75% / 100% optical-flow resolution, lower is faster (next launch)
  * Tuning > LSFG in HDR: lets LSFG run with HDR output; experimental, checked on a base PS5 only. If its 10-bit path fails, the help says so and real frames run in HDR
  * Tuning > Character guard also works with LSFG: the player is taken from the real frame inside their outline, no ghosting around them
  * The Generator row's help shows LSFG's state: running, being built (a few seconds), no room this session, no DLL found
  * One generator a session: the Generator row picks the one for the next launch and the others are never loaded, which leaves the memory for LSFG and Output 4K
  * `/data/ps5-fg-f4t-no4k` holds an LSFG session at Output 1440p (the old behaviour)
* 🚗 Glossy cars: R3 + D-pad Up steps Off → Gloss → Very glossy → Mirror on the cars' own paint; roads, people and buildings stay as they are, Off puts the game's car shading back exactly
* 🎞️ WINDYFILM / WINDYLIGHTING as the PC mods (VODKA 0.7.7 / LMB 0.6.3): the same choice lists and rows, 112 lenses with 17 looks, lens photos beside the lens rows
* 📦 The lens pack is in the release: `ps5-vicefx-1.0.0-lenses.zip` (112 lenses, their bokeh maps and pictures). Unzip it and copy the `ps5-fg-lens` folder over FTP to `/data/` on the PS5
* 🌅 WINDY NATURAL 1.0 lighting (WINDYLIGHTING > Lighting): the game's own time cycle retuned, based on the style of NaturalVision Enhanced (NVE) on PC
* 🎥 Depth of field, as on the PC (WINDYLIGHTING > Depth of field), a real lens blur in front of and behind the focus:
  * CINEMATICS ONLY (the default when on): blur only in cutscenes and the game's cinematic cameras; while you play the picture stays sharp and the blur costs nothing. WHOLE GAME blurs all the time, OFF never. No button: the blur comes on by itself when the game's cinematic camera takes over (found from the camera itself) and goes off as soon as you play again; with Focus AUTO it holds what the cinematic shot puts in the middle, with THE CHARACTER it stays on your character
  * Bokeh in the lens's own shape: each lens with a bokeh map (Helios 44-2, Petzval, ...) draws its out-of-focus lights in that lens's shape, turned along the field so they swirl toward the corners; lenses without one draw round discs
  * Focus: THE CHARACTER (always yours, even off centre), AUTO (whatever is in the middle) or a held distance; Aperture (smaller number, more blur, never wider than the lens), Blur amount (1 as on the PC), Bokeh boost for brighter discs from lights
  * DOF quality: AUTO / QUARTER / HALF. QUARTER makes the blur at a quarter of the output (960x540 at 4K) and costs about +4.2 ms on a base PS5; HALF has finer edges and discs for about +10 ms; AUTO picks HALF on a PS5 Pro, QUARTER on a base PS5
  * Picking a lens with Depth of field OFF turns it on (CINEMATICS ONLY)
* 🧩 ViceTuner merged in (HSgod): LOOK & WORLD page with 16 looks (Vice City Neon, Filmic Cinema, Neo-Noir B&W, ...), Saturation, Exposure, Warmth, Bloom, Film grain, Lens effects, all live
* 🧩 VI-Patch merged in (ZiZc3): its own menu page runs your VI-Patch file row by row (First person, Freecam, Gyro aim, Play as Mandy / Vicky, ...), with a code-room check so frame gen still fits; your file is recognised from any 5 of its rows
* 🩷 VI-Patch and ViceTuner pages in the game's own Settings too, as the PC versions: same sections, order, names and steps; Look adds contrast, highlights, saturation (5 % steps), vignette (0–150 %), stars and sun light; rows ViceFX already runs show locked
* 🎮 Trainer, 4 pages, Triangle opens it from any menu page
* 🧍 PLAYER: God mode, Never wanted, Wanted level, Heal, Infinite stamina, Run speed, Invisible, Super jump, No ragdoll, Ignored by police / everyone
* 🔫 WEAPONS: Infinite ammo, Refill ammo, three weapon sets
* 🚙 VEHICLE: spawn 16 vehicles, each on its wheels in front of you; Repair, Vehicle god mode, Flip upright, Top speed +25 / +50 / +100 %, Seatbelt, Wash
* 🌦️ WORLD: Hour, Freeze time, Weather, Season, Slow motion, Traffic, Pedestrians; Go to place (16 spots), map waypoint and four saved places. Lighting only shows here; set it in WINDYLIGHTING
* 🌧️ Real rain: DRIZZLE / RAIN / SHOWER / THUNDERSTORM set the game's own rain amount
* ⏩ Game TAA under FSR4 = SKIP (Upscaling page): the game's own TAA stops running under FSR4, about 3 ms back at 4K output (experimental)
* 🌗 HDR trim: make HDR look like your SDR with `hdrmatch-g`, `-gam`, `-sat`, `-off`, live; SDR stays exactly as before
* 📊 Overlay position (Tuning): stats bar TOP / BOTTOM / AUTO, live
* 🔭 Field of view 70–140 %, live
* 🏔️ Quality lock and LOD lock: no more shadow and draw-distance cuts in action and at speed
* 🕹️ Menu button: L1 + R1 + touchpad, a 1 s hold, L3 + R3 or an L3 + R3 hold
* 🔛 Picking FSR3 or LSFG turns the Frame gen row back ON
* 📜 Your XML patches: entries that can't be used are hidden, and the loader log says why. `PPSA38500.xml` in the download: the frame-rate and PSSR patches plus the VI-Patch and ViceTuner patches ViceFX has built in, each credited (not needed with ViceFX; without it, put it in `/data/user/patches/xml_prospero/`)
* 🙈 The game's Graphics settings tab is hidden until it's shown to work
* 🌴 New menu look: Vice City colours, dusk sky, palms
* 🏷️ New name, ViceFX: logo, Payload Manager name and icon, links to windystrife/ps5-vicefx

**Faster ⚡** (base PS5, render 1080p → output 4K, GPU timestamps, 15 s averages)

* 🌾 Lab film grain: +2.1 → +0.5 to +0.8 ms (its noise is made once a frame on a small tile)
* ✨ Lens flare: +0.8 → +0.6 ms (dark parts of the frame are skipped, about 0.2 ms back)
* 📊 What each effect costs: FSR4 upscale 4.7 ms, Film LUT +1.2, grain Even +0.3 / Fine +0.6, Halation +0.9 to +1.1 (Wrap +1.0), Film bloom +1.1 to +1.2, Mist +0.8, Anamorphic streak +0.7, Sharpness +0.5, DOF Quarter +4.2 / Half about +10 ms. A 40 fps frame has 25 ms in all
* 📊 At render 1440p → output 4K (FSR4-SOLIZ, photo studio, same method): FSR4-SOLIZ + Film LUT 5.6 ms, Halation WRAP +1.0, grain Even Strong +0.6, Anamorphic streak UDS FLARE +0.7, Film bloom +0.1 with Halation on, Mist Black 1/4 +0.7; all together 8.6 ms; depth of field QUARTER (WHOLE GAME) +3.9, 12.5 ms with everything on

**Fixed 🔧**

* 🌃 FSR4 at night: no more grey flicker when a strong light enters the frame; exposure follows the game's input, not FSR4's history (frame-to-frame step 0.003 against the game TAA's 0.02)
* ✨ Lens flare streaks hold still: no more pumping at neon signs and lamps (step cut to about a fifth, brightness kept within 0.05 %)
* 🟦 Squares over trees and buildings below 1440p with the "darkened edges off" patch (issue #16, thanks ExplodingFistz): at render 1080p and lower ViceFX turns on the game's own volumetric full resolution (`volres-auto-off` leaves it alone)
* 🔁 Switching FSR4-SOLIZ ↔ FSR4 FULL live no longer closes the game (12 switches in a row held); the switch checks memory first and says so if it can't
* 🔍 Focus (L3 + R3) keeps FSR4 and your Color preset (it used to drop back to the game's TAA; issue #11)
* 👣 MOTION x2: moving car and pedestrian shadows no longer jump on generated frames (issue #4; `noshadowfade` turns it off)
* ☀️ FSR4 in HDR: steady exposure in still scenes, no flash on skipped frames, Sharpness leaves highlights alone (issue #6)
* 🎯 Frame gen off: the game paces its own frames again (issue #6)
* 🌙 Less grain at night: Sharpness backs off in dark areas
* 🎨 Film LUT colours, as the PC: a coloured lamp keeps its colour instead of going paper white, nights no longer turn grey; HDR contrast starts at 100 % (off)
* 🌾 Film grain in bright areas: no more purple / green specks on lit walls
* 🟣 PS5 Pro: frame generation starts again (issues #5, #12), and a Pro in TAA mode can pick FSR4 on the Upscaling page
* 🧷 Frame gen not starting at a 1440p render (reported on FW 10.01): the Frame gen row now says ON: NEEDS 1080P, and its help says what to change
* 📌 The stats bar no longer jumps to the bottom when OnionHEN Mod isn't running

**Coming next 🔭** (planned, not in 1.0.0)

* 🧠 FSR4-SOLIZ trained again: less ghosting at fast speed
* 🪶 A new FSR4-SOLIZ LITE for 1440p → 4K, so the film effects stay on at 30 fps
* 🚗 The cars' paint shader rewritten, as ENB and NVE did on PC: lighter and less noisy, keeping the reflections
* 🎛️ The game's graphics settings down to Series S / Series S low, checked on the console that they really apply
* ☀️ Ray tracing in the game Settings: tune the game's ray-tracing options or turn them off, for more frame rate
* 🎬 Depth of field that follows the game's own cutscene camera (its focus distance, as the PC version reads it), so a dialogue keeps the one the game frames in focus (R&D)
* 👁️ Eye focus: depth of field that focuses on the eyes of the person in focus (R&D)

**Known ⚠️**

* LSFG makes one frame per real frame (x2), from the picture alone: the HUD and fast edges may smear a little more than with MOTION or FSR3
* No `Lossless.dll` in `/data/ps5-lsfg/`: an LSFG session shows real frames only, and the Generator row's help asks for the DLL
* Changing the generator takes a game restart
* FSR3 X3 / X4 hold Output at 1440p; at Output 4K, FSR3, MOTION and LSFG run x2
* Trainer, Look & world and VI-Patch page: story mode on 01.002.001 only, back up your save first
* VI-Patch: with many code entries on, frame gen may say NO ROOM
* Don't run ViceTuner beside this payload
* In Focus, frame gen pauses and comes back under a second after
* Glossy cars: Gloss is subtle, Mirror is the one you'll see; after about 128 car types in one session new ones stay matte (logged, safe)
* Issue #16: checked at render 1080p → 4K; at 720p the squares may stay; with frame gen on at Output 1440P the fix waits for your next render or output change
* Small neon lights can still shimmer a little at night: the game's own input flickers there first
* Depth of field CINEMATICS ONLY is checked on the idle cinematic camera; cutscenes, driving and aiming not yet. At QUARTER, fine hair against a blurred background can show bright specks; HALF is cleaner
* Anamorphic 2.00x stretches every bokeh disc upright, which hides a lens's swirl: use 1.00x to see it
* Game TAA SKIP: after switching back the picture may ghost for a few frames
* HDR trim has no menu row yet, it's set by files
* The game's Paper White changes the look more than you'd think: try 60–65 if HDR looks dark next to SDR
* The PS5 Pro fix hasn't been checked on a Pro yet (there is none here)
