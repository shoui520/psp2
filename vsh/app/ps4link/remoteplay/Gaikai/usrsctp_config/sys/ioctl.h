#ifndef GAIKAI_USRSCTP_SYS_IOCTL_H
#define GAIKAI_USRSCTP_SYS_IOCTL_H

#define SIOCGIFMTU 0x8921

#ifdef __cplusplus
extern "C" {
#endif
int ioctl(int fd, unsigned long request, ...);
#ifdef __cplusplus
}
#endif

#endif
