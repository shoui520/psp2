#ifndef PSP2_COMPAT_DIRENT_H
#define PSP2_COMPAT_DIRENT_H

#include <sys/types.h>

typedef struct ScePsp2CompatDir DIR;

struct dirent {
	char d_name[256];
};

#ifdef __cplusplus
extern "C" {
#endif

DIR *opendir(const char *name);
int closedir(DIR *dirp);
int readdir_r(DIR *dirp, struct dirent *entry, struct dirent **result);

#ifdef __cplusplus
}
#endif

#endif /* PSP2_COMPAT_DIRENT_H */
