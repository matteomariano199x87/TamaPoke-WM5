// Shim per Visual Studio 2008 (non ha <stdint.h>): serve solo a quirc.
#ifndef TP_STDINT_SHIM
#define TP_STDINT_SHIM
#if defined(_MSC_VER)
typedef signed char int8_t; typedef unsigned char uint8_t;
typedef short int16_t; typedef unsigned short uint16_t;
typedef int int32_t; typedef unsigned int uint32_t;
#define UINT8_MAX 0xff
#define UINT16_MAX 0xffff
#else
#include <stdint.h>
#endif
#endif
