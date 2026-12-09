#ifndef NGP_KERMIT_SCE_PD_H
#define NGP_KERMIT_SCE_PD_H

#include "kermit_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Factory-only ScePd* kernel driver syscalls imported by factTest (14 libraries, 192 functions).
 * Exact parameter lists are refined per driver as libpd*dev.c wrappers are verified in IDA. */

/* ScePdTouch */
int ScePdTouch_014DF470(); /* 0x014df470 */
int ScePdTouch_0F5848A6(); /* 0x0f5848a6 */
int ScePdTouch_17952C80(); /* 0x17952c80 */
int ScePdTouch_19EB9114(); /* 0x19eb9114 */
int ScePdTouch_1A0EDF60(); /* 0x1a0edf60 */
int ScePdTouch_1B7927AB(); /* 0x1b7927ab */
int ScePdTouch_245ED490(); /* 0x245ed490 */
int ScePdTouch_2E9F320D(); /* 0x2e9f320d */
int ScePdTouch_3D3A557D(); /* 0x3d3a557d */
int ScePdTouch_3DDED8E3(); /* 0x3dded8e3 */
int ScePdTouch_4C2BF081(); /* 0x4c2bf081 */
int ScePdTouch_4CA60A34(); /* 0x4ca60a34 */
int ScePdTouch_4D51BE0A(); /* 0x4d51be0a */
int ScePdTouch_56BB8EB5(); /* 0x56bb8eb5 */
int ScePdTouch_6019B82A(); /* 0x6019b82a */
int ScePdTouch_68F44DB5(); /* 0x68f44db5 */
int ScePdTouch_7C0C1FF2(); /* 0x7c0c1ff2 */
int ScePdTouch_8BE05B9A(); /* 0x8be05b9a */
int ScePdTouch_9375816D(); /* 0x9375816d */
int ScePdTouch_A785F985(); /* 0xa785f985 */
int ScePdTouch_B10D70E7(); /* 0xb10d70e7 */
int ScePdTouch_BC3EBAC4(); /* 0xbc3ebac4 */
int ScePdTouch_D2617D40(); /* 0xd2617d40 */
int ScePdTouch_DA51AC7A(); /* 0xda51ac7a */
int ScePdTouch_E84C0074(); /* 0xe84c0074 */
int ScePdTouch_EEDF2132(); /* 0xeedf2132 */
int ScePdTouch_F1753EA7(); /* 0xf1753ea7 */
int ScePdTouch_F1A98599(); /* 0xf1a98599 */
int ScePdTouch_FF1E7736(); /* 0xff1e7736 */
int ScePdTouch_FF6B89BB(); /* 0xff6b89bb */

/* ScePdCamera */
int ScePdCamera_3A94C23E(); /* 0x3a94c23e */
int ScePdCamera_4323AC5A(); /* 0x4323ac5a */
int ScePdCamera_72E42086(); /* 0x72e42086 */
int ScePdCamera_CC73FCE5(); /* 0xcc73fce5 */
int ScePdCamera_E9D6E598(); /* 0xe9d6e598 */

/* ScePdAudio */
int ScePdAudio_09A66DCB(); /* 0x09a66dcb */
int ScePdAudio_146F4950(); /* 0x146f4950 */
int ScePdAudio_4AAEAC25(); /* 0x4aaeac25 */
int ScePdAudio_999FAF7E(); /* 0x999faf7e */
int ScePdAudio_9A2A0EB5(); /* 0x9a2a0eb5 */
int ScePdAudio_BCB5CA88(); /* 0xbcb5ca88 */
int ScePdAudio_CEDAF82B(); /* 0xcedaf82b */
int ScePdAudio_E8F72377(); /* 0xe8f72377 */
int ScePdAudio_EE7A5A3A(); /* 0xee7a5a3a */
int ScePdAudio_F802726E(); /* 0xf802726e */
int ScePdAudio_FFF8A76A(); /* 0xfff8a76a */

/* ScePdSdif */
int ScePdSdif_04433803(); /* 0x04433803 */
int ScePdSdif_04589B93(); /* 0x04589b93 */
int ScePdSdif_0914C338(); /* 0x0914c338 */
int ScePdSdif_09894FB6(); /* 0x09894fb6 */
int ScePdSdif_0E8AF752(); /* 0x0e8af752 */
int ScePdSdif_10DABA22(); /* 0x10daba22 */
int ScePdSdif_156D35E1(); /* 0x156d35e1 */
int ScePdSdif_15D39D8C(); /* 0x15d39d8c */
int ScePdSdif_1E050AB0(); /* 0x1e050ab0 */
int ScePdSdif_20F1A55A(); /* 0x20f1a55a */
int ScePdSdif_2F3B53F5(); /* 0x2f3b53f5 */
int ScePdSdif_315477BC(); /* 0x315477bc */
int ScePdSdif_3171D492(); /* 0x3171d492 */
int ScePdSdif_385D5E19(); /* 0x385d5e19 */
int ScePdSdif_47DBC4A1(); /* 0x47dbc4a1 */
int ScePdSdif_52369B35(); /* 0x52369b35 */
int ScePdSdif_56C48847(); /* 0x56c48847 */
int ScePdSdif_58D94D9F(); /* 0x58d94d9f */
int ScePdSdif_73769427(); /* 0x73769427 */
int ScePdSdif_73C95E51(); /* 0x73c95e51 */
int ScePdSdif_79C206B3(); /* 0x79c206b3 */
int ScePdSdif_A235F4C9(); /* 0xa235f4c9 */
int ScePdSdif_AA236063(); /* 0xaa236063 */
int ScePdSdif_AA6D5C81(); /* 0xaa6d5c81 */
int ScePdSdif_AFC6971F(); /* 0xafc6971f */
int ScePdSdif_B3FBAD27(); /* 0xb3fbad27 */
int ScePdSdif_BE4642EF(); /* 0xbe4642ef */
int ScePdSdif_BF7776ED(); /* 0xbf7776ed */
int ScePdSdif_C0E91D61(); /* 0xc0e91d61 */
int ScePdSdif_CB487893(); /* 0xcb487893 */
int ScePdSdif_D97F609F(); /* 0xd97f609f */
int ScePdSdif_DA2CDB09(); /* 0xda2cdb09 */
int ScePdSdif_DE3EC647(); /* 0xde3ec647 */
int ScePdSdif_E025713D(); /* 0xe025713d */
int ScePdSdif_E570AE3B(); /* 0xe570ae3b */
int ScePdSdif_E6442E37(); /* 0xe6442e37 */
int ScePdSdif_F20B3BBE(); /* 0xf20b3bbe */
int ScePdSdif_FBD8922F(); /* 0xfbd8922f */

/* ScePdCtrl */
int ScePdCtrl_06F2E393(); /* 0x06f2e393 */
int ScePdCtrl_24951A17(); /* 0x24951a17 */
int ScePdCtrl_29483FED(); /* 0x29483fed */
int ScePdCtrl_30ACF1F3(); /* 0x30acf1f3 */
int ScePdCtrl_31E63B75(); /* 0x31e63b75 */
int ScePdCtrl_6ABEDAF6(); /* 0x6abedaf6 */
int ScePdCtrl_CF104E1E(); /* 0xcf104e1e */
int ScePdCtrl_D088EF39(); /* 0xd088ef39 */

/* ScePdHdmi */
int ScePdHdmi_4E59C99B(); /* 0x4e59c99b */
int ScePdHdmi_88EAB9B2(); /* 0x88eab9b2 */
int ScePdHdmi_BFF0BA43(); /* 0xbff0ba43 */
int ScePdHdmi_C09E075B(); /* 0xc09e075b */
int ScePdHdmi_CB3A360C(); /* 0xcb3a360c */

/* ScePdLed */
int ScePdLed_87530BF0(); /* 0x87530bf0 */
int ScePdLed_8C4ECB19(); /* 0x8c4ecb19 */
int ScePdLed_998D0253(); /* 0x998d0253 */
int ScePdLed_AB33FFDA(); /* 0xab33ffda */
int ScePdLed_F29A00AC(); /* 0xf29a00ac */

/* ScePdPower */
int ScePdPower_0625F8F0(); /* 0x0625f8f0 */
int ScePdPower_0C1BD4E1(); /* 0x0c1bd4e1 */
int ScePdPower_24BBB3C9(); /* 0x24bbb3c9 */
int ScePdPower_24E5F003(); /* 0x24e5f003 */
int ScePdPower_2CB4D509(); /* 0x2cb4d509 */
int ScePdPower_305AD34A(); /* 0x305ad34a */
int ScePdPower_39C43C0A(); /* 0x39c43c0a */
int ScePdPower_4F97DD38(); /* 0x4f97dd38 */
int ScePdPower_501769CC(); /* 0x501769cc */
int ScePdPower_52B82A79(); /* 0x52b82a79 */
int ScePdPower_565ADDDE(); /* 0x565addde */
int ScePdPower_5BDB1D66(); /* 0x5bdb1d66 */
int ScePdPower_6F214E15(); /* 0x6f214e15 */
int ScePdPower_6F412384(); /* 0x6f412384 */
int ScePdPower_72A6E756(); /* 0x72a6e756 */
int ScePdPower_76C8C9A4(); /* 0x76c8c9a4 */
int ScePdPower_7AA95DE9(); /* 0x7aa95de9 */
int ScePdPower_7D02157D(); /* 0x7d02157d */
int ScePdPower_8152065A(); /* 0x8152065a */
int ScePdPower_89B2EBBD(); /* 0x89b2ebbd */
int ScePdPower_93B5B750(); /* 0x93b5b750 */
int ScePdPower_99FC1CAE(); /* 0x99fc1cae */
int ScePdPower_A920A2DF(); /* 0xa920a2df */
int ScePdPower_B0C1B6B8(); /* 0xb0c1b6b8 */
int ScePdPower_D30F0D03(); /* 0xd30f0d03 */
int ScePdPower_D35E7D68(); /* 0xd35e7d68 */
int ScePdPower_D7A704BE(); /* 0xd7a704be */
int ScePdPower_DFB6D39A(); /* 0xdfb6d39a */
int ScePdPower_E0ECB6EE(); /* 0xe0ecb6ee */
int ScePdPower_EE949C3B(); /* 0xee949c3b */
int ScePdPower_F89704F2(); /* 0xf89704f2 */
int ScePdPower_FB528D55(); /* 0xfb528d55 */
int ScePdPower_FC7CCA6C(); /* 0xfc7cca6c */
int ScePdPower_FD3CD024(); /* 0xfd3cd024 */

/* ScePdDisplay */
int ScePdDisplay_0997E86F(); /* 0x0997e86f */
int ScePdDisplay_65E63975(); /* 0x65e63975 */
int ScePdDisplay_7237387A(); /* 0x7237387a */
int ScePdDisplay_8B923A64(); /* 0x8b923a64 */
int ScePdDisplay_A5C68C22(); /* 0xa5c68c22 */
int ScePdDisplay_F39ECC63(); /* 0xf39ecc63 */

/* ScePdUart */
int ScePdUart_2723FC97(); /* 0x2723fc97 */
int ScePdUart_41B1EB51(); /* 0x41b1eb51 */
int ScePdUart_641C378B(); /* 0x641c378b */
int ScePdUart_7041E9BB(); /* 0x7041e9bb */
int ScePdUart_7314701F(); /* 0x7314701f */
int ScePdUart_7DD853FC(); /* 0x7dd853fc */
int ScePdUart_8ACB80C1(); /* 0x8acb80c1 */
int ScePdUart_8F9978AC(); /* 0x8f9978ac */
int ScePdUart_96172F5C(); /* 0x96172f5c */

/* ScePdIdStorage */
int ScePdIdStorage_270040AE(); /* 0x270040ae */
int ScePdIdStorage_531576DA(); /* 0x531576da */
int ScePdIdStorage_B32D1392(); /* 0xb32d1392 */
int ScePdIdStorage_B5DE290E(); /* 0xb5de290e */

/* ScePdMotion */
int ScePdMotion_0706EFB8(); /* 0x0706efb8 */
int ScePdMotion_07428CCA(); /* 0x07428cca */
int ScePdMotion_22BB26CF(); /* 0x22bb26cf */
int ScePdMotion_54AA5646(); /* 0x54aa5646 */
int ScePdMotion_5713C38C(); /* 0x5713c38c */
int ScePdMotion_58262F26(); /* 0x58262f26 */
int ScePdMotion_79AF291A(); /* 0x79af291a */
int ScePdMotion_7C5E2C88(); /* 0x7c5e2c88 */
int ScePdMotion_825277DA(); /* 0x825277da */
int ScePdMotion_9C621FB5(); /* 0x9c621fb5 */
int ScePdMotion_9E21C92A(); /* 0x9e21c92a */
int ScePdMotion_B1BE2227(); /* 0xb1be2227 */
int ScePdMotion_C9626B1B(); /* 0xc9626b1b */
int ScePdMotion_D4875687(); /* 0xd4875687 */
int ScePdMotion_DBEEDAB5(); /* 0xdbeedab5 */
int ScePdMotion_EC2F13FE(); /* 0xec2f13fe */

/* ScePdSyscon */
int ScePdSyscon_10EA7661(); /* 0x10ea7661 */
int ScePdSyscon_162C2D85(); /* 0x162c2d85 */
int ScePdSyscon_1F57B2A1(); /* 0x1f57b2a1 */
int ScePdSyscon_3469FB35(); /* 0x3469fb35 */
int ScePdSyscon_38961951(); /* 0x38961951 */
int ScePdSyscon_3D0C4FCA(); /* 0x3d0c4fca */
int ScePdSyscon_44FD71DB(); /* 0x44fd71db */
int ScePdSyscon_513592F8(); /* 0x513592f8 */
int ScePdSyscon_79BC7B7A(); /* 0x79bc7b7a */
int ScePdSyscon_7D2BE0FA(); /* 0x7d2be0fa */
int ScePdSyscon_7E6E369F(); /* 0x7e6e369f */
int ScePdSyscon_929AA97B(); /* 0x929aa97b */
int ScePdSyscon_96F943D0(); /* 0x96f943d0 */
int ScePdSyscon_A71C4DCC(); /* 0xa71c4dcc */
int ScePdSyscon_C3835745(); /* 0xc3835745 */
int ScePdSyscon_D0D1B3AE(); /* 0xd0d1b3ae */

/* ScePdEther */
int ScePdEther_1C0A3D42(); /* 0x1c0a3d42 */
int ScePdEther_78E3FC70(); /* 0x78e3fc70 */
int ScePdEther_95F6338D(); /* 0x95f6338d */
int ScePdEther_BBB6E7B7(); /* 0xbbb6e7b7 */
int ScePdEther_FE1CD724(); /* 0xfe1cd724 */

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SCE_PD_H */
