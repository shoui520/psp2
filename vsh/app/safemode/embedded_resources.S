/*
 * Embedded resources and fonts carried verbatim by os0:ue/safemode.self:
 * common_resource.rco, safemode_plugin.rco, four system UI fonts (Latin,
 * Japanese, Chinese, Korean), and the symbol font table. Not kept in the
 * source tree; each path is set by fw/<FW>.local.cmake from ${PSP2_FW_DIR}.
 */
	.section .data.g_commonResourceRco, "aw", %progbits
	.balign 16
	.global g_commonResourceRco
	.type g_commonResourceRco, %object
g_commonResourceRco:
	.incbin SAFEMODE_COMMON_RESOURCE_RCO
	.size g_commonResourceRco, . - g_commonResourceRco

	.section .data.g_safemodePluginRco, "aw", %progbits
	.balign 16
	.global g_safemodePluginRco
	.type g_safemodePluginRco, %object
g_safemodePluginRco:
	.incbin SAFEMODE_PLUGIN_RCO
	.size g_safemodePluginRco, . - g_safemodePluginRco

	.section .data.g_latinFontOtf, "aw", %progbits
	.balign 16
	.global g_latinFontOtf
	.type g_latinFontOtf, %object
g_latinFontOtf:
	.incbin SAFEMODE_LTN_FONT_OTF
	.size g_latinFontOtf, . - g_latinFontOtf

	.section .data.g_japaneseFontOtf, "aw", %progbits
	.balign 16
	.global g_japaneseFontOtf
	.type g_japaneseFontOtf, %object
g_japaneseFontOtf:
	.incbin SAFEMODE_JPN_FONT_OTF
	.size g_japaneseFontOtf, . - g_japaneseFontOtf

	.section .data.g_chineseFontTtf, "aw", %progbits
	.balign 16
	.global g_chineseFontTtf
	.type g_chineseFontTtf, %object
g_chineseFontTtf:
	.incbin SAFEMODE_CHN_FONT_TTF
	.size g_chineseFontTtf, . - g_chineseFontTtf

	.section .data.g_koreanFontOtf, "aw", %progbits
	.balign 16
	.global g_koreanFontOtf
	.type g_koreanFontOtf, %object
g_koreanFontOtf:
	.incbin SAFEMODE_KR_FONT_OTF
	.size g_koreanFontOtf, . - g_koreanFontOtf

	.section .data.g_symbolFontBin, "aw", %progbits
	.balign 16
	.global g_symbolFontBin
	.type g_symbolFontBin, %object
g_symbolFontBin:
	.incbin SAFEMODE_SYMBOL_FONT_BIN
	.size g_symbolFontBin, . - g_symbolFontBin

	.section .note.GNU-stack, "", %progbits
