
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

typedef struct {
   uint32_t red;
   uint32_t green;
   uint32_t blue;
} rgb_triple_32_t;

static RGBQUAD palette[MAX_PALETTE_SIZE];
static rgb_triple_32_t box_acc_buf[LCD_WIDTH];
static COLOR lcd_line_buf[LCD_WIDTH];

static int img_x;
static int img_y;
static int lcd_y;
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
   triple->rgbtBlue  = nxt_chr();
   triple->rgbtGreen = nxt_chr();
   triple->rgbtRed   = nxt_chr();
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
   memset(box_acc_buf, 0, sizeof(box_acc_buf));
}

void add_to_acc(RGBTRIPLE color) {
   rgb_triple_32_t* triple = &box_acc_buf[img_x / box_size];
   triple->red   += color.rgbtRed;
   triple->green += color.rgbtGreen;
   triple->blue  += color.rgbtBlue;
}

void flush_box() {
   for (int line_idx=0; line_idx<LCD_WIDTH; line_idx++) {
      rgb_triple_32_t* total = &box_acc_buf[line_idx];
      uint32_t coeff = (uint32_t)(box_size * box_size);

      RGBTRIPLE avg = {
         total->blue  / coeff,
         total->green / coeff,
         total->red   / coeff,
      };

      lcd_line_buf[line_idx] = calc_color(&avg);
   }

   lcd_y++;
   Coordinate coord = {0, LCD_HEIGHT - lcd_y};
   GUI_WriteLine(coord, LCD_WIDTH, lcd_line_buf);
}

void flush_line(bool force) {
   if (force || (((img_y + 1) % box_size) == 0)) {
      flush_box();
      clear_line_buf();
   }
}

static void calc_scale(BITMAPINFOHEADER* info_hdr) {
   double scale_x = (double)LCD_WIDTH / info_hdr->biWidth;
   double scale_y = (double)LCD_HEIGHT / info_hdr->biHeight;
   double scale = MIN(scale_x, scale_y);
   box_size = ceil((double)1.0F / scale); // TODO check box_size > BOX_SCALING_SIZE
}

void show_uncompressed(BITMAPINFOHEADER* info_hdr) {
   calc_scale(info_hdr);

   int row_width = (((info_hdr->biWidth * info_hdr->biBitCount) + 31) / 32) * 4;   // NOLINT
   int row_padding = row_width - (info_hdr->biWidth * (info_hdr->biBitCount / 8)); // NOLINT
   
   lcd_y = 0;
   for (img_y=0; img_y<info_hdr->biHeight; img_y++) {
      for (img_x=0; img_x<info_hdr->biWidth; img_x++) {
         RGBTRIPLE triple;

         if (info_hdr->biBitCount == BI_24_BIT) {
            read_triple(&triple);
         } else {
            triple = get_palette_color(nxt_chr());
         }

         add_to_acc(triple);
      }

      flush_line(false);

      for (int i=0; i<row_padding; i++) {
         nxt_chr(); // Skip padding
      }
   }

   if ((img_y % box_size) != 0) {
      flush_line(true);
   }
}

static void comp_handle_eol() {
   flush_line(false);
   img_y++;
   img_x = 0;
}

static void comp_handle_eof() {
   if ((img_y % box_size) != 0) {
      flush_line(true);
   }
}

static void comp_handle_delta() {
   img_x += nxt_chr();
   int delta_y = nxt_chr();

   if (delta_y != 0) { // TODO: Double check logic
      int old_box = img_y / box_size;
      img_y += delta_y;
      int new_box = img_y / box_size;
      if (new_box > old_box) {
         flush_line(true);
         lcd_y += (new_box - old_box - 1);
      }
   }
}

static void comp_handle_absolute(int amount) {
   for (int i=0; i<amount; i++) {
      RGBTRIPLE triple = get_palette_color(nxt_chr());
      add_to_acc(triple);
      img_x++;
   }

   if ((amount % 2) == 1) {
      nxt_chr(); // Align to word boundary
   }
}

static void comp_handle_encoded(int amount) {
   RGBTRIPLE triple = get_palette_color(nxt_chr());

   for (int i=0; i<amount; i++) { // TODO: Check oob
      add_to_acc(triple);
      img_x++;
   }
}

void show_compressed(BITMAPINFOHEADER* info_hdr) {
   calc_scale(info_hdr);

   img_y = 0;
   img_x = 0;
   lcd_y = 0;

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
            comp_handle_eol();
            break;
         case 1: // EOF
            comp_handle_eof();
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