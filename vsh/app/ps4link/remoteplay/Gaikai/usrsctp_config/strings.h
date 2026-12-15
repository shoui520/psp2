#ifndef GAIKAI_USRSCTP_STRINGS_H
#define GAIKAI_USRSCTP_STRINGS_H

#include <string.h>

#ifndef bzero
#define bzero(b, len) memset((b), 0, (len))
#endif
#ifndef bcopy
#define bcopy(s, d, len) memmove((d), (s), (len))
#endif
#ifndef bcmp
#define bcmp(a, b, len) memcmp((a), (b), (len))
#endif

#endif
