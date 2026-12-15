#ifndef GAIKAI_UTILS_STRING_UTIL_H
#define GAIKAI_UTILS_STRING_UTIL_H

#include <string>
#include <vector>

namespace StringUtil {

std::vector<std::string> split(const std::string &str, const std::string &delim);
std::string replaceAll(std::string str, const std::string &from, const std::string &to);
void trim(std::string &str);
int findCaseInsensitive(const std::string &str, const std::string &substr);
bool startsWith(const std::string &str, const std::string &prefix, bool caseSensitive);

}

#endif
