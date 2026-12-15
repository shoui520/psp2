#ifndef GAIKAI_USRSCTP_SYS_CDEFS_H
#define GAIKAI_USRSCTP_SYS_CDEFS_H

#ifdef __cplusplus
#define __BEGIN_DECLS extern "C" {
#define __END_DECLS   }
#else
#define __BEGIN_DECLS
#define __END_DECLS
#endif

#ifndef __FBSDID
#define __FBSDID(s)
#endif
#ifndef __unused
#define __unused
#endif
#ifndef __packed
#define __packed __attribute__((__packed__))
#endif

#endif
