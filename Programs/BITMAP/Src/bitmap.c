
#include "LCD_GUI.h"
#include "LCD_general.h"
#include "input.h"        /* ask_transport, init_input */
#include "bitmap.h"
#include <stdint.h>
#include <timer.h>

static int palette_size;
static RGBQUAD palette[256];

static COLOR calc_color(RGBTRIPLE* triple) {
   COLOR color = 0;

   color |= (triple->rgbtBlue  / 8) << 0;
   color |= (triple->rgbtGreen / 4) << 5;
   color |= (triple->rgbtRed   / 8) << 11;

   return color;
}

static COLOR get_palette_color(int index) {
   return calc_color((RGBTRIPLE*)&palette[index]);
}

static void read_triple(RGBTRIPLE* triple) {
   triple->rgbtBlue = nxt_chr();
   triple->rgbtGreen = nxt_chr();
   triple->rgbtRed = nxt_chr();
}

static void read_quad(RGBQUAD* quad) {
   read_triple((RGBTRIPLE*)quad);
   quad->rgbReserved = nxt_chr();
}

void read_palette(int amount) {
   RGBQUAD quad;

   if (amount == 0) {
      amount = 256;
   }

   for (int palette_idx=0; palette_idx<amount; palette_idx++) {
      read_quad(&quad);
      palette[palette_idx] = quad;
   }
}

void show_uncompressed(BITMAPINFOHEADER* info_hdr) {
    int row_width = (((info_hdr->biWidth * info_hdr->biBitCount) + 31) / 32) * 4;
    int row_padding = row_width - (info_hdr->biWidth * 3);

    for (int y=info_hdr->biHeight; y>0; y--) {
        for (int x=0; x<info_hdr->biWidth; x++) {
            COLOR color;

            if (info_hdr->biBitCount == 24) {
            RGBTRIPLE triple;
            read_triple(&triple);
            color = calc_color(&triple);
            } else {
            color = get_palette_color(nxt_chr());
            }

            Coordinate coord = {x, y-1};
            GUI_drawPoint(coord, color, DOT_PIXEL_1X1, DOT_FILL_AROUND);
        }

        for (int i=0; i<row_padding; i++) {
            nxt_chr(); // Skip padding
        }
    }
}

void show_compressed(BITMAPINFOHEADER* info_hdr) {
   int x = 0;
   int y = LCD_HEIGHT - 1;

   while (true) {
      uint8_t amount = nxt_chr();

      if (amount > 0) {
         COLOR color = get_palette_color(nxt_chr());

         for (int i=0; i<amount; i++) {
            Coordinate coord = {x++, y};
            GUI_drawPoint(coord, color, DOT_PIXEL_1X1, DOT_FILL_AROUND);
         }
      } else {
         int postbyte = nxt_chr();
         switch (postbyte) {
            case 0: // EOL
               y--;
               x = 0;
               break;
            case 1: // EOF
               return;
            case 2: // Delta
               x += nxt_chr();
               y -= nxt_chr();
               break;
            default: // Absolute mode
               for (int i=0; i<postbyte; i++) {
                  COLOR color = get_palette_color(nxt_chr());
                  Coordinate coord = {x++, y};
                  GUI_drawPoint(coord, color, DOT_PIXEL_1X1, DOT_FILL_AROUND);
               }
               if ((postbyte % 2) == 1) {
                  nxt_chr(); // Align to word boundary
               }
               break;
         }
      }
   }
}