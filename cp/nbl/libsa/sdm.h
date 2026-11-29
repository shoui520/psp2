/*
 * The storage manager's regions (sdm.c), as libsa's code uses them
 */
#ifndef _SDM_H_
#define _SDM_H_

int	sdm_open __P((const char *, int));
int	sdm_blksize __P((int));
int	sdm_write __P((int, const void *, size_t));
int	sdm_close __P((int));

#endif /* _SDM_H_ */
