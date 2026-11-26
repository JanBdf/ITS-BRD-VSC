#ifndef BITMAP_H
#define BITMAP_H

#include "BMP_types.h"

void read_palette(int amount);
void show_uncompressed(BITMAPINFOHEADER* info_hdr);
void show_compressed(BITMAPINFOHEADER* info_hdr);

#endif // BITMAP_H