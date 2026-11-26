#include "bitmap_error.h"
#include "LCD_GUI.h"
#include "lcd.h"
#include <stdio.h>



void print_error(char* msg) {
    GUI_clear(WHITE);
    lcdGotoXY(0, 0);
    lcdPrintS(msg);
}
