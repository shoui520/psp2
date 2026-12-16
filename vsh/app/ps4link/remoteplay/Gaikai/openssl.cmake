set(GAIKAI_OPENSSL_DIR "${PSP2_SRC}/contrib/openssl-1.0.1l")
set(GAIKAI_OPENSSL_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/openssl_config")

set(GAIKAI_OPENSSL_SOURCES
	# SHA / MD5
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/sha1dgst.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/asm/sha1-armv4-large.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/sha256.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/asm/sha256-armv4.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/sha512.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/asm/sha512-armv4.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/md5/md5_dgst.c"
	# Modes
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/cbc128.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/ctr128.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/cfb128.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/ofb128.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/gcm128.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/ccm128.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/xts128.c"
	# Core utilities (cryptlib, ex_data, stack, lhash, buffer, mem, err, bio, rand, objects)
	"${GAIKAI_OPENSSL_DIR}/crypto/cryptlib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ex_data.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/o_init.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/stack/stack.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/lhash/lhash.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/buffer/buffer.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/buffer/buf_str.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/mem.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/armv4cpuid.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/mem_dbg.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/o_str.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/o_time.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/err/err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bio/bio_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bio/b_dump.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bio/b_print.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bio/bss_file.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bio/bss_mem.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bio/bss_null.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bio/bf_buff.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/err/err_prn.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/aes/asm/aes-armv4.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/aes/aes_misc.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/aes/aes_ecb.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/aes/aes_cbc.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/aes/aes_wrap.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/openssl_vita.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/objects/obj_dat.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/objects/obj_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/objects/obj_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/objects/obj_xref.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/objects/o_names.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rand/rand_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rand/md_rand.c"
	# HMAC / CMAC
	"${GAIKAI_OPENSSL_DIR}/crypto/hmac/hmac.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/hmac/hm_ameth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/hmac/hm_pmeth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cmac/cmac.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cmac/cm_ameth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cmac/cm_pmeth.c"
	# BigNum
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_add.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_asm.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_blind.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_const.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_ctx.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_div.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_exp.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_exp2.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_gcd.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_gf2m.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/asm/armv4-gf2m.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_kron.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_mod.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_mont.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_mul.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_prime.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_print.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_rand.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_recp.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_shift.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_sqr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_sqrt.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_word.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_x931p.c"
	# RSA
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_eay.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_gen.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_sign.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_saos.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_pk1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_ssl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_none.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_oaep.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_chk.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_null.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_pss.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_x931.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_asn1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_depr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_ameth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_prn.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_pmeth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/rsa/rsa_crpt.c"
	# DSA
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_gen.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_key.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_asn1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_vrf.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_sign.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_ossl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_depr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_ameth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_pmeth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dsa/dsa_prn.c"
	# DH
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_asn1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_gen.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_key.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_check.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_depr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_ameth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_pmeth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dh/dh_prn.c"
	# EC / ECDH / ECDSA
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ecp_smpl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ecp_mont.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_cvt.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_mult.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_curve.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_check.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_print.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_asn1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_key.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec2_smpl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec2_mult.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_ameth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_pmeth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/eck_prn.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ecp_oct.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec2_oct.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_oct.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdh/ech_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdh/ech_ossl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdh/ech_key.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdh/ech_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdsa/ecs_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdsa/ecs_asn1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdsa/ecs_ossl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdsa/ecs_sign.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdsa/ecs_vrf.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/ecdsa/ecs_err.c"
	# ASN.1
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_bitstr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_bool.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_bytes.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_d2i_fp.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_digest.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_dup.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_enum.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_gentm.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_i2d_fp.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_int.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_mbstr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_object.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_octet.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_print.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_set.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_sign.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_strex.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_strnid.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_time.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_type.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_utctm.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_utf8.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/a_verify.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/ameth_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/asn1_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/asn1_gen.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/asn1_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/asn1_par.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/asn_mime.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/asn_moid.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/asn_pack.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/bio_asn1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/bio_ndef.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/d2i_pr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/d2i_pu.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/evp_asn1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/f_enum.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/f_int.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/i2d_pr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/i2d_pu.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/n_pkey.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/nsseq.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/p5_pbe.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/p5_pbev2.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/p8_pkey.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/t_bitst.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/t_crl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/t_pkey.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/t_req.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/t_spki.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/t_x509.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/t_x509a.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/tasn_dec.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/tasn_enc.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/tasn_fre.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/tasn_new.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/tasn_prn.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/tasn_typ.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/tasn_utl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_algor.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_attrib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_bignum.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_crl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_exten.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_info.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_long.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_name.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_nx509.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_pkey.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_pubkey.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_req.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_sig.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_spki.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_val.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_x509.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/asn1/x_x509a.c"
	# EVP (core)
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/bio_b64.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/bio_enc.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/bio_md.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/bio_ok.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/digest.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/e_aes.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/e_null.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/encode.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/evp_acnf.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/evp_cnf.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/evp_enc.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/evp_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/evp_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/evp_pbe.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/evp_pkey.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/m_md5.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/m_sha1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/m_sigver.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/names.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/p5_crpt.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/p5_crpt2.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/p_dec.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/p_enc.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/p_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/p_open.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/p_seal.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/p_sign.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/p_verify.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/pmeth_fn.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/pmeth_gn.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/evp/pmeth_lib.c"
	# PEM / CONF / DSO
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_all.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_info.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_oth.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_pk8.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_pkey.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_seal.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_sign.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_x509.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pem/pem_xaux.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/conf/conf_api.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/conf/conf_def.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/conf/conf_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/conf/conf_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/conf/conf_mall.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/conf/conf_mod.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/conf/conf_sap.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dso/dso_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dso/dso_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dso/dso_null.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/dso/dso_openssl.c"
	# X509 / X509v3
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/by_dir.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/by_file.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_att.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_cmp.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_d2.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_def.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_ext.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_lu.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_obj.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_r2x.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_req.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_set.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_trs.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_txt.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_v3.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_vfy.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_vpm.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509cset.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509name.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509rset.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509spki.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509type.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x_all.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/pcy_cache.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/pcy_data.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/pcy_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/pcy_map.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/pcy_node.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/pcy_tree.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_addr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_akey.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_akeya.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_alt.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_asid.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_bcons.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_bitst.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_conf.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_cpols.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_crld.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_enum.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_extku.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_genn.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_ia5.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_info.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_int.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_ncons.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_pci.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_pcia.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_pcons.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_pku.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_pmaps.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_prn.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_purp.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_skey.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_sxnet.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_utl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3err.c"
	# PKCS7 / PKCS12 / CMS
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs7/bio_pk7.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs7/pk7_asn1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs7/pk7_attr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs7/pk7_dgst.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs7/pk7_doit.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs7/pk7_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs7/pk7_mime.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs7/pk7_smime.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs7/pkcs7err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_add.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_asn.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_attr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_crpt.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_crt.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_decr.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_init.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_key.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_kiss.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_mutl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_npas.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_p8d.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_p8e.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/p12_utl.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/pkcs12/pk12err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_asn1.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_att.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_cd.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_dd.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_enc.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_env.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_err.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_ess.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_io.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_lib.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_pwri.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_sd.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/cms/cms_smime.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/asm/ghash-armv4.S"
)

set_source_files_properties(${GAIKAI_OPENSSL_SOURCES} PROPERTIES
	COMPILE_OPTIONS "-O3"
	COMPILE_DEFINITIONS "NDEBUG;OPENSSL_THREADS;OPENSSL_NO_ASM;L_ENDIAN;NO_SYS_TYPES_H;OPENSSL_IMPLEMENTS_strncasecmp;ossl_ssize_t=int;gmtime_r=gmtime_s;malloc=gk_malloc;free=gk_free;calloc=gk_calloc;realloc=gk_realloc"
	INCLUDE_DIRECTORIES "${GAIKAI_OPENSSL_CONFIG_DIR};${GAIKAI_OPENSSL_DIR};${GAIKAI_OPENSSL_DIR}/crypto;${GAIKAI_OPENSSL_DIR}/crypto/asn1;${GAIKAI_OPENSSL_DIR}/crypto/evp;${GAIKAI_OPENSSL_DIR}/crypto/modes;${GAIKAI_OPENSSL_DIR}/include;$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/sha1dgst.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/sha256.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/sha512.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/bn_gf2m.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/gcm128.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/ccm128.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/xts128.c"
	PROPERTIES
	COMPILE_DEFINITIONS "NDEBUG;OPENSSL_THREADS;SHA1_ASM;SHA256_ASM;SHA512_ASM;OPENSSL_BN_ASM_GF2m;GHASH_ASM;L_ENDIAN;NO_SYS_TYPES_H;OPENSSL_IMPLEMENTS_strncasecmp;ossl_ssize_t=int;gmtime_r=gmtime_s;malloc=gk_malloc;free=gk_free;calloc=gk_calloc;realloc=gk_realloc"
)
set_source_files_properties(
	"${GAIKAI_OPENSSL_DIR}/crypto/armv4cpuid.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/aes/asm/aes-armv4.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/bn/asm/armv4-gf2m.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/asm/ghash-armv4.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/asm/sha1-armv4-large.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/asm/sha256-armv4.S"
	"${GAIKAI_OPENSSL_DIR}/crypto/sha/asm/sha512-armv4.S"
	PROPERTIES
	INCLUDE_DIRECTORIES "${GAIKAI_OPENSSL_DIR}/crypto"
)
set_source_files_properties(
	"${GAIKAI_OPENSSL_DIR}/crypto/modes/asm/ghash-armv4.S"
	PROPERTIES
	COMPILE_DEFINITIONS "__ARM_ARCH__=4"
	INCLUDE_DIRECTORIES "${GAIKAI_OPENSSL_DIR}/crypto"
)
set_source_files_properties(
	"${GAIKAI_OPENSSL_DIR}/crypto/ec/ec_cvt.c"
	PROPERTIES
	COMPILE_DEFINITIONS "NDEBUG;OPENSSL_THREADS;OPENSSL_NO_ASM;OPENSSL_BN_ASM_MONT;L_ENDIAN;NO_SYS_TYPES_H;OPENSSL_IMPLEMENTS_strncasecmp;ossl_ssize_t=int;gmtime_r=gmtime_s;malloc=gk_malloc;free=gk_free;calloc=gk_calloc;realloc=gk_realloc"
)
set_source_files_properties(
	"${GAIKAI_OPENSSL_DIR}/crypto/x509v3/v3_lib.c"
	PROPERTIES
	COMPILE_DEFINITIONS "NDEBUG;OPENSSL_THREADS;OPENSSL_NO_ASM;OPENSSL_NO_OCSP;L_ENDIAN;NO_SYS_TYPES_H;OPENSSL_IMPLEMENTS_strncasecmp;ossl_ssize_t=int;gmtime_r=gmtime_s;malloc=gk_malloc;free=gk_free;calloc=gk_calloc;realloc=gk_realloc"
)
set_source_files_properties(
	"${GAIKAI_OPENSSL_DIR}/crypto/conf/conf_api.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/conf/conf_mod.c"
	"${GAIKAI_OPENSSL_DIR}/crypto/x509/x509_vfy.c"
	PROPERTIES
	COMPILE_OPTIONS "-O3;-include;${GAIKAI_OPENSSL_CONFIG_DIR}/openssl_no_getenv.h"
)
foreach(_ossl_src ${GAIKAI_OPENSSL_SOURCES})
	if(_ossl_src MATCHES "\\.c$")
		get_filename_component(_ossl_name "${_ossl_src}" NAME)
		set_property(SOURCE "${_ossl_src}" APPEND PROPERTY COMPILE_DEFINITIONS "__FILE__=\"${_ossl_name}\"")
	endif()
endforeach()

# Keep OpenSSL 1.0.1l crypto entry points until their Gaikai callers are linked.
set(GAIKAI_OPENSSL_KEEP_RSP "${CMAKE_CURRENT_BINARY_DIR}/openssl_keep.rsp")
file(WRITE "${GAIKAI_OPENSSL_KEEP_RSP}" "-u BIO_clear_flags
-u BIO_copy_next_retry
-u BIO_ctrl
-u BIO_get_ex_new_index
-u BIO_new
-u BIO_new_mem_buf
-u BIO_next
-u BIO_number_read
-u BIO_set
-u BIO_set_flags
-u BIO_test_flags
-u BIO_vsnprintf
-u BN_CTX_end
-u BN_CTX_new
-u BN_MONT_CTX_copy
-u BN_MONT_CTX_free
-u BN_MONT_CTX_init
-u BN_MONT_CTX_new
-u BN_RECP_CTX_free
-u BN_RECP_CTX_init
-u BN_RECP_CTX_new
-u BN_RECP_CTX_set
-u BN_clear
-u BN_clear_bit
-u BN_clear_free
-u BN_div_word
-u BN_dup
-u BN_free
-u BN_from_montgomery
-u BN_get_params
-u BN_get_word
-u BN_init
-u BN_is_bit_set
-u BN_mod_add_quick
-u BN_mod_lshift1_quick
-u BN_mod_sqr
-u BN_mod_sub_quick
-u BN_mod_word
-u BN_new
-u BN_nnmod
-u BN_num_bits_word
-u BN_print
-u BN_reciprocal
-u BN_rshift1
-u BN_set_negative
-u BN_set_params
-u BN_swap
-u BN_uadd
-u BUF_MEM_free
-u BUF_MEM_new
-u CRYPTO_THREADID_cpy
-u CRYPTO_THREADID_current
-u CRYPTO_THREADID_set_callback
-u CRYPTO_THREADID_set_numeric
-u CRYPTO_THREADID_set_pointer
-u CRYPTO_get_ex_data
-u CRYPTO_get_lock_name
-u CRYPTO_get_locked_mem_ex_functions
-u CRYPTO_get_locked_mem_functions
-u CRYPTO_get_mem_debug_functions
-u CRYPTO_get_mem_debug_options
-u CRYPTO_get_mem_ex_functions
-u CRYPTO_get_mem_functions
-u CRYPTO_memcmp
-u CRYPTO_num_locks
-u CRYPTO_set_locked_mem_ex_functions
-u CRYPTO_set_locked_mem_functions
-u CRYPTO_set_locking_callback
-u CRYPTO_set_mem_debug_functions
-u CRYPTO_set_mem_debug_options
-u CRYPTO_set_mem_ex_functions
-u CRYPTO_set_mem_functions
-u ERR_error_string
-u ERR_get_error
-u ERR_get_error_line
-u ERR_get_error_line_data
-u ERR_load_strings
-u ERR_peek_error
-u ERR_peek_error_line
-u ERR_peek_error_line_data
-u ERR_peek_last_error
-u ERR_peek_last_error_line
-u ERR_peek_last_error_line_data
-u ERR_put_error
-u ERR_set_error_data
-u ERR_set_mark
-u ERR_unload_strings
-u OBJ_add_sigid
-u OBJ_find_sigid_by_algs
-u OBJ_sigid_free
-u OPENSSL_showfatal
-u SHA1_Init
-u SHA384_Init
-u SHA512_Init
-u bn_add_words
-u bn_expand2
-u bn_mul_add_words
-u bn_mul_comba4
-u bn_mul_comba8
-u bn_mul_words
-u bn_sqr_comba8
-u bn_sqr_normal
-u bn_sqr_words
-u bn_sub_words
-u lh_num_items
-u lh_strhash
-u md5_block_data_order
-u sk_delete
-u sk_free
-u sk_is_sorted
-u sk_num
-u sk_pop
-u sk_set
-u sk_set_cmp_func
-u sk_shift
-u sk_sort
-u sk_value
-u sk_zero
-u CRYPTO_destroy_dynlockid
-u ERR_reason_error_string
-u sk_insert
-u ASN1_BIT_STRING_check
-u ASN1_BIT_STRING_get_bit
-u ASN1_BIT_STRING_set_bit
-u ASN1_ENUMERATED_get
-u ASN1_GENERALIZEDTIME_check
-u ASN1_GENERALIZEDTIME_print
-u ASN1_INTEGER_cmp
-u ASN1_INTEGER_get
-u ASN1_INTEGER_set
-u ASN1_INTEGER_to_BN
-u ASN1_OBJECT_free
-u ASN1_OBJECT_new
-u ASN1_PCTX_new
-u ASN1_PRINTABLE_type
-u ASN1_STRING_TABLE_cleanup
-u ASN1_STRING_TABLE_get
-u ASN1_STRING_free
-u ASN1_STRING_new
-u ASN1_STRING_print
-u ASN1_STRING_set
-u ASN1_STRING_set0
-u ASN1_STRING_to_UTF8
-u ASN1_STRING_type_new
-u ASN1_TIME_check
-u ASN1_TIME_print
-u ASN1_TIME_set
-u ASN1_TIME_to_generalizedtime
-u ASN1_TYPE_set
-u ASN1_TYPE_set_int_octetstring
-u ASN1_TYPE_set_octetstring
-u ASN1_UTCTIME_check
-u ASN1_UTCTIME_print
-u ASN1_bn_print
-u ASN1_d2i_bio
-u ASN1_d2i_fp
-u ASN1_generate_nconf
-u ASN1_get_object
-u ASN1_i2d_fp
-u ASN1_item_ex_i2d
-u ASN1_item_free
-u ASN1_item_i2d
-u ASN1_item_i2d_bio
-u ASN1_item_ndef_i2d
-u ASN1_item_pack
-u ASN1_item_print
-u ASN1_item_sign_ctx
-u ASN1_item_verify
-u ASN1_mbstring_copy
-u ASN1_object_size
-u ASN1_primitive_free
-u ASN1_primitive_new
-u ASN1_put_object
-u ASN1_tag2bit
-u ASN1_tag2str
-u ASN1_template_i2d
-u ASN1_template_new
-u ASN1_unpack_string
-u BIO_asn1_get_prefix
-u BIO_asn1_get_suffix
-u BIO_asn1_set_prefix
-u BIO_asn1_set_suffix
-u BIO_ctrl_pending
-u BIO_ctrl_wpending
-u BIO_dup_chain
-u BIO_find_type
-u BIO_free
-u BIO_free_all
-u BIO_get_retry_BIO
-u BIO_gets
-u BIO_indent
-u BIO_int_ctrl
-u BIO_new_file
-u BIO_new_fp
-u BIO_pop
-u BIO_push
-u BIO_puts
-u BIO_read
-u BIO_set_cipher
-u BIO_vfree
-u BN_BLINDING_convert_ex
-u BN_BLINDING_create_param
-u BN_BLINDING_free
-u BN_BLINDING_invert
-u BN_BLINDING_invert_ex
-u BN_BLINDING_new
-u BN_BLINDING_update
-u BN_CTX_free
-u BN_CTX_init
-u BN_GENCB_call
-u BN_GF2m_add
-u BN_GF2m_arr2poly
-u BN_GF2m_mod_arr
-u BN_GF2m_mod_div
-u BN_GF2m_mod_div_arr
-u BN_GF2m_mod_exp
-u BN_GF2m_mod_exp_arr
-u BN_GF2m_mod_inv
-u BN_GF2m_mod_inv_arr
-u BN_GF2m_mod_solve_quad_arr
-u BN_GF2m_mod_sqr_arr
-u BN_GF2m_mod_sqrt_arr
-u BN_GF2m_poly2arr
-u BN_MONT_CTX_set_locked
-u BN_add_word
-u BN_asc2bn
-u BN_bin2bn
-u BN_bn2bin
-u BN_bn2dec
-u BN_bn2hex
-u BN_bntest_rand
-u BN_dec2bn
-u BN_div_recp
-u BN_exp
-u BN_gcd
-u BN_generate_prime_ex
-u BN_hex2bn
-u BN_is_prime_fasttest_ex
-u BN_mask_bits
-u BN_mod_exp
-u BN_mod_exp_mont_consttime
-u BN_mod_exp_mont_word
-u BN_mod_exp_recp
-u BN_mod_lshift
-u BN_mod_lshift1
-u BN_mod_lshift_quick
-u BN_mod_mul
-u BN_mod_mul_reciprocal
-u BN_print_fp
-u BN_pseudo_rand
-u BN_rand
-u BN_sub_word
-u BN_to_ASN1_ENUMERATED
-u BN_to_ASN1_INTEGER
-u BUF_MEM_grow
-u BUF_reverse
-u BUF_strndup
-u CMAC_CTX_cleanup
-u CMAC_CTX_copy
-u CMAC_CTX_free
-u CMAC_CTX_new
-u CMAC_Init
-u CMAC_Update
-u CMS_EnvelopedData_create
-u CMS_RecipientInfo_decrypt
-u CMS_RecipientInfo_kekri_get0_id
-u CMS_RecipientInfo_kekri_id_cmp
-u CMS_RecipientInfo_ktri_cert_cmp
-u CMS_RecipientInfo_ktri_get0_algs
-u CMS_RecipientInfo_ktri_get0_signer_id
-u CMS_RecipientInfo_set0_key
-u CMS_RecipientInfo_set0_pkey
-u CMS_SignedData_init
-u CMS_SignerInfo_cert_cmp
-u CMS_SignerInfo_get0_algs
-u CMS_SignerInfo_get0_signer_id
-u CMS_SignerInfo_set1_signer_cert
-u CMS_SignerInfo_verify_content
-u CMS_add0_CertificateChoices
-u CMS_add0_RevocationInfoChoice
-u CMS_add0_cert
-u CMS_add0_crl
-u CMS_add0_recipient_key
-u CMS_add0_recipient_password
-u CMS_add1_cert
-u CMS_add1_crl
-u CMS_add1_recipient_cert
-u CMS_add_simple_smimecap
-u CMS_add_standard_smimecap
-u CMS_dataInit
-u CMS_get0_RecipientInfos
-u CMS_get0_SignerInfos
-u CMS_get0_content
-u CMS_get0_signers
-u CMS_get1_certs
-u CMS_get1_crls
-u CMS_is_detached
-u CMS_set1_eContentType
-u CMS_set1_signers_certs
-u CMS_set_detached
-u CMS_signed_add1_attr
-u CMS_stream
-u CMS_unsigned_add1_attr
-u CONF_get_section
-u CONF_load
-u CONF_module_add
-u CONF_modules_finish
-u CONF_modules_free
-u CONF_modules_unload
-u CONF_set_nconf
-u CRYPTO_cfb128_1_encrypt
-u CRYPTO_cfb128_encrypt
-u CRYPTO_ctr128_encrypt
-u CRYPTO_ctr128_encrypt_ctr32
-u CRYPTO_free_locked
-u CRYPTO_gcm128_aad
-u CRYPTO_gcm128_decrypt
-u CRYPTO_gcm128_decrypt_ctr32
-u CRYPTO_gcm128_encrypt
-u CRYPTO_gcm128_encrypt_ctr32
-u CRYPTO_gcm128_finish
-u CRYPTO_gcm128_new
-u CRYPTO_gcm128_setiv
-u CRYPTO_is_mem_check_on
-u CRYPTO_mem_leaks
-u CRYPTO_mem_leaks_cb
-u CRYPTO_ofb128_encrypt
-u CRYPTO_remove_all_info
-u DH_check
-u DH_free
-u DH_generate_parameters_ex
-u DH_get_ex_new_index
-u DH_new
-u DH_new_method
-u DH_set_method
-u DH_up_ref
-u DHparams_print
-u DIST_POINT_set_dpname
-u DSA_SIG_free
-u DSA_SIG_new
-u DSA_free
-u DSA_generate_parameters_ex
-u DSA_get_ex_new_index
-u DSA_new
-u DSA_new_method
-u DSA_set_method
-u DSA_up_ref
-u DSO_bind_func
-u DSO_bind_var
-u DSO_convert_filename
-u DSO_ctrl
-u DSO_free
-u DSO_get_filename
-u DSO_get_loaded_filename
-u DSO_merge
-u DSO_pathbyaddr
-u DSO_set_filename
-u DSO_set_name_converter
-u DSO_up_ref
-u ECDH_compute_key
-u ECDH_get_ex_data
-u ECDH_get_ex_new_index
-u ECDH_set_ex_data
-u ECDH_set_method
-u ECDSA_do_sign
-u ECDSA_do_sign_ex
-u ECDSA_do_verify
-u ECDSA_get_ex_data
-u ECDSA_get_ex_new_index
-u ECDSA_set_ex_data
-u ECDSA_set_method
-u ECDSA_sign_setup
-u ECPKParameters_print_fp
-u ECParameters_print_fp
-u EC_EX_DATA_clear_free_all_data
-u EC_EX_DATA_clear_free_data
-u EC_EX_DATA_free_all_data
-u EC_EX_DATA_free_data
-u EC_EX_DATA_get_data
-u EC_GROUP_check_discriminant
-u EC_GROUP_clear_free
-u EC_GROUP_cmp
-u EC_GROUP_copy
-u EC_GROUP_dup
-u EC_GROUP_free
-u EC_GROUP_get_basis_type
-u EC_GROUP_get_cofactor
-u EC_GROUP_get_curve_GF2m
-u EC_GROUP_get_curve_GFp
-u EC_GROUP_get_degree
-u EC_GROUP_get_order
-u EC_GROUP_get_pentanomial_basis
-u EC_GROUP_get_trinomial_basis
-u EC_GROUP_new
-u EC_GROUP_new_by_curve_name
-u EC_GROUP_new_curve_GFp
-u EC_GROUP_precompute_mult
-u EC_GROUP_set_curve_GF2m
-u EC_GROUP_set_curve_GFp
-u EC_GROUP_set_generator
-u EC_GROUP_set_seed
-u EC_KEY_check_key
-u EC_KEY_copy
-u EC_KEY_dup
-u EC_KEY_free
-u EC_KEY_generate_key
-u EC_KEY_get_key_method_data
-u EC_KEY_insert_key_method_data
-u EC_KEY_new
-u EC_KEY_new_by_curve_name
-u EC_KEY_print_fp
-u EC_KEY_set_group
-u EC_KEY_set_private_key
-u EC_KEY_set_public_key
-u EC_KEY_set_public_key_affine_coordinates
-u EC_KEY_up_ref
-u EC_POINT_add
-u EC_POINT_bn2point
-u EC_POINT_clear_free
-u EC_POINT_cmp
-u EC_POINT_copy
-u EC_POINT_dbl
-u EC_POINT_dup
-u EC_POINT_free
-u EC_POINT_get_Jprojective_coordinates_GFp
-u EC_POINT_get_affine_coordinates_GF2m
-u EC_POINT_get_affine_coordinates_GFp
-u EC_POINT_invert
-u EC_POINT_is_at_infinity
-u EC_POINT_is_on_curve
-u EC_POINT_make_affine
-u EC_POINT_mul
-u EC_POINT_new
-u EC_POINT_point2bn
-u EC_POINT_point2hex
-u EC_POINT_point2oct
-u EC_POINT_set_Jprojective_coordinates_GFp
-u EC_POINT_set_affine_coordinates_GF2m
-u EC_POINT_set_affine_coordinates_GFp
-u EC_POINT_set_compressed_coordinates_GF2m
-u EC_POINT_set_compressed_coordinates_GFp
-u EC_POINT_set_to_infinity
-u EC_POINTs_make_affine
-u EC_POINTs_mul
-u ERR_add_error_data
-u ERR_clear_error
-u ERR_free_strings
-u ERR_func_error_string
-u ERR_get_err_state_table
-u ERR_get_implementation
-u ERR_get_next_error_library
-u ERR_get_string_table
-u ERR_pop_to_mark
-u ERR_release_err_state_table
-u ERR_remove_state
-u ERR_set_implementation
-u EVP_CIPHER_CTX_cleanup
-u EVP_CIPHER_CTX_ctrl
-u EVP_CIPHER_CTX_free
-u EVP_CIPHER_CTX_rand_key
-u EVP_CIPHER_CTX_set_key_length
-u EVP_CIPHER_CTX_set_padding
-u EVP_CIPHER_get_asn1_iv
-u EVP_CIPHER_param_to_asn1
-u EVP_CIPHER_set_asn1_iv
-u EVP_CIPHER_type
-u EVP_CipherInit
-u EVP_DecodeBlock
-u EVP_DecodeUpdate
-u EVP_DecryptFinal_ex
-u EVP_DecryptUpdate
-u EVP_DigestInit
-u EVP_DigestInit_ex
-u EVP_DigestSignFinal
-u EVP_EncodeBlock
-u EVP_EncodeFinal
-u EVP_EncryptFinal
-u EVP_EncryptFinal_ex
-u EVP_EncryptInit
-u EVP_EncryptUpdate
-u EVP_MD_CTX_cleanup
-u EVP_MD_CTX_copy
-u EVP_MD_CTX_copy_ex
-u EVP_MD_size
-u EVP_PBE_CipherInit
-u EVP_PBE_alg_add
-u EVP_PBE_alg_add_type
-u EVP_PKEY2PKCS8
-u EVP_PKEY2PKCS8_broken
-u EVP_PKEY_CTX_ctrl
-u EVP_PKEY_CTX_dup
-u EVP_PKEY_CTX_free
-u EVP_PKEY_CTX_get_keygen_info
-u EVP_PKEY_add1_attr
-u EVP_PKEY_asn1_add_alias
-u EVP_PKEY_asn1_copy
-u EVP_PKEY_asn1_find
-u EVP_PKEY_asn1_find_str
-u EVP_PKEY_asn1_free
-u EVP_PKEY_asn1_get0
-u EVP_PKEY_asn1_get0_info
-u EVP_PKEY_asn1_get_count
-u EVP_PKEY_asn1_set_param
-u EVP_PKEY_asn1_set_public
-u EVP_PKEY_assign
-u EVP_PKEY_bits
-u EVP_PKEY_cmp
-u EVP_PKEY_cmp_parameters
-u EVP_PKEY_copy_parameters
-u EVP_PKEY_decrypt
-u EVP_PKEY_decrypt_init
-u EVP_PKEY_derive
-u EVP_PKEY_derive_init
-u EVP_PKEY_derive_set_peer
-u EVP_PKEY_encrypt
-u EVP_PKEY_encrypt_init
-u EVP_PKEY_free
-u EVP_PKEY_get1_DH
-u EVP_PKEY_get1_DSA
-u EVP_PKEY_get1_EC_KEY
-u EVP_PKEY_get1_RSA
-u EVP_PKEY_keygen
-u EVP_PKEY_keygen_init
-u EVP_PKEY_meth_copy
-u EVP_PKEY_meth_new
-u EVP_PKEY_new
-u EVP_PKEY_new_mac_key
-u EVP_PKEY_paramgen
-u EVP_PKEY_paramgen_init
-u EVP_PKEY_print_params
-u EVP_PKEY_print_private
-u EVP_PKEY_print_public
-u EVP_PKEY_save_parameters
-u EVP_PKEY_set1_DH
-u EVP_PKEY_set1_DSA
-u EVP_PKEY_sign
-u EVP_PKEY_sign_init
-u EVP_PKEY_size
-u EVP_PKEY_verify
-u EVP_PKEY_verify_init
-u EVP_PKEY_verify_recover
-u EVP_PKEY_verify_recover_init
-u EVP_add_cipher
-u EVP_add_digest
-u EVP_cleanup
-u GENERAL_NAME_cmp
-u GENERAL_NAME_dup
-u GENERAL_NAME_get0_value
-u GENERAL_NAME_print
-u GENERAL_NAME_set0_othername
-u GENERAL_NAME_set0_value
-u HMAC_CTX_cleanup
-u HMAC_CTX_copy
-u HMAC_CTX_init
-u HMAC_CTX_set_flags
-u HMAC_Final
-u HMAC_Init
-u NCONF_dump_bio
-u NCONF_dump_fp
-u NCONF_get_number_e
-u NCONF_get_section
-u NCONF_get_string
-u NCONF_load
-u NCONF_load_bio
-u NCONF_load_fp
-u NCONF_new
-u OBJ_NAME_add
-u OBJ_NAME_cleanup
-u OBJ_NAME_init
-u OBJ_NAME_new_index
-u OBJ_cleanup
-u OBJ_create
-u OBJ_create_objects
-u OBJ_nid2ln
-u OBJ_obj2nid
-u OBJ_txt2nid
-u OPENSSL_uni2asc
-u OTHERNAME_cmp
-u PEM_ASN1_read
-u PEM_ASN1_write
-u PEM_bytes_read_bio
-u PEM_dek_info
-u PEM_proc_type
-u PEM_write_bio_ASN1_stream
-u PKCS12_MAKE_KEYBAG
-u PKCS12_MAKE_SHKEYBAG
-u PKCS12_certbag2x509
-u PKCS12_item_pack_safebag
-u PKCS12_key_gen_asc
-u PKCS12_pack_authsafes
-u PKCS12_pack_p7data
-u PKCS12_pack_p7encdata
-u PKCS12_unpack_p7data
-u PKCS12_unpack_p7encdata
-u PKCS12_x5092certbag
-u PKCS12_x509crl2certbag
-u PKCS5_PBKDF2_HMAC_SHA1
-u PKCS5_v2_PBE_keyivgen
-u PKCS7_RECIP_INFO_set
-u PKCS7_SIGNER_INFO_get0_algs
-u PKCS7_SIGNER_INFO_set
-u PKCS7_add0_attrib_signing_time
-u PKCS7_add_attrib_content_type
-u PKCS7_add_attrib_smimecap
-u PKCS7_add_certificate
-u PKCS7_add_crl
-u PKCS7_add_recipient
-u PKCS7_add_recipient_info
-u PKCS7_add_signed_attribute
-u PKCS7_add_signer
-u PKCS7_cert_from_signer_info
-u PKCS7_content_new
-u PKCS7_ctrl
-u PKCS7_dataDecode
-u PKCS7_dataVerify
-u PKCS7_digest_from_attributes
-u PKCS7_get_attribute
-u PKCS7_get_issuer_and_serial
-u PKCS7_get_signed_attribute
-u PKCS7_get_signer_info
-u PKCS7_get_smimecap
-u PKCS7_set0_type_other
-u PKCS7_set_attributes
-u PKCS7_set_cipher
-u PKCS7_set_content
-u PKCS7_set_digest
-u PKCS7_set_signed_attributes
-u PKCS7_set_type
-u PKCS7_simple_smimecap
-u PKCS8_pkey_get0
-u PKCS8_pkey_set0
-u PKCS8_set_broken
-u RSA_X931_hash_id
-u RSA_blinding_off
-u RSA_free
-u RSA_generate_key_ex
-u RSA_get_ex_new_index
-u RSA_new
-u RSA_new_method
-u RSA_padding_add_PKCS1_OAEP
-u RSA_padding_check_PKCS1_OAEP
-u RSA_padding_check_X931
-u RSA_set_method
-u RSA_size
-u RSA_up_ref
-u RSA_verify_ASN1_OCTET_STRING
-u RSA_verify_PKCS1_PSS
-u SHA224
-u SHA224_Update
-u SHA256
-u SMIME_write_ASN1
-u SMIME_write_CMS
-u SXNET_add_id_INTEGER
-u SXNET_add_id_asc
-u SXNET_add_id_ulong
-u SXNET_get_id_INTEGER
-u SXNET_get_id_asc
-u SXNET_get_id_ulong
-u UTF8_getc
-u X509V3_EXT_CRL_add_conf
-u X509V3_EXT_CRL_add_nconf
-u X509V3_EXT_REQ_add_conf
-u X509V3_EXT_add
-u X509V3_EXT_add_conf
-u X509V3_EXT_add_list
-u X509V3_EXT_add_nconf
-u X509V3_EXT_add_nconf_sk
-u X509V3_EXT_print_fp
-u X509V3_EXT_val_prn
-u X509V3_NAME_from_section
-u X509V3_add1_i2d
-u X509V3_conf_free
-u X509V3_extensions_print
-u X509V3_get_section
-u X509V3_get_string
-u X509V3_get_value_bool
-u X509V3_get_value_int
-u X509_ALGOR_get0
-u X509_ALGOR_set0
-u X509_ALGOR_set_md
-u X509_ATTRIBUTE_count
-u X509_ATTRIBUTE_create_by_NID
-u X509_ATTRIBUTE_create_by_OBJ
-u X509_ATTRIBUTE_create_by_txt
-u X509_ATTRIBUTE_get0_data
-u X509_ATTRIBUTE_get0_type
-u X509_ATTRIBUTE_set1_data
-u X509_CRL_METHOD_new
-u X509_CRL_add0_revoked
-u X509_CRL_add1_ext_i2d
-u X509_CRL_add_ext
-u X509_CRL_cmp
-u X509_CRL_get0_by_cert
-u X509_CRL_get0_by_serial
-u X509_CRL_set_default_method
-u X509_CRL_sign
-u X509_CRL_sign_ctx
-u X509_EXTENSION_create_by_NID
-u X509_EXTENSION_create_by_OBJ
-u X509_EXTENSION_get_critical
-u X509_EXTENSION_set_critical
-u X509_EXTENSION_set_data
-u X509_LOOKUP_by_alias
-u X509_LOOKUP_by_fingerprint
-u X509_LOOKUP_by_issuer_serial
-u X509_LOOKUP_by_subject
-u X509_LOOKUP_ctrl
-u X509_LOOKUP_free
-u X509_LOOKUP_init
-u X509_LOOKUP_new
-u X509_LOOKUP_shutdown
-u X509_NAME_ENTRY_create_by_NID
-u X509_NAME_ENTRY_create_by_txt
-u X509_NAME_ENTRY_set_data
-u X509_NAME_ENTRY_set_object
-u X509_NAME_add_entry
-u X509_NAME_add_entry_by_NID
-u X509_NAME_add_entry_by_OBJ
-u X509_NAME_add_entry_by_txt
-u X509_NAME_delete_entry
-u X509_NAME_get_entry
-u X509_NAME_get_index_by_NID
-u X509_NAME_get_index_by_OBJ
-u X509_NAME_print_ex
-u X509_NAME_print_ex_fp
-u X509_NAME_set
-u X509_OBJECT_free_contents
-u X509_OBJECT_retrieve_by_subject
-u X509_OBJECT_retrieve_match
-u X509_OBJECT_up_ref_count
-u X509_POLICY_NODE_print
-u X509_PUBKEY_get
-u X509_PUBKEY_get0_param
-u X509_PUBKEY_set
-u X509_PUBKEY_set0_param
-u X509_PURPOSE_add
-u X509_PURPOSE_cleanup
-u X509_PURPOSE_get0
-u X509_PURPOSE_get_by_id
-u X509_PURPOSE_get_count
-u X509_PURPOSE_set
-u X509_REQ_add1_attr
-u X509_REQ_add_extensions
-u X509_REQ_add_extensions_nid
-u X509_REQ_check_private_key
-u X509_REQ_extension_nid
-u X509_REQ_get1_email
-u X509_REQ_get_pubkey
-u X509_REQ_set_subject_name
-u X509_REQ_sign_ctx
-u X509_REVOKED_add_ext
-u X509_STORE_CTX_cleanup
-u X509_STORE_CTX_free
-u X509_STORE_CTX_get1_chain
-u X509_STORE_CTX_get_ex_new_index
-u X509_STORE_CTX_init
-u X509_STORE_CTX_purpose_inherit
-u X509_STORE_CTX_set_default
-u X509_STORE_CTX_set_purpose
-u X509_STORE_CTX_set_trust
-u X509_STORE_add_cert
-u X509_STORE_add_crl
-u X509_STORE_add_lookup
-u X509_STORE_free
-u X509_STORE_get1_crls
-u X509_STORE_get_by_subject
-u X509_STORE_new
-u X509_TRUST_cleanup
-u X509_TRUST_get0
-u X509_TRUST_get_by_id
-u X509_TRUST_get_count
-u X509_VERIFY_PARAM_add0_policy
-u X509_VERIFY_PARAM_add0_table
-u X509_VERIFY_PARAM_free
-u X509_VERIFY_PARAM_inherit
-u X509_VERIFY_PARAM_lookup
-u X509_VERIFY_PARAM_set1
-u X509_VERIFY_PARAM_set1_name
-u X509_VERIFY_PARAM_set1_policies
-u X509_VERIFY_PARAM_set_flags
-u X509_VERIFY_PARAM_table_cleanup
-u X509_add1_ext_i2d
-u X509_add1_reject_object
-u X509_add1_trust_object
-u X509_add_ext
-u X509_alias_get0
-u X509_alias_set1
-u X509_check_akid
-u X509_check_ca
-u X509_check_issued
-u X509_check_private_key
-u X509_cmp
-u X509_find_by_issuer_and_serial
-u X509_get1_email
-u X509_get1_ocsp
-u X509_get_ex_new_index
-u X509_get_pubkey
-u X509_get_pubkey_parameters
-u X509_gmtime_adj
-u X509_issuer_and_serial_cmp
-u X509_issuer_and_serial_hash
-u X509_issuer_name_cmp
-u X509_issuer_name_hash_old
-u X509_keyid_get0
-u X509_keyid_set1
-u X509_ocspid_print
-u X509_policy_level_get0_node
-u X509_policy_level_node_count
-u X509_policy_tree_free
-u X509_policy_tree_get0_level
-u X509_policy_tree_get0_user_policies
-u X509_print_ex
-u X509_print_ex_fp
-u X509_print_fp
-u X509_pubkey_digest
-u X509_reject_clear
-u X509_sign
-u X509_sign_ctx
-u X509_signature_dump
-u X509_time_adj_ex
-u X509_to_X509_REQ
-u X509_trust_clear
-u X509_verify
-u X509at_add1_attr
-u X509at_add1_attr_by_NID
-u X509at_add1_attr_by_OBJ
-u X509at_add1_attr_by_txt
-u X509at_get0_data_by_OBJ
-u X509v3_add_ext
-u X509v3_get_ext_by_critical
-u _CONF_add_string
-u _CONF_free_data
-u _CONF_new_data
-u _CONF_new_section
-u a2i_ASN1_INTEGER
-u a2i_GENERAL_NAME
-u asn1_GetSequence
-u asn1_add_error
-u asn1_do_lock
-u asn1_enc_free
-u asn1_enc_init
-u asn1_enc_restore
-u asn1_enc_save
-u asn1_ex_c2i
-u asn1_template_print_ctx
-u bn_add_part_words
-u bn_cmp_part_words
-u bn_dup_expand
-u bn_mul_high
-u bn_mul_low_normal
-u bn_mul_low_recursive
-u bn_mul_normal
-u bn_mul_part_recursive
-u bn_mul_recursive
-u bn_sub_part_words
-u c2i_ASN1_OBJECT
-u check_defer
-u cms_Data_create
-u cms_DigestAlgorithm_find_ctx
-u cms_DigestAlgorithm_set
-u cms_DigestedData_create
-u cms_DigestedData_do_final
-u cms_EncryptedData_init_bio
-u cms_RecipientInfo_pwri_crypt
-u cms_SignedData_final
-u cms_SignedData_init_bio
-u cms_SignerIdentifier_cert_cmp
-u cms_SignerIdentifier_get0_signer_id
-u cms_content_bio
-u cms_get0_enveloped
-u cms_set1_SignerIdentifier
-u d2i_ASN1_OBJECT
-u d2i_ECPKParameters
-u d2i_ECParameters
-u d2i_PUBKEY
-u d2i_PrivateKey
-u d2i_X509_AUX
-u ec_GF2m_simple_add
-u ec_GF2m_simple_cmp
-u ec_GF2m_simple_field_mul
-u ec_GF2m_simple_group_check_discriminant
-u ec_GF2m_simple_group_clear_finish
-u ec_GF2m_simple_group_copy
-u ec_GF2m_simple_group_get_curve
-u ec_GF2m_simple_group_init
-u ec_GF2m_simple_group_set_curve
-u ec_GF2m_simple_invert
-u ec_GF2m_simple_is_on_curve
-u ec_GF2m_simple_make_affine
-u ec_GF2m_simple_mul
-u ec_GF2m_simple_point2oct
-u ec_GF2m_simple_point_get_affine_coordinates
-u ec_GF2m_simple_point_init
-u ec_GF2m_simple_point_set_affine_coordinates
-u ec_GF2m_simple_points_make_affine
-u ec_GF2m_simple_set_compressed_coordinates
-u ec_GFp_mont_field_decode
-u ec_GFp_mont_field_encode
-u ec_GFp_mont_field_mul
-u ec_GFp_mont_field_sqr
-u ec_GFp_mont_group_copy
-u ec_GFp_mont_group_init
-u ec_GFp_mont_group_set_curve
-u ec_GFp_simple_add
-u ec_GFp_simple_cmp
-u ec_GFp_simple_dbl
-u ec_GFp_simple_get_Jprojective_coordinates_GFp
-u ec_GFp_simple_group_check_discriminant
-u ec_GFp_simple_group_copy
-u ec_GFp_simple_group_get_curve
-u ec_GFp_simple_group_init
-u ec_GFp_simple_group_set_curve
-u ec_GFp_simple_invert
-u ec_GFp_simple_is_on_curve
-u ec_GFp_simple_make_affine
-u ec_GFp_simple_point2oct
-u ec_GFp_simple_point_get_affine_coordinates
-u ec_GFp_simple_point_init
-u ec_GFp_simple_point_set_affine_coordinates
-u ec_GFp_simple_points_make_affine
-u ec_GFp_simple_set_Jprojective_coordinates_GFp
-u ec_GFp_simple_set_compressed_coordinates
-u ec_wNAF_have_precompute_mult
-u ec_wNAF_precompute_mult
-u ecdh_check
-u ecdsa_check
-u hex_to_string
-u i2a_ASN1_OBJECT
-u i2d_ASN1_bio_stream
-u i2d_DSA_PUBKEY
-u i2d_ECPKParameters
-u i2d_ECParameters
-u i2d_ECPrivateKey
-u i2d_EC_PUBKEY
-u i2d_PUBKEY
-u i2d_RSA_PUBKEY
-u i2d_X509_AUX
-u i2s_ASN1_ENUMERATED
-u i2s_ASN1_INTEGER
-u i2v_GENERAL_NAMES
-u int_rsa_verify
-u level_add_node
-u level_find_node
-u lh_doall_arg
-u name_cmp
-u o2i_ECPublicKey
-u policy_cache_find_data
-u policy_cache_free
-u policy_cache_set
-u policy_cache_set_mapping
-u policy_data_free
-u policy_data_new
-u policy_node_match
-u sk_delete_ptr
-u sk_find_ex
-u sk_unshift
-u v2i_GENERAL_NAME
-u v2i_GENERAL_NAMES
-u v2i_GENERAL_NAME_ex
-u ASN1_STRING_print_ex_fp
-u BIO_dump_indent_fp
-u BN_BLINDING_convert
-u BN_mod_sub
-u DSO_flags
-u DSO_set_method
-u EC_KEY_clear_flags
-u EC_KEY_precompute_mult
-u EC_KEY_set_asn1_flag
-u EC_KEY_set_conv_form
-u EC_KEY_set_flags
-u ERR_print_errors_fp
-u EVP_CIPHER_CTX_clear_flags
-u EVP_CIPHER_CTX_set_flags
-u EVP_CipherFinal
-u EVP_PKEY_asn1_set_private
-u EVP_PKEY_meth_free
-u EVP_PKEY_meth_get0_info
-u NCONF_free
-u NCONF_free_data
-u NETSCAPE_SPKI_sign
-u OBJ_new_nid
-u PKCS12_decrypt_skey
-u RAND_cleanup
-u RSA_flags
-u SHA384_Update
-u X509V3_EXT_add_alias
-u X509V3_EXT_cleanup
-u X509V3_set_conf_lhash
-u X509V3_set_ctx
-u X509V3_string_free
-u X509_ATTRIBUTE_get0_object
-u X509_CRL_METHOD_free
-u X509_REQ_set_version
-u X509_REVOKED_add1_ext_i2d
-u X509_STORE_CTX_set0_param
-u X509_STORE_CTX_set_time
-u X509_STORE_CTX_trusted_stack
-u X509_STORE_set_depth
-u X509_TRUST_set_default
-u X509_VERIFY_PARAM_clear_flags
-u X509_VERIFY_PARAM_set_purpose
-u X509_VERIFY_PARAM_set_time
-u X509_VERIFY_PARAM_set_trust
-u X509_cmp_current_time
-u X509_policy_node_get0_policy
-u X509_policy_node_get0_qualifiers
-u X509_policy_tree_get0_policies
-u app_info_free
-u do_all_fn_LHASH_DOALL_ARG
-u do_all_sorted_fn
-u get_issuer_sk
-u i2a_ACCESS_DESCRIPTION
-u mem_LHASH_COMP
-u mem_LHASH_HASH
-u mime_hdr_free
-u mime_param_free
-u print_fp
-u write_fp
-u CRYPTO_gcm128_init
-u CRYPTO_gcm128_setiv
-u CRYPTO_gcm128_aad
-u CRYPTO_gcm128_encrypt
-u CRYPTO_gcm128_decrypt
-u CRYPTO_gcm128_encrypt_ctr32
-u CRYPTO_gcm128_decrypt_ctr32
-u CRYPTO_gcm128_finish
-u CRYPTO_gcm128_tag
-u CRYPTO_gcm128_new
-u CRYPTO_gcm128_release
-u SMIME_read_ASN1
-u SMIME_text
")
set(GAIKAI_OPENSSL_KEEP_OPTS "-Wl,@${GAIKAI_OPENSSL_KEEP_RSP}")
