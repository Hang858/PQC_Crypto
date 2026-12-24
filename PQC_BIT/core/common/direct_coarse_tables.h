/* Direct fixed-grid coarse Q60 geometry tables (from direct-parabola-fixed-grid-20261122). */
#ifndef BIT_DIRECT_COARSE_TABLES_H
#define BIT_DIRECT_COARSE_TABLES_H

#include <stdint.h>

static const uint64_t grid_cos[4] = {
    UINT64_C(0xffffffffffff879), UINT64_C(0x13bd3cc9bd54f2),
    UINT64_C(0x40f07bd5230),     UINT64_C(0x556d6a6f)
};

static const uint64_t grid_sin[4] = {
    UINT64_C(0x1921fb54442d126), UINT64_C(0xa55de7312905),
    UINT64_C(0x1466bc55b8),      UINT64_C(0x132bb25)
};

static const uint64_t grid_center[4][4] = {
    {UINT64_C(0xfbe830c1ce58bb4),  UINT64_C(0xf239f209e322a33),  UINT64_C(0xdf3cb16b210c054),  UINT64_C(0xc3ab3f96c3ef9c5)},
    {UINT64_C(0x18cf8849ee58dda),  UINT64_C(0x497a82e503b963c),  UINT64_C(0x77529ce2c7e0d75),  UINT64_C(0xa094d33de6bb05a)},
    {UINT64_C(0x114b7b90bbcb198f), UINT64_C(0x13bb474eee6dc06f), UINT64_C(0x1568f4e4de8ecdc9), UINT64_C(0x1644012d4aaaaa1e)},
    {UINT64_C(0xe318a877dfffdda),  UINT64_C(0xa8bf6f24df693f7),  UINT64_C(0x67ea1488592b2df),  UINT64_C(0x23166c58dd3496b)},
};

static const uint64_t grid_seeds[4][4] = {
    {UINT64_C(0x3d3219b63f05d910), UINT64_C(0x39f8fb463b84cf7d), UINT64_C(0x3735db75388a7b22), UINT64_C(0x34cf0b6835f833b1)},
    {UINT64_C(0x32b20fd733b8457d), UINT64_C(0x30d1399031bad68b), UINT64_C(0x2f2227d72ff4047e), UINT64_C(0x2d9cd2642e5ab389)},
    {UINT64_C(0x2b459b192c905a6f), UINT64_C(0x28fe28a02a160d52), UINT64_C(0x270a257427fb00f0), UINT64_C(0x25576878262987b2)},
    {UINT64_C(0x23d8e02524924925), UINT64_C(0x2284df58232a0fda), UINT64_C(0x21540f7b21e8748c), UINT64_C(0x2040c28920c70664)},
};

#endif
