# SceLibMtpHttp (vs0:vsh/common/libmtphttp.suprx), built by Sony with SNC 3.57: a copy of
# SceLibSsl (RSA SSL-C over CRYPTOCME, the same sources as ssl/mes3.2.1, its
# paths under work/ in the module's strings), an HTTP client of SceLibHttp's design, and the MTP
# client's remote SceNet calls (vsh/app/common/src/mtp_client) the HTTP sockets go through.
# Sony's psp2ld --strip-unused dropped what nothing calls.
enable_language(CXX)
set(MODULE_IMPORT_NAMES vsh/paf/exports.yml)
set(libmtphttp_ssl ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../ssl/mes3.2.1)
set(libmtphttp_ssleay ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../contrib/ssleay-0.9.1b)
set(libmtphttp_mtp ${CMAKE_CURRENT_SOURCE_DIR}/../mtp_client)
set(libmtphttp_http ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../sys/internal/usermode/src/libhttp)
set(libmtphttp_zlib ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../contrib/zlib-1.2.5)
include(${libmtphttp_ssl}/vendor_patch.cmake)
# SceLibSsl's SSL-C adaptation of SSLeay, generated as in its own folder
foreach(item
		crypto/asn1/asn1.h:objects/asn1_object_sce.patch:asn1_object_sce.h
		crypto/objects/objects.h:objects/objects_sce.patch:objects_sce.h
		crypto/objects/obj_dat.h:objects/obj_dat_sce.patch:obj_dat_sce.inc
		crypto/lhash/lhash.c:lhash/lhash_sce.patch:lhash_sce.inc
		crypto/stack/stack.c:stack/stack_sce.patch:stack_sce.inc
		crypto/ex_data.c:ex_data_sce.patch:ex_data_sce.inc
		crypto/bio/bio.h:bio/bio_sce.patch:bio_sce.h
		crypto/bio/bio_lib.c:bio/bio_lib_sce.patch:bio_lib_sce.inc
		crypto/bio/bss_sock.c:bio/bss_sock_sce.patch:bss_sock_sce.inc
		crypto/bio/bss_mem.c:bio/bss_mem_sce.patch:bss_mem_sce.inc
		crypto/bio/bf_buff.c:bio/bf_buff_sce.patch:bf_buff_sce.inc
		crypto/bio/b_print.c:bio/b_print_sce.patch:b_print_sce.inc
		crypto/bio/b_dump.c:bio/b_dump_sce.patch:b_dump_sce.inc
		crypto/cryptlib.c:cryptlib_sce.patch:cryptlib_sce.inc
		crypto/mem.c:mem_ctrl_sce.patch:mem_ctrl_sce.inc
		ssl/ssl_stat.c:ssl/ssl_stat_sce.patch:ssl_stat_sce.inc
		ssl/ssl_lib.c:ssl/ssl_lib_sce.patch:ssl_lib_sce.inc
		ssl/ssl_sess.c:ssl/ssl_sess_sce.patch:ssl_sess_sce.inc
		ssl/ssl_ciph.c:ssl/ssl_ciph_sce.patch:ssl_ciph_sce.inc
		ssl/ssl_sess.c:ssl/ssl_sess_sm_sce.patch:ssl_sess_sm_sce.inc
		ssl/ssl_sess.c:ssl/ssl_sess_bad_sce.patch:ssl_sess_bad_sce.inc
		ssl/ssl_cert.c:ssl/ssl_cert_sce.patch:ssl_cert_sce.inc
		ssl/ssl_locl.h:ssl/ssl_cert_layout_sce.patch:ssl_cert_layout_sce.h
		ssl/s3_lib.c:ssl/s3_lib_sce.patch:s3_lib_sce.inc
		ssl/s3_both.c:ssl/s3_both_sce.patch:s3_both_sce.inc
		ssl/s3_pkt.c:ssl/s3_pkt_sce.patch:s3_pkt_sce.inc
		ssl/s3_srvr.c:ssl/s3_srvr_sce.patch:s3_srvr_sce.inc
		ssl/s3_clnt.c:ssl/s3_clnt_sce.patch:s3_clnt_sce.inc
		ssl/s3_enc.c:ssl/s3_enc_sce.patch:s3_enc_sce.inc
		ssl/tls1.h:ssl/tls1_sce.patch:tls1_sce.h
		ssl/t1_enc.c:ssl/t1_enc_sce.patch:t1_enc_sce.inc
		ssl/s23_pkt.c:ssl/s23_pkt_sce.patch:s23_pkt_sce.inc
		ssl/s23_srvr.c:ssl/s23_srvr_sce.patch:s23_srvr_sce.inc
		ssl/s23_clnt.c:ssl/s23_clnt_sce.patch:s23_clnt_sce.inc
		ssl/s23_lib.c:ssl/s23_lib_sce.patch:s23_lib_sce.inc
		ssl/t1_lib.c:ssl/t1_lib_sce.patch:t1_lib_sce.inc
		ssl/t1_clnt.c:ssl/t1_clnt_sce.patch:t1_clnt_sce.inc
		ssl/t1_srvr.c:ssl/t1_srvr_sce.patch:t1_srvr_sce.inc
		ssl/ssl_algs.c:ssl/ssl_algs_sce.patch:ssl_algs_sce.inc
		ssl/ssl_rsa.c:ssl/ssl_rsa_sce.patch:ssl_rsa_sce.inc
		ssl/ssl3.h:ssl/ssl3_sce.patch:ssl3_sce.h
		ssl/ssl.h:ssl/ssl_sce.patch:ssl_sce.h
		crypto/buffer/buffer.c:buffer/buffer_sce.patch:buffer_sce.inc
		crypto/evp/encode.c:evp/encode_sce.patch:encode_sce.inc
		crypto/pem/pem_lib.c:pem/pem_lib_sce.patch:pem_lib_sce.inc
		crypto/bn/bn_asm.c:CRYPTOCME/common/module/crypto/bn_asm_sce.patch:bn_asm_sce.inc)
	string(REPLACE ":" ";" item "${item}")
	list(GET item 0 upstream)
	list(GET item 1 patch)
	list(GET item 2 output)
	libssl_prepare_patched(${libmtphttp_ssleay}/${upstream} ${libmtphttp_ssl}/${patch}
		${CMAKE_CURRENT_BINARY_DIR}/${output})
endforeach()
configure_file(${libmtphttp_ssleay}/ssl/ssl23.h ${CMAKE_CURRENT_BINARY_DIR}/ssl23_upstream.h COPYONLY)
configure_file(${libmtphttp_ssleay}/crypto/buffer/buffer.h ${CMAKE_CURRENT_BINARY_DIR}/buffer_upstream.h COPYONLY)
configure_file(${libmtphttp_ssleay}/crypto/bn/bn.h ${CMAKE_CURRENT_BINARY_DIR}/bn.h COPYONLY)
configure_file(${libmtphttp_ssleay}/crypto/bn/bn_lcl.h ${CMAKE_CURRENT_BINARY_DIR}/bn_lcl.h COPYONLY)
configure_file(${libmtphttp_ssleay}/crypto/des/sk.h ${CMAKE_CURRENT_BINARY_DIR}/sk.h COPYONLY)
configure_file(${libmtphttp_ssleay}/crypto/des/spr.h ${CMAKE_CURRENT_BINARY_DIR}/spr.h COPYONLY)
set(libmtphttp_ssl_sources
	asn1.c objects/obj_dat.c
	bio/bio_lib.c bio/bss_sock.c bio/bss_mem.c bio/bf_buff.c bio/b_print.c bio/b_dump.c
	MES/common/cert/src/cert_api.c MES/common/cert/src/name_api.c
	MES/common/cert/src/name_format.c MES/common/cert/src/extension_api.c
	MES/common/cert/src/x509.c MES/common/module/crt_stor/src/small_stor.c
	MES/common/verify/r_verify.c MES/common/cert/src/ri_cert.c
	asn1interpreter.c ex_data.c
	ssl/ssl_stat.c ssl/s3_both.c ssl/s3_pkt.c ssl/s3_srvr.c ssl/s3_clnt.c ssl/ssl_cert.c
	ssl/s3_enc.c ssl/t1_enc.c ssl/s23_pkt.c ssl/s23_srvr.c ssl/s23_clnt.c ssl/s23_lib.c
	ssl/t1_lib.c ssl/t1_clnt.c ssl/t1_srvr.c ssl/ssl_algs.c ssl/ssl_rsa.c ssl/ssl_sess_sm.c
	ssl/ssl_lib.c ssl/ssl_sess.c ssl/ssl_ciph.c ssl/s3_lib.c ssl/ssl_ext.c
	err/err.c buffer/buffer.c evp/encode.c pem/pem_lib.c bio/bio_flags.c
	string.c format.c
	CRYPTOCME/common/property.c CRYPTOCME/common/asn1_props.c
	lhash/lhash.c stack/stack.c
	CRYPTOCME/common/key/pkey_api.c CRYPTOCME/common/key/pkey_pk.c
	CRYPTOCME/common/key/key_api.c
	CRYPTOCME/common/library/lib_ctx.c CRYPTOCME/common/library/lib_def.c
	CRYPTOCME/common/library/lib_getm.c CRYPTOCME/common/library/lib_api.c
	CRYPTOCME/common/key/pkey_ctx.c
	CRYPTOCME/common/module/dmem/mem_dmem.c CRYPTOCME/common/module/dmem/dmem_api.c
	CRYPTOCME/common/module/dmem/dmem_rmem.c
	CRYPTOCME/common/module/crypto/cry_meth.c CRYPTOCME/common/module/crypto/cry_api.c
	CRYPTOCME/common/module/crypto/cry_init.c CRYPTOCME/common/module/crypto/cry_info.c
	CRYPTOCME/common/module/crypto/ctx_info.c CRYPTOCME/common/module/crypto/ctx_init.c
	CRYPTOCME/common/module/crypto/cry_dgst.c CRYPTOCME/common/module/crypto/cry_dsgn.c
	CRYPTOCME/common/module/crypto/cry_ciph.c CRYPTOCME/common/module/crypto/cry_prng.c
	CRYPTOCME/common/module/crypto/cry_rsa.c CRYPTOCME/common/module/crypto/cry_hmac.c
	CRYPTOCME/common/module/crypto/ll_bnfixed.c CRYPTOCME/common/module/crypto/ll_obj.c
	CRYPTOCME/common/module/crypto/ll_rsamont.c CRYPTOCME/common/module/crypto/ll_rsarecp.c
	CRYPTOCME/common/module/crypto/ll_rsablind.c CRYPTOCME/common/module/crypto/ll_rsapkcs1.c
	CRYPTOCME/common/module/crypto/ll_cmode.c CRYPTOCME/common/module/crypto/ll_ciph.c
	CRYPTOCME/common/module/crypto/ll_des.c CRYPTOCME/common/module/crypto/ll_aes.c
	CRYPTOCME/common/module/crypto/ll_cpad.c CRYPTOCME/common/module/crypto/ll_rc4.c
	CRYPTOCME/common/module/crypto/ll_dgst.c CRYPTOCME/common/module/crypto/ll_bn.c
	CRYPTOCME/common/module/crypto/ll_bnrecp.c CRYPTOCME/common/module/crypto/ll_rsaraw.c
	CRYPTOCME/common/module/crypto/ll_md5.c CRYPTOCME/common/module/crypto/ll_sha1.c
	CRYPTOCME/common/module/crypto/ll_sha2.c CRYPTOCME/common/module/crypto/ll_cbuf.c
	CRYPTOCME/common/module/crypto/ll_hashdf.c CRYPTOCME/common/module/crypto/ll_entropy.c
	CRYPTOCME/common/module/crypto/ll_prng.c CRYPTOCME/common/module/crypto/ll_sdkdgst.c
	CRYPTOCME/common/module/crypto/ll_entsrc.c CRYPTOCME/common/module/crypto/ll_fips186.c
	CRYPTOCME/common/module/crypto/ll_lprng.c CRYPTOCME/common/module/crypto/ll_bnkara.c
	CRYPTOCME/common/module/crypto/ll_bnarith.c CRYPTOCME/common/module/crypto/ll_bncomba.c
	runtime.c memory.c time.c date.c
	libssl.c)
list(TRANSFORM libmtphttp_ssl_sources PREPEND ${libmtphttp_ssl}/)
set(libmtphttp_sdk ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../sys/sdk/target/src)
psp2_module(vs0_vsh_common_libmtphttp KIND user COMPILER snc SOURCES
	${libmtphttp_ssl_sources}
	libmtphttp.c
	auth.c authcache.c conn.c cookie.c debug.c header.c request.c https.c http.c object.c
	pool.c sock.c parse.c redirect.c req.c template.c uri.c util.c cert.c ssl.c
	mtp_net.cpp
	${libmtphttp_zlib}/inflate.c ${libmtphttp_zlib}/inffast.c ${libmtphttp_zlib}/inftrees.c
	${libmtphttp_http}/zlib/checksum.c ${libmtphttp_http}/zlib/checksum_neon.S
	${libmtphttp_sdk}/base64/base64.c
	${libmtphttp_mtp}/mtp_client_api.cpp
	${libmtphttp_mtp}/mtp_client_netrpc.cpp
	${libmtphttp_mtp}/mtp_client_rpc.cpp
	${libmtphttp_mtp}/mtp_client_util.cpp
	${libmtphttp_mtp}/mtp_client_context.cpp
	${libmtphttp_sdk}/../../../../toolchains/libsnc/unwind_pr0.c
	${libmtphttp_sdk}/../../../../toolchains/libsnc/unwind_pr1.c
	${libmtphttp_sdk}/sha224/libsha224.c ${libmtphttp_sdk}/sha224/sha224.S
	${libmtphttp_sdk}/sha256/libsha256.c ${libmtphttp_sdk}/sha256/sha256.S
	${libmtphttp_sdk}/sha384/libsha384.c ${libmtphttp_sdk}/sha384/sha384.S
	${libmtphttp_sdk}/sha512/libsha512.c ${libmtphttp_sdk}/sha512/sha512.S
	${libmtphttp_sdk}/../../../internal/usermode/src/libaes/libaes.c ${libmtphttp_sdk}/../../../internal/usermode/src/libaes/aes.S
	${libmtphttp_sdk}/md5/libmd5.c ${libmtphttp_sdk}/md5/md5.S
	${libmtphttp_sdk}/../../../../toolchains/libsnc/i64ops.c ${libmtphttp_sdk}/../../../../toolchains/libsnc/i64mod.c
	${libmtphttp_sdk}/../../../../toolchains/libsnc/i32ops.c ${libmtphttp_sdk}/../../../../toolchains/libsnc/aeabi_div0.c
)
target_include_directories(vs0_vsh_common_libmtphttp PRIVATE
	${libmtphttp_ssleay}/crypto ${libmtphttp_ssleay}/crypto/stack
	${libmtphttp_ssleay}/crypto/lhash ${CMAKE_CURRENT_BINARY_DIR}
	${libmtphttp_zlib} ../../../../../cmake/compat/zlib
	"${PSP2_SRC}/vsh/paf/include" "${PSP2_SRC}/vsh/paf")
set_source_files_properties(
	${libmtphttp_sdk}/sha224/sha224.S ${libmtphttp_sdk}/sha256/sha256.S
	${libmtphttp_sdk}/sha384/sha384.S ${libmtphttp_sdk}/sha512/sha512.S
	${libmtphttp_sdk}/../../../internal/usermode/src/libaes/aes.S ${libmtphttp_sdk}/md5/md5.S
	${libmtphttp_ssl}/libssl.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# this copy of libssl.c is an older one without the certificate getters (sceSslGetNotBefore,
# ...): a section per function leaves them out
set_source_files_properties(${libmtphttp_ssl}/libssl.c PROPERTIES COMPILE_OPTIONS -ffunction-sections)
# SceLibSsl's per-file inlining (see its CMakeLists.txt)
set_source_files_properties(${libmtphttp_ssl}/ssl/s3_both.c ${libmtphttp_ssl}/ssl/ssl_ciph.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=24)
set_source_files_properties(${libmtphttp_ssl}/ssl/ssl_algs.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(${libmtphttp_ssl}/CRYPTOCME/common/module/crypto/ll_rsamont.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=48)
# object.c keeps the library lock and the object helpers out of line
set_source_files_properties(object.c PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
# this copy's err.c has the error read in sslGetError and sslPeekError each
set_source_files_properties(${libmtphttp_ssl}/err/err.c PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=64)
# the SDK's hash, AES and MD5 libraries, built by Sony with GCC 4.8, a section per function
set_source_files_properties(
	${libmtphttp_sdk}/sha224/libsha224.c ${libmtphttp_sdk}/sha256/libsha256.c
	${libmtphttp_sdk}/sha384/libsha384.c ${libmtphttp_sdk}/sha512/libsha512.c
	${libmtphttp_sdk}/../../../internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ${libmtphttp_sdk}/../../../internal/usermode/src/libaes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(${libmtphttp_sdk}/md5/libmd5.c ${libmtphttp_sdk}/base64/base64.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48 COMPILE_OPTIONS -fno-stack-protector)
# zlib 1.2.5's inflate, for gzip bodies (req.c), as in SceLibHttp: pristine upstream, its
# memory copies through the SSL layer's sslCopyMemory (one function serves both here), and
# the NEON check values
set_source_files_properties(${libmtphttp_zlib}/inflate.c ${libmtphttp_zlib}/inffast.c
	${libmtphttp_zlib}/inftrees.c ${libmtphttp_http}/zlib/checksum.c
	PROPERTIES COMPILE_DEFINITIONS "NO_MEMCPY;zmemcpy=sslCopyMemory")
# this copy of libssl's x509.c looks extension OIDs up in place
target_compile_definitions(vs0_vsh_common_libmtphttp PRIVATE PSP2_STRIP_UNUSED SSL_EXTENSION_OID_INLINE)
target_link_options(vs0_vsh_common_libmtphttp PRIVATE -Wl,--gc-sections)
# psp2ld strips only what SNC compiled: the GCC objects keep the functions nothing calls
target_link_options(vs0_vsh_common_libmtphttp PRIVATE
	-Wl,--undefined=SceSslInternal_33737FDC -Wl,--undefined=SceSslInternal_422DFE70
	-Wl,--undefined=SceSslInternal_56FE376A -Wl,--undefined=SceSslInternal_C0B135F0
	-Wl,--undefined=sceSha224Digest -Wl,--undefined=sceSha256Digest
	-Wl,--undefined=sceSha384Digest -Wl,--undefined=sceSha512Digest
	# and Sony kept these separate where our SNC build inlines them into their callers
	-Wl,--undefined=sslDecodeX509CertificateProperties -Wl,--undefined=sslEncodeX509CertificateProperties
	-Wl,--undefined=sslEncodeX509BodyProperties -Wl,--undefined=sslDecodeX509ExtensionProperties
	-Wl,--undefined=sslDecodeAuthorityKeyIdentifier -Wl,--undefined=sslGetCertificateAuthorityKeyIdentifier
	-Wl,--undefined=sslGetCertificateKeyUsage -Wl,--undefined=sslUpdateVerifyChainEntryError
	-Wl,--undefined=sslValidateVerifyChainEntry -Wl,--undefined=_sceSslCertDebugLog)
set_property(SOURCE auth.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_sceHttpAuthDigestParam")
set_property(SOURCE https.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_sceHttpsSslResult")
set_property(SOURCE sock.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_sceHttpResolverGetError")
set_property(SOURCE redirect.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_sceHttpRedirectCacheLookup+_sceHttpRedirectCacheLookupRequest")
set_property(SOURCE req.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_sceHttpRequestAbortNonblock")
