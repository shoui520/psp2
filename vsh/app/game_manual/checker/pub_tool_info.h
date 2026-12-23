/* The information the publishing tools leave in a content: "key=value" items after another. */
#ifndef CHECKER_PUB_TOOL_INFO_H
#define CHECKER_PUB_TOOL_INFO_H

#include <stdint.h>

#define TOOL_INFO_VALUE_SIZE	32

int GetToolInfo(const char *info, const char *key, char *value);
/* the signed time a content was made at; 0 without one */
int GetToolTime(const char *info, const char *contentId, uint64_t *time);

#endif
