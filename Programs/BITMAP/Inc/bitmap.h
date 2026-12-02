#ifndef BITMAP_H
#define BITMAP_H

#include "BMP_types.h"

#define BI_8_BIT 8
#define BI_24_BIT 24
#define MAX_PALETTE_SIZE 256

typedef int err_t;

err_t display_image(BITMAPFILEHEADER* file_hdr, BITMAPINFOHEADER* info_hdr);

#endif // BITMAP_H