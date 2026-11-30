# The library's sources that are NetBSD's, by the release each is from (the revisions the
# library's .ident section lists), as paths under lib/libc. Generated from that list.

# NetBSD 3.1
LIBC31 := \
	../../lib/libcompat/4.1/ftime.c ../../lib/libcompat/4.3/rexec.c \
	../../lib/libcompat/4.3/ruserpass.c arch/arm/gen/byte_swap_2.S arch/arm/gen/byte_swap_4.S \
	arch/arm/gen/fabs.c arch/arm/gen/flt_rounds.c arch/arm/gen/nanf.c arch/arm/string/bzero.S \
	arch/arm/string/ffs.S arch/arm/string/memcmp.S arch/arm/string/memcpy.S \
	arch/arm/string/memmove.S arch/arm/string/memset.S arch/arm/string/strcmp.S \
	arch/arm/string/strncmp.S compat-43/creat.c compat-43/killpg.c compat-43/setpgrp.c \
	gen/__siglist14.c gen/__sigsetops14.c gen/_errno.c gen/errno.c gen/alarm.c gen/arc4random.c \
	gen/assert.c gen/basename.c gen/ctype_.c gen/daemon.c gen/dirname.c gen/fnmatch.c \
	gen/fpclassifyd_ieee754.c gen/fpclassifyf_ieee754.c gen/ftok.c gen/getcwd.c \
	gen/getgrent.c gen/getgrouplist.c gen/getgroupmembership.c gen/getprogname.c \
	gen/infinity_ieee754.c gen/infinityf_ieee754.c gen/infinityl_dbl_ieee754.c \
	gen/initgroups.c gen/isascii.c gen/isatty.c gen/isctype.c gen/isfinited_ieee754.c \
	gen/isfinitef_ieee754.c gen/isinfd_ieee754.c gen/isinff_ieee754.c gen/isnand_ieee754.c \
	gen/isnanf_ieee754.c gen/ldexp_ieee754.c gen/nice.c gen/raise.c gen/randomid.c \
	gen/scandir.c gen/scandir64.c gen/signal.c gen/time.c gen/tolower_.c gen/toupper_.c gen/utime.c \
	gen/utmp.c gen/wait.c gen/wait3.c gen/waitpid.c inet/inet_addr.c inet/inet_makeaddr.c \
	inet/inet_network.c inet/inet_ntoa.c inet/inet_ntop.c inet/inet_pton.c inet/nsap_addr.c \
	isc/assertions.c isc/ev_streams.c isc/ev_timers.c locale/__mb_cur_max.c \
	locale/_def_monetary.c locale/_def_numeric.c locale/_def_time.c \
	locale/aliasname.c locale/ctypeio.c locale/localeconv.c locale/multibyte_sb.c \
	locale/setlocale.c locale/setlocale1.c locale/setlocale32.c md/md5c.c \
	nameser/ns_name.c \
	nameser/ns_netint.c nameser/ns_parse.c nameser/ns_print.c nameser/ns_samedomain.c \
	nameser/ns_ttl.c net/__cmsg_alignbytes.c net/base64.c net/getaddrinfo.c net/getnameinfo.c \
	net/getnetent.c net/getprotobyname.c net/getprotobyname_r.c net/getprotobynumber.c \
	net/getprotobynumber_r.c net/getprotoent.c net/getprotoent_r.c net/getservbyname.c \
	net/getservbyname_r.c net/getservbyport.c net/getservbyport_r.c net/getservent.c \
	net/getservent_r.c net/nsdispatch.c net/rcmd.c net/sethostent.c net/vars6.c \
	resolv/h_errno.c resolv/herror.c resolv/res_comp.c resolv/res_compat.c resolv/res_data.c \
	resolv/res_debug.c resolv/res_init.c resolv/res_mkquery.c resolv/res_query.c \
	resolv/res_send.c resolv/res_state.c rpc/__rpc_getxid.c rpc/auth_none.c rpc/auth_unix.c \
	rpc/authunix_prot.c rpc/bindresvport.c rpc/clnt_bcast.c rpc/clnt_dg.c rpc/clnt_generic.c \
	rpc/clnt_perror.c rpc/clnt_raw.c rpc/clnt_simple.c rpc/clnt_vc.c rpc/getnetconfig.c \
	rpc/getnetpath.c rpc/getrpcent.c rpc/mt_misc.c rpc/pmap_clnt.c rpc/pmap_getmaps.c \
	rpc/pmap_getport.c rpc/pmap_prot.c rpc/pmap_prot2.c rpc/pmap_rmt.c rpc/rpc_callmsg.c \
	rpc/rpc_commondata.c rpc/rpc_generic.c rpc/rpc_prot.c rpc/rpc_soc.c rpc/rpcb_clnt.c \
	rpc/rpcb_prot.c rpc/svc.c rpc/svc_auth.c rpc/svc_auth_unix.c rpc/svc_dg.c \
	rpc/svc_generic.c rpc/svc_raw.c rpc/svc_run.c rpc/svc_simple.c rpc/svc_vc.c rpc/xdr.c \
	rpc/xdr_array.c rpc/xdr_mem.c rpc/xdr_rec.c rpc/xdr_reference.c rpc/xdr_stdio.c \
	stdio/asprintf.c stdio/clrerr.c stdio/fclose.c stdio/fdopen.c stdio/feof.c stdio/ferror.c \
	stdio/fflush.c stdio/fgetc.c stdio/fgetln.c stdio/fgetpos.c stdio/fgets.c stdio/fgetstr.c \
	stdio/fileno.c stdio/findfp.c stdio/flags.c stdio/flockfile.c stdio/fopen.c stdio/fopen64.c \
	stdio/fparseln.c stdio/fprintf.c stdio/fputc.c stdio/fputs.c stdio/fread.c \
	stdio/freopen.c stdio/fscanf.c stdio/fseek.c stdio/fseeko.c stdio/fseeko64.c stdio/fsetpos.c stdio/ftell.c \
	stdio/ftello.c stdio/ftello64.c stdio/fvwrite.c stdio/fwalk.c stdio/fwrite.c stdio/getc.c stdio/getchar.c \
	stdio/gets.c stdio/gettemp.c stdio/makebuf.c stdio/mkdtemp.c stdio/mkstemp.c \
	stdio/mktemp.c stdio/printf.c stdio/putc.c stdio/putchar.c stdio/puts.c stdio/refill.c \
	stdio/remove.c stdio/rewind.c stdio/rget.c stdio/scanf.c stdio/setbuf.c stdio/setvbuf.c \
	stdio/snprintf.c stdio/sprintf.c stdio/sscanf.c stdio/stdio.c stdio/tempnam.c \
	stdio/tmpfile.c stdio/tmpnam.c stdio/ungetc.c stdio/vasprintf.c stdio/vfprintf.c \
	stdio/vfscanf.c stdio/vprintf.c stdio/vsnprintf.c stdio/vsprintf.c stdio/wbuf.c \
	stdio/wsetup.c stdlib/_rand48.c stdlib/abort.c stdlib/abs.c stdlib/atexit.c stdlib/atof.c \
	stdlib/atoi.c stdlib/atol.c stdlib/bsearch.c stdlib/div.c stdlib/drand48.c \
	stdlib/erand48.c stdlib/exit.c stdlib/getenv.c stdlib/getopt_long.c stdlib/ldiv.c \
	stdlib/lldiv.c stdlib/mrand48.c stdlib/putenv.c stdlib/qsort.c stdlib/rand.c \
	stdlib/rand_r.c stdlib/random.c stdlib/setenv.c stdlib/srand48.c stdlib/strtoimax.c \
	stdlib/strtol.c stdlib/strtoll.c stdlib/strtoul.c stdlib/strtoull.c stdlib/strtoumax.c \
	stdlib/system.c string/__strsignal.c string/bcmp.c \
	string/memchr.c string/mempcpy.c string/strcasecmp.c string/strcat.c string/strchr.c \
	string/strcoll.c \
	string/strcpy.c string/strcspn.c string/strdup.c string/strlcat.c string/strlcpy.c \
	string/strncat.c string/strncpy.c string/strpbrk.c string/strrchr.c string/strsep.c \
	string/strsignal.c string/strspn.c string/strstr.c string/strtok.c string/strtok_r.c \
	string/strxfrm.c termios/tcgetpgrp.c termios/tcsetpgrp.c thread-stub/__isthreaded.c \
	thread-stub/thread-stub.c \
	time/asctime.c time/difftime.c time/localtime.c time/strftime.c time/strptime.c \
	yp/yplib.c

# NetBSD 4.0
LIBC40 := \
	gdtoa/dmisc.c gdtoa/dtoa.c gdtoa/gdtoa_locks.c gdtoa/gethex.c gdtoa/gmisc.c \
	gdtoa/hd_init.c gdtoa/hexnan.c gdtoa/misc.c gdtoa/smisc.c gdtoa/strtod.c gdtoa/strtodg.c \
	gdtoa/strtord.c gdtoa/sum.c gdtoa/ulp.c gen/_vwarnx.c gen/_warnx.c gen/errlist.c \
	gen/execl.c gen/execle.c gen/execlp.c gen/execv.c gen/fts.c gen/glob.c gen/nftw.c \
	gen/popen.c gen/syslog.c net/ip6opt.c net/rthdr.c stdio/perror.c stdlib/unsetenv.c \
	string/strerror.c string/strerror_r.c

# NetBSD-current of 2007
LIBCCUR := \
	gen/err.c gen/execvp.c gen/verr.c gen/vwarn.c gen/vwarnx.c gen/warn.c gen/warnx.c \
	net/gethnamaddr.c net/getnetnamadr.c regex/regcomp.c regex/regerror.c regex/regexec.c \
	regex/regfree.c stdio/snprintf_ss.c stdio/vsnprintf_ss.c

