**ViceFX 1.1.0 changelog (since 1.0.0)**

**Supports:** GTA VI **01.003.001** (PPSA38500 and PPSA01547) and **01.002.001** (PPSA38500), one file for all of them, on a jailbroken PS5 or PS5 Pro (ELF loader on port 9021, kstuff running). ViceFX tells the version by the game's own code at every launch. On any other version it stops before it changes anything

**What was checked**

* On a base PS5, FW 10.40, with 01.003.001 (23 December 2026):
  * PPSA01547, in the open world: frame generation MOTION x2 and FSR3 x2, FSR4-SOLIZ 1080p → 1440p, FSR4 FULL at 1440p, WINDY NATURAL lighting on and off live, films, one ViceTuner look, Field of view
  * PPSA38500, in the opening of the story: frame generation MOTION x2, WINDY NATURAL lighting on and off live, a film, the menu pages. The two titles have the same game code in 01.003.001
* LSFG x2, x3 and x4 on 01.003.001: run in game on both titles, up to 120 fps with UNLOCK FG 120HZ (`Lossless.dll` 3.2.2.0 and 3.3)
* Not run on 01.003.001 yet: FSR3 x3 / x4, a PS5 Pro. Output 4K and about half of the Trainer's rows were run later, see [1.1.1](CHANGELOG-1.1.1.md)
* 01.002.001: this build was checked on PC only (its addresses are the ones 1.0.0 used). If something is worse there than with 1.0.0, tell us; [1.0.0](https://github.com/windystrife/ps5-vicefx/releases/tag/v1.0.0) stays available

**New ✨**

* 🎮 Game version 01.003.001, on PPSA38500 and PPSA01547 (issues #22, #23, #24, #26): upscaling, frame generation, film, lens, lighting, ViceTuner looks, glossy cars, the built-in game patches and the menu look up the running version's own places
* ⚡ LSFG x3 / x4 beside FSR4 (Multiplier row; issue #29), at Output 1440p: about 3.9 / 6.4 / 8.9 ms of GPU a real frame at x2 / x3 / x4 on a base PS5 (run on 01.002.001)
* 🌏 Language row (Main page): the menu and the stats bar in English (the default) or Simplified Chinese, live. Translation by @lzq960605 (pull request 25, issue #19)

**Fixed 🔧**

* PS5 Pro: FSR3 frame generation and FSR4 no longer close the game when they are built (issue #12; the fix of the Pro test build of 21 December, confirmed there by a player)
* LSFG: the player's head and upper body no longer wobble when the camera turns (the Character guard now runs over LSFG's frames beside FSR4; issue #29)
* LSFG: no generated frame across the end of a menu or a camera cut (the still pause picture was blended into the scene)
* LSFG: a HUD that stands still is taken back from the real frames, and so are pixels that fit neither of them (checked on PC only)
* "module.img: open-failed" on consoles where the game cannot see `/data` (issue #30): the payload now puts `/data/viceFx` in the game's sandbox itself, only where it is missing, and takes it away when the game closes (checked on PC only: please tell us whether it helps)

**Known ⚠️**

* **VI-Patch on 01.003.001:** VI-Patch's published file (1.9.5) is made for 01.002.001. On 01.003.001 its entries stay off and the page asks for a file for that version. The patches built into ViceFX (Field of view, Story Mode Weather Fix, resolution, motion blur, skip intro and the others) do not need it
* LSFG needs your own `Lossless.dll`, from Lossless Scaling 3.2.2.0 or 3.3. Version 4.0 is not supported

**Source:** the 01.003.001 address tables (`game_build_0103.h`, `game_patches_0103.h`, `game_tc_0103.h`) are not in the repository. A build made from this source knows 01.002.001 only and refuses other versions

**Files**

* `ps5-vicefx-1.1.0.elf`: the payload with its resident auto-launcher. Send it once per jailbreak; every launch of the game gets ViceFX until the console restarts. SHA-256 `375bbdec04a0f8e4f695a705dfff9c6d157305de6acba8ab9e8edde3fe9be6e4`
* `ps5-vicefx-1.0.0-lenses.zip`: the lens pack, the same file as with 1.0.0. Skip it if you already have it
