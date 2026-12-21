# Smoothie Operator - blending stage (3DS)

A graphical version of the blending stage, using the artwork from the original Flash game
(blender, lid and ingredients were rendered from `smoothie_mixing12_kb.swf`).

## Build
GitHub: push this folder to a repo. The workflow in `.github/workflows/build.yml` builds it in the
devkitPro container. Download `smoothie-3dsx` from the Actions run (or run `make` with devkitARM + libctru).

## How it plays
- Top screen: the kitchen. Tapped ingredients fly into the blender, the lid flies on, the blender runs.
- Bottom screen: touch the FRUIT and MEAT plates, then LID, then BLEND. CLEAR empties the blender. START exits.
- Messages match the original build: new combo / already made / forgot the lid / missing ingredient.

## Files
- `source/game.h`  rules and drawing (no libctru, so it also builds on a PC)
- `source/gfx.h`   small software renderer for the 3DS framebuffers
- `source/main.c`  3DS glue (input, screens, romfs)
- `romfs/`         graphics + font in the 3DS-friendly format, `assets_src/` has the same as PNGs
- `tools/make_assets.py` converts the PNG captures to `romfs/*.bin`
- `tools/preview.c` renders screenshots on a PC: `gcc -O2 -o tools/preview tools/preview.c -lm && mkdir -p preview && ./tools/preview`

## Things to set
- `TOTAL_COMBOS` in `source/game.h` (default 25 = 5 fruits x 5 meats; the old build used 19).
  If some pairs are not valid, add the check in `game_touch` before starting the blend.
- Not included yet: story video, bottle label stage, sound.

## Lid-off cutscene
Pressing Blend with the lid off plays `romfs/cutscenes/dry_cleaned/` (81 raw 400x240 BGR8 frames @15 fps + `audio.bin`,
22050 Hz mono PCM16): juice splatters out of the blender, Ruff covered in it, voice line, then the blender resets.
A / B / touch skips it. Code: `source/cutscene.c`, trigger in `game_touch()` (game.h) and `main.c`.

## Episode clips (opening / phone calls / ending)
`romfs/movies/{intro,ending}/` = `video.pak` (320x240 JPEG frames, 15 fps, decoded with `stb_image`) + `audio.bin`
(22050 Hz mono PCM16). `intro` (opening + phone calls) plays at launch, `ending` plays when the last smoothie is made. Code: `source/movie.c`.
