/**
 ******************************************************************************
 * @file    bitmap.c  --  Modul zur Verarbeitung von BITMAP Daten
 * @brief   Empfängt, dekodiert und stellt BITMAP Bilddaten da.
 ******************************************************************************
 */
 
#include "BMP_types.h"
#include "LCD_GUI.h"
#include "LCD_general.h"
#include "errorhandler.h"
#include "input.h"        /* ask_transport, init_input */
#include "usbd_def.h"
#include "bitmap.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <timer.h>

#define RGB_OFFSET_R 11U
#define RGB_OFFSET_G 5U
#define RGB_OFFSET_B 0U
#define MATH_5_TO_8_BITS 8U
#define MATH_6_TO_8_BITS 4U

/**
* RGB triple with 32 bit color components for color summation
*/
typedef struct {
   uint32_t red;
   uint32_t green;
   uint32_t blue;
} rgb_triple_32_t;

static RGBQUAD palette[MAX_PALETTE_SIZE];
static rgb_triple_32_t box_sum_buf[LCD_WIDTH];
static COLOR lcd_line_buf[LCD_WIDTH];

static uint32_t palette_size;
static int img_x;
static int img_y;
static int lcd_y;
static int box_size;

BITMAPFILEHEADER* curr_file_hdr;
BITMAPINFOHEADER* curr_info_hdr;

static err_t read_chr_into(uint8_t* var) {
   int value = nxt_chr();
   CHECK_OR_RETURN(value != EOF, READ_ERR);
   *var = value;
   return EOK;
}

static COLOR calc_color(RGBTRIPLE* triple) {
   COLOR color = 0;

   color |= (triple->rgbtBlue  / MATH_5_TO_8_BITS) << RGB_OFFSET_B;
   color |= (triple->rgbtGreen / MATH_6_TO_8_BITS) << RGB_OFFSET_G;
   color |= (triple->rgbtRed   / MATH_5_TO_8_BITS) << RGB_OFFSET_R;

   return color;
}

static err_t get_palette_color(int index, RGBTRIPLE* triple) {
   CHECK_OR_RETURN(index >= 0, INDEX_ERR);
   CHECK_OR_RETURN(index < (int)palette_size, INDEX_ERR);

   *triple = *(RGBTRIPLE*)&palette[index];
   return EOK;
}

static err_t read_triple(RGBTRIPLE* triple) {
   RETURN_ON_ERROR(read_chr_into(&triple->rgbtBlue));
   RETURN_ON_ERROR(read_chr_into(&triple->rgbtGreen));
   RETURN_ON_ERROR(read_chr_into(&triple->rgbtRed));
   return EOK;
}

static err_t read_quad(RGBQUAD* quad) {
   RETURN_ON_ERROR(read_triple((RGBTRIPLE*)quad));
   RETURN_ON_ERROR(read_chr_into(&quad->rgbReserved));
   return EOK;
}

err_t read_palette(int amount) {
   CHECK_OR_RETURN(amount >= 0, INDEX_ERR);
   CHECK_OR_RETURN(amount <= 256, INDEX_ERR);

   RGBQUAD quad;

   for (int palette_idx=0; palette_idx<amount; palette_idx++) {
      RETURN_ON_ERROR(read_quad(&quad));
      palette[palette_idx] = quad;
   }

   return EOK;
}

void clear_line_buf() {
   memset(box_sum_buf, 0, sizeof(box_sum_buf));
}

err_t add_to_sum(RGBTRIPLE color) {
   CHECK_OR_RETURN(img_x < curr_info_hdr->biWidth, LINE_BUF_ERR);
   CHECK_OR_RETURN(img_y < curr_info_hdr->biHeight, LINE_BUF_ERR);

   rgb_triple_32_t* triple = &box_sum_buf[img_x / box_size];
   triple->red   += color.rgbtRed;
   triple->green += color.rgbtGreen;
   triple->blue  += color.rgbtBlue;

   return EOK;
}

err_t flush_box() {
   for (int line_idx=0; line_idx<LCD_WIDTH; line_idx++) {
      rgb_triple_32_t* total = &box_sum_buf[line_idx];
      uint32_t coeff = (uint32_t)(box_size * box_size);

      RGBTRIPLE avg = {
         total->blue  / coeff,
         total->green / coeff,
         total->red   / coeff,
      };

      lcd_line_buf[line_idx] = calc_color(&avg);
   }

   clear_line_buf();

   lcd_y++;
   CHECK_OR_RETURN(lcd_y <= LCD_HEIGHT, LINE_BUF_ERR);
   Coordinate coord = {0, LCD_HEIGHT - lcd_y};
   GUI_WriteLine(coord, LCD_WIDTH, lcd_line_buf);

   return EOK;
}

err_t flush_line() {
   CHECK_OR_RETURN(img_y < curr_info_hdr->biHeight, LINE_BUF_ERR);

   if (((img_y + 1) % box_size) == 0) {
      RETURN_ON_ERROR(flush_box());
   }

   return EOK;
}

static void calc_scale(BITMAPINFOHEADER* info_hdr) {
   double scale_x = (double)LCD_WIDTH / info_hdr->biWidth;
   double scale_y = (double)LCD_HEIGHT / info_hdr->biHeight;
   double scale = MIN(scale_x, scale_y);
   box_size = ceil((double)1.0F / scale);
}

err_t uncomp_next_pixel(WORD bit_count) {
   RGBTRIPLE triple;

   if (bit_count == BI_24_BIT) {
      RETURN_ON_ERROR(read_triple(&triple));
   } else {
      uint8_t index;
      RETURN_ON_ERROR(read_chr_into(&index));
      RETURN_ON_ERROR(get_palette_color(index, &triple));
   }

   RETURN_ON_ERROR(add_to_sum(triple));

   return EOK;
}

err_t show_uncompressed(BITMAPINFOHEADER* info_hdr) { // NOLINT(readability-function-cognitive-complexity)
   calc_scale(info_hdr);

   // Calculate row padding in bytes to align with 4 byte boundary
   int row_width = (((info_hdr->biWidth * info_hdr->biBitCount) + 31) / 32) * 4;   // NOLINT(readability-magic-numbers)
   int row_padding = row_width - (info_hdr->biWidth * (info_hdr->biBitCount / 8)); // NOLINT(readability-magic-numbers)
   
   for (img_y=0; img_y<info_hdr->biHeight; img_y++) {
      for (img_x=0; img_x<info_hdr->biWidth; img_x++) {
         RETURN_ON_ERROR(uncomp_next_pixel(info_hdr->biBitCount));
      }

      RETURN_ON_ERROR(flush_line());

      // Skip padding
      for (int i=0; i<row_padding; i++) {
         CHECK_OR_RETURN(nxt_chr() != EOF, READ_ERR);
      }
   }

   if ((img_y % box_size) != 0) {
      RETURN_ON_ERROR(flush_box());
   }

   return EOK;
}

static err_t comp_handle_eol() {
   RETURN_ON_ERROR(flush_line());
   img_y++;
   img_x = 0;

   return EOK;
}

static err_t comp_handle_eof() {
   // Draw remaining pixels if box was not filled
   if ((img_x > 0) || ((img_y % box_size) != 0)) {
      RETURN_ON_ERROR(flush_box());
   }

   return EOK;
}

static err_t comp_handle_delta() {
   uint8_t delta_x;
   uint8_t delta_y;

   RETURN_ON_ERROR(read_chr_into(&delta_x));
   RETURN_ON_ERROR(read_chr_into(&delta_y));

   img_x += delta_x;

   if (delta_y != 0) {
      int old_box = img_y / box_size;
      img_y += delta_y;
      CHECK_OR_RETURN(img_y < curr_info_hdr->biHeight, LINE_BUF_ERR);
      int new_box = img_y / box_size;
      if (new_box > old_box) {
         RETURN_ON_ERROR(flush_box());
         // Add offset if delta > 1
         lcd_y += (new_box - old_box - 1);
      }
   }

   return EOK;
}

static err_t comp_handle_absolute(int amount) {
   for (int i=0; i<amount; i++) {
      uint8_t index;
      RETURN_ON_ERROR(read_chr_into(&index));
      RGBTRIPLE triple;
      RETURN_ON_ERROR(get_palette_color(index, &triple));
      RETURN_ON_ERROR(add_to_sum(triple));
      img_x++;
   }

   if ((amount % 2) == 1) {
      CHECK_OR_RETURN(nxt_chr() != EOF, READ_ERR); // Align to word boundary
   }

   return EOK;
}

static err_t comp_handle_encoded(int amount) {
   uint8_t index;
   RETURN_ON_ERROR(read_chr_into(&index));
   RGBTRIPLE triple;
   RETURN_ON_ERROR(get_palette_color(index, &triple));

   for (int i=0; i<amount; i++) {
      RETURN_ON_ERROR(add_to_sum(triple));
      img_x++;
   }

   return EOK;
}

err_t comp_handle_escape(bool* eof_fence) {
   uint8_t postbyte;
   RETURN_ON_ERROR(read_chr_into(&postbyte));

   switch (postbyte) {
      case 0: // EOL
         RETURN_ON_ERROR(comp_handle_eol());
         break;
      case 1: // EOF
         RETURN_ON_ERROR(comp_handle_eof());
         *eof_fence = true;
         break;
      case 2: // Delta
         RETURN_ON_ERROR(comp_handle_delta());
         break;
      default: // Absolute mode
         RETURN_ON_ERROR(comp_handle_absolute(postbyte));
         break;
   }

   return EOK;
}

err_t show_compressed(BITMAPINFOHEADER* info_hdr) {
   calc_scale(info_hdr);

   bool eof_fence = false;

   while (!eof_fence) { // Only exit on EOF
      uint8_t amount;
      RETURN_ON_ERROR(read_chr_into(&amount));

      if (amount > 0) {
         RETURN_ON_ERROR(comp_handle_encoded(amount));
      } else {
         RETURN_ON_ERROR(comp_handle_escape(&eof_fence));
      }
   }

   return EOK;
}

err_t display_image(BITMAPFILEHEADER* file_hdr, BITMAPINFOHEADER* info_hdr) { // NOLINT(readability-function-cognitive-complexity)
   curr_file_hdr = file_hdr;
   curr_info_hdr = info_hdr;
   
   palette_size = 0;
   img_y = 0;
   img_x = 0;
   lcd_y = 0;

   clear_line_buf();

   if (info_hdr->biBitCount == BI_8_BIT) {
      palette_size = info_hdr->biClrUsed;
      palette_size = (palette_size == 0) ? MAX_PALETTE_SIZE : palette_size;

      RETURN_ON_ERROR(read_palette((int)palette_size));
   }

   uint32_t header_bytes = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + (palette_size * 4);
   CHECK_OR_RETURN(file_hdr->bfOffBits >= header_bytes, HEADER_ERR);
   uint32_t offset = file_hdr->bfOffBits - header_bytes;

   for (uint32_t i=0; i<offset; i++) {
      CHECK_OR_RETURN(nxt_chr() != EOF, READ_ERR);
   }

   GUI_clear(BLACK);

   if (info_hdr->biCompression == BI_RGB) {
      RETURN_ON_ERROR(show_uncompressed(info_hdr));
   } else if (info_hdr->biCompression == BI_RLE8) {
      RETURN_ON_ERROR(show_compressed(info_hdr));
   } else {
      CHECK_OR_RETURN(false, UNSUPPORTED_FORMAT_ERR);
   }

   return EOK;
}