# Build all decompiled Vita PAF .rco resources for the selected firmware (-DFW=<FW>).
#
#   cmake --build <builddir> --target rco_all -j8
#   cmake -S . -B <builddir> -DFW=3.650.011-CEX -DPSP2_BUILD_RCOS=ON -DPSP2_FW_DIR=/path/to/fw
#
# When PSP2_FW_DIR contains <FW>/<fw_rel>, unextracted binary assets (textures,
# sounds, models) are pulled directly from the original firmware .rco via
# --assets-rco for a 100% lossless rebuild. When PSP2_FW_DIR is unset (or
# PSP2_RCO_REQUIRE_ASSETS=OFF), missing binary assets fall back to 0-byte
# placeholders so XML/locale/JSON sources always build standalone.

option(PSP2_BUILD_RCOS "Include PAF .rco resources in the default ALL build target" OFF)
option(PSP2_RCO_REQUIRE_ASSETS "Fail if original firmware .rco assets are absent under PSP2_FW_DIR" OFF)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/manifest.tsv" rco_manifest REGEX "^[^#]")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/manifest.tsv")

set(rco_outputs "")
foreach(row IN LISTS rco_manifest)
	string(REPLACE "\t" ";" cols "${row}")
	list(GET cols 0 out_rel)
	list(GET cols 1 fw_rel)
	list(GET cols 2 fw_csv)

	string(REPLACE "," ";" fw_list "${fw_csv}")
	list(FIND fw_list "${FW}" fw_idx)
	if(fw_idx EQUAL -1)
		continue()
	endif()

	if(PSP2_ONLY AND NOT out_rel MATCHES "${PSP2_ONLY}" AND NOT "vsh/resource" MATCHES "${PSP2_ONLY}")
		continue()
	endif()

	string(REGEX REPLACE "\\.rco$" "" src_rel "${out_rel}")
	get_filename_component(stem "${src_rel}" NAME)
	set(xml_path "${CMAKE_CURRENT_SOURCE_DIR}/${src_rel}/${stem}.xml")
	set(out_path "${CMAKE_BINARY_DIR}/${out_rel}")
	string(MAKE_C_IDENTIFIER "rco_${src_rel}" rco_target)

	set(assets_rco "")
	if(PSP2_FW_DIR AND EXISTS "${PSP2_FW_DIR}/${FW}/${fw_rel}")
		set(assets_rco "${PSP2_FW_DIR}/${FW}/${fw_rel}")
	endif()

	set(extra_args "")
	if(assets_rco)
		list(APPEND extra_args ASSETS_RCO "${assets_rco}")
	elseif(NOT PSP2_RCO_REQUIRE_ASSETS)
		list(APPEND extra_args ALLOW_MISSING_ASSETS)
	endif()

	psp2_rco(${rco_target}
		XML "${xml_path}"
		OUTPUT "${out_path}"
		${extra_args}
	)
	list(APPEND rco_outputs "${out_path}")
endforeach()

if(PSP2_BUILD_RCOS)
	add_custom_target(rco_all ALL DEPENDS ${rco_outputs})
else()
	add_custom_target(rco_all DEPENDS ${rco_outputs})
endif()
