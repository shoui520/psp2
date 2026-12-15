#ifndef GAIKAI_UTILS_BASE64_H
#define GAIKAI_UTILS_BASE64_H

#include <string>

std::string base64_encode(const unsigned char *bytesToEncode, unsigned int inLen);
std::string base64_decode(const std::string &encodedString);

#endif
