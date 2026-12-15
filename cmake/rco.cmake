# PAF CXML / RCO resource build helper (tools/rcotool.py).
#
#   psp2_rco(<target>
#            XML <path/to/name.xml>
#            OUTPUT <path/to/name.rco>
#            [HEADER <path/to/name.rch>]
#            [DEBUG_SYMBOLS <path/to/name.rcd>]
#            [ASSETS_RCO <orig.rco>]
#            [ASSETS_DIR <dir>]
#            [ALLOW_MISSING_ASSETS]
#            [ALL])
#
#   psp2_add_firmware_resources()
#
# Compiles Sony-tree RCO XMLs (+ locale/*.xml and decoded file/*.json sources)
# listed in release/resources.tsv into binary RCOF files staged at their
# firmware paths under the build directory (and optional .rch C headers / .rcd
# resource debug symbol files). Binary assets (textures, sounds, models) are
# not committed in git; when ASSETS_RCO points to the original firmware .rco
# (via PSP2_FW_DIR) rcotool.py pulls them in-memory for a 100% lossless
# rebuild. Without a firmware dump, ALLOW_MISSING_ASSETS compiles cleanly with
# 0-byte placeholders.

set(PSP2_RCOTOOL "${CMAKE_CURRENT_LIST_DIR}/../tools/rcotool.py")

function(psp2_rco target)
	cmake_parse_arguments(RCO
		"ALL;ALLOW_MISSING_ASSETS"
		"XML;OUTPUT;HEADER;DEBUG_SYMBOLS;ASSETS_RCO;ASSETS_DIR"
		""
		${ARGN})
	if(NOT RCO_XML OR NOT RCO_OUTPUT)
		message(FATAL_ERROR "psp2_rco(${target}): XML and OUTPUT are required")
	endif()

	get_filename_component(xml_dir "${RCO_XML}" DIRECTORY)
	get_filename_component(out_dir "${RCO_OUTPUT}" DIRECTORY)

	# Track direct sibling source assets (locale/*.xml, file/*.json) without recursing into sibling subdirs
	file(GLOB rco_deps CONFIGURE_DEPENDS
		"${xml_dir}/locale/*.xml"
		"${xml_dir}/file/*.json"
	)
	list(APPEND rco_deps "${RCO_XML}" "${PSP2_RCOTOOL}")

	set(rco_outputs "${RCO_OUTPUT}")
	set(cmd python3 "${PSP2_RCOTOOL}" compile "${RCO_XML}" -o "${RCO_OUTPUT}")
	if(RCO_HEADER)
		list(APPEND cmd --out-rch "${RCO_HEADER}")
		list(APPEND rco_outputs "${RCO_HEADER}")
	endif()
	if(RCO_DEBUG_SYMBOLS)
		list(APPEND cmd --out-rcd "${RCO_DEBUG_SYMBOLS}")
		list(APPEND rco_outputs "${RCO_DEBUG_SYMBOLS}")
	endif()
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
		OUTPUT ${rco_outputs}
		COMMAND ${CMAKE_COMMAND} -E make_directory "${out_dir}"
		COMMAND ${cmd}
		DEPENDS ${rco_deps}
		COMMENT "Building RCO ${RCO_OUTPUT}"
		VERBATIM
	)

	if(RCO_ALL)
		add_custom_target(${target} ALL DEPENDS ${rco_outputs})
	else()
		add_custom_target(${target} DEPENDS ${rco_outputs})
	endif()
endfunction()

function(psp2_add_firmware_resources)
	option(PSP2_BUILD_RCOS "Include PAF .rco resources in the default ALL build target" OFF)
	option(PSP2_RCO_REQUIRE_ASSETS "Fail if original firmware .rco assets are absent under PSP2_FW_DIR" OFF)
	option(PSP2_BUILD_RCO_HEADERS "Also emit Sony-style .rch resource ID headers alongside compiled .rco files" OFF)
	option(PSP2_BUILD_RCO_DEBUG "Also emit Sony-format .rcd resource debug symbol files alongside compiled .rco files" OFF)

	set(manifest_path "${CMAKE_SOURCE_DIR}/release/resources.tsv")
	file(STRINGS "${manifest_path}" rco_manifest REGEX "^[^#]")
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest_path}")

	set(all_rco_outputs "")
	foreach(row IN LISTS rco_manifest)
		string(REPLACE "\t" ";" cols "${row}")
		list(GET cols 0 out_rel)
		if(out_rel STREQUAL "output_rel")
			continue()
		endif()
		list(GET cols 1 src_xml)
		list(GET cols 2 fw_rel)
		list(GET cols 3 fw_csv)

		string(REPLACE "," ";" fw_list "${fw_csv}")
		list(FIND fw_list "${FW}" fw_idx)
		if(fw_idx EQUAL -1)
			continue()
		endif()

		if(PSP2_ONLY AND NOT out_rel MATCHES "${PSP2_ONLY}" AND NOT src_xml MATCHES "${PSP2_ONLY}" AND NOT "resources" MATCHES "${PSP2_ONLY}")
			continue()
		endif()

		set(xml_path "${CMAKE_SOURCE_DIR}/${src_xml}")
		set(out_path "${CMAKE_BINARY_DIR}/${out_rel}")
		string(REGEX REPLACE "\\.rco$" "" out_stem "${out_rel}")
		string(MAKE_C_IDENTIFIER "rco_${out_stem}" rco_target)

		set(extra_args "")
		set(target_outputs "${out_path}")
		if(PSP2_BUILD_RCO_HEADERS)
			list(APPEND extra_args HEADER "${CMAKE_BINARY_DIR}/${out_stem}.rch")
			list(APPEND target_outputs "${CMAKE_BINARY_DIR}/${out_stem}.rch")
		endif()
		if(PSP2_BUILD_RCO_DEBUG)
			list(APPEND extra_args DEBUG_SYMBOLS "${CMAKE_BINARY_DIR}/${out_stem}.rcd")
			list(APPEND target_outputs "${CMAKE_BINARY_DIR}/${out_stem}.rcd")
		endif()
		if(PSP2_FW_DIR AND EXISTS "${PSP2_FW_DIR}/${FW}/${fw_rel}")
			list(APPEND extra_args ASSETS_RCO "${PSP2_FW_DIR}/${FW}/${fw_rel}")
		elseif(NOT PSP2_RCO_REQUIRE_ASSETS)
			list(APPEND extra_args ALLOW_MISSING_ASSETS)
		endif()

		psp2_rco(${rco_target}
			XML "${xml_path}"
			OUTPUT "${out_path}"
			${extra_args}
		)
		list(APPEND all_rco_outputs ${target_outputs})
	endforeach()

	if(PSP2_BUILD_RCOS)
		add_custom_target(rco_all ALL DEPENDS ${all_rco_outputs})
	else()
		add_custom_target(rco_all DEPENDS ${all_rco_outputs})
	endif()
endfunction()
