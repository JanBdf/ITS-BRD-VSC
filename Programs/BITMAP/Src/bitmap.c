
#include "BMP_types.h"
#include "LCD_GUI.h"
#include "LCD_general.h"
#include "input.h"        /* ask_transport, init_input */
#include "usbd_def.h"
#include "bitmap.h"
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <timer.h>

#define BOX_SCALING_SIZE 5
#define MAX_PALETTE_SIZE 256
#define RGB_OFFSET_R 11
#define RGB_OFFSET_G 5
#define RGB_OFFSET_B 0
#define MATH_5_TO_8_BITS 8
#define MATH_6_TO_8_BITS 4

static int palette_size;
static RGBQUAD palette[MAX_PALETTE_SIZE];
static RGBTRIPLE imgLineBuf[LCD_WIDTH * BOX_SCALING_SIZE];
static RGBTRIPLE boxAlgBuf[BOX_SCALING_SIZE][LCD_WIDTH];
static COLOR lcdLineBuf[LCD_WIDTH];

static int imgX;
static int lcdY;
static int imgY;
static int box_size;

static COLOR calc_color(RGBTRIPLE* triple) {
   COLOR color = 0;

   color |= (triple->rgbtBlue  / MATH_5_TO_8_BITS) << RGB_OFFSET_B;
   color |= (triple->rgbtGreen / MATH_6_TO_8_BITS) << RGB_OFFSET_G;
   color |= (triple->rgbtRed   / MATH_5_TO_8_BITS) << RGB_OFFSET_R;

   return color;
}

static RGBTRIPLE get_palette_color(int index) {
   return *(RGBTRIPLE*)&palette[index];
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
      amount = MAX_PALETTE_SIZE;
   }

   for (int palette_idx=0; palette_idx<amount; palette_idx++) {
      read_quad(&quad);
      palette[palette_idx] = quad;
   }
}

void clear_line_buf() {
   memset(imgLineBuf, 0, sizeof(imgLineBuf));
}

void flush_box() {
   for (int line_idx=0; line_idx<LCD_WIDTH; line_idx++) {
      uint16_t total_r = 0;
      uint16_t total_g = 0;
      uint16_t total_b = 0;

      for (int box_y=0; box_y<box_size; box_y++) {
         RGBTRIPLE* pixel = &boxAlgBuf[box_y][line_idx];
         total_b += pixel->rgbtBlue;
         total_g += pixel->rgbtGreen;
         total_r += pixel->rgbtRed;
      }

      RGBTRIPLE avg = {
         total_b / box_size,
         total_g / box_size,
         total_r / box_size,
      };
      lcdLineBuf[line_idx] = calc_color(&avg);
   }

   lcdY++;
   Coordinate coord = {0, LCD_HEIGHT - lcdY};
   GUI_WriteLine(coord, LCD_WIDTH, lcdLineBuf);
}

void flush_line() {
   for (int line_idx=0; line_idx<LCD_WIDTH; line_idx++) {
      uint16_t total_r = 0;
      uint16_t total_g = 0;
      uint16_t total_b = 0;

      for (int box_x=0; box_x<box_size; box_x++) {
         int abs_x = (line_idx * box_size) + box_x;
         RGBTRIPLE* pixel = &imgLineBuf[abs_x];
         total_b += pixel->rgbtBlue;
         total_g += pixel->rgbtGreen;
         total_r += pixel->rgbtRed;
      }

      RGBTRIPLE avg = {
         total_b / box_size,
         total_g / box_size,
         total_r / box_size,
      };
      boxAlgBuf[imgY % box_size][line_idx] = avg;
   }

   clear_line_buf();

   if (((imgY + 1) % box_size) == 0) {
      flush_box();
   }
}

static void calc_scale(BITMAPINFOHEADER* info_hdr) {
   double scaleX = (double)LCD_WIDTH / info_hdr->biWidth;
   double scaleY = (double)LCD_HEIGHT / info_hdr->biHeight;
   double scale = MIN(scaleX, scaleY);
   box_size = ceil((double)1.0F / scale); // TODO check box_size > BOX_SCALING_SIZE
}

void show_uncompressed(BITMAPINFOHEADER* info_hdr) {
   calc_scale(info_hdr);

   int row_width = (((info_hdr->biWidth * info_hdr->biBitCount) + 31) / 32) * 4;
   int row_padding = row_width - (info_hdr->biWidth * (info_hdr->biBitCount / 8));
   
   lcdY = 0;
   for (imgY=0; imgY<info_hdr->biHeight; imgY++) {
      for (imgX=0; imgX<info_hdr->biWidth; imgX++) {
         RGBTRIPLE triple;

         if (info_hdr->biBitCount == BI_24_BIT) {
            read_triple(&triple);
         } else {
            triple = get_palette_color(nxt_chr());
         }

         imgLineBuf[imgX] = triple;
      }

      flush_line();

      for (int i=0; i<row_padding; i++) {
         nxt_chr(); // Skip padding
      }
   }
}

static void comp_handle_EOL() {
   flush_line();
   imgY++;
   imgX = 0;
}

static void comp_handle_EOF() {
   if (imgX > 0) {
      flush_line();
   }
}

static void comp_handle_delta() {
   imgX += nxt_chr();
   int delta_y = nxt_chr();

   if (delta_y != 0) {
      flush_line();
      imgY += delta_y;
   }
}

static void comp_handle_absolute(int amount) {
   for (int i=0; i<amount; i++) {
      RGBTRIPLE triple = get_palette_color(nxt_chr());
      imgLineBuf[imgX++] = triple;
   }

   if ((amount % 2) == 1) {
      nxt_chr(); // Align to word boundary
   }
}

static void comp_handle_encoded(int amount) {
   RGBTRIPLE triple = get_palette_color(nxt_chr());

   for (int i=0; i<amount; i++) { // TODO: Check oob
      imgLineBuf[imgX++] = triple;
   }
}

void show_compressed(BITMAPINFOHEADER* info_hdr) {
   calc_scale(info_hdr);

   imgY = 0;
   imgX = 0;
   lcdY = 0;

   while (true) {
      uint8_t amount = nxt_chr();

      if (amount > 0) {
         comp_handle_encoded(amount);
         continue;
      }
      
      // Escape value
      int postbyte = nxt_chr();
      switch (postbyte) {
         case 0: // EOL
            comp_handle_EOL();
            break;
         case 1: // EOF
            comp_handle_EOF();
            return;
         case 2: // Delta
            comp_handle_delta();
            break;
         default: // Absolute mode
            comp_handle_absolute(postbyte);
            break;
      }
   }
}