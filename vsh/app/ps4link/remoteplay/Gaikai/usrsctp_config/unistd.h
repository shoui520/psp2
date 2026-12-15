#ifndef GAIKAI_USRSCTP_UNISTD_H
#define GAIKAI_USRSCTP_UNISTD_H

#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif
int close(int fd);
int usleep(unsigned int usec);
unsigned int sleep(unsigned int seconds);
#define random rand
#define srandom srand
#ifdef __cplusplus
}
#endif

#endif
