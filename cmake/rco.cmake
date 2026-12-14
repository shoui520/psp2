# PAF CXML / RCO resource build helper (tools/rcotool.py).
#
#   psp2_rco(<target>
#            XML <path/to/name.xml>
#            OUTPUT <path/to/name.rco>
#            [ASSETS_RCO <orig.rco>]
#            [ASSETS_DIR <dir>]
#            [ALLOW_MISSING_ASSETS]
#            [ALL])
#
# Compiles a decompiled RCO XML (+ locale/*.xml and decoded file/*.json sources)
# into a binary RCOF. Binary assets (textures, sounds, models) are not committed
# in git; when ASSETS_RCO points to the original firmware .rco (via PSP2_FW_DIR)
# rcotool.py pulls them in-memory for a 100% lossless rebuild. Without a firmware
# dump, ALLOW_MISSING_ASSETS compiles cleanly with 0-byte placeholders.

set(PSP2_RCOTOOL "${CMAKE_CURRENT_LIST_DIR}/../tools/rcotool.py")

function(psp2_rco target)
	cmake_parse_arguments(RCO "ALL;ALLOW_MISSING_ASSETS" "XML;OUTPUT;ASSETS_RCO;ASSETS_DIR" "" ${ARGN})
	if(NOT RCO_XML OR NOT RCO_OUTPUT)
		message(FATAL_ERROR "psp2_rco(${target}): XML and OUTPUT are required")
	endif()

	get_filename_component(xml_dir "${RCO_XML}" DIRECTORY)
	get_filename_component(out_dir "${RCO_OUTPUT}" DIRECTORY)

	# Track all decompiled source siblings (locale/*.xml, file/*.json, etc.)
	file(GLOB_RECURSE rco_deps CONFIGURE_DEPENDS
		"${xml_dir}/locale/*.xml"
		"${xml_dir}/file/*.json"
	)
	list(APPEND rco_deps "${RCO_XML}" "${PSP2_RCOTOOL}")

	set(cmd python3 "${PSP2_RCOTOOL}" compile "${RCO_XML}" -o "${RCO_OUTPUT}")
	if(RCO_ASSETS_DIR)
		list(APPEND cmd --assets-dir "${RCO_ASSETS_DIR}")
	endif()
	if(RCO_ASSETS_RCO AND EXISTS "${RCO_ASSETS_RCO}")
		list(APPEND cmd --assets-rco "${RCO_ASSETS_RCO}")
		list(APPEND rco_deps "${RCO_ASSETS_RCO}")
	elseif(RCO_ALLOW_MISSING_ASSETS)
		list(APPEND cmd --allow-missing-files)
	endif()

	add_custom_command(
		OUTPUT "${RCO_OUTPUT}"
		COMMAND ${CMAKE_COMMAND} -E make_directory "${out_dir}"
		COMMAND ${cmd}
		DEPENDS ${rco_deps}
		COMMENT "Building RCO ${RCO_OUTPUT}"
		VERBATIM
	)

	if(RCO_ALL)
		add_custom_target(${target} ALL DEPENDS "${RCO_OUTPUT}")
	else()
		add_custom_target(${target} DEPENDS "${RCO_OUTPUT}")
	endif()
endfunction()
