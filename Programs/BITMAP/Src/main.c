/**
 ******************************************************************************
 * @file    main.c  --  Starthilfe zur BITMAP-Uebung
 * @brief   Rahmenprogramm, das den Studierenden als Starthilfe uebergeben wird. 
 *
 *          Diese Version leistet bereits:
 *            1. Transport waehlen (S7/PF7 = USB-CDC, S6/PF6 = UART-via-USB)
 *               und initialisieren: ask_transport() + init_input(); danach
 *               Hilfetext (show_s5_hint()) und Warten auf S5 (PF5), bevor das
 *               erste Bild uebertragen wird
 *            2. BITMAP-Header der naechsten Datei einlesen, pruefen und die
 *               Infos auf dem LCD-Display ausgeben: input_file_header()
 *               aus fileHeader.c 
 *            3. danach wird per Tastendruck S5 (PF5) das naechste Bild
 *               angefordert -- das Warten auf S5 passiert in
 *               input_file_header() (wait_for_s_i(5)), ein Tastendruck
 *               (egal wie lange) genuegt; die naechste Schleifeniteration
 *               liest das Bild ueber open_nxt_file() ein
 *
 ******************************************************************************
 */

#include "BMP_types.h"
#include "LCD_GUI.h"
#include "LCD_Touch.h"
#include "LCD_general.h"
#include "error.h"
#include "errorhandler.h" /* EOK */
#include "fileHeader.h"   /* input_file_header */
#include "fontsFLASH.h"
#include "headers.h"
#include "init.h"
#include "input.h"        /* ask_transport, init_input */
#include "usb_clock_config.h"
#include <stdint.h>
#include <stdio.h>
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

static void read_palette(int amount) {
   RGBQUAD quad;

   if (amount == 0) {
      amount = 256;
   }

   for (int palette_idx=0; palette_idx<amount; palette_idx++) {
      read_quad(&quad);
      palette[palette_idx] = quad;
   }
}

static void show_uncompressed(BITMAPINFOHEADER* info_hdr) {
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
      }
}

static void show_compressed(BITMAPINFOHEADER* info_hdr) {
   int x = 0;
   int y = 0;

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
               y++;
               x = 0;
               break;
            case 1: // EOF
               return;
            case 2: // Delta
               x += nxt_chr();
               y += nxt_chr();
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

/**
 * @brief  Main program
 * @param  None
 * @retval None
 */
int main(void) {
   initITSboard();       // Initialisierung des ITS Boards
   switch_to_168_MHz();  // Zur Unterstützung von USB wird die Taktrate auf ein vielfaches von 42 MHz gesetzt
   initTimer();
   GUI_init(DEFAULT_BRIGHTNESS); // Initialisierung des LCD Boards mit Touch
   TP_Init(false);                     // Initialisierung des LCD Boards mit Touch
   if (!checkVersionFlashFonts()) {
      Error_Handler();
   }

   transport_t transport = ask_transport(); // Anwender waehlt am LCD: S7 (PF7) = USB-CDC, S6 (PF6) = UART-via-USB
   init_input(transport); // Verbindung aufgebaut (Handshake H/R/G)

   /* Hilfetext einmalig anzeigen und auf S5 warten, sobald die Verbindung
      steht -- erst dann das erste Bild einlesen. */
   show_s5_hint();
   wait_for_s_i(BUTTON_S5); // erst S5 (PF5) startet die Uebertragung des ersten Bilds

   while (1) {
      /* Naechste Datei oeffnen, BITMAP-Header einlesen + pruefen und auf dem
         Display ausgeben; danach wartet input_file_header() selbst ohne
         Textausgabe auf S5 (PF5) und loescht dann das Display -- ein
         Tastendruck (egal wie lange) genuegt fuer den naechsten Header. */
      if (EOK != input_file_header()) {
         /* Fehler wurde bereits im Error-Handler auf dem LCD gemeldet und
            die laufende Operation abgebrochen; Meldung stehen lassen, erst
            S5 (PF5) fordert die naechste Datei an. */
         wait_for_s_i(BUTTON_S5);
      }

      BITMAPINFOHEADER info_hdr;
      BITMAPFILEHEADER file_hdr;
      get_info_hdr(&info_hdr);
      get_file_hdr(&file_hdr);

      if (info_hdr.biBitCount == 8) {
         read_palette((int)info_hdr.biClrUsed);
      }

      // uint32_t offset = file_hdr.bfOffBits 
      // - sizeof(BITMAPFILEHEADER) 
      // - info_hdr.biSize
      // - (info_hdr.biClrUsed * 4);

      // for (uint32_t i=0; i<offset; i++) {
      //    nxt_chr();
      // }

      if (info_hdr.biCompression == BI_RGB) {
         show_uncompressed(&info_hdr);
      } else { // BI_RLE8
         show_compressed(&info_hdr);
      }

      wait_for_s_i(BUTTON_S5);
   }
}
// EOF
