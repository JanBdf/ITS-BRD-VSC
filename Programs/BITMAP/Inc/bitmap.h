#ifndef BITMAP_H
#define BITMAP_H

#include "BMP_types.h"

#define BI_8_BIT 8
#define BI_24_BIT 24

void read_palette(int amount);
void show_uncompressed(BITMAPINFOHEADER* info_hdr);
void show_compressed(BITMAPINFOHEADER* info_hdr);

#endif // BITMAP_H