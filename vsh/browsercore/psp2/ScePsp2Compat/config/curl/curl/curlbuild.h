#ifndef __CURL_CURLBUILD_H
#define __CURL_CURLBUILD_H

#include <sys/types.h>
#include <sys/socket.h>
#include <stdint.h>

#define CURL_SIZEOF_LONG 4

#define CURL_TYPEOF_CURL_SOCKLEN_T socklen_t
#define CURL_SIZEOF_CURL_SOCKLEN_T 4

#define CURL_SIZEOF_CURL_OFF_T 8
#define CURL_TYPEOF_CURL_OFF_T int64_t
#define CURL_FORMAT_CURL_OFF_T "lld"
#define CURL_FORMAT_CURL_OFF_TU "llu"
#define CURL_FORMAT_OFF_T "%lld"
#define CURL_SUFFIX_CURL_OFF_T LL
#define CURL_SUFFIX_CURL_OFF_TU ULL

typedef CURL_TYPEOF_CURL_SOCKLEN_T curl_socklen_t;
typedef CURL_TYPEOF_CURL_OFF_T curl_off_t;

#endif /* __CURL_CURLBUILD_H */
