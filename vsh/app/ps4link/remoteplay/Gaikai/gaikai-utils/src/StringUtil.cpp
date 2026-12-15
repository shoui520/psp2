#include "StringUtil.h"

#include <ctype.h>
#include <algorithm>
#include <sstream>

namespace {

struct CaseInsensitiveEqual {
	bool operator()(char lhs, char rhs) const
	{
		return toupper(lhs) == toupper(rhs);
	}
};

}

namespace StringUtil {

std::vector<std::string> split(const std::string &str, const std::string &delim)
{
	std::vector<std::string> tokens;
	std::string::size_type lastPos = str.find_first_not_of(delim, 0);
	std::string::size_type pos = str.find_first_of(delim, lastPos);

	while (std::string::npos != pos || std::string::npos != lastPos) {
		tokens.push_back(str.substr(lastPos, pos - lastPos));
		lastPos = str.find_first_not_of(delim, pos);
		pos = str.find_first_of(delim, lastPos);
	}
	return tokens;
}

std::string replaceAll(std::string str, const std::string &from, const std::string &to)
{
	std::string::size_type pos;
	while ((pos = str.find(from)) != std::string::npos) {
		str.replace(pos, from.length(), to);
	}
	return str;
}

void trim(std::string &str)
{
	std::stringstream ss;
	ss << str;
	str.clear();
	ss >> str;
}

int findCaseInsensitive(const std::string &str, const std::string &substr)
{
	std::string::const_iterator it = std::search(
		str.begin(), str.end(), substr.begin(), substr.end(), CaseInsensitiveEqual());
	if (it == str.end()) {
		return -1;
	}
	return static_cast<int>(it - str.begin());
}

bool startsWith(const std::string &str, const std::string &prefix, bool caseSensitive)
{
	if (prefix.length() > str.length()) {
		return false;
	}
	if (caseSensitive) {
		return str.compare(0, prefix.length(), prefix) == 0;
	}
	return std::equal(prefix.begin(), prefix.end(), str.begin(), CaseInsensitiveEqual());
}

}
