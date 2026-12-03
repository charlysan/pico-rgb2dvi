#ifndef RGB2DVI_SHOT_H
#define RGB2DVI_SHOT_H

#include <stdbool.h>
#include <stddef.h>

// The picture on screen to shots/<prefix>_NNNN.bmp on the SD card; messages on the OSD.
bool shot_take(const char *prefix, char *path, size_t size);
int shot_save(const char *path);    // card mounted; a FatFs FRESULT

#endif
