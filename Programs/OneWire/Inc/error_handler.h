#ifndef ERROR_H
#define ERROR_H

typedef enum {
    EOK = 0,
    ERR_NO_DEVICES = -1,
    ERR_DATA_INVALID = -2,
} err_t;

#define RETURN_ON_ERROR(fcall) \
   do { \
      int erg = (fcall); \
      if (EOK != erg) { return erg; } \
   } while (0)

#endif // ERROR_H