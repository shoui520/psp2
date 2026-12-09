/*
 * nftw64(): NetBSD's nftw.c for struct stat64.
 */

#include "fts64.h"

#define nftw		nftw64

#include "gen/nftw.c"
