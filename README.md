# SmoothieOperator-Wii

A Wii Homebrew Channel port of the Smoothie Operator blending stage.

## Install on an SD card

1. Download `SmoothieOperator-Wii.zip`.
2. Extract the archive.
3. Copy the extracted `apps` folder to the root of a Wii-compatible SD card.
4. Launch Homebrew Channel and select **Smoothie Operator**.

The result should look like this:

```text
SD:/apps/smoothie/boot.dol
SD:/apps/smoothie/meta.xml
SD:/apps/smoothie/romfs/
```

## Controls

- Hold A while pointing at an ingredient, drag it to the blender, then release.
- Point at LID, BLEND, CLEAR, YES, or NO and press A.
- D-pad left/right: choose fruit or meat
- D-pad up/down: switch fruit/meat row
- A: add the highlighted ingredient
- B: toggle the blender lid
- 1: blend
- 2: clear the blender
- Point at YES/NO and press A to answer the story prompt.
- PLUS or Home: exit

## Build from source

The Wii build uses devkitPro's devkitPPC and libogc.

```sh
cd wii
make package
```

This produces `SmoothieOperator-Wii.zip` with a ready-to-copy `apps/smoothie` folder.
