# SceLibSsl, built by Sony with SNC 3.57; implementation in progress.
set(libssl_ssleay ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../contrib/ssleay-0.9.1b)
include(vendor_patch.cmake)
libssl_prepare_patched(${libssl_ssleay}/crypto/asn1/asn1.h
	${CMAKE_CURRENT_SOURCE_DIR}/objects/asn1_object_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/asn1_object_sce.h)
libssl_prepare_patched(${libssl_ssleay}/crypto/objects/objects.h
	${CMAKE_CURRENT_SOURCE_DIR}/objects/objects_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/objects_sce.h)
libssl_prepare_patched(${libssl_ssleay}/crypto/objects/obj_dat.h
	${CMAKE_CURRENT_SOURCE_DIR}/objects/obj_dat_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/obj_dat_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/lhash/lhash.c
	${CMAKE_CURRENT_SOURCE_DIR}/lhash/lhash_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/lhash_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/stack/stack.c
	${CMAKE_CURRENT_SOURCE_DIR}/stack/stack_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/stack_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/ex_data.c
	${CMAKE_CURRENT_SOURCE_DIR}/ex_data_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ex_data_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/bio/bio.h
	${CMAKE_CURRENT_SOURCE_DIR}/bio/bio_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/bio_sce.h)
libssl_prepare_patched(${libssl_ssleay}/crypto/bio/bio_lib.c
	${CMAKE_CURRENT_SOURCE_DIR}/bio/bio_lib_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/bio_lib_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/bio/bss_sock.c
	${CMAKE_CURRENT_SOURCE_DIR}/bio/bss_sock_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/bss_sock_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/bio/bss_mem.c
	${CMAKE_CURRENT_SOURCE_DIR}/bio/bss_mem_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/bss_mem_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/bio/bf_buff.c
	${CMAKE_CURRENT_SOURCE_DIR}/bio/bf_buff_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/bf_buff_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/bio/b_print.c
	${CMAKE_CURRENT_SOURCE_DIR}/bio/b_print_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/b_print_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/bio/b_dump.c
	${CMAKE_CURRENT_SOURCE_DIR}/bio/b_dump_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/b_dump_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/cryptlib.c
	${CMAKE_CURRENT_SOURCE_DIR}/cryptlib_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/cryptlib_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/mem.c
	${CMAKE_CURRENT_SOURCE_DIR}/mem_ctrl_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/mem_ctrl_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_stat.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_stat_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_stat_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_lib.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_lib_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_lib_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_sess.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_sess_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_sess_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_ciph.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_ciph_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_ciph_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_sess.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_sess_sm_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_sess_sm_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_sess.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_sess_bad_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_sess_bad_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_cert.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_cert_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_cert_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_locl.h
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_cert_layout_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_cert_layout_sce.h)
libssl_prepare_patched(${libssl_ssleay}/ssl/s3_lib.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s3_lib_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s3_lib_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/s3_both.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s3_both_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s3_both_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/s3_pkt.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s3_pkt_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s3_pkt_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/s3_srvr.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s3_srvr_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s3_srvr_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/s3_clnt.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s3_clnt_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s3_clnt_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/s3_enc.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s3_enc_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s3_enc_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/tls1.h
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/tls1_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/tls1_sce.h)
libssl_prepare_patched(${libssl_ssleay}/ssl/t1_enc.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/t1_enc_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/t1_enc_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/s23_pkt.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s23_pkt_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s23_pkt_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/s23_srvr.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s23_srvr_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s23_srvr_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/s23_clnt.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s23_clnt_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s23_clnt_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/s23_lib.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/s23_lib_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/s23_lib_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/t1_lib.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/t1_lib_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/t1_lib_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/t1_clnt.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/t1_clnt_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/t1_clnt_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/t1_srvr.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/t1_srvr_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/t1_srvr_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_algs.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_algs_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_algs_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl_rsa.c
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_rsa_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_rsa_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl3.h
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl3_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl3_sce.h)
libssl_prepare_patched(${libssl_ssleay}/ssl/ssl.h
	${CMAKE_CURRENT_SOURCE_DIR}/ssl/ssl_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/ssl_sce.h)
configure_file(${libssl_ssleay}/ssl/ssl23.h
	${CMAKE_CURRENT_BINARY_DIR}/ssl23_upstream.h COPYONLY)
libssl_prepare_patched(${libssl_ssleay}/crypto/buffer/buffer.c
	${CMAKE_CURRENT_SOURCE_DIR}/buffer/buffer_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/buffer_sce.inc)
configure_file(${libssl_ssleay}/crypto/buffer/buffer.h
	${CMAKE_CURRENT_BINARY_DIR}/buffer_upstream.h COPYONLY)
libssl_prepare_patched(${libssl_ssleay}/crypto/evp/encode.c
	${CMAKE_CURRENT_SOURCE_DIR}/evp/encode_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/encode_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/pem/pem_lib.c
	${CMAKE_CURRENT_SOURCE_DIR}/pem/pem_lib_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/pem_lib_sce.inc)
libssl_prepare_patched(${libssl_ssleay}/crypto/bn/bn_asm.c
	${CMAKE_CURRENT_SOURCE_DIR}/CRYPTOCME/common/module/crypto/bn_asm_sce.patch
	${CMAKE_CURRENT_BINARY_DIR}/bn_asm_sce.inc)
configure_file(${libssl_ssleay}/crypto/bn/bn.h
	${CMAKE_CURRENT_BINARY_DIR}/bn.h COPYONLY)
configure_file(${libssl_ssleay}/crypto/bn/bn_lcl.h
	${CMAKE_CURRENT_BINARY_DIR}/bn_lcl.h COPYONLY)
configure_file(${libssl_ssleay}/crypto/des/sk.h
	${CMAKE_CURRENT_BINARY_DIR}/sk.h COPYONLY)
configure_file(${libssl_ssleay}/crypto/des/spr.h
	${CMAKE_CURRENT_BINARY_DIR}/spr.h COPYONLY)
psp2_module(vs0_sys_external_libssl KIND user COMPILER snc SOURCES
	asn1.c
	objects/obj_dat.c
	bio/bio_lib.c
	bio/bss_sock.c
	bio/bss_mem.c
	bio/bf_buff.c
	bio/b_print.c
	bio/b_dump.c
	MES/common/cert/src/cert_api.c
	MES/common/cert/src/name_api.c
	MES/common/cert/src/name_format.c
	MES/common/cert/src/extension_api.c
	MES/common/cert/src/x509.c
	MES/common/module/crt_stor/src/small_stor.c
	MES/common/verify/r_verify.c
	MES/common/cert/src/ri_cert.c
	asn1interpreter.c
	ex_data.c
	ssl/ssl_stat.c
	ssl/s3_both.c
	ssl/s3_pkt.c
	ssl/s3_srvr.c
	ssl/s3_clnt.c
	ssl/ssl_cert.c
	ssl/s3_enc.c
	ssl/t1_enc.c
	ssl/s23_pkt.c
	ssl/s23_srvr.c
	ssl/s23_clnt.c
	ssl/s23_lib.c
	ssl/t1_lib.c
	ssl/t1_clnt.c
	ssl/t1_srvr.c
	ssl/ssl_algs.c
	ssl/ssl_rsa.c
	ssl/ssl_sess_sm.c
	ssl/ssl_lib.c
	ssl/ssl_sess.c
	ssl/ssl_ciph.c
	ssl/s3_lib.c
	ssl/ssl_ext.c
	err/err.c
	buffer/buffer.c
	evp/encode.c
	pem/pem_lib.c
	bio/bio_flags.c
	string.c
	format.c
	CRYPTOCME/common/property.c
	CRYPTOCME/common/asn1_props.c
	lhash/lhash.c
	stack/stack.c
	CRYPTOCME/common/key/pkey_api.c
	CRYPTOCME/common/key/pkey_pk.c
	CRYPTOCME/common/key/key_api.c
	CRYPTOCME/common/library/lib_ctx.c
	CRYPTOCME/common/library/lib_def.c
	CRYPTOCME/common/library/lib_getm.c
	CRYPTOCME/common/library/lib_api.c
	CRYPTOCME/common/key/pkey_ctx.c
	CRYPTOCME/common/module/dmem/mem_dmem.c
	CRYPTOCME/common/module/dmem/dmem_api.c
	CRYPTOCME/common/module/dmem/dmem_rmem.c
	CRYPTOCME/common/module/crypto/cry_meth.c
	CRYPTOCME/common/module/crypto/cry_api.c
	CRYPTOCME/common/module/crypto/cry_init.c
	CRYPTOCME/common/module/crypto/cry_info.c
	CRYPTOCME/common/module/crypto/ctx_info.c
	CRYPTOCME/common/module/crypto/ctx_init.c
	CRYPTOCME/common/module/crypto/cry_dgst.c
	CRYPTOCME/common/module/crypto/cry_dsgn.c
	CRYPTOCME/common/module/crypto/cry_ciph.c
	CRYPTOCME/common/module/crypto/cry_prng.c
	CRYPTOCME/common/module/crypto/cry_rsa.c
	CRYPTOCME/common/module/crypto/cry_hmac.c
	CRYPTOCME/common/module/crypto/ll_bnfixed.c
	CRYPTOCME/common/module/crypto/ll_obj.c
	CRYPTOCME/common/module/crypto/ll_rsamont.c
	CRYPTOCME/common/module/crypto/ll_rsarecp.c
	CRYPTOCME/common/module/crypto/ll_rsablind.c
	CRYPTOCME/common/module/crypto/ll_rsapkcs1.c
	CRYPTOCME/common/module/crypto/ll_cmode.c
	CRYPTOCME/common/module/crypto/ll_ciph.c
	CRYPTOCME/common/module/crypto/ll_des.c
	CRYPTOCME/common/module/crypto/ll_aes.c
	CRYPTOCME/common/module/crypto/ll_cpad.c
	CRYPTOCME/common/module/crypto/ll_rc4.c
	CRYPTOCME/common/module/crypto/ll_dgst.c
	CRYPTOCME/common/module/crypto/ll_bn.c
	CRYPTOCME/common/module/crypto/ll_bnrecp.c
	CRYPTOCME/common/module/crypto/ll_rsaraw.c
	CRYPTOCME/common/module/crypto/ll_md5.c
	CRYPTOCME/common/module/crypto/ll_sha1.c
	CRYPTOCME/common/module/crypto/ll_sha2.c
	CRYPTOCME/common/module/crypto/ll_cbuf.c
	CRYPTOCME/common/module/crypto/ll_hashdf.c
	CRYPTOCME/common/module/crypto/ll_entropy.c
	CRYPTOCME/common/module/crypto/ll_prng.c
	CRYPTOCME/common/module/crypto/ll_sdkdgst.c
	CRYPTOCME/common/module/crypto/ll_entsrc.c
	CRYPTOCME/common/module/crypto/ll_fips186.c
	CRYPTOCME/common/module/crypto/ll_lprng.c
	CRYPTOCME/common/module/crypto/ll_bnkara.c
	CRYPTOCME/common/module/crypto/ll_bnarith.c
	CRYPTOCME/common/module/crypto/ll_bncomba.c
	runtime.c
	memory.c
	time.c
	date.c
	../../../../sdk/target/src/sha224/libsha224.c
	../../../../sdk/target/src/sha384/libsha384.c
	../../../../sdk/target/src/sha512/libsha512.c
	../../../../../toolchains/libgcc/udiv.S
	../../../../../toolchains/libgcc/idiv.S
	../../../../../toolchains/libgcc/umod.S
	../../../../../toolchains/libgcc/mod.S
	../../../../../toolchains/libgcc/dvmd_tls.S
	../../../../../toolchains/libgcc/ashldi3.S
	libssl.c
	../../../../sdk/target/src/sha224/sha224.S
	../../../../sdk/target/src/sha256/libsha256.c
	../../../../sdk/target/src/sha256/sha256.S
	../../../../sdk/target/src/sha384/sha384.S
	../../../../sdk/target/src/sha512/sha512.S
	../../../../sdk/target/src/aes/libaes.c
	../../../../sdk/target/src/aes/aes.S
	../../../../../toolchains/libgcc/div64.c
	../../../../../toolchains/libgcc/mod64.c
	../../../../../toolchains/libgcc/udiv64.c
)
target_include_directories(vs0_sys_external_libssl PRIVATE
	${libssl_ssleay}/crypto ${libssl_ssleay}/crypto/stack
	${libssl_ssleay}/crypto/lhash ${CMAKE_CURRENT_BINARY_DIR}
	../../../../../toolchains/libgcc
	../../../../../toolchains/libgcc/target
	../../../../../contrib/gcc-4.8-2014.05/gcc
	../../../../../contrib/gcc-4.8-2014.05/gcc/ginclude
	../../../../../contrib/gcc-4.8-2014.05/libgcc
	../../../../../contrib/gcc-4.8-2014.05/include)
include(../../../../../toolchains/libgcc/lib1funcs.cmake)
gcc48_use_lib1funcs(vs0_sys_external_libssl)
set_source_files_properties(
	../../../../sdk/target/src/sha224/sha224.S
	../../../../sdk/target/src/sha256/sha256.S
	../../../../sdk/target/src/sha384/sha384.S
	../../../../sdk/target/src/sha512/sha512.S
	../../../../sdk/target/src/aes/aes.S
	../../../../../toolchains/libgcc/udiv.S
	../../../../../toolchains/libgcc/idiv.S
	../../../../../toolchains/libgcc/umod.S
	../../../../../toolchains/libgcc/mod.S
	../../../../../toolchains/libgcc/dvmd_tls.S
	../../../../../toolchains/libgcc/ashldi3.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
set_source_files_properties(
	libssl.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# Sony's s3_both.c inlines ssl3_part_read (30 B) into ssl3_get_message while
# keeping ssl3ResizeWriteBuffer (104 B) and ssl3ResizeReadBuffer (110 B) out of line;
# ssl_ciph.c keeps SSL_CIPHER_get_bits (144 B) out of line in sslCipherGetBits;
# ssl_algs.c keeps the 12 B temporary-RSA getters out of line in the callback.
set_source_files_properties(
	ssl/s3_both.c
	ssl/ssl_ciph.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=24)
set_source_files_properties(
	ssl/ssl_algs.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
# CRYPTOCME's ll_rsamont.c inlines sslFreeRsaKeyState (96 B, with
# sslClearRsaKeyState) into the key's Control and keeps its ModExp calls out
# of line.
set_source_files_properties(
	CRYPTOCME/common/module/crypto/ll_rsamont.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=48)
# The SDK's hash and AES libraries, a section per function: libssl links
# sceSha256Digest's object but not the function
set_source_files_properties(
	../../../../sdk/target/src/sha224/libsha224.c
	../../../../sdk/target/src/sha384/libsha384.c
	../../../../sdk/target/src/sha512/libsha512.c
	../../../../sdk/target/src/aes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ../../../../sdk/target/src/aes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(
	../../../../sdk/target/src/sha256/libsha256.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;SCE_SHA256_NO_DIGEST"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
set_source_files_properties(
	../../../../../toolchains/libgcc/div64.c
	../../../../../toolchains/libgcc/mod64.c
	../../../../../toolchains/libgcc/udiv64.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;IN_LIBGCC2"
	COMPILE_OPTIONS "-fno-stack-protector;-fbuilding-libgcc")
# Sony's libssl.elf keeps SNC's .eh_frame (~51 KB) in the RX segment (linked without
# GNU ld --gc-sections, which strips orphan .eh_frame sections). Keep all 1,686 Sony
# functions and their .eh_frame entries intact.
