#ifndef PSP2_COMPAT_UNISTD_H
#define PSP2_COMPAT_UNISTD_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>

#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

#ifdef __cplusplus
extern "C" {
#endif

int close(int fd);
ssize_t read(int fd, void *buf, size_t count);
ssize_t write(int fd, const void *buf, size_t count);
off_t lseek(int fd, off_t offset, int whence);
int rmdir(const char *pathname);
int ftruncate(int fd, off_t length);
int unlink(const char *pathname);
int access(const char *pathname, int mode);
char *getcwd(char *buf, size_t size);
int gethostname(char *name, size_t len);
int fsync(int fd);
int getpagesize(void);
unsigned int sleep(unsigned int seconds);
int usleep(useconds_t usec);
long random(void);
pid_t getpid(void);
uid_t getuid(void);
int pipe(int pipefd[2]);
int sched_yield(void);

char *getenv(const char *name);
int setenv(const char *name, const char *value, int overwrite);

size_t strlcpy(char *dst, const char *src, size_t size);
size_t strlcat(char *dst, const char *src, size_t size);

#ifndef _PSP2_COMPAT_TIME_R_DECLARED
#define _PSP2_COMPAT_TIME_R_DECLARED
struct tm;
struct tm *gmtime_r(const time_t *timep, struct tm *result);
struct tm *localtime_r(const time_t *timep, struct tm *result);
#endif

#ifdef __cplusplus
}
#endif

#endif /* PSP2_COMPAT_UNISTD_H */
