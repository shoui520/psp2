/* -*- Mode: C -*- */

#ifndef ICALSTRINGSETIMPL_H
#define ICALSTRINGSETIMPL_H

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <icalgauge.h>

struct icalstringset_impl {
  icalset super;		/**< parent class */
  char *icalendar_str_work;		/**< for work **/
  char *icalendar_str;			/**< has original address **/
  icalstringset_options options;  /**< copy of options passed to icalset_new() */

  icalcomponent* cluster;	/**< cluster containing data */
  icalgauge* gauge;		/**< gauge for filtering out data */
  int changed;			/**< boolean flag, 1 if data has changed */
};

#endif // ICALSTRINGSETIMPL_H

