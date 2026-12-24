**ViceFX 1.1.2 changelog (since 1.1.1)**

**Supports:** GTA VI **01.003.001** (PPSA38500 and PPSA01547) and **01.002.001** (PPSA38500), one file for all of them, on a jailbroken PS5 or PS5 Pro (ELF loader on port 9021, kstuff running). On any other version it stops before it changes anything

**New ✨**

* **VI-Patch works on 01.003.001**, on both title IDs. Keep VI-Patch's own file (1.9.5, made for 01.002.001) in `/data/viceFx/ps5-fg-patches/`: ViceFX finds each entry's place in the running game by itself. The file is not changed, and nothing of VI-Patch ships with ViceFX
  * Three entries are not moved: Weather fix (built into ViceFX as Story Mode Weather Fix), No clothing and Uncensored
  * An entry of another VI-Patch version works when it is the same as in 1.9.5; a changed one stays off and says which version it is for
  * A file made for 01.003.001 goes first where you have both

**Fixed 🔧**

* **Trainer, Wanted level** works on 01.003.001: the row was grey
* **Trainer, Wanted level 0 and Never wanted** now end a search that is already on, and its stars go. Before, only new stars were kept away

**What was checked**

* On a base PS5, FW 10.40, PPSA01547 with 01.003.001 (24 December 2026):
  * With this file: Never wanted with 3 and with 5 stars on. They were gone within a second and did not come back, also after it was switched OFF
  * With test builds that differ from this file only in the Trainer's wanted level code:
    * Wanted level from 5 to 0
    * VI-Patch's own 1.9.5 file: 30 entries found their place; No Camera Shake was put in, First person and Freecam were used in the game. The other entries were checked on PC only
    * FSR3 x3 with UNLOCK FG 120HZ, 1080p to 1440p: about 40 real and 120 fps on screen
    * The Trainer's Infinite ammo, Refill ammo, Weapon set and Ignored by: the game took them
* Not run on a console with this file: PPSA38500, a PS5 Pro. On 01.003.001 still never tried: FSR3 x4 and the Trainer's Season, Freeze time, Repair, Vehicle god mode, Flip upright and teleports (back up your save first)
* 01.002.001: checked on PC only

**Known ⚠️**

* On some consoles the game does not load at its usual address and closes when frame generation starts ([issue #33](https://github.com/windystrife/ps5-vicefx/issues/33), firmware 14.10). This version does not fix that yet
* The game saves by itself while you play, also after an arrest. Clear the stars, or back up your save, before you play with Wanted level
* The test console was found switched off after the game was closed, twice by now: once before 1.1.1, once with a test build of this version. We found no cause. The last run, with this file, closed normally. If yours does this, please tell us
* In very fast turns with LSFG, small text on glass can still look doubled and thin streaks can stay at the player's edge
* LSFG needs your own `Lossless.dll`, from Lossless Scaling 3.2.2.0 or 3.3. Version 4.0 is not supported

**Source:** as with 1.1.0, the 01.003.001 tables are not in the repository. A build made from this source knows 01.002.001 only and refuses other versions

**Files**

* `ps5-vicefx-1.1.2.elf`: the payload with its resident auto-launcher. Send it once per jailbreak; every launch of the game gets ViceFX until the console restarts. SHA-256 `cf5eff9bae0304ed0cdcc5754f220e74360007a3027e7c26048a41e4bbafe461`
* `ps5-vicefx-1.0.0-lenses.zip`: the lens pack, the same file as with 1.0.0. Skip it if you already have it
