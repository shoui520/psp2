# libpaf's libjpeg: pristine contrib/jpeg-8c plus Sony's changes (jpeg-8c-sce.patch: the
# duplicate component check in get_sos, huffval zeroed in get_dht, error messages formatted
# by paf and not shown, jmemnobs allocating from the paf heap), configured into the build
# tree with this folder's jconfig.h. Sets <prefix>_SOURCES (in Sony's link order) and
# <prefix>_INCLUDE.
set(PSP2_LIBJPEG_UPSTREAM "${PSP2_SRC}/contrib/jpeg-8c")
set(PSP2_LIBJPEG_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(PSP2_LIBJPEG_PATCH "${PSP2_LIBJPEG_DIR}/jpeg-8c-sce.patch")

function(psp2_libjpeg_sce prefix)
	set(dir "${CMAKE_BINARY_DIR}/jpeg-8c-sce")
	file(MD5 "${PSP2_LIBJPEG_PATCH}" patch_md5)
	set(need_patch TRUE)
	if(EXISTS "${dir}/.patched")
		file(READ "${dir}/.patched" saved_stamp)
		file(GLOB_RECURSE cur_files LIST_DIRECTORIES FALSE "${dir}/*")
		list(FILTER cur_files EXCLUDE REGEX "/\\.patched$")
		list(SORT cur_files)
		set(cur_manifest "patch:${patch_md5}\n")
		foreach(f IN LISTS cur_files)
			file(RELATIVE_PATH rel "${dir}" "${f}")
			file(MD5 "${f}" fmd5)
			string(APPEND cur_manifest "${rel}:${fmd5}\n")
		endforeach()
		if(saved_stamp STREQUAL cur_manifest)
			set(need_patch FALSE)
		endif()
	endif()
	if(need_patch)	# re-apply if patch or any patched file changed
		file(REMOVE_RECURSE "${dir}")
		file(GLOB upstream "${PSP2_LIBJPEG_UPSTREAM}/*.[ch]")
		file(COPY ${upstream} DESTINATION "${dir}")
		execute_process(COMMAND patch -s -p1 -d "${dir}" -i "${PSP2_LIBJPEG_PATCH}"
			RESULT_VARIABLE result ERROR_VARIABLE error)
		if(NOT result EQUAL 0)
			message(FATAL_ERROR "libjpeg SCE patch failed: ${error}")
		endif()
		file(GLOB_RECURSE new_files LIST_DIRECTORIES FALSE "${dir}/*")
		list(SORT new_files)
		set(new_manifest "patch:${patch_md5}\n")
		foreach(f IN LISTS new_files)
			file(RELATIVE_PATH rel "${dir}" "${f}")
			file(MD5 "${f}" fmd5)
			string(APPEND new_manifest "${rel}:${fmd5}\n")
		endforeach()
		file(WRITE "${dir}/.patched" "${new_manifest}")
	endif()
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PSP2_LIBJPEG_PATCH}")
	set(${prefix}_INCLUDE "${dir}" "${PSP2_LIBJPEG_DIR}" PARENT_SCOPE)
	# the decoder's core, the rest of the decoder, the compressor: three places in libpaf
	set(core jcomapi jdapimin jdapistd jdinput jdmarker jdmaster jdmerge jdpostct jdsample
		jerror jmemmgr jquant1 jquant2 jutils)
	set(decoder jdarith jaricom jdcoefct jdcolor jddctmgr jdhuff jdmainct jidctflt jidctfst
		jidctint)
	set(compressor jcapimin jcapistd jcinit jcmainct jcmarker jcmaster jcparam jcprepct
		jcsample jcarith jccoefct jccolor jcdctmgr jchuff jfdctflt jfdctfst jfdctint)
	set(sources "")
	foreach(name IN LISTS core decoder compressor)
		list(APPEND sources "${dir}/${name}.c")
	endforeach()
	list(APPEND sources "${dir}/jmemnobs.c")
	set(${prefix}_SOURCES ${sources} PARENT_SCOPE)
endfunction()
