#ifndef SENSOR_H
#define SENSOR_H

#define CONVERSION_TIME 760
#define TEMP_FACTOR 16.0F

#define CMD_ROM_READ   0x33
#define CMD_ROM_MATCH  0x55
#define CMD_ROM_SKIP   0xCC
#define CMD_ROM_SEARCH 0xF0
#define CMD_CONVERT_T  0x44
#define CMD_SCRATCHPAD 0xBE

#endif // SENSOR_H