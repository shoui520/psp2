/* Sony built OpenCV 2.1.0 / FLANN without C++ exceptions and stripped unused
 * Logger::log/fatal/error/warn methods (only Logger::info is live @ 0x8112263a). */
#define throw (void)
#include "util/logger.h"

namespace flann
{
    Logger logger;

    int Logger::info(const char *fmt, ...)
    {
        if (LOG_INFO > logLevel)
            return -1;
        va_list arglist;
        va_start(arglist, fmt);
        int ret = vfprintf(stream, fmt, arglist);
        va_end(arglist);
        return ret;
    }
}
