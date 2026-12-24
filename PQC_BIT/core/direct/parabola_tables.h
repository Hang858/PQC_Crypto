/*
 * Verified fixed-point tables for the NGCC Q_s = 2^80 hardened direct
 * fixed-grid paraboloid sampler across BiT-128, BiT-256, and BiT-512.
 * Coarse cosine uses degree-8 (5-term) Chebyshev economization (err < 2^-59.2);
 * coarse sine uses degree-7 (4-term); fine tables use Q90 degree-12/11.
 */
#ifndef BIT_DIRECT_TABLES_H
#define BIT_DIRECT_TABLES_H

#include <stdint.h>
#include "u128.h"
#include "params.h"

static const uint64_t grid_cos[5] = {
    UINT64_C(0x1000000000000000),
    UINT64_C(0x13bd3cc9be45dc),
    UINT64_C(0x40f07c206c2),
    UINT64_C(0x5574f1bf),
    UINT64_C(0x3c3a8),
};

static const uint64_t grid_sin[4] = {
    UINT64_C(0x1921fb54442d126),
    UINT64_C(0xa55de7312905),
    UINT64_C(0x1466bc55b8),
    UINT64_C(0x132bb25),
};

static const uint64_t grid_seeds[4][4] = {
    {UINT64_C(0x3d3219b63f05d910), UINT64_C(0x39f8fb463b84cf7d),
     UINT64_C(0x3735db75388a7b22), UINT64_C(0x34cf0b6835f833b1)},
    {UINT64_C(0x32b20fd733b8457d), UINT64_C(0x30d1399031bad68b),
     UINT64_C(0x2f2227d72ff4047e), UINT64_C(0x2d9cd2642e5ab389)},
    {UINT64_C(0x2b459b192c905a6f), UINT64_C(0x28fe28a02a160d52),
     UINT64_C(0x270a257427fb00f0), UINT64_C(0x25576878262987b2)},
    {UINT64_C(0x23d8e02524924925), UINT64_C(0x2284df58232a0fda),
     UINT64_C(0x21540f7b21e8748c), UINT64_C(0x2040c28920c70664)},
};

static const bit_u128 fine_cos[7] = {
    BIT_U128_C(0x4000000, 0x0000000000000000),
    BIT_U128_C(0x004ef4f, 0x326f91779692b712),
    BIT_U128_C(0x0000103, 0xc1f081b5ac3b351e),
    BIT_U128_C(0x0000000, 0x155d3c7e3cbff97e),
    BIT_U128_C(0x0000000, 0x0000f0fa83448c6e),
    BIT_U128_C(0x0000000, 0x000000069b47c878),
    BIT_U128_C(0x0000000, 0x00000000001f9bb9),
};

static const bit_u128 fine_sin[6] = {
    BIT_U128_C(0x06487ed, 0x5110b4611a626300),
    BIT_U128_C(0x0002957, 0x79cc4b7ca57d5204),
    BIT_U128_C(0x0000005, 0x19af19dd6ab84920),
    BIT_U128_C(0x0000000, 0x004cb4b3398a6122),
    BIT_U128_C(0x0000000, 0x000002a0f0681799),
    BIT_U128_C(0x0000000, 0x000000000f1773e0),
};

static const uint32_t fine_seed[32] = {
    UINT32_C(0x3f05d910), UINT32_C(0x3d3219b6), UINT32_C(0x3b84cf7d), UINT32_C(0x39f8fb46),
    UINT32_C(0x388a7b22), UINT32_C(0x3735db75), UINT32_C(0x35f833b1), UINT32_C(0x34cf0b68),
    UINT32_C(0x33b8457d), UINT32_C(0x32b20fd7), UINT32_C(0x31bad68b), UINT32_C(0x30d13990),
    UINT32_C(0x2ff4047e), UINT32_C(0x2f2227d7), UINT32_C(0x2e5ab389), UINT32_C(0x2d9cd264),
    UINT32_C(0x2c905a6f), UINT32_C(0x2b459b19), UINT32_C(0x2a160d52), UINT32_C(0x28fe28a0),
    UINT32_C(0x27fb00f0), UINT32_C(0x270a2574), UINT32_C(0x262987b2), UINT32_C(0x25576878),
    UINT32_C(0x24924925), UINT32_C(0x23d8e025), UINT32_C(0x232a0fda), UINT32_C(0x2284df58),
    UINT32_C(0x21e8748c), UINT32_C(0x21540f7b), UINT32_C(0x20c70664), UINT32_C(0x2040c289),
};

#if BIT_VARIANT_Q128

/* Q60 and Q90 rotations at angles (2*k+1)*pi/32, scaled by sqrt(R2)/2^13. */
BIT_STATIC_ASSERT(BIT_DIRECT_RADIUS2 == UINT64_C(59290448) && BIT_DIRECT_RADIUS_SCALE == 13,
                  q128_rotation_table_radius);

static const uint64_t grid_center[4][4] = {
    {UINT64_C(0x0ef779c5b5ebf074), UINT64_C(0x0e643bf54bdbe4f4),
     UINT64_C(0x0d4368e1d0a02bd9), UINT64_C(0x0ba019fb3275c831)},
    {UINT64_C(0x01795e0ef917118b), UINT64_C(0x045d99a8a811c773),
     UINT64_C(0x0716e2610e2ab450), UINT64_C(0x098a6c6213f6d131)},
    {UINT64_C(0x1070d7d4af0301ff), UINT64_C(0x12c1d59df3edac67),
     UINT64_C(0x145a4b42decae029), UINT64_C(0x152a865d466c9962)},
    {UINT64_C(0x0d7e1bb6bcd4dee9), UINT64_C(0x0a06a24ca3ca1d82),
     UINT64_C(0x062c8680c2757789), UINT64_C(0x0215ad991e7ef701)},
};

static const bit_u128 fine_rotation[4][4] = {
    {BIT_U128_C(0x3bdde71, 0x6d7afc1cf69de2ad), BIT_U128_C(0x05e5783, 0xbe45c462b8bdc66a),
     BIT_U128_C(0x41c35f5, 0x2bc0c07faf5ba917), BIT_U128_C(0x35f86ed, 0xaf3537ba3de01c43)},
    {BIT_U128_C(0x3990efd, 0x52f6f93d10820974), BIT_U128_C(0x117666a, 0x2a0471dcad082ed7),
     BIT_U128_C(0x4b07567, 0x7cfb6b19bd8a384a), BIT_U128_C(0x281a893, 0x28f287606379da9d)},
    {BIT_U128_C(0x350da38, 0x74280af63ef4fde2), BIT_U128_C(0x1c5b898, 0x438aad13e6ae4a3a),
     BIT_U128_C(0x51692d0, 0xb7b2b80a25a3481c), BIT_U128_C(0x18b21a0, 0x309d5de25846b3a7)},
    {BIT_U128_C(0x2e8067e, 0xcc9d720c5e53ef83), BIT_U128_C(0x2629b18, 0x84fdb44c38d54a0a),
     BIT_U128_C(0x54aa197, 0x519b26589729398d), BIT_U128_C(0x0856b66, 0x479fbdc0257ea57a)},
};

#elif !BIT_VARIANT_COMPACT

#if BIT_SECURITY_BITS == 128

static const uint64_t grid_center[4][4] = {
    {UINT64_C(0xfbe830c1ce58bb4), UINT64_C(0xf239f209e322a33),
     UINT64_C(0xdf3cb16b210c054), UINT64_C(0xc3ab3f96c3ef9c5)},
    {UINT64_C(0x18cf8849ee58dda), UINT64_C(0x497a82e503b963c),
     UINT64_C(0x77529ce2c7e0d75), UINT64_C(0xa094d33de6bb05a)},
    {UINT64_C(0x114b7b90bbcb198f), UINT64_C(0x13bb474eee6dc06f),
     UINT64_C(0x1568f4e4de8ecdc9), UINT64_C(0x1644012d4aaaaa1e)},
    {UINT64_C(0xe318a877dfffdda), UINT64_C(0xa8bf6f24df693f7),
     UINT64_C(0x67ea1488592b2df), UINT64_C(0x23166c58dd3496b)},
};

static const bit_u128 fine_rotation[4][4] = {
    {BIT_U128_C(0x3efa0c3, 0x073962ed0a209cfb), BIT_U128_C(0x0633e21, 0x27b963769dc44aca),
     BIT_U128_C(0x452dee4, 0x2ef2c663a7e4e7c5), BIT_U128_C(0x38c62a1, 0xdf7fff766c5c5231)},
    {BIT_U128_C(0x3c8e7c8, 0x278c8a8cc0031cca), BIT_U128_C(0x125ea0b, 0x940ee58ef7b02b69),
     BIT_U128_C(0x4eed1d3, 0xbb9b701bb7b34833), BIT_U128_C(0x2a2fdbc, 0x937da4fdc852f161)},
    {BIT_U128_C(0x37cf2c5, 0xac843015029d7f40), BIT_U128_C(0x1dd4a73, 0x8b1f835d25501a2b),
     BIT_U128_C(0x55a3d39, 0x37a3b37227ed996b), BIT_U128_C(0x19fa852, 0x2164acb7dd4d6515)},
    {BIT_U128_C(0x30eacfe, 0x5b0fbe7132cb6d70), BIT_U128_C(0x282534c, 0xf79aec16655f37ff),
     BIT_U128_C(0x591004b, 0x52aaaa87982aa56f), BIT_U128_C(0x08c59b1, 0x6374d25acd6c3572)},
};

#elif BIT_SECURITY_BITS == 256

static const uint64_t grid_center[4][4] = {
    {UINT64_C(0xef777eb61b0b729), UINT64_C(0xe643a2d320be44a),
     UINT64_C(0xd43673d7852ade1), UINT64_C(0xba0188ac2fe7133)},
    {UINT64_C(0x1795de0417404de), UINT64_C(0x45d991e4cc2c73d),
     UINT64_C(0x716e1806054a8a1), UINT64_C(0x98a6b33b5fa8acf)},
    {UINT64_C(0x1070d5cba324bc08), UINT64_C(0x12c1d34b7eceab87),
     UINT64_C(0x145a48bdd8a75682), UINT64_C(0x152a83be78f8fc01)},
    {UINT64_C(0xd7e1a0b203cb24b), UINT64_C(0xa06a10ee5491d0d),
     UINT64_C(0x62c85bd17fe053f), UINT64_C(0x215ad570d03e664)},
};

static const bit_u128 fine_rotation[4][4] = {
    {BIT_U128_C(0x3bdddfa, 0xd86c2dca57667702), BIT_U128_C(0x05e5778, 0x105d013790d4e914),
     BIT_U128_C(0x41c3572, 0xe8c92f01e83b6017), BIT_U128_C(0x35f8682, 0xc80f2c92c6918dee)},
    {BIT_U128_C(0x3990e8b, 0x4c82f9126a6e8ab3), BIT_U128_C(0x1176647, 0x9330b1cf49d193e1),
     BIT_U128_C(0x4b074d2, 0xdfb3aae1b4401e94), BIT_U128_C(0x281a843, 0xb9524743209cf6d2)},
    {BIT_U128_C(0x350d9cf, 0x5e14ab7820ad701c), BIT_U128_C(0x1c5b860, 0x18152a285395a96c),
     BIT_U128_C(0x516922f, 0x7629d5a074431989), BIT_U128_C(0x18b216f, 0x45ff814fcd17c6b0)},
    {BIT_U128_C(0x2e80622, 0xb0bf9c4cafda9a9e), BIT_U128_C(0x2629acc, 0xed7ea2b3a3ffc5aa),
     BIT_U128_C(0x54aa0ef, 0x9e3e3f0053da6049), BIT_U128_C(0x0856b55, 0xc340f9990bdad4f4)},
};

#elif BIT_SECURITY_BITS == 512

static const uint64_t grid_center[4][4] = {
    {UINT64_C(0x80491a4cdd9430f), UINT64_C(0x7b5b099e7fd1760),
     UINT64_C(0x71af685fac8ccda), UINT64_C(0x63a559a73c73e8b)},
    {UINT64_C(0xca290f8c9bb988), UINT64_C(0x256b65753720ff7),
     UINT64_C(0x3cc41873ac7b891), UINT64_C(0x51c6fb9126c2112)},
    {UINT64_C(0x8cebab45a74fc97), UINT64_C(0xa0c66f13b6f2757),
     UINT64_C(0xae7380d3590856b), UINT64_C(0xb56c55386335f9d)},
    {UINT64_C(0x73a6895413d8987), UINT64_C(0x55efa42948b0769),
     UINT64_C(0x34eb4fec001144a), UINT64_C(0x11de5e1615b1d78)},
};

static const bit_u128 fine_rotation[4][4] = {
    {BIT_U128_C(0x2012469, 0x337650c3c84bf390), BIT_U128_C(0x0328a43, 0xe326ee6202ba9366),
     BIT_U128_C(0x233aead, 0x169d3f25cb0686f7), BIT_U128_C(0x1ce9a25, 0x504f6261c591602a)},
    {BIT_U128_C(0x1ed6c26, 0x79ff45d7f3519a08), BIT_U128_C(0x095ad95, 0xd4dc83fdb2c25a64),
     BIT_U128_C(0x28319bc, 0x4edbc9d5a613f46c), BIT_U128_C(0x157be90, 0xa522c1da408f3fa4)},
    {BIT_U128_C(0x1c6bda1, 0x7eb2333688a98375), BIT_U128_C(0x0f31061, 0xceb1ee2425320398),
     BIT_U128_C(0x2b9ce03, 0x4d64215aaddb870d), BIT_U128_C(0x0d3ad3f, 0xb000451263777fdd)},
    {BIT_U128_C(0x18e9566, 0x9cf1cfa2a22686c9), BIT_U128_C(0x1471bee, 0x449b08449f42e7dc),
     BIT_U128_C(0x2d5b154, 0xe18cd7e741696ea5), BIT_U128_C(0x0477978, 0x5856c75e02e39eec)},
};

#else
#error "Unsupported BIT_SECURITY_BITS for direct paraboloid tables"
#endif

#else /* BIT_VARIANT_COMPACT */

#if BIT_SECURITY_BITS == 128

/* compact-128: gamma1=2115, D=1792, R=sqrt(4473673), scale=13 (Q60 coarse / Q90 fine). */
static const uint64_t grid_center[4][4] = {
    {UINT64_C(0x41c75e66c49c48d), UINT64_C(0x3f403dc314f8c28),
     UINT64_C(0x3a4adae1e6c468d), UINT64_C(0x3317fde761223b3)},
    {UINT64_C(0x67a8876a54b064), UINT64_C(0x132fdcd8f98f275),
     UINT64_C(0x1f286ea3874dd4d), UINT64_C(0x29ee78cc1727bdf)},
    {UINT64_C(0x4841e6dd69e74f1), UINT64_C(0x52701a9c0e87e9d),
     UINT64_C(0x597349856e123da), UINT64_C(0x5d0676b37849f92)},
    {UINT64_C(0x3b4cd5f01f51429), UINT64_C(0x2c1060ea1b699b4),
     UINT64_C(0x1b226c3e5f7693f), UINT64_C(0x929851b49fa7d5)},
};

static const bit_u128 fine_rotation[4][4] = {
    {BIT_U128_C(0x1071d79, 0x9b12712340474029), BIT_U128_C(0x019ea21, 0xda952c18e344f11e),
     BIT_U128_C(0x121079b, 0x75a79d3c238c3148), BIT_U128_C(0x0ed3357, 0xc07d450a5d024f0b)},
    {BIT_U128_C(0x0fd00f7, 0x0c53e30a172a6fcf), BIT_U128_C(0x04cbf73, 0x63e63c9d23e05c52),
     BIT_U128_C(0x149c06a, 0x703a1fa73b0acc21), BIT_U128_C(0x0b04183, 0xa86da66cf34a137d)},
    {BIT_U128_C(0x0e92b6b, 0x879b11a32015855e), BIT_U128_C(0x07ca1ba, 0x8e1d3753583e486d),
     BIT_U128_C(0x165cd26, 0x15b848f67853cdcb), BIT_U128_C(0x06c89b0, 0xf97dda4fc7d73cf0)},
    {BIT_U128_C(0x0cc5ff7, 0x9d8488eccf5cd48b), BIT_U128_C(0x0a7b9e3, 0x305c9ef7ac6c1daa),
     BIT_U128_C(0x17419da, 0xcde127e47bc8f235), BIT_U128_C(0x024a614, 0x6d27e9f522f0b6e1)},
};

#elif BIT_SECURITY_BITS == 256

/* compact-256: gamma1=5505, D=3584, R=sqrt(30305921), scale=13 (Q60 coarse / Q90 fine). */
static const uint64_t grid_center[4][4] = {
    {UINT64_C(0xab3495510331e4e), UINT64_C(0xa4a0468013863ae),
     UINT64_C(0x97b862fb5726833), UINT64_C(0x84fbe2355a0c2c2)},
    {UINT64_C(0x10dcbd19af34977), UINT64_C(0x31f05380151dd6e),
     UINT64_C(0x51189e831786f4d), UINT64_C(0x6d2317df37a1859)},
    {UINT64_C(0xbc11526ab2667c5), UINT64_C(0xd6909a0028a411d),
     UINT64_C(0xe8d1017e6ead780), UINT64_C(0xf21efa1491adb1b)},
    {UINT64_C(0x9a57d83753fd4d7), UINT64_C(0x72aff2fffe68640),
     UINT64_C(0x469fc4783f9f8e6), UINT64_C(0x17d8ca56226aa69)},
};

static const bit_u128 fine_rotation[4][4] = {
    {BIT_U128_C(0x2acd255, 0x440cc79389b89bf0), BIT_U128_C(0x04372f4, 0x66bcd25db9a8184f),
     BIT_U128_C(0x2f04549, 0xaac999f14360b43f), BIT_U128_C(0x2695f60, 0xdd4ff535d01083a1)},
    {BIT_U128_C(0x292811a, 0x004e18eb9e8a73cf), BIT_U128_C(0x0c7c14e, 0x0054775b8fbfee1e),
     BIT_U128_C(0x35a4268, 0x00a290472e4a61ed), BIT_U128_C(0x1cabfcb, 0xfff9a1900eca85b2)},
    {BIT_U128_C(0x25ee18b, 0xed5c9a0cc0a32ea9), BIT_U128_C(0x144627a, 0x0c5e1bd332c514df),
     BIT_U128_C(0x3a34405, 0xf9bab5dff3684388), BIT_U128_C(0x11a7f11, 0xe0fe7e398dde19ca)},
    {BIT_U128_C(0x213ef88, 0xd56830b07cadc638), BIT_U128_C(0x1b48c5f, 0x7cde8616335461b1),
     BIT_U128_C(0x3c87be8, 0x5246b6c6b00227e8), BIT_U128_C(0x05f6329, 0x5889aa9a49596487)},
};

#elif BIT_SECURITY_BITS == 512

/* compact-512: gamma1=18530, D=7168, R=sqrt(343362692), scale=15 (Q60 coarse / Q90 fine). */
static const uint64_t grid_center[4][4] = {
    {UINT64_C(0x9011a4680d60939), UINT64_C(0x8a884d27a1046c0),
     UINT64_C(0x7fac165c4699154), UINT64_C(0x6fe7d797a830ef4)},
    {UINT64_C(0xe308652b74f1f6), UINT64_C(0x2a05fa6c17f0edd),
     UINT64_C(0x443e02372f8a047), UINT64_C(0x5bd6ad2c9c5bb8d)},
    {UINT64_C(0x9e422abac4afb2f), UINT64_C(0xb48e4793b8f559d),
     UINT64_C(0xc3ea1893762319a), UINT64_C(0xcbbe84c4448ca81)},
    {UINT64_C(0x81e11e155611743), UINT64_C(0x608252bb89137e4),
     UINT64_C(0x3b6e1425170f10d), UINT64_C(0x14112a6b0bd5367)},
};

static const bit_u128 fine_rotation[4][4] = {
    {BIT_U128_C(0x2404691, 0xa035824e41c4d047), BIT_U128_C(0x038c219, 0x4add3c7d89150b0e),
     BIT_U128_C(0x27908aa, 0xeb12becbcad9db56), BIT_U128_C(0x2078478, 0x555845d0b8afc539)},
    {BIT_U128_C(0x22a2134, 0x9e8411b01a2bfedd), BIT_U128_C(0x0a817e9, 0xb05fc3b730a63d15),
     BIT_U128_C(0x2d2391e, 0x4ee3d5674ad23bf2), BIT_U128_C(0x182094a, 0xee244df8e985c1c8)},
    {BIT_U128_C(0x1feb059, 0x711a6454ef2e25e0), BIT_U128_C(0x110f808, 0xdcbe2811a00edbdf),
     BIT_U128_C(0x30fa862, 0x4dd88c668f3d01bf), BIT_U128_C(0x0edb850, 0x945c3c434f1f4a02)},
    {BIT_U128_C(0x1bf9f5e, 0x5ea0c3bd02f843dc), BIT_U128_C(0x16f5ab4, 0xb2716ee35c63fabc),
     BIT_U128_C(0x32efa13, 0x111232a05f5c3e99), BIT_U128_C(0x05044a9, 0xac2f54d9a6944920)},
};

#else
#error "Unsupported BIT_SECURITY_BITS for compact direct paraboloid tables"
#endif

#endif /* parameter set */

#endif
