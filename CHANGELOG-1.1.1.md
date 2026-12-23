**ViceFX 1.1.1 changelog (since 1.1.0)**

**Supports:** GTA VI **01.003.001** (PPSA38500 and PPSA01547) and **01.002.001** (PPSA38500), one file for all of them, on a jailbroken PS5 or PS5 Pro (ELF loader on port 9021, kstuff running). On any other version it stops before it changes anything

**Fixed 🔧**

* **LSFG in fast camera turns:** the player and the walls behind him no longer come apart when the camera turns at full speed. The check of LSFG's frames against the two real ones used to wait until a HUD had been on screen; now it also runs with none, and in fast turns it puts back whole blocks instead of single pixels
* **LSFG:** the player's outline is kept from the real frame beside a near wall too
* **Mode 40→120** (FSR3 or LSFG at Output 1440p) now gets the x3 it needs by itself when the game starts. Before, without `ON X3` it made no generated frames and still said "FRAME GEN STARTING"
  * Picked during the game, the row says `40→120: RESTART`
  * Where it cannot make frames (MOTION, Output 4K, no memory for x3) it says `40 LOCK, NO FG` and points to UNLOCK FG 120HZ

**What was checked**

* On a base PS5, FW 10.40, with 01.003.001 (23 December 2026), Render and Output 1440p, Upscaler OFF, Generator LSFG:
  * PPSA01547, in the open world: Mode 40→120 with x3 by itself, the camera turned at full stick, the menu's new texts
  * PPSA38500, in the opening of the story: UNLOCK FG 120HZ with x4, about 120 fps in a light scene; in heavy ones the dynamic count goes down to x2
  * PPSA01547, in the open world: Output 4K with FSR4-SOLIZ from 1080p and FSR3 x2, about 30 real and 60 fps on screen
  * PPSA01547, the Trainer: the PLAYER page (all but Ignored by), Spawn, and WORLD's Hour, Weather, Clear weather, Slow motion, Traffic and Pedestrians. The game took every one of them. **Wanted level stays grey on 01.003.001**: this build does not find that function of the game yet
* Not run on a console with this build: a fast turn at x4, FSR4 beside LSFG, MOTION (unchanged since 1.1.0) and a PS5 Pro. On 01.003.001 still never run: FSR3 x3 / x4 and the Trainer's other rows (back up your save first)
* 01.002.001: checked on PC only

**Known ⚠️**

* In very fast turns with LSFG, small text on glass can still look doubled and thin streaks can stay at the player's edge
* The stronger check costs GPU time: about 7.5 ms a real frame at x3 in a fast turn at 1440p on a base PS5, about 2 ms more than 1.1.0
* Mode 40→120 needs a game that reaches 40 real fps. At 1440p with the Upscaler OFF the test scene ran at about 30, so 84 to 94 fps on screen; upscaling from 1080p leaves more room
* The test console switched itself off once, just after the game was closed, when it had been on for more than 7 hours. We found no cause; it did not happen in the test after that. If yours does this, please tell us
* VI-Patch's published file (1.9.5) is made for 01.002.001; on 01.003.001 its entries stay off
* LSFG needs your own `Lossless.dll`, from Lossless Scaling 3.2.2.0 or 3.3. Version 4.0 is not supported

**Source:** as with 1.1.0, the 01.003.001 address tables are not in the repository. A build made from this source knows 01.002.001 only and refuses other versions

**Files**

* `ps5-vicefx-1.1.1.elf`: the payload with its resident auto-launcher. Send it once per jailbreak; every launch of the game gets ViceFX until the console restarts. SHA-256 `07734e8a01cb8efa04409abaf1ca3e3e709056989782c87aecd25b3b5dbc5fae`
* `ps5-vicefx-1.0.0-lenses.zip`: the lens pack, the same file as with 1.0.0. Skip it if you already have it
