#include <dirent.h>
#include <stdint.h>
#include <string.h>
#include <kernel/iofilemgr.h>

DIR *opendir(const char *name)
{
    SceUID fd = sceIoDopen(name);
    if (fd < 0)
        return NULL;
    return (DIR *)(intptr_t)fd;
}

int closedir(DIR *dirp)
{
    if (!dirp)
        return -1;
    return sceIoDclose((SceUID)(intptr_t)dirp) == 0 ? 0 : -1;
}

int readdir_r(DIR *dirp, struct dirent *entry, struct dirent **result)
{
    SceIoDirent sceEntry;
    int ret;

    if (result)
        *result = NULL;
    if (!dirp || !entry)
        return -1;

    memset(&sceEntry, 0, sizeof(sceEntry));
    ret = sceIoDread((SceUID)(intptr_t)dirp, &sceEntry);
    if (ret > 0) {
        memcpy(entry->d_name, sceEntry.d_name, sizeof(entry->d_name));
        *result = entry;
    }
    return ret > 0 ? 0 : -1;
}
