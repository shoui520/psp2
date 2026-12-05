/*
 * pocs_assets.S: verbatim PocketStation binary assets embedded via
 * fw/<FW>.local.cmake from ${PSP2_FW_DIR} (no binary files in src/):
 * - PocketStation ARM7TDMI 16 KiB kernel BIOS ROM (.data, runtime-patched)
 * - PocketStation GXM vertex and fragment GXP shader programs (.rodata)
 * - PocketStation LCD shadow and LED indicator textures/palettes (.rodata)
 */
	.section .data.g_pocsBiosRom, "aw", %progbits
	.balign 16
	.global g_pocsBiosRom
	.type g_pocsBiosRom, %object
g_pocsBiosRom:
	.incbin PSPEMU_POCS_BIOS_BIN
	.size g_pocsBiosRom, . - g_pocsBiosRom

	.section .rodata.g_pocsVertexShaderGxp, "a", %progbits
	.balign 16
	.global g_pocsVertexShaderGxp
	.type g_pocsVertexShaderGxp, %object
g_pocsVertexShaderGxp:
	.incbin PSPEMU_POCS_TEX_V_GXP
	.size g_pocsVertexShaderGxp, . - g_pocsVertexShaderGxp

	.section .rodata.g_pocsFragmentShaderGxp, "a", %progbits
	.balign 16
	.global g_pocsFragmentShaderGxp
	.type g_pocsFragmentShaderGxp, %object
g_pocsFragmentShaderGxp:
	.incbin PSPEMU_POCS_TEX_F_GXP
	.size g_pocsFragmentShaderGxp, . - g_pocsFragmentShaderGxp

	.section .rodata.g_pocsLedShadowData, "a", %progbits
	.balign 4
	.global g_pocsLedShadowData
	.type g_pocsLedShadowData, %object
g_pocsLedShadowData:
	.incbin PSPEMU_POCS_LED_SHADOW_BIN
	.size g_pocsLedShadowData, . - g_pocsLedShadowData

	.section .rodata.g_pocsLedLargeData, "a", %progbits
	.balign 16
	.global g_pocsLedLargeData
	.type g_pocsLedLargeData, %object
g_pocsLedLargeData:
	.incbin PSPEMU_POCS_LED_LARGE_BIN
	.size g_pocsLedLargeData, . - g_pocsLedLargeData

	.section .rodata.g_pocsLedSmallData, "a", %progbits
	.balign 16
	.global g_pocsLedSmallData
	.type g_pocsLedSmallData, %object
g_pocsLedSmallData:
	.incbin PSPEMU_POCS_LED_SMALL_BIN
	.size g_pocsLedSmallData, . - g_pocsLedSmallData

	.section .note.GNU-stack, "", %progbits
