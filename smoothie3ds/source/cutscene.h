#pragma once
// Plays romfs:/cutscenes/<name>/f000.bin.. (raw 400x240 BGR8 frames) with audio.bin
// (22050 Hz mono PCM16) on the top screen. Blocks until finished; A/B/touch skips it.
// Returns 0 if the frames are missing so the game can just carry on.
int cutscene_play(const char *name, int frame_count, int fps);
