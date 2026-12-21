#pragma once
// Plays romfs:/movies/<name>/video.pak (320x240 JPEG frames, 15 fps) + audio.bin (22050 Hz mono PCM16)
// on the top screen, centred. Blocks until finished; A / B / touch skips the clip.
// Returns 0 if the files are missing so the game can just carry on.
int movie_play(const char *name, int fps);
