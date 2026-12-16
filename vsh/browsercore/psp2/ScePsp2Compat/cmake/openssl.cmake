# OpenSSL 1.0.1l (libcrypto + libssl + ccgost, pure C) for ScePsp2Compat
set(COMPAT_OSSL_DIR "${PSP2_SRC}/contrib/openssl-1.0.1l")
set(COMPAT_OSSL_CFG "${CMAKE_CURRENT_LIST_DIR}/../config/openssl")

file(GLOB_RECURSE _OSSL_CRYPTO_ALL "${COMPAT_OSSL_DIR}/crypto/*.c")
list(SORT _OSSL_CRYPTO_ALL)

# Filter out standalone test/speed/benchmark/platform-specific .c files
set(COMPAT_OSSL_CRYPTO_SOURCES "")
foreach(_f ${_OSSL_CRYPTO_ALL})
	get_filename_component(_bn "${_f}" NAME)
	if(_bn MATCHES "^(LPdir_.*\\.c|armcap\\.c|ppccap\\.c|s390xcap\\.c|sparcv9cap\\.c|e_dsa\\.c|bio_pk7\\.c|pk7_enc\\.c|rand_unix\\.c|bf_cbc\\.c|aes_x86core\\.c|bf_opts\\.c|bfspeed\\.c|bnspeed\\.c|bn_exp2\\.c|exp\\.c|expspeed\\.c|cast_spd\\.c|castopts\\.c|cnf_save\\.c|des\\.c|des_opts\\.c|rpw\\.c|speed\\.c|p1024\\.c|p192\\.c|p512\\.c|dsagen\\.c|idea_spd\\.c|md2\\.c|md4\\.c|md5\\.c|rc2speed\\.c|tab\\.c|rc4\\.c|rc4speed\\.c|rc5speed\\.c|rmd160\\.c|sha\\.c|sha1\\.c|sha256t\\.c|sha512t\\.c|v3conf\\.c|v3prin\\.c|fips_ers\\.c|o_fips\\.c|ebcdic\\.c|mem_clr\\.c)$"
	   OR _bn MATCHES "test\\.c$"
	   OR _f MATCHES "/crypto/(bf|camellia|cast|idea|jpake|krb5|md2|md4|mdc2|rc2|rc5|ripemd|seed|srp|store|threads|whrlpool)/"
	   OR _f MATCHES "/crypto/dso/dso_(beos|dl|dlfcn|vms|win32)\\.c$"
	   OR _f MATCHES "/crypto/rand/rand_(nw|os2|vms|win)\\.c$"
	   OR _f MATCHES "/crypto/bio/bss_(log|rtcp)\\.c$"
	   OR _f MATCHES "/crypto/engine/eng_cryptodev\\.c$"
	   OR _f MATCHES "/crypto/ec/ecp_nistp(224|256|521)\\.c$"
	   OR _f MATCHES "/crypto/bn/rsaz_exp\\.c$"
	   OR _f MATCHES "/crypto/des/(ncbc_enc|read_pwd)\\.c$")
		continue()
	endif()
	list(APPEND COMPAT_OSSL_CRYPTO_SOURCES "${_f}")
endforeach()
# Include bn_exp2.c and mem_clr.c (needed by bn/evp)
list(APPEND COMPAT_OSSL_CRYPTO_SOURCES
	"${COMPAT_OSSL_DIR}/crypto/bn/bn_exp2.c"
	"${COMPAT_OSSL_DIR}/crypto/mem_clr.c"
	"${CMAKE_CURRENT_LIST_DIR}/../src/rand_psp2.c"
)

file(GLOB _OSSL_SSL_ALL "${COMPAT_OSSL_DIR}/ssl/*.c")
list(SORT _OSSL_SSL_ALL)
set(COMPAT_OSSL_SSL_SOURCES "")
foreach(_f ${_OSSL_SSL_ALL})
	get_filename_component(_bn "${_f}" NAME)
	if(_bn MATCHES "^(kssl\\.c|ssl_task\\.c|ssl_utst\\.c|d1_sctp\\.c)$" OR _bn MATCHES "test\\.c$")
		continue()
	endif()
	list(APPEND COMPAT_OSSL_SSL_SOURCES "${_f}")
endforeach()

file(GLOB _OSSL_GOST_ALL "${COMPAT_OSSL_DIR}/engines/ccgost/*.c")
list(SORT _OSSL_GOST_ALL)
set(COMPAT_OSSL_GOST_SOURCES "")
foreach(_f ${_OSSL_GOST_ALL})
	get_filename_component(_bn "${_f}" NAME)
	if(_bn STREQUAL "gostsum.c")
		continue()
	endif()
	list(APPEND COMPAT_OSSL_GOST_SOURCES "${_f}")
endforeach()

set(COMPAT_OSSL_SOURCES ${COMPAT_OSSL_CRYPTO_SOURCES} ${COMPAT_OSSL_SSL_SOURCES} ${COMPAT_OSSL_GOST_SOURCES})

set_source_files_properties(${COMPAT_OSSL_SOURCES} PROPERTIES
	COMPILE_OPTIONS "-O2;-Xssp=strong"
	COMPILE_DEFINITIONS "NDEBUG;OPENSSL_THREADS;OPENSSL_NO_ASM;OPENSSL_NO_ERR;L_ENDIAN;OPENSSL_IMPLEMENTS_strncasecmp;OPENSSL_SYS_VITA;ossl_ssize_t=int"
	INCLUDE_DIRECTORIES "${COMPAT_OSSL_CFG};${COMPAT_OSSL_DIR};${COMPAT_OSSL_DIR}/crypto;${COMPAT_OSSL_DIR}/crypto/asn1;${COMPAT_OSSL_DIR}/crypto/evp;${COMPAT_OSSL_DIR}/crypto/modes;${COMPAT_OSSL_DIR}/include;${PSP2_SRC}/contrib/zlib-1.2.6;${COMPAT_POSIX_INC};$ENV{PSP2_SDK}/target/include;$ENV{PSP2_SDK}/target/include_common"
)

foreach(_ossl_src ${COMPAT_OSSL_SOURCES})
	get_filename_component(_ossl_name "${_ossl_src}" NAME)
	set_property(SOURCE "${_ossl_src}" APPEND PROPERTY COMPILE_DEFINITIONS "__FILE__=\"${_ossl_name}\"")
endforeach()

set_property(SOURCE "${COMPAT_OSSL_DIR}/crypto/uid.c" APPEND PROPERTY COMPILE_DEFINITIONS "OPENSSL_SYS_VXWORKS")
set_property(SOURCE "${COMPAT_OSSL_DIR}/crypto/ui/ui_openssl.c" APPEND PROPERTY COMPILE_DEFINITIONS "MAC_OS_GUSI_SOURCE")
set_property(SOURCE
	"${COMPAT_OSSL_DIR}/crypto/bio/b_sock.c"
	"${COMPAT_OSSL_DIR}/crypto/bio/bss_dgram.c"
	APPEND PROPERTY COMPILE_DEFINITIONS "OPENSSL_USE_IPV6=0"
)
set_property(SOURCE "${COMPAT_OSSL_DIR}/crypto/bio/bss_sock.c" APPEND PROPERTY COMPILE_DEFINITIONS "close=closesocket")
set_property(SOURCE "${COMPAT_OSSL_DIR}/crypto/rand/rand_egd.c" APPEND PROPERTY COMPILE_DEFINITIONS "NO_SYS_UN_H;OPENSSL_UNISTD=<unistd.h>")
set_property(SOURCE ${COMPAT_OSSL_GOST_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS "OPENSSL_NO_DYNAMIC_ENGINE")
