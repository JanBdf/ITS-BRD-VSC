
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
static uint16_t lineBuf[LCD_WIDTH];
static uint16_t imgBuf[BOX_SCALING_SIZE][LCD_WIDTH * BOX_SCALING_SIZE];

static int img_x;
static int img_y;
static int lcd_y;
static int scale_x;
static int scale_y;
static int scale;
static int box_size;

static COLOR calc_color(RGBTRIPLE* triple) {
   COLOR color = 0;

   color |= (triple->rgbtBlue  / MATH_5_TO_8_BITS) << RGB_OFFSET_B;
   color |= (triple->rgbtGreen / MATH_6_TO_8_BITS) << RGB_OFFSET_G;
   color |= (triple->rgbtRed   / MATH_5_TO_8_BITS) << RGB_OFFSET_R;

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
      amount = MAX_PALETTE_SIZE;
   }

   for (int palette_idx=0; palette_idx<amount; palette_idx++) {
      read_quad(&quad);
      palette[palette_idx] = quad;
   }
}

void clear_line_buf() {
   memset(lineBuf, 0, sizeof(lineBuf));
}

int draw_line_buf(int y) {
   if (((y + 1) % box_size) != 0) {
      return 0;
   }

   for (int lineIdx=0; lineIdx<LCD_WIDTH; lineIdx++) {
      int total_r = 0;
      int total_g = 0;
      int total_b = 0;

      for (int box_x=0; box_x<box_size; box_x++) {
         for (int box_y=0; box_y<box_size; box_y++) {
            int abs_x = (lineIdx * box_size) + box_x;
            int color = imgBuf[box_y][abs_x];
            total_r += (color >> RGB_OFFSET_R) * MATH_5_TO_8_BITS;
            total_g += (color >> RGB_OFFSET_G) * MATH_6_TO_8_BITS;
            total_b += (color >> RGB_OFFSET_B) * MATH_5_TO_8_BITS;
         }
      }
   }

   Coordinate coord = {0, y};
   GUI_WriteLine(coord, LCD_WIDTH, lineBuf);
   clear_line_buf();

   return 0;
}

static void calc_scale(BITMAPINFOHEADER* info_hdr) {
   scale_x = LCD_WIDTH / info_hdr->biWidth;
   scale_y = LCD_HEIGHT / info_hdr->biHeight;
   scale = MIN(scale_x, scale_y);
   box_size = ceil((double)1.0F / scale);
}

void show_uncompressed(BITMAPINFOHEADER* info_hdr) {
   calc_scale(info_hdr);

   int row_width = (((info_hdr->biWidth * info_hdr->biBitCount) + 31) / 32) * 4;
   int row_padding = row_width - (info_hdr->biWidth * (info_hdr->biBitCount / 8));

   for (img_y=info_hdr->biHeight; img_y>0; img_y--) {
      for (img_x=0; img_x<info_hdr->biWidth; img_x++) {
         COLOR color;

         if (info_hdr->biBitCount == 24) {
            RGBTRIPLE triple;
            read_triple(&triple);
            color = calc_color(&triple);
         } else {
            color = get_palette_color(nxt_chr());
         }

         lineBuf[img_x] = color;
      }

      draw_line_buf(img_y+1);

      for (int i=0; i<row_padding; i++) {
         nxt_chr(); // Skip padding
      }
   }
}

static void comp_handle_EOL() {
   draw_line_buf(img_y++);
   img_x = 0;
}

static void comp_handle_EOF() {
   if (img_x > 0) {
      draw_line_buf(img_y);
   }
}

static void comp_handle_delta() {
   img_x += nxt_chr();
   int yDelta = nxt_chr();

   if (yDelta != 0) {
      draw_line_buf(img_y);
      img_y += yDelta;
   }
}

static void comp_handle_absolute(int amount) {
   for (int i=0; i<amount; i++) {
      COLOR color = get_palette_color(nxt_chr());
      imgBuf[img_y % box_size][img_x++] = color;
   }
   if ((amount % 2) == 1) {
      nxt_chr(); // Align to word boundary
   }
}

static void comp_handle_encoded(int amount) {
   COLOR color = get_palette_color(nxt_chr());

   for (int i=0; i<amount; i++) {
      imgBuf[img_y % box_size][img_x++] = color;
   }
}

void show_compressed(BITMAPINFOHEADER* info_hdr) {
   calc_scale(info_hdr);

   img_x = 0;
   img_y = 0;
   lcd_y = LCD_HEIGHT - 1;


   while (true) {
      uint8_t amount = nxt_chr();

      if (amount > 0) {
         comp_handle_encoded(amount);
         continue;
      }
      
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