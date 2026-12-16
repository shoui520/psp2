#ifndef GAIKAI_CLIENT_CONFIG_PARSER_H
#define GAIKAI_CLIENT_CONFIG_PARSER_H

#include "ClientConfig.h"
#include "cJSON.h"

#include <string>

class ConfigParserBase {
public:
	virtual ~ConfigParserBase() {}
};

class ClientConfigParser : public ConfigParserBase {
public:
	virtual ~ClientConfigParser() {}
	static std::string formatOption(const std::string &name, const cJSON *item);
	bool applyJsonItem(ClientConfig *config, const cJSON *item);
	bool applyJsonItem(ClientConfig *config, const cJSON *const *rootPtr);
	bool setOption(ClientConfig *config, const char *key, const ConfigValueBase &val);
	bool parseKeyValue(ClientConfig *config, const char *key, const char *value);
	bool parseJson(ClientConfig *config, const char *jsonStr);
	bool parseFile(ClientConfig *config, const char *path);
};

#endif
