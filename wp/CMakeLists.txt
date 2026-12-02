# Standalone Welcome Park (pd0: pidata / NPXS10007) build.
#
# Welcome Park is frozen factory preinstall data (pidata) and is independent of
# system-software firmware updates. Configure and build it on its own:
#
#   cmake -S wp -B build/wp-pidata
#   cmake --build build/wp-pidata -j8
#
# Produces all four Welcome Park executables self-contained in wp/:
#   - eboot.bin (pd0:app/NPXS10007/eboot.bin)
#   - sce_module/libc.suprx
#   - sce_module/libfios2.suprx
#   - sce_module/libult.suprx

cmake_minimum_required(VERSION 3.19)

get_filename_component(WP_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." REALPATH)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
	set(CMAKE_TOOLCHAIN_FILE "${WP_REPO_ROOT}/cmake/toolchain.cmake" CACHE PATH "toolchain file")
endif()

project(wp C CXX ASM)

set(WP_SRC "${CMAKE_CURRENT_LIST_DIR}")
set(PSP2_SRC "${WP_REPO_ROOT}")

function(wp_module name)
	cmake_parse_arguments(M "PARTIAL" "KIND;COMPILER;SELF_NAME" "SOURCES" ${ARGN})
	set(specfile "${CMAKE_CURRENT_SOURCE_DIR}/pidata.cmake")
	if(NOT EXISTS "${specfile}")
		message(FATAL_ERROR "wp_module(${name}): missing ${specfile}")
	endif()

	set(MODULE_ATTR 0)
	set(MODULE_IMPORT_LIBS "")
	set(MODULE_EXPORT_ATTRS "")
	set(MODULE_DEFINES "")
	set(MODULE_NID0_VARS "")
	set(MODULE_IMPORT_NIDS "")
	set(MODULE_EXPORT_ORDER "")
	set(MODULE_EXPORT_AUX "")
	set(MODULE_IMPORT_FORMAT 0x34)
	set(MODULE_NID0_VAR_ORDER "")
	set(MODULE_IMPORT_NAMES "")
	unset(MODULE_SDK_VERSION)
	include("${specfile}")

	if(M_PARTIAL)
		add_library(${name} OBJECT ${M_SOURCES})
		target_include_directories(${name} PRIVATE
			"${CMAKE_CURRENT_SOURCE_DIR}/include"
			"${CMAKE_CURRENT_SOURCE_DIR}"
			"${WP_SRC}")
		target_compile_definitions(${name} PRIVATE ${MODULE_DEFINES})
		target_compile_options(${name} PRIVATE -Wall -Wno-unused-parameter -O2 -fno-builtin -ffreestanding)
		if(M_COMPILER STREQUAL "snc")
			set_target_properties(${name} PROPERTIES
				C_COMPILER_LAUNCHER "python3;-I;${WP_REPO_ROOT}/tools/sonycc.py;snc"
				CXX_COMPILER_LAUNCHER "python3;-I;${WP_REPO_ROOT}/tools/sonycc.py;snc")
		endif()
		return()
	endif()

	set(tables "${CMAKE_CURRENT_BINARY_DIR}/scetables.S")
	set(sdk "")
	if(DEFINED MODULE_SDK_VERSION)
		set(sdk --sdk-version ${MODULE_SDK_VERSION})
	endif()
	set(nid0 "")
	foreach(v IN LISTS MODULE_NID0_VARS)
		list(APPEND nid0 ${v})
	endforeach()
	set(import_names "")
	foreach(v IN LISTS MODULE_IMPORT_NAMES)
		list(APPEND import_names "${WP_REPO_ROOT}/${v}")
	endforeach()

	add_custom_command(OUTPUT "${tables}"
		COMMAND python3 "${WP_REPO_ROOT}/tools/mkprx.py" tables -o "${tables}"
			--exports "${CMAKE_CURRENT_SOURCE_DIR}/${MODULE_EXPORTS}"
			--nids "${WP_REPO_ROOT}/tools/nids/user.yml"
			--import-names ${import_names}
			--nid ${MODULE_NID} --attr ${MODULE_ATTR} ${sdk}
			--import ${MODULE_IMPORT_LIBS} --import-nids ${MODULE_IMPORT_NIDS}
			--import-format ${MODULE_IMPORT_FORMAT}
			--export-attr ${MODULE_EXPORT_ATTRS} --export-order ${MODULE_EXPORT_ORDER}
			--export-aux ${MODULE_EXPORT_AUX} --nid0 ${nid0}
			--nid0-var-order ${MODULE_NID0_VAR_ORDER}
		DEPENDS "${WP_REPO_ROOT}/tools/mkprx.py" "${CMAKE_CURRENT_SOURCE_DIR}/${MODULE_EXPORTS}" "${specfile}"
			"${WP_REPO_ROOT}/tools/nids/user.yml" ${import_names}
		VERBATIM)

	add_executable(${name} ${M_SOURCES} "${tables}")
	target_include_directories(${name} PRIVATE
		"${CMAKE_CURRENT_SOURCE_DIR}/include"
		"${CMAKE_CURRENT_SOURCE_DIR}"
		"${WP_SRC}")
	target_compile_definitions(${name} PRIVATE ${MODULE_DEFINES})
	if(DEFINED MODULE_SDK_VERSION)
		target_compile_definitions(${name} PRIVATE SCE_PSP2_SDK_VERSION=${MODULE_SDK_VERSION})
	endif()
	target_compile_options(${name} PRIVATE
		-Wall -Wno-unused-parameter -O2 -fno-builtin -ffreestanding -fno-stack-protector
		"$<$<COMPILE_LANGUAGE:C>:-funwind-tables>")
	if(M_COMPILER STREQUAL "snc")
		set_target_properties(${name} PROPERTIES
			C_COMPILER_LAUNCHER "python3;-I;${WP_REPO_ROOT}/tools/sonycc.py;snc"
			CXX_COMPILER_LAUNCHER "python3;-I;${WP_REPO_ROOT}/tools/sonycc.py;snc")
	endif()

	set_target_properties(${name} PROPERTIES LINK_DEPENDS "${WP_REPO_ROOT}/cmake/prx.ld")
	target_link_options(${name} PRIVATE -nostdlib -Wl,-q -Wl,-T,${WP_REPO_ROOT}/cmake/prx.ld
		-Wl,--no-merge-exidx-entries)

	add_custom_command(OUTPUT ${name}.velf
		COMMAND python3 "${WP_REPO_ROOT}/tools/mkprx.py" elf $<TARGET_FILE:${name}> ${name}.velf
			--exports "${CMAKE_CURRENT_SOURCE_DIR}/${MODULE_EXPORTS}"
		DEPENDS ${name} $<TARGET_FILE:${name}> "${WP_REPO_ROOT}/tools/mkprx.py"
		VERBATIM)
	add_custom_target(${name}_velf ALL DEPENDS ${name}.velf)

	if(M_SELF_NAME)
		add_custom_command(OUTPUT ${M_SELF_NAME}
			COMMAND python3 "${WP_REPO_ROOT}/tools/mkfself.py"
				--self-type 8 --auth-id 0x2800900000000001
				--app-version 0x0001000000000000 --compress
				"${CMAKE_CURRENT_BINARY_DIR}/${name}.velf" ${M_SELF_NAME}
			DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/${name}.velf" "${WP_REPO_ROOT}/tools/mkfself.py" "${specfile}"
			VERBATIM)
		add_custom_target(${name}_self ALL DEPENDS ${M_SELF_NAME})
	endif()
endfunction()

add_subdirectory(sce_module/libult)
add_subdirectory(sce_module/libfios2)
add_subdirectory(sce_module/libc)
add_subdirectory(prog/wp)

# Build Welcome Park's external Iroha .vsd GXP shader packs (148 vertex + 1174 fragment)
set(WP_VSD_V_OUT "${CMAKE_BINARY_DIR}/shader/vsd/irh_surface_v.psp2.vsd")
set(WP_VSD_F_OUT "${CMAKE_BINARY_DIR}/shader/vsd/irh_surface_f.psp2.vsd")

add_custom_command(OUTPUT "${WP_VSD_V_OUT}"
	COMMAND python3 "${WP_SRC}/tools/wp_cgc.py" pack-vsd
		"${WP_SRC}/prog/graphics/shader/irh/manifest_v.json"
		-o "${WP_VSD_V_OUT}"
		--work-dir "${CMAKE_BINARY_DIR}/gen_shaders/vsd_v"
		-j 4
	DEPENDS
		"${WP_SRC}/tools/wp_cgc.py"
		"${WP_SRC}/prog/graphics/shader/irh/manifest_v.json"
		"${WP_SRC}/prog/graphics/shader/irh/irh_common.cgh"
		"${WP_SRC}/prog/graphics/shader/irh/irh_surface_v.cg"
		"${WP_SRC}/prog/graphics/shader/irh/irh_custom_v.cg"
	VERBATIM)

add_custom_command(OUTPUT "${WP_VSD_F_OUT}"
	COMMAND python3 "${WP_SRC}/tools/wp_cgc.py" pack-vsd
		"${WP_SRC}/prog/graphics/shader/irh/manifest_f.json"
		-o "${WP_VSD_F_OUT}"
		--work-dir "${CMAKE_BINARY_DIR}/gen_shaders/vsd_f"
		-j 4
	DEPENDS
		"${WP_SRC}/tools/wp_cgc.py"
		"${WP_SRC}/prog/graphics/shader/irh/manifest_f.json"
		"${WP_SRC}/prog/graphics/shader/irh/irh_common.cgh"
		"${WP_SRC}/prog/graphics/shader/irh/irh_surface_f.cg"
		"${WP_SRC}/prog/graphics/shader/irh/irh_custom_f.cg"
	VERBATIM)

add_custom_target(wp_vsd_shaders ALL DEPENDS "${WP_VSD_V_OUT}" "${WP_VSD_F_OUT}")
