# Smoothie Operator for Wii

This is a Wii Homebrew Channel port of the 3DS blending game. It builds a `boot.dol` and a ready-to-copy SD-card package; it does not create a Wii disc image.

## Build

Use the devkitPro Wii environment with devkitPPC and libogc, then run:

```sh
cd wii
make package
```

The output is `wii/SmoothieOperator-Wii.zip`. Extract its `apps` directory to the root of an SD card and launch Smoothie from the Homebrew Channel.

## Controls

- Hold A while pointing at a fruit or meat, drag it to the blender, then release.
- Point at **LID**, **BLEND**, or **CLEAR** and press A to use that control.
- Point at **YES** or **NO** and press A to answer the story prompt.
- D-pad left/right chooses an ingredient; up/down switches between fruit and meat.
- A adds the highlighted ingredient. After adding fruit, selection moves to meat.
- B toggles the lid, 1 blends, and 2 clears the blender.
- A/B answer the story prompt when not pointing at an on-screen option; PLUS or HOME exits.

The existing intro, story clips, ending and lid-off cutscene play on the Wii. Their original PCM audio is played when available. Gameplay and asset data are loaded from `sd:/apps/smoothie/romfs/`.
