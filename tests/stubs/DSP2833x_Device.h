#ifndef TEST_DSP2833X_DEVICE_H_
#define TEST_DSP2833X_DEVICE_H_

/* Only the board API types are mocked. Production board sources are not host-built. */
#include <stdint.h>
typedef uint16_t Uint16;
typedef uint32_t Uint32;
typedef void (*PINT)(void);
#define interrupt

#endif
