# 4.000.000-DEBUG: embedded RCO resources and UI fonts (extracted outside src/ by payloads.py)
set(SAFEMODE_PAYLOAD_DIR "${PSP2_FW_DIR}/4.000.000-DEBUG/payload/safemode")
set(MODULE_DEFINES
	SAFEMODE_COMMON_RESOURCE_RCO="${SAFEMODE_PAYLOAD_DIR}/common_resource.rco"
	SAFEMODE_PLUGIN_RCO="${SAFEMODE_PAYLOAD_DIR}/safemode_plugin.rco"
	SAFEMODE_LTN_FONT_OTF="${SAFEMODE_PAYLOAD_DIR}/ltn_font.otf"
	SAFEMODE_JPN_FONT_OTF="${SAFEMODE_PAYLOAD_DIR}/jpn_font.otf"
	SAFEMODE_CHN_FONT_TTF="${SAFEMODE_PAYLOAD_DIR}/chn_font.ttf"
	SAFEMODE_KR_FONT_OTF="${SAFEMODE_PAYLOAD_DIR}/kr_font.otf"
	SAFEMODE_SYMBOL_FONT_BIN="${SAFEMODE_PAYLOAD_DIR}/symbol_font.bin"
)
set(MODULE_DEPENDS
	${SAFEMODE_PAYLOAD_DIR}/common_resource.rco
	${SAFEMODE_PAYLOAD_DIR}/safemode_plugin.rco
	${SAFEMODE_PAYLOAD_DIR}/ltn_font.otf
	${SAFEMODE_PAYLOAD_DIR}/jpn_font.otf
	${SAFEMODE_PAYLOAD_DIR}/chn_font.ttf
	${SAFEMODE_PAYLOAD_DIR}/kr_font.otf
	${SAFEMODE_PAYLOAD_DIR}/symbol_font.bin
)
