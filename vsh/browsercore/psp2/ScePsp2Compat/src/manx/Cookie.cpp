#include <manx/CookieJar.h>

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct curl_slist {
	char *data;
	struct curl_slist *next;
};

struct Cookie {
	struct Cookie *next;
	char *name;
	char *value;
	char *path;
	char *domain;
	long long expires;
	char *expirestr;
	bool tailmatch;
	char *version;
	char *maxage;
	bool secure;
	bool livecookie;
	bool httponly;
};

struct CookieInfo {
	struct Cookie *cookies;
	char *filename;
	bool running;
	long numcookies;
	bool newsession;
};

struct SessionHandle;

enum curl_lock_data {
	CURL_LOCK_DATA_NONE = 0,
	CURL_LOCK_DATA_SHARE,
	CURL_LOCK_DATA_COOKIE,
	CURL_LOCK_DATA_DNS,
	CURL_LOCK_DATA_SSL_SESSION,
	CURL_LOCK_DATA_CONNECT,
	CURL_LOCK_DATA_LAST
};

enum curl_lock_access {
	CURL_LOCK_ACCESS_NONE = 0,
	CURL_LOCK_ACCESS_SHARED = 1,
	CURL_LOCK_ACCESS_SINGLE = 2,
	CURL_LOCK_ACCESS_LAST
};

typedef void (*curl_lock_function)(struct SessionHandle *handle,
	enum curl_lock_data data, enum curl_lock_access locktype, void *userptr);
typedef void (*curl_unlock_function)(struct SessionHandle *handle,
	enum curl_lock_data data, void *userptr);

struct Curl_share {
	unsigned int specifier;
	volatile unsigned int dirty;
	curl_lock_function lockfunc;
	curl_unlock_function unlockfunc;
	void *clientdata;
	struct CookieInfo *cookies;
};

struct SessionHandle {
	struct Curl_share *share;
	struct {
		bool cookiesession;
		char *cookie_unused;
		char *cookiejar;
	} set;
	struct {
		struct curl_slist *cookielist;
	} change;
	struct CookieInfo *cookies;
};

namespace Manx {

#define MAX_COOKIE_LINE 5000
#define MAX_COOKIE_LINE_TXT "4999"
#define MAX_NAME 1024
#define MAX_NAME_TXT "1023"
#define ISBLANK(x) (((unsigned char)(x) == ' ') || ((unsigned char)(x) == '\t'))
#define ISCNTRL(x) (iscntrl((unsigned char)(x)))
#define ISDIGIT(x) (isdigit((unsigned char)(x)))
#define ISALPHA(x) (isalpha((unsigned char)(x)))
#define ISALNUM(x) (isalnum((unsigned char)(x)))
#define ISSPACE(x) (isspace((unsigned char)(x)))
#define WHILE_FALSE while (0)

#define HAVE_LONG_LONG_CONSTANT 1
#define HAVE_LONGLONG 1
#define HAVE_LONG_LONG_TYPE 1
#define LONG_LONG_TYPE long long
#define HAVE_LL 1
#define SIZEOF_CURL_OFF_T 8
#define CURL_FORMAT_CURL_OFF_T "lld"
#define BUFFSIZE 256
#define MAX_PARAMETERS 128
#define mp_intmax_t long long
#define mp_uintmax_t unsigned long long
#define HAVE_STDINT_H 1
#define Curl_isspace(x) isspace((unsigned char)(x))
#define Curl_isdigit(x) isdigit((unsigned char)(x))
#define Curl_isalpha(x) isalpha((unsigned char)(x))
#define Curl_isalnum(x) isalnum((unsigned char)(x))
#define Curl_isxdigit(x) isxdigit((unsigned char)(x))
#define CURL_MASK_SLONG 0x7fffffffL
#define CURL_MASK_SINT 0x7fffffff
#define CURL_MASK_UINT 0xffffffffU
#define curlx_sltosi(x) ((int)(x))
#define curlx_sltoui(x) ((unsigned int)(x))
#define curlx_uztosi(x) ((int)(x))
#define curlx_uztosz(x) ((ssize_t)(x))
#define curlx_sztosi(x) ((int)(x))
#define curlx_sitouz(x) ((size_t)(x))
#define TRUE true
#define FALSE false

static int curl_strequal(const char *first, const char *second)
{
	while (*first && *second) {
		if (toupper(*first) != toupper(*second))
			break;
		first++;
		second++;
	}
	return toupper(*first) == toupper(*second);
}

static struct curl_slist *slist_append(struct curl_slist *list, const char *data)
{
	struct curl_slist *new_item;
	char *dupdata;

	new_item = (struct curl_slist *)malloc(sizeof(struct curl_slist));
	if (!new_item)
		return NULL;

	dupdata = strdup(data);
	if (!dupdata) {
		free(new_item);
		return NULL;
	}

	new_item->data = dupdata;
	new_item->next = NULL;

	if (!list)
		return new_item;

	struct curl_slist *last = list;
	while (last->next)
		last = last->next;
	last->next = new_item;
	return list;
}

static void slist_free_all(struct curl_slist *list)
{
	struct curl_slist *next;
	struct curl_slist *item;

	if (!list)
		return;

	item = list;
	do {
		next = item->next;
		if (item->data) {
			free(item->data);
			item->data = NULL;
		}
		free(item);
		item = next;
	} while (next);
}

static void share_lock(struct SessionHandle *data, enum curl_lock_data type,
	enum curl_lock_access accesstype)
{
	struct Curl_share *share = data->share;
	if (!share)
		return;
	if (share->specifier & (1 << type)) {
		if (share->lockfunc)
			share->lockfunc(data, type, accesstype, share->clientdata);
	}
}

static void share_unlock(struct SessionHandle *data, enum curl_lock_data type)
{
	struct Curl_share *share = data->share;
	if (!share)
		return;
	if (share->specifier & (1 << type)) {
		if (share->unlockfunc)
			share->unlockfunc(data, type, share->clientdata);
	}
}


static char Curl_raw_toupper(char in)
{
  switch (in) {
  case 'a':
    return 'A';
  case 'b':
    return 'B';
  case 'c':
    return 'C';
  case 'd':
    return 'D';
  case 'e':
    return 'E';
  case 'f':
    return 'F';
  case 'g':
    return 'G';
  case 'h':
    return 'H';
  case 'i':
    return 'I';
  case 'j':
    return 'J';
  case 'k':
    return 'K';
  case 'l':
    return 'L';
  case 'm':
    return 'M';
  case 'n':
    return 'N';
  case 'o':
    return 'O';
  case 'p':
    return 'P';
  case 'q':
    return 'Q';
  case 'r':
    return 'R';
  case 's':
    return 'S';
  case 't':
    return 'T';
  case 'u':
    return 'U';
  case 'v':
    return 'V';
  case 'w':
    return 'W';
  case 'x':
    return 'X';
  case 'y':
    return 'Y';
  case 'z':
    return 'Z';
  }
  return in;
}

static int Curl_raw_equal(const char *first, const char *second)
{
  while(*first && *second) {
    if(Curl_raw_toupper(*first) != Curl_raw_toupper(*second))
      /* get out of the loop as soon as they don't match */
      break;
    first++;
    second++;
  }
  /* we do the comparison here (possibly again), just to make sure that if the
     loop above is skipped because one of the strings reached zero, we must not
     return this as a successful match */
  return (Curl_raw_toupper(*first) == Curl_raw_toupper(*second));
}

static int Curl_raw_nequal(const char *first, const char *second, size_t max)
{
  while(*first && *second && max) {
    if(Curl_raw_toupper(*first) != Curl_raw_toupper(*second)) {
      break;
    }
    max--;
    first++;
    second++;
  }
  if(0 == max)
    return 1; /* they are equal this far */

  return Curl_raw_toupper(*first) == Curl_raw_toupper(*second);
}

static const char * const Curl_wkday[] =
{"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char * const weekday[] =
{ "Monday", "Tuesday", "Wednesday", "Thursday",
  "Friday", "Saturday", "Sunday" };
static const char * const Curl_month[]=
{ "Jan", "Feb", "Mar", "Apr", "May", "Jun",
  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

struct tzinfo {
  char name[5];
  int offset; /* +/- in minutes */
};

/*
 * parsedate()
 *
 * Returns:
 *
 * PARSEDATE_OK     - a fine conversion
 * PARSEDATE_FAIL   - failed to convert
 * PARSEDATE_LATER  - time overflow at the far end of time_t
 * PARSEDATE_SOONER - time underflow at the low end of time_t
 */

static int parsedate(const char *date, time_t *output);

#define PARSEDATE_OK     0
#define PARSEDATE_FAIL   -1
#define PARSEDATE_LATER  1
#define PARSEDATE_SOONER 2

/* Here's a bunch of frequently used time zone names. These were supported
   by the old getdate parser. */
#define tDAYZONE -60       /* offset for daylight savings time */
static const struct tzinfo tz[]= {
  {"GMT", 0},              /* Greenwich Mean */
  {"UTC", 0},              /* Universal (Coordinated) */
  {"WET", 0},              /* Western European */
  {"BST", 0 tDAYZONE},     /* British Summer */
  {"WAT", 60},             /* West Africa */
  {"AST", 240},            /* Atlantic Standard */
  {"ADT", 240 tDAYZONE},   /* Atlantic Daylight */
  {"EST", 300},            /* Eastern Standard */
  {"EDT", 300 tDAYZONE},   /* Eastern Daylight */
  {"CST", 360},            /* Central Standard */
  {"CDT", 360 tDAYZONE},   /* Central Daylight */
  {"MST", 420},            /* Mountain Standard */
  {"MDT", 420 tDAYZONE},   /* Mountain Daylight */
  {"PST", 480},            /* Pacific Standard */
  {"PDT", 480 tDAYZONE},   /* Pacific Daylight */
  {"YST", 540},            /* Yukon Standard */
  {"YDT", 540 tDAYZONE},   /* Yukon Daylight */
  {"HST", 600},            /* Hawaii Standard */
  {"HDT", 600 tDAYZONE},   /* Hawaii Daylight */
  {"CAT", 600},            /* Central Alaska */
  {"AHST", 600},           /* Alaska-Hawaii Standard */
  {"NT",  660},            /* Nome */
  {"IDLW", 720},           /* International Date Line West */
  {"CET", -60},            /* Central European */
  {"MET", -60},            /* Middle European */
  {"MEWT", -60},           /* Middle European Winter */
  {"MEST", -60 tDAYZONE},  /* Middle European Summer */
  {"CEST", -60 tDAYZONE},  /* Central European Summer */
  {"MESZ", -60 tDAYZONE},  /* Middle European Summer */
  {"FWT", -60},            /* French Winter */
  {"FST", -60 tDAYZONE},   /* French Summer */
  {"EET", -120},           /* Eastern Europe, USSR Zone 1 */
  {"WAST", -420},          /* West Australian Standard */
  {"WADT", -420 tDAYZONE}, /* West Australian Daylight */
  {"CCT", -480},           /* China Coast, USSR Zone 7 */
  {"JST", -540},           /* Japan Standard, USSR Zone 8 */
  {"EAST", -600},          /* Eastern Australian Standard */
  {"EADT", -600 tDAYZONE}, /* Eastern Australian Daylight */
  {"GST", -600},           /* Guam Standard, USSR Zone 9 */
  {"NZT", -720},           /* New Zealand */
  {"NZST", -720},          /* New Zealand Standard */
  {"NZDT", -720 tDAYZONE}, /* New Zealand Daylight */
  {"IDLE", -720},          /* International Date Line East */
  /* Next up: Military timezone names. RFC822 allowed these, but (as noted in
     RFC 1123) had their signs wrong. Here we use the correct signs to match
     actual military usage.
   */
  {"A",  +1 * 60},         /* Alpha */
  {"B",  +2 * 60},         /* Bravo */
  {"C",  +3 * 60},         /* Charlie */
  {"D",  +4 * 60},         /* Delta */
  {"E",  +5 * 60},         /* Echo */
  {"F",  +6 * 60},         /* Foxtrot */
  {"G",  +7 * 60},         /* Golf */
  {"H",  +8 * 60},         /* Hotel */
  {"I",  +9 * 60},         /* India */
  /* "J", Juliet is not used as a timezone, to indicate the observer's local
     time */
  {"K", +10 * 60},         /* Kilo */
  {"L", +11 * 60},         /* Lima */
  {"M", +12 * 60},         /* Mike */
  {"N",  -1 * 60},         /* November */
  {"O",  -2 * 60},         /* Oscar */
  {"P",  -3 * 60},         /* Papa */
  {"Q",  -4 * 60},         /* Quebec */
  {"R",  -5 * 60},         /* Romeo */
  {"S",  -6 * 60},         /* Sierra */
  {"T",  -7 * 60},         /* Tango */
  {"U",  -8 * 60},         /* Uniform */
  {"V",  -9 * 60},         /* Victor */
  {"W", -10 * 60},         /* Whiskey */
  {"X", -11 * 60},         /* X-ray */
  {"Y", -12 * 60},         /* Yankee */
  {"Z", 0},                /* Zulu, zero meridian, a.k.a. UTC */
};

/* returns:
   -1 no day
   0 monday - 6 sunday
*/

static int checkday(const char *check, size_t len)
{
  int i;
  const char * const *what;
  bool found= false;
  if(len > 3)
    what = &weekday[0];
  else
    what = &Curl_wkday[0];
  for(i=0; i<7; i++) {
    if(Curl_raw_equal(check, what[0])) {
      found=true;
      break;
    }
    what++;
  }
  return found?i:-1;
}

static int checkmonth(const char *check)
{
  int i;
  const char * const *what;
  bool found= false;

  what = &Curl_month[0];
  for(i=0; i<12; i++) {
    if(Curl_raw_equal(check, what[0])) {
      found=true;
      break;
    }
    what++;
  }
  return found?i:-1; /* return the offset or -1, no real offset is -1 */
}

/* return the time zone offset between GMT and the input one, in number
   of seconds or -1 if the timezone wasn't found/legal */

static int checktz(const char *check)
{
  unsigned int i;
  const struct tzinfo *what;
  bool found= false;

  what = tz;
  for(i=0; i< sizeof(tz)/sizeof(tz[0]); i++) {
    if(Curl_raw_equal(check, what->name)) {
      found=true;
      break;
    }
    what++;
  }
  return found?what->offset*60:-1;
}

static void skip(const char **date)
{
  /* skip everything that aren't letters or digits */
  while(**date && !isalnum((unsigned char)**date))
    (*date)++;
}

enum assume {
  DATE_MDAY,
  DATE_YEAR,
  DATE_TIME
};

/* this is a clone of 'struct tm' but with all fields we don't need or use
   cut out */
struct my_tm {
  int tm_sec;
  int tm_min;
  int tm_hour;
  int tm_mday;
  int tm_mon;
  int tm_year;
};

/* struct tm to time since epoch in GMT time zone.
 * This is similar to the standard mktime function but for GMT only, and
 * doesn't suffer from the various bugs and portability problems that
 * some systems' implementations have.
 */
static time_t my_timegm(struct my_tm *tm)
{
  static const int month_days_cumulative [12] =
    { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
  int month, year, leap_days;

  if(tm->tm_year < 70)
    /* we don't support years before 1970 as they will cause this function
       to return a negative value */
    return -1;

  year = tm->tm_year + 1900;
  month = tm->tm_mon;
  if(month < 0) {
    year += (11 - month) / 12;
    month = 11 - (11 - month) % 12;
  }
  else if(month >= 12) {
    year -= month / 12;
    month = month % 12;
  }

  leap_days = year - (tm->tm_mon <= 1);
  leap_days = ((leap_days / 4) - (leap_days / 100) + (leap_days / 400)
               - (1969 / 4) + (1969 / 100) - (1969 / 400));

  return ((((time_t) (year - 1970) * 365
            + leap_days + month_days_cumulative [month] + tm->tm_mday - 1) * 24
           + tm->tm_hour) * 60 + tm->tm_min) * 60 + tm->tm_sec;
}

/*
 * parsedate()
 *
 * Returns:
 *
 * PARSEDATE_OK     - a fine conversion
 * PARSEDATE_FAIL   - failed to convert
 * PARSEDATE_LATER  - time overflow at the far end of time_t
 * PARSEDATE_SOONER - time underflow at the low end of time_t
 */

static int parsedate(const char *date, time_t *output)
{
  time_t t = 0;
  int wdaynum=-1;  /* day of the week number, 0-6 (mon-sun) */
  int monnum=-1;   /* month of the year number, 0-11 */
  int mdaynum=-1; /* day of month, 1 - 31 */
  int hournum=-1;
  int minnum=-1;
  int secnum=-1;
  int yearnum=-1;
  int tzoff=-1;
  struct my_tm tm;
  enum assume dignext = DATE_MDAY;
  const char *indate = date; /* save the original pointer */
  int part = 0; /* max 6 parts */

  while(*date && (part < 6)) {
    bool found=false;

    skip(&date);

    if(isalpha((unsigned char)*date)) {
      /* a name coming up */
      char buf[32]="";
      size_t len;
      sscanf(date, "%31[ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz]",
             buf);
      len = strlen(buf);

      if(wdaynum == -1) {
        wdaynum = checkday(buf, len);
        if(wdaynum != -1)
          found = true;
      }
      if(!found && (monnum == -1)) {
        monnum = checkmonth(buf);
        if(monnum != -1)
          found = true;
      }

      if(!found && (tzoff == -1)) {
        /* this just must be a time zone string */
        tzoff = checktz(buf);
        if(tzoff != -1)
          found = true;
      }

      if(!found)
        return PARSEDATE_FAIL; /* bad string */

      date += len;
    }
    else if(isdigit((unsigned char)*date)) {
      /* a digit */
      int val;
      char *end;
      if((secnum == -1) &&
         (3 == sscanf(date, "%02d:%02d:%02d", &hournum, &minnum, &secnum))) {
        /* time stamp! */
        date += 8;
      }
      else if((secnum == -1) &&
              (2 == sscanf(date, "%02d:%02d", &hournum, &minnum))) {
        /* time stamp without seconds */
        date += 5;
        secnum = 0;
      }
      else {
        val = curlx_sltosi(strtol(date, &end, 10));

        if((tzoff == -1) &&
           ((end - date) == 4) &&
           (val <= 1400) &&
           (indate< date) &&
           ((date[-1] == '+' || date[-1] == '-'))) {
          /* four digits and a value less than or equal to 1400 (to take into
             account all sorts of funny time zone diffs) and it is preceded
             with a plus or minus. This is a time zone indication.  1400 is
             picked since +1300 is frequently used and +1400 is mentioned as
             an edge number in the document "ISO C 200X Proposal: Timezone
             Functions" at http://david.tribble.com/text/c0xtimezone.html If
             anyone has a more authoritative source for the exact maximum time
             zone offsets, please speak up! */
          found = true;
          tzoff = (val/100 * 60 + val%100)*60;

          /* the + and - prefix indicates the local time compared to GMT,
             this we need ther reversed math to get what we want */
          tzoff = date[-1]=='+'?-tzoff:tzoff;
        }

        if(((end - date) == 8) &&
           (yearnum == -1) &&
           (monnum == -1) &&
           (mdaynum == -1)) {
          /* 8 digits, no year, month or day yet. This is YYYYMMDD */
          found = true;
          yearnum = val/10000;
          monnum = (val%10000)/100-1; /* month is 0 - 11 */
          mdaynum = val%100;
        }

        if(!found && (dignext == DATE_MDAY) && (mdaynum == -1)) {
          if((val > 0) && (val<32)) {
            mdaynum = val;
            found = true;
          }
          dignext = DATE_YEAR;
        }

        if(!found && (dignext == DATE_YEAR) && (yearnum == -1)) {
          yearnum = val;
          found = true;
          if(yearnum < 1900) {
            if(yearnum > 70)
              yearnum += 1900;
            else
              yearnum += 2000;
          }
          if(mdaynum == -1)
            dignext = DATE_MDAY;
        }

        if(!found)
          return PARSEDATE_FAIL;

        date = end;
      }
    }

    part++;
  }

  if(-1 == secnum)
    secnum = minnum = hournum = 0; /* no time, make it zero */

  if((-1 == mdaynum) ||
     (-1 == monnum) ||
     (-1 == yearnum))
    /* lacks vital info, fail */
    return PARSEDATE_FAIL;

#if 4 < 5
  /* 32 bit time_t can only hold dates to the beginning of 2038 */
  if(yearnum > 2037) {
    *output = 0x7fffffff;
    return PARSEDATE_LATER;
  }
#endif

  if(yearnum < 1970) {
    *output = 0;
    return PARSEDATE_SOONER;
  }

  if((mdaynum > 31) || (monnum > 11) ||
     (hournum > 23) || (minnum > 59) || (secnum > 60))
    return PARSEDATE_FAIL; /* clearly an illegal date */

  tm.tm_sec = secnum;
  tm.tm_min = minnum;
  tm.tm_hour = hournum;
  tm.tm_mday = mdaynum;
  tm.tm_mon = monnum;
  tm.tm_year = yearnum - 1900;

  /* my_timegm() returns a time_t. time_t is often 32 bits, even on many
     architectures that feature 64 bit 'long'.

     Some systems have 64 bit time_t and deal with years beyond 2038. However,
     even on some of the systems with 64 bit time_t mktime() returns -1 for
     dates beyond 03:14:07 UTC, January 19, 2038. (Such as AIX 5100-06)
  */
  t = my_timegm(&tm);

  /* time zone adjust (cast t to int to compare to negative one) */
  if(-1 != (int)t) {

    /* Add the time zone diff between local time zone and GMT. */
    long delta = (long)(tzoff!=-1?tzoff:0);

    if((delta>0) && (t + delta < t))
      return -1; /* time_t overflow */

    t += delta;
  }

  *output = t;

  return PARSEDATE_OK;
}

static time_t curl_getdate(const char *p, const time_t *now)
{
  time_t parsed;
  int rc = parsedate(p, &parsed);
  (void)now; /* legacy argument from the past that we ignore */

  switch(rc) {
  case PARSEDATE_OK:
  case PARSEDATE_LATER:
  case PARSEDATE_SOONER:
    return parsed;
  }
  /* everything else is fail */
  return -1;
}

static const char lower_digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";

/* Upper-case digits.  */
static const char upper_digits[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";

#define OUTCHAR(x) \
  do{ \
    if(stream((unsigned char)(x), (FILE *)data) != -1) \
      done++; \
    else \
     return done; /* return immediately on failure */ \
  } WHILE_FALSE

/* Data type to read from the arglist */
typedef enum  {
  FORMAT_UNKNOWN = 0,
  FORMAT_STRING,
  FORMAT_PTR,
  FORMAT_INT,
  FORMAT_INTPTR,
  FORMAT_LONG,
  FORMAT_LONGLONG,
  FORMAT_DOUBLE,
  FORMAT_LONGDOUBLE,
  FORMAT_WIDTH /* For internal use */
} FormatType;

/* conversion and display flags */
enum {
  FLAGS_NEW        = 0,
  FLAGS_SPACE      = 1<<0,
  FLAGS_SHOWSIGN   = 1<<1,
  FLAGS_LEFT       = 1<<2,
  FLAGS_ALT        = 1<<3,
  FLAGS_SHORT      = 1<<4,
  FLAGS_LONG       = 1<<5,
  FLAGS_LONGLONG   = 1<<6,
  FLAGS_LONGDOUBLE = 1<<7,
  FLAGS_PAD_NIL    = 1<<8,
  FLAGS_UNSIGNED   = 1<<9,
  FLAGS_OCTAL      = 1<<10,
  FLAGS_HEX        = 1<<11,
  FLAGS_UPPER      = 1<<12,
  FLAGS_WIDTH      = 1<<13, /* '*' or '*<num>$' used */
  FLAGS_WIDTHPARAM = 1<<14, /* width PARAMETER was specified */
  FLAGS_PREC       = 1<<15, /* precision was specified */
  FLAGS_PRECPARAM  = 1<<16, /* precision PARAMETER was specified */
  FLAGS_CHAR       = 1<<17, /* %c story */
  FLAGS_FLOATE     = 1<<18, /* %e or %E */
  FLAGS_FLOATG     = 1<<19  /* %g or %G */
};

typedef struct {
  FormatType type;
  int flags;
  long width;     /* width OR width parameter number */
  long precision; /* precision OR precision parameter number */
  union {
    char *str;
    void *ptr;
    union {
      mp_intmax_t as_signed;
      mp_uintmax_t as_unsigned;
    } num;
    double dnum;
  } data;
} va_stack_t;

struct nsprintf {
  char *buffer;
  size_t length;
  size_t max;
};

struct asprintf {
  char *buffer; /* allocated buffer */
  size_t len;   /* length of string */
  size_t alloc; /* length of alloc */
  int fail;     /* (!= 0) if an alloc has failed and thus
                   the output is not the complete data */
};

static long dprintf_DollarString(char *input, char **end)
{
  int number=0;
  while(ISDIGIT(*input)) {
    number *= 10;
    number += *input-'0';
    input++;
  }
  if(number && ('$'==*input++)) {
    *end = input;
    return number;
  }
  return 0;
}

static int dprintf_IsQualifierNoDollar(char c)
{
  switch (c) {
  case '-': case '+': case ' ': case '#': case '.':
  case '0': case '1': case '2': case '3': case '4':
  case '5': case '6': case '7': case '8': case '9':
  case 'h': case 'l': case 'L': case 'z': case 'q':
  case '*': case 'O':
    return 1; /* true */
  default:
    return 0; /* false */
  }
}

#ifdef DPRINTF_DEBUG2
static void dprintf_Pass1Report(va_stack_t *vto, int max)
{
  int i;
  char buffer[256];
  int bit;
  int flags;

  for(i=0; i<max; i++) {
    char *type;
    switch(vto[i].type) {
    case FORMAT_UNKNOWN:
      type = "unknown";
      break;
    case FORMAT_STRING:
      type ="string";
      break;
    case FORMAT_PTR:
      type ="pointer";
      break;
    case FORMAT_INT:
      type = "int";
      break;
    case FORMAT_INTPTR:
      type = "intptr";
      break;
    case FORMAT_LONG:
      type = "long";
      break;
    case FORMAT_LONGLONG:
      type = "long long";
      break;
    case FORMAT_DOUBLE:
      type = "double";
      break;
    case FORMAT_LONGDOUBLE:
      type = "long double";
      break;
    }


    buffer[0]=0;

    for(bit=0; bit<31; bit++) {
      flags = vto[i].flags & (1<<bit);

      if(flags & FLAGS_SPACE)
        strcat(buffer, "space ");
      else if(flags & FLAGS_SHOWSIGN)
        strcat(buffer, "plus ");
      else if(flags & FLAGS_LEFT)
        strcat(buffer, "left ");
      else if(flags & FLAGS_ALT)
        strcat(buffer, "alt ");
      else if(flags & FLAGS_SHORT)
        strcat(buffer, "short ");
      else if(flags & FLAGS_LONG)
        strcat(buffer, "long ");
      else if(flags & FLAGS_LONGLONG)
        strcat(buffer, "longlong ");
      else if(flags & FLAGS_LONGDOUBLE)
        strcat(buffer, "longdouble ");
      else if(flags & FLAGS_PAD_NIL)
        strcat(buffer, "padnil ");
      else if(flags & FLAGS_UNSIGNED)
        strcat(buffer, "unsigned ");
      else if(flags & FLAGS_OCTAL)
        strcat(buffer, "octal ");
      else if(flags & FLAGS_HEX)
        strcat(buffer, "hex ");
      else if(flags & FLAGS_UPPER)
        strcat(buffer, "upper ");
      else if(flags & FLAGS_WIDTH)
        strcat(buffer, "width ");
      else if(flags & FLAGS_WIDTHPARAM)
        strcat(buffer, "widthparam ");
      else if(flags & FLAGS_PREC)
        strcat(buffer, "precision ");
      else if(flags & FLAGS_PRECPARAM)
        strcat(buffer, "precparam ");
      else if(flags & FLAGS_CHAR)
        strcat(buffer, "char ");
      else if(flags & FLAGS_FLOATE)
        strcat(buffer, "floate ");
      else if(flags & FLAGS_FLOATG)
        strcat(buffer, "floatg ");
    }
    printf("REPORT: %d. %s [%s]\n", i, type, buffer);

  }


}
#endif

/******************************************************************
 *
 * Pass 1:
 * Create an index with the type of each parameter entry and its
 * value (may vary in size)
 *
 ******************************************************************/

static long dprintf_Pass1(const char *format, va_stack_t *vto, char **endpos,
                          va_list arglist)
{
  char *fmt = (char *)format;
  int param_num = 0;
  long this_param;
  long width;
  long precision;
  int flags;
  long max_param=0;
  long i;

  while(*fmt) {
    if(*fmt++ == '%') {
      if(*fmt == '%') {
        fmt++;
        continue; /* while */
      }

      flags = FLAGS_NEW;

      /* Handle the positional case (N$) */

      param_num++;

      this_param = dprintf_DollarString(fmt, &fmt);
      if(0 == this_param)
        /* we got no positional, get the next counter */
        this_param = param_num;

      if(this_param > max_param)
        max_param = this_param;

      /*
       * The parameter with number 'i' should be used. Next, we need
       * to get SIZE and TYPE of the parameter. Add the information
       * to our array.
       */

      width = 0;
      precision = 0;

      /* Handle the flags */

      while(dprintf_IsQualifierNoDollar(*fmt)) {
        switch (*fmt++) {
        case ' ':
          flags |= FLAGS_SPACE;
          break;
        case '+':
          flags |= FLAGS_SHOWSIGN;
          break;
        case '-':
          flags |= FLAGS_LEFT;
          flags &= ~FLAGS_PAD_NIL;
          break;
        case '#':
          flags |= FLAGS_ALT;
          break;
        case '.':
          flags |= FLAGS_PREC;
          if('*' == *fmt) {
            /* The precision is picked from a specified parameter */

            flags |= FLAGS_PRECPARAM;
            fmt++;
            param_num++;

            i = dprintf_DollarString(fmt, &fmt);
            if(i)
              precision = i;
            else
              precision = param_num;

            if(precision > max_param)
              max_param = precision;
          }
          else {
            flags |= FLAGS_PREC;
            precision = strtol(fmt, &fmt, 10);
          }
          break;
        case 'h':
          flags |= FLAGS_SHORT;
          break;
        case 'l':
          if(flags & FLAGS_LONG)
            flags |= FLAGS_LONGLONG;
          else
            flags |= FLAGS_LONG;
          break;
        case 'L':
          flags |= FLAGS_LONGDOUBLE;
          break;
        case 'q':
          flags |= FLAGS_LONGLONG;
          break;
        case 'z':
          /* the code below generates a warning if -Wunreachable-code is
             used */
#if (SIZEOF_SIZE_T > CURL_SIZEOF_LONG)
          flags |= FLAGS_LONGLONG;
#else
          flags |= FLAGS_LONG;
#endif
          break;
        case 'O':
#if (CURL_SIZEOF_CURL_OFF_T > CURL_SIZEOF_LONG)
          flags |= FLAGS_LONGLONG;
#else
          flags |= FLAGS_LONG;
#endif
          break;
        case '0':
          if(!(flags & FLAGS_LEFT))
            flags |= FLAGS_PAD_NIL;
          /* FALLTHROUGH */
        case '1': case '2': case '3': case '4':
        case '5': case '6': case '7': case '8': case '9':
          flags |= FLAGS_WIDTH;
          width = strtol(fmt-1, &fmt, 10);
          break;
        case '*':  /* Special case */
          flags |= FLAGS_WIDTHPARAM;
          param_num++;

          i = dprintf_DollarString(fmt, &fmt);
          if(i)
            width = i;
          else
            width = param_num;
          if(width > max_param)
            max_param=width;
          break;
        default:
          break;
        }
      } /* switch */

      /* Handle the specifier */

      i = this_param - 1;

      switch (*fmt) {
      case 'S':
        flags |= FLAGS_ALT;
        /* FALLTHROUGH */
      case 's':
        vto[i].type = FORMAT_STRING;
        break;
      case 'n':
        vto[i].type = FORMAT_INTPTR;
        break;
      case 'p':
        vto[i].type = FORMAT_PTR;
        break;
      case 'd': case 'i':
        vto[i].type = FORMAT_INT;
        break;
      case 'u':
        vto[i].type = FORMAT_INT;
        flags |= FLAGS_UNSIGNED;
        break;
      case 'o':
        vto[i].type = FORMAT_INT;
        flags |= FLAGS_OCTAL;
        break;
      case 'x':
        vto[i].type = FORMAT_INT;
        flags |= FLAGS_HEX;
        break;
      case 'X':
        vto[i].type = FORMAT_INT;
        flags |= FLAGS_HEX|FLAGS_UPPER;
        break;
      case 'c':
        vto[i].type = FORMAT_INT;
        flags |= FLAGS_CHAR;
        break;
      case 'f':
        vto[i].type = FORMAT_DOUBLE;
        break;
      case 'e':
        vto[i].type = FORMAT_DOUBLE;
        flags |= FLAGS_FLOATE;
        break;
      case 'E':
        vto[i].type = FORMAT_DOUBLE;
        flags |= FLAGS_FLOATE|FLAGS_UPPER;
        break;
      case 'g':
        vto[i].type = FORMAT_DOUBLE;
        flags |= FLAGS_FLOATG;
        break;
      case 'G':
        vto[i].type = FORMAT_DOUBLE;
        flags |= FLAGS_FLOATG|FLAGS_UPPER;
        break;
      default:
        vto[i].type = FORMAT_UNKNOWN;
        break;
      } /* switch */

      vto[i].flags = flags;
      vto[i].width = width;
      vto[i].precision = precision;

      if(flags & FLAGS_WIDTHPARAM) {
        /* we have the width specified from a parameter, so we make that
           parameter's info setup properly */
        vto[i].width = width - 1;
        i = width - 1;
        vto[i].type = FORMAT_WIDTH;
        vto[i].flags = FLAGS_NEW;
        vto[i].precision = vto[i].width = 0; /* can't use width or precision
                                                of width! */
      }
      if(flags & FLAGS_PRECPARAM) {
        /* we have the precision specified from a parameter, so we make that
           parameter's info setup properly */
        vto[i].precision = precision - 1;
        i = precision - 1;
        vto[i].type = FORMAT_WIDTH;
        vto[i].flags = FLAGS_NEW;
        vto[i].precision = vto[i].width = 0; /* can't use width or precision
                                                of width! */
      }
      *endpos++ = fmt + 1; /* end of this sequence */
    }
  }

#ifdef DPRINTF_DEBUG2
  dprintf_Pass1Report(vto, max_param);
#endif

  /* Read the arg list parameters into our data list */
  for(i=0; i<max_param; i++) {
    if((i + 1 < max_param) && (vto[i + 1].type == FORMAT_WIDTH)) {
      /* Width/precision arguments must be read before the main argument
       * they are attached to
       */
      vto[i + 1].data.num.as_signed = (mp_intmax_t)va_arg(arglist, int);
    }

    switch (vto[i].type) {
    case FORMAT_STRING:
      vto[i].data.str = va_arg(arglist, char *);
      break;

    case FORMAT_INTPTR:
    case FORMAT_UNKNOWN:
    case FORMAT_PTR:
      vto[i].data.ptr = va_arg(arglist, void *);
      break;

    case FORMAT_INT:
#ifdef HAVE_LONG_LONG_TYPE
      if((vto[i].flags & FLAGS_LONGLONG) && (vto[i].flags & FLAGS_UNSIGNED))
        vto[i].data.num.as_unsigned =
          (mp_uintmax_t)va_arg(arglist, mp_uintmax_t);
      else if(vto[i].flags & FLAGS_LONGLONG)
        vto[i].data.num.as_signed =
          (mp_intmax_t)va_arg(arglist, mp_intmax_t);
      else
#endif
      {
        if((vto[i].flags & FLAGS_LONG) && (vto[i].flags & FLAGS_UNSIGNED))
          vto[i].data.num.as_unsigned =
            (mp_uintmax_t)va_arg(arglist, unsigned long);
        else if(vto[i].flags & FLAGS_LONG)
          vto[i].data.num.as_signed =
            (mp_intmax_t)va_arg(arglist, long);
        else if(vto[i].flags & FLAGS_UNSIGNED)
          vto[i].data.num.as_unsigned =
            (mp_uintmax_t)va_arg(arglist, unsigned int);
        else
          vto[i].data.num.as_signed =
            (mp_intmax_t)va_arg(arglist, int);
      }
      break;

    case FORMAT_DOUBLE:
      vto[i].data.dnum = va_arg(arglist, double);
      break;

    case FORMAT_WIDTH:
      /* Argument has been read. Silently convert it into an integer
       * for later use
       */
      vto[i].type = FORMAT_INT;
      break;

    default:
      break;
    }
  }

  return max_param;

}

static size_t strlcat(char *dst, const char *src, size_t siz)
{
	char *d = dst;
	const char *s = src;
	size_t n = siz;
	size_t dlen;

	if (!dst || !src)
		return 0;

	while (n != 0 && *d != '\0') {
		n--;
		d++;
	}
	dlen = (size_t)(d - dst);

	while (n > 1) {
		if ((*d++ = *s) == '\0')
			break;
		s++;
		n--;
	}
	if (n == 1)
		*d = '\0';

	while (*s++)
		;
	return dlen + (size_t)(s - src - 1);
}

static int curl_msnprintf(char *buffer, size_t maxlength, const char *format, ...);

static int dprintf_formatf(
  void *data, /* untouched by format(), just sent to the stream() function in
                 the second argument */
  /* function pointer called for each output character */
  int (*stream)(int, FILE *),
  const char *format,    /* %-formatted string */
  va_list ap_save) /* list of parameters */
{
  /* Base-36 digits for numbers.  */
  const char *digits = lower_digits;

  /* Pointer into the format string.  */
  char *f;

  /* Number of characters written.  */
  int done = 0;

  long param; /* current parameter to read */
  long param_num=0; /* parameter counter */

  va_stack_t vto[MAX_PARAMETERS];
  char *endpos[MAX_PARAMETERS];
  char **end;

  char work[BUFFSIZE];

  va_stack_t *p;

  /* Do the actual %-code parsing */
  dprintf_Pass1(format, vto, endpos, ap_save);

  end = &endpos[0]; /* the initial end-position from the list dprintf_Pass1()
                       created for us */

  f = (char *)format;
  while(*f != '\0') {
    /* Format spec modifiers.  */
    int is_alt;

    /* Width of a field.  */
    long width;

    /* Precision of a field.  */
    long prec;

    /* Decimal integer is negative.  */
    int is_neg;

    /* Base of a number to be written.  */
    long base;

    /* Integral values to be written.  */
    mp_uintmax_t num;

    /* Used to convert negative in positive.  */
    mp_intmax_t signed_num;

    if(*f != '%') {
      /* This isn't a format spec, so write everything out until the next one
         OR end of string is reached.  */
      do {
        OUTCHAR(*f);
      } while(*++f && ('%' != *f));
      continue;
    }

    ++f;

    /* Check for "%%".  Note that although the ANSI standard lists
       '%' as a conversion specifier, it says "The complete format
       specification shall be `%%'," so we can avoid all the width
       and precision processing.  */
    if(*f == '%') {
      ++f;
      OUTCHAR('%');
      continue;
    }

    /* If this is a positional parameter, the position must follow immediately
       after the %, thus create a %<num>$ sequence */
    param=dprintf_DollarString(f, &f);

    if(!param)
      param = param_num;
    else
      --param;

    param_num++; /* increase this always to allow "%2$s %1$s %s" and then the
                    third %s will pick the 3rd argument */

    p = &vto[param];

    /* pick up the specified width */
    if(p->flags & FLAGS_WIDTHPARAM)
      width = (long)vto[p->width].data.num.as_signed;
    else
      width = p->width;

    /* pick up the specified precision */
    if(p->flags & FLAGS_PRECPARAM) {
      prec = (long)vto[p->precision].data.num.as_signed;
      param_num++; /* since the precision is extraced from a parameter, we
                      must skip that to get to the next one properly */
    }
    else if(p->flags & FLAGS_PREC)
      prec = p->precision;
    else
      prec = -1;

    is_alt = (p->flags & FLAGS_ALT) ? 1 : 0;

    switch (p->type) {
    case FORMAT_INT:
      num = p->data.num.as_unsigned;
      if(p->flags & FLAGS_CHAR) {
        /* Character.  */
        if(!(p->flags & FLAGS_LEFT))
          while(--width > 0)
            OUTCHAR(' ');
        OUTCHAR((char) num);
        if(p->flags & FLAGS_LEFT)
          while(--width > 0)
            OUTCHAR(' ');
        break;
      }
      if(p->flags & FLAGS_UNSIGNED) {
        /* Decimal unsigned integer.  */
        base = 10;
        goto unsigned_number;
      }
      if(p->flags & FLAGS_OCTAL) {
        /* Octal unsigned integer.  */
        base = 8;
        goto unsigned_number;
      }
      if(p->flags & FLAGS_HEX) {
        /* Hexadecimal unsigned integer.  */

        digits = (p->flags & FLAGS_UPPER)? upper_digits : lower_digits;
        base = 16;
        goto unsigned_number;
      }

      /* Decimal integer.  */
      base = 10;

      is_neg = (p->data.num.as_signed < (mp_intmax_t)0) ? 1 : 0;
      if(is_neg) {
        /* signed_num might fail to hold absolute negative minimum by 1 */
        signed_num = p->data.num.as_signed + (mp_intmax_t)1;
        signed_num = -signed_num;
        num = (mp_uintmax_t)signed_num;
        num += (mp_uintmax_t)1;
      }

      goto number;

      unsigned_number:
      /* Unsigned number of base BASE.  */
      is_neg = 0;

      number:
      /* Number of base BASE.  */
      {
        char *workend = &work[sizeof(work) - 1];
        char *w;

        /* Supply a default precision if none was given.  */
        if(prec == -1)
          prec = 1;

        /* Put the number in WORK.  */
        w = workend;
        while(num > 0) {
          *w-- = digits[num % base];
          num /= base;
        }
        width -= (long)(workend - w);
        prec -= (long)(workend - w);

        if(is_alt && base == 8 && prec <= 0) {
          *w-- = '0';
          --width;
        }

        if(prec > 0) {
          width -= prec;
          while(prec-- > 0)
            *w-- = '0';
        }

        if(is_alt && base == 16)
          width -= 2;

        if(is_neg || (p->flags & FLAGS_SHOWSIGN) || (p->flags & FLAGS_SPACE))
          --width;

        if(!(p->flags & FLAGS_LEFT) && !(p->flags & FLAGS_PAD_NIL))
          while(width-- > 0)
            OUTCHAR(' ');

        if(is_neg)
          OUTCHAR('-');
        else if(p->flags & FLAGS_SHOWSIGN)
          OUTCHAR('+');
        else if(p->flags & FLAGS_SPACE)
          OUTCHAR(' ');

        if(is_alt && base == 16) {
          OUTCHAR('0');
          if(p->flags & FLAGS_UPPER)
            OUTCHAR('X');
          else
            OUTCHAR('x');
        }

        if(!(p->flags & FLAGS_LEFT) && (p->flags & FLAGS_PAD_NIL))
          while(width-- > 0)
            OUTCHAR('0');

        /* Write the number.  */
        while(++w <= workend) {
          OUTCHAR(*w);
        }

        if(p->flags & FLAGS_LEFT)
          while(width-- > 0)
            OUTCHAR(' ');
      }
      break;

    case FORMAT_STRING:
            /* String.  */
      {
        static const char null[] = "(nil)";
        const char *str;
        size_t len;

        str = (char *) p->data.str;
        if(str == NULL) {
          /* Write null[] if there's space.  */
          if(prec == -1 || prec >= (long) sizeof(null) - 1) {
            str = null;
            len = sizeof(null) - 1;
            /* Disable quotes around (nil) */
            p->flags &= (~FLAGS_ALT);
          }
          else {
            str = "";
            len = 0;
          }
        }
        else
          len = strlen(str);

        if(prec != -1 && (size_t) prec < len)
          len = (size_t)prec;
        width -= (long)len;

        if(p->flags & FLAGS_ALT)
          OUTCHAR('"');

        if(!(p->flags&FLAGS_LEFT))
          while(width-- > 0)
            OUTCHAR(' ');

        while(len-- > 0)
          OUTCHAR(*str++);
        if(p->flags&FLAGS_LEFT)
          while(width-- > 0)
            OUTCHAR(' ');

        if(p->flags & FLAGS_ALT)
          OUTCHAR('"');
      }
      break;

    case FORMAT_PTR:
      /* Generic pointer.  */
      {
        void *ptr;
        ptr = (void *) p->data.ptr;
        if(ptr != NULL) {
          /* If the pointer is not NULL, write it as a %#x spec.  */
          base = 16;
          digits = (p->flags & FLAGS_UPPER)? upper_digits : lower_digits;
          is_alt = 1;
          num = (size_t) ptr;
          is_neg = 0;
          goto number;
        }
        else {
          /* Write "(nil)" for a nil pointer.  */
          static const char strnil[] = "(nil)";
          const char *point;

          width -= (long)(sizeof(strnil) - 1);
          if(p->flags & FLAGS_LEFT)
            while(width-- > 0)
              OUTCHAR(' ');
          for(point = strnil; *point != '\0'; ++point)
            OUTCHAR(*point);
          if(! (p->flags & FLAGS_LEFT))
            while(width-- > 0)
              OUTCHAR(' ');
        }
      }
      break;

    case FORMAT_DOUBLE:
      {
        char formatbuf[32]="%";
        char *fptr;
        size_t left = sizeof(formatbuf)-strlen(formatbuf);
        int len;

        width = -1;
        if(p->flags & FLAGS_WIDTH)
          width = p->width;
        else if(p->flags & FLAGS_WIDTHPARAM)
          width = (long)vto[p->width].data.num.as_signed;

        prec = -1;
        if(p->flags & FLAGS_PREC)
          prec = p->precision;
        else if(p->flags & FLAGS_PRECPARAM)
          prec = (long)vto[p->precision].data.num.as_signed;

        if(p->flags & FLAGS_LEFT)
          strlcat(formatbuf, "-", sizeof(formatbuf));
        if(p->flags & FLAGS_SHOWSIGN)
          strlcat(formatbuf, "+", sizeof(formatbuf));
        if(p->flags & FLAGS_SPACE)
          strlcat(formatbuf, " ", sizeof(formatbuf));
        if(p->flags & FLAGS_ALT)
          strlcat(formatbuf, "#", sizeof(formatbuf));

        fptr=&formatbuf[strlen(formatbuf)];

        if(width >= 0) {
          /* RECURSIVE USAGE */
          len = curl_msnprintf(fptr, left, "%ld", width);
          fptr += len;
          left -= len;
        }
        if(prec >= 0) {
          /* RECURSIVE USAGE */
          len = curl_msnprintf(fptr, left, ".%ld", prec);
          fptr += len;
        }
        if(p->flags & FLAGS_LONG)
          *fptr++ = 'l';

        if(p->flags & FLAGS_FLOATE)
          *fptr++ = (char)((p->flags & FLAGS_UPPER) ? 'E':'e');
        else if(p->flags & FLAGS_FLOATG)
          *fptr++ = (char)((p->flags & FLAGS_UPPER) ? 'G' : 'g');
        else
          *fptr++ = 'f';

        *fptr = 0; /* and a final zero termination */

        /* NOTE NOTE NOTE!! Not all sprintf() implementations returns number
           of output characters */
        snprintf(work, sizeof(work), formatbuf, p->data.dnum);

        for(fptr=work; *fptr; fptr++)
          OUTCHAR(*fptr);
      }
      break;

    case FORMAT_INTPTR:
      /* Answer the count of characters written.  */
#ifdef HAVE_LONG_LONG_TYPE
      if(p->flags & FLAGS_LONGLONG)
        *(LONG_LONG_TYPE *) p->data.ptr = (LONG_LONG_TYPE)done;
      else
#endif
        if(p->flags & FLAGS_LONG)
          *(long *) p->data.ptr = (long)done;
      else if(!(p->flags & FLAGS_SHORT))
        *(int *) p->data.ptr = (int)done;
      else
        *(short *) p->data.ptr = (short)done;
      break;

    default:
      break;
    }
    f = *end++; /* goto end of %-code */

  }
  return done;
}

/* fputc() look-alike */
static int addbyter(int output, FILE *data)
{
  struct nsprintf *infop=(struct nsprintf *)data;
  unsigned char outc = (unsigned char)output;

  if(infop->length < infop->max) {
    /* only do this if we haven't reached max length yet */
    infop->buffer[0] = outc; /* store */
    infop->buffer++; /* increase pointer */
    infop->length++; /* we are now one byte larger */
    return outc;     /* fputc() returns like this on success */
  }
  return -1;
}

static int curl_mvsnprintf(char *buffer, size_t maxlength, const char *format,
                    va_list ap_save)
{
  int retcode;
  struct nsprintf info;

  info.buffer = buffer;
  info.length = 0;
  info.max = maxlength;

  retcode = dprintf_formatf(&info, addbyter, format, ap_save);
  if(info.max) {
    /* we terminate this with a zero byte */
    if(info.max == info.length)
      /* we're at maximum, scrap the last letter */
      info.buffer[-1] = 0;
    else
      info.buffer[0] = 0;
  }
  return retcode;
}

static int curl_msnprintf(char *buffer, size_t maxlength, const char *format, ...)
{
  int retcode;
  va_list ap_save; /* argument pointer */
  va_start(ap_save, format);
  retcode = curl_mvsnprintf(buffer, maxlength, format, ap_save);
  va_end(ap_save);
  return retcode;
}

/* fputc() look-alike */
static int alloc_addbyter(int output, FILE *data)
{
  struct asprintf *infop=(struct asprintf *)data;
  unsigned char outc = (unsigned char)output;

  if(!infop->buffer) {
    infop->buffer = (char *)malloc(32);
    if(!infop->buffer) {
      infop->fail = 1;
      return -1; /* fail */
    }
    infop->alloc = 32;
    infop->len =0;
  }
  else if(infop->len+1 >= infop->alloc) {
    char *newptr;

    newptr = (char *)realloc(infop->buffer, infop->alloc*2);

    if(!newptr) {
      infop->fail = 1;
      return -1; /* fail */
    }
    infop->buffer = newptr;
    infop->alloc *= 2;
  }

  infop->buffer[ infop->len ] = outc;

  infop->len++;

  return outc; /* fputc() returns like this on success */
}

static char *curl_maprintf(const char *format, ...)
{
  va_list ap_save; /* argument pointer */
  int retcode;
  struct asprintf info;

  info.buffer = NULL;
  info.len = 0;
  info.alloc = 0;
  info.fail = 0;

  va_start(ap_save, format);
  retcode = dprintf_formatf(&info, alloc_addbyter, format, ap_save);
  va_end(ap_save);
  if((-1 == retcode) || info.fail) {
    if(info.alloc)
      free(info.buffer);
    return NULL;
  }
  if(info.alloc) {
    info.buffer[info.len] = 0; /* we terminate this with a zero byte */
    return info.buffer;
  }
  else
    return strdup("");
}

static void freecookie(::Cookie *co)
{
	if (co->expirestr)
		free(co->expirestr);
	if (co->domain)
		free(co->domain);
	if (co->path)
		free(co->path);
	if (co->name)
		free(co->name);
	if (co->value)
		free(co->value);
	if (co->maxage)
		free(co->maxage);
	if (co->version)
		free(co->version);
	free(co);
}

bool tailmatch(const char *little, const char *bigone)
{
	size_t littlelen = strlen(little);
	size_t biglen = strlen(bigone);

	if (littlelen > biglen)
		return false;

	if (!Curl_raw_equal(little, bigone + biglen - littlelen))
		return false;

	if (biglen == littlelen)
		return true;

	if ('.' == *(bigone + biglen - littlelen - 1))
		return true;

	return false;
}

static void strstore(char **str, const char *newstr)
{
	if (*str)
		free(*str);
	*str = strdup(newstr);
}

::Cookie *Curl_cookie_add(struct CookieInfo *c, bool httpheader,
	char *lineptr, const char *domain, const char *path)
{
	::Cookie *clist;
	char name[MAX_NAME];
	::Cookie *co;
	::Cookie *lastc = NULL;
	time_t now = time(NULL);
	bool replace_old = false;
	bool badcookie = false;

	co = (::Cookie *)calloc(1, sizeof(::Cookie));
	if (!co)
		return NULL;

	if (httpheader) {
		const char *ptr;
		const char *semiptr;
		char *what;

		what = (char *)malloc(MAX_COOKIE_LINE);
		if (!what) {
			free(co);
			return NULL;
		}

		semiptr = strchr(lineptr, ';');
		while (*lineptr && ISBLANK(*lineptr))
			lineptr++;

		ptr = lineptr;
		do {
			name[0] = what[0] = 0;
			if (1 <= sscanf(ptr, "%" MAX_NAME_TXT "[^;\r\n =]=%" MAX_COOKIE_LINE_TXT "[^;\r\n]", name, what)) {
				const char *whatptr;
				bool done = false;
				bool sep;
				size_t len = strlen(what);
				size_t nlen = strlen(name);
				const char *endofn = &ptr[nlen];

				while (*endofn && ISBLANK(*endofn))
					endofn++;
				sep = (*endofn == '=');

				while (len && ISBLANK(what[len - 1])) {
					what[len - 1] = 0;
					len--;
				}
				whatptr = what;
				while (*whatptr && ISBLANK(*whatptr))
					whatptr++;

				if (!len) {
					done = true;
					if (Curl_raw_equal("secure", name))
						co->secure = true;
					else if (Curl_raw_equal("httponly", name))
						co->httponly = true;
					else if (sep)
						done = false;
					else if (!co->name) {
						co->name = strdup(name);
						co->value = strdup("");
						if (!co->name || !co->value) {
							badcookie = true;
							break;
						}
					}
				}
				if (done) {
					/* already handled */
				} else if (Curl_raw_equal("path", name)) {
					strstore(&co->path, whatptr);
					if (!co->path) {
						badcookie = true;
						break;
					}
				} else if (Curl_raw_equal("domain", name)) {
					const char *dotp;
					int dots = 1;
					const char *p = whatptr;
					if ('.' == *p)
						p++;
					while ((dotp = strchr(p, '.')) != NULL) {
						if (dotp != p)
							dots++;
						p = dotp + 1;
					}
					if (dots < 2) {
						badcookie = true;
					} else {
						if ('.' == *whatptr)
							whatptr++;
						if (domain && !tailmatch(whatptr, domain)) {
							badcookie = true;
						} else {
							strstore(&co->domain, ('.' == *whatptr) ? whatptr + 1 : whatptr);
							if (!co->domain) {
								badcookie = true;
								break;
							}
							co->tailmatch = true;
						}
					}
				} else if (Curl_raw_equal("version", name)) {
					strstore(&co->version, whatptr);
					if (!co->version) {
						badcookie = true;
						break;
					}
				} else if (Curl_raw_equal("max-age", name)) {
					strstore(&co->maxage, whatptr);
					if (!co->maxage) {
						badcookie = true;
						break;
					}
					const char *maxagep = co->maxage;
					if ('\"' == *maxagep)
						maxagep++;
					co->expires = strtol(maxagep, NULL, 10) + (long long)now;
				} else if (Curl_raw_equal("expires", name)) {
					strstore(&co->expirestr, whatptr);
					if (!co->expirestr) {
						badcookie = true;
						break;
					}
					co->expires = (long long)(unsigned int)curl_getdate(what, &now);
					if (co->expires == 0)
						co->expires = 1;
					else if (co->expires == (long long)(unsigned int)-1)
						co->expires = 0;
				} else if (!co->name) {
					co->name = strdup(name);
					co->value = strdup(whatptr);
					if (!co->name || !co->value) {
						badcookie = true;
						break;
					}
				}
			}

			if (!semiptr || !*semiptr) {
				semiptr = NULL;
				continue;
			}

			ptr = semiptr + 1;
			while (*ptr && ISBLANK(*ptr))
				ptr++;
			semiptr = strchr(ptr, ';');
			if (!semiptr && *ptr)
				semiptr = strchr(ptr, '\0');
		} while (semiptr);

		if (!badcookie) {
			if (!co->domain && domain) {
				co->domain = strdup(domain);
				if (!co->domain)
					badcookie = true;
			}
			if (!badcookie && !co->path && path) {
				const char *queryp = strchr(path, '?');
				const char *endslash;
				if (!queryp)
					endslash = strrchr(path, '/');
				else {
					endslash = queryp - 1;
					while (endslash >= path && *endslash != '/')
						endslash--;
					if (endslash < path)
						endslash = NULL;
				}
				if (endslash) {
					size_t pathlen = (size_t)(endslash - path + 1);
					co->path = (char *)malloc(pathlen + 1);
					if (co->path) {
						memcpy(co->path, path, pathlen);
						co->path[pathlen] = 0;
					} else {
						badcookie = true;
					}
				}
			}
		}

		free(what);

		if (badcookie || !co->name) {
			freecookie(co);
			return NULL;
		}
	} else {
		char *ptr;
		char *firstptr;
		char *tok_buf = NULL;
		int fields;

		if (strncmp(lineptr, "#HttpOnly_", 10) == 0) {
			lineptr += 10;
			co->httponly = true;
		}

		if (lineptr[0] == '#') {
			free(co);
			return NULL;
		}

		ptr = strchr(lineptr, '\r');
		if (ptr)
			*ptr = 0;
		ptr = strchr(lineptr, '\n');
		if (ptr)
			*ptr = 0;

		firstptr = strtok_r(lineptr, "\t", &tok_buf);
		if (!firstptr || strchr(firstptr, ':')) {
			free(co);
			return NULL;
		}

		for (ptr = firstptr, fields = 0; ptr && !badcookie;
		     ptr = strtok_r(NULL, "\t", &tok_buf), fields++) {
			switch (fields) {
			case 0:
				if (ptr[0] == '.')
					ptr++;
				co->domain = strdup(ptr);
				if (!co->domain)
					badcookie = true;
				break;
			case 1:
				co->tailmatch = Curl_raw_equal(ptr, "TRUE") ? true : false;
				break;
			case 2:
				if (strcmp("TRUE", ptr) && strcmp("FALSE", ptr)) {
					co->path = strdup(ptr);
					if (!co->path)
						badcookie = true;
					break;
				}
				co->path = strdup("/");
				if (!co->path)
					badcookie = true;
				fields++;
				/* fall through */
			case 3:
				co->secure = Curl_raw_equal(ptr, "TRUE") ? true : false;
				break;
			case 4:
				co->expires = strtoll(ptr, NULL, 10);
				break;
			case 5:
				co->name = strdup(ptr);
				if (!co->name)
					badcookie = true;
				break;
			case 6:
				co->value = strdup(ptr);
				if (!co->value)
					badcookie = true;
				break;
			}
		}
		if (6 == fields) {
			co->value = strdup("");
			if (!co->value)
				badcookie = true;
			else
				fields++;
		}

		if (!badcookie && (7 != fields))
			badcookie = true;

		if (badcookie) {
			freecookie(co);
			return NULL;
		}
	}

	if (!c->running && c->newsession && !co->expires) {
		freecookie(co);
		return NULL;
	}

	co->livecookie = c->running;

	clist = c->cookies;
	replace_old = false;
	while (clist) {
		if (Curl_raw_equal(clist->name, co->name)) {
			if (clist->domain && co->domain) {
				if (Curl_raw_equal(clist->domain, co->domain))
					replace_old = true;
			} else if (!clist->domain && !co->domain) {
				replace_old = true;
			}

			if (replace_old) {
				if (clist->path && co->path) {
					if (Curl_raw_equal(clist->path, co->path))
						replace_old = true;
					else
						replace_old = false;
				} else if (!clist->path && !co->path) {
					replace_old = true;
				} else {
					replace_old = false;
				}
			}

			if (replace_old && !co->livecookie && clist->livecookie) {
				freecookie(co);
				return NULL;
			}

			if (replace_old) {
				co->next = clist->next;

				free(clist->name);
				if (clist->value)
					free(clist->value);
				if (clist->domain)
					free(clist->domain);
				if (clist->path)
					free(clist->path);
				if (clist->expirestr)
					free(clist->expirestr);
				if (clist->version)
					free(clist->version);
				if (clist->maxage)
					free(clist->maxage);

				*clist = *co;
				free(co);
				co = clist;

				do {
					lastc = clist;
					clist = clist->next;
				} while (clist);
				break;
			}
		}
		lastc = clist;
		clist = clist->next;
	}

	if (!replace_old) {
		if (lastc)
			lastc->next = co;
		else
			c->cookies = co;
	}
	c->numcookies++;

	return co;
}

struct CookieInfo *Curl_cookie_init(struct SessionHandle *data,
	const char *file, struct CookieInfo *inc, bool newsession)
{
	struct CookieInfo *c;
	FILE *fp = NULL;
	bool fromfile = true;

	(void)data;

	if (NULL == inc) {
		c = (struct CookieInfo *)calloc(1, sizeof(struct CookieInfo));
		if (!c)
			return NULL;
		c->filename = strdup(file ? file : "none");
	} else {
		c = inc;
	}
	c->running = false;

	if (file && curl_strequal(file, "-")) {
		fp = stdin;
		fromfile = false;
	} else if (file && !*file) {
		fp = NULL;
	} else {
		fp = file ? fopen(file, "r") : NULL;
	}

	c->newsession = newsession;

	if (fp) {
		char *lineptr;
		bool headerline;

		char *line = (char *)malloc(MAX_COOKIE_LINE);
		if (line) {
			while (fgets(line, MAX_COOKIE_LINE, fp)) {
				if (Curl_raw_nequal("Set-Cookie:", line, 11)) {
					lineptr = &line[11];
					headerline = true;
				} else {
					lineptr = line;
					headerline = false;
				}
				while (*lineptr && ISBLANK(*lineptr))
					lineptr++;

				Curl_cookie_add(c, headerline, lineptr, NULL, NULL);
			}
			free(line);
		}
		if (fromfile)
			fclose(fp);
	}

	c->running = true;
	return c;
}

void Curl_cookie_loadfiles(struct SessionHandle *data)
{
	struct curl_slist *list = data->change.cookielist;
	if (list) {
		share_lock(data, CURL_LOCK_DATA_COOKIE, CURL_LOCK_ACCESS_SINGLE);
		while (list) {
			data->cookies = Curl_cookie_init(data, list->data, data->cookies,
				data->set.cookiesession);
			list = list->next;
		}
		slist_free_all(data->change.cookielist);
		data->change.cookielist = NULL;
		share_unlock(data, CURL_LOCK_DATA_COOKIE);
	}
}

static int cookie_sort(const void *lhsPtr, const void *rhsPtr)
{
	::Cookie *lhsCookie = *(::Cookie **)lhsPtr;
	::Cookie *rhsCookie = *(::Cookie **)rhsPtr;
	size_t lhsLen, rhsLen;

	lhsLen = lhsCookie->path ? strlen(lhsCookie->path) : 0;
	rhsLen = rhsCookie->path ? strlen(rhsCookie->path) : 0;

	if (lhsLen < rhsLen)
		return 1;
	if (lhsLen > rhsLen)
		return -1;
	return 0;
}

void Curl_cookie_freelist(::Cookie *co, bool cookiestoo)
{
	::Cookie *next;
	while (co) {
		next = co->next;
		if (cookiestoo)
			freecookie(co);
		else
			free(co);
		co = next;
	}
}

::Cookie *Curl_cookie_getlist(struct CookieInfo *c, const char *host,
	const char *path, bool secure)
{
	::Cookie *newco;
	::Cookie *co;
	time_t now = time(NULL);
	::Cookie *mainco = NULL;
	size_t matches = 0;

	if (!c || !c->cookies)
		return NULL;

	co = c->cookies;

	while (co) {
		if (!co->expires || (co->expires > now)) {
			if (co->secure ? secure : true) {
				if (!co->domain ||
				    (co->tailmatch && tailmatch(co->domain, host)) ||
				    (!co->tailmatch && Curl_raw_equal(host, co->domain))) {
					if (!co->path ||
					    (strncmp(co->path, path, strlen(co->path)) == 0)) {
						newco = (::Cookie *)malloc(sizeof(::Cookie));
						if (newco) {
							memcpy(newco, co, sizeof(::Cookie));
							newco->next = mainco;
							mainco = newco;
							matches++;
						} else {
							goto fail;
						}
					}
				}
			}
		}
		co = co->next;
	}

	if (matches) {
		::Cookie **array;
		size_t i;

		array = (::Cookie **)malloc(sizeof(::Cookie *) * matches);
		if (!array)
			goto fail;

		co = mainco;
		for (i = 0; co; co = co->next)
			array[i++] = co;

		qsort(array, matches, sizeof(::Cookie *), cookie_sort);

		mainco = array[0];
		for (i = 0; i < matches - 1; i++)
			array[i]->next = array[i + 1];
		array[matches - 1]->next = NULL;

		free(array);
	}

	return mainco;

fail:
	while (mainco) {
		::Cookie *next = mainco->next;
		free(mainco);
		mainco = next;
	}
	return NULL;
}

void Curl_cookie_clearall(struct CookieInfo *cookies)
{
	if (cookies) {
		Curl_cookie_freelist(cookies->cookies, true);
		cookies->cookies = NULL;
		cookies->numcookies = 0;
	}
}

void Curl_cookie_clearsess(struct CookieInfo *cookies)
{
	::Cookie *first, *curr, *next, *prev = NULL;

	if (!cookies || !cookies->cookies)
		return;

	first = curr = prev = cookies->cookies;

	for (; curr; curr = next) {
		next = curr->next;
		if (!curr->expires) {
			if (first == curr)
				first = next;

			if (prev == curr)
				prev = next;
			else
				prev->next = next;

			freecookie(curr);
			cookies->numcookies--;
		} else {
			prev = curr;
		}
	}

	cookies->cookies = first;
}

void Curl_cookie_cleanup(struct CookieInfo *c)
{
	::Cookie *co;
	::Cookie *next;
	if (c) {
		if (c->filename)
			free(c->filename);
		co = c->cookies;
		while (co) {
			next = co->next;
			freecookie(co);
			co = next;
		}
		free(c);
	}
}

char *get_netscape_format(const ::Cookie *co)
{
	return curl_maprintf(
		"%s%s%s\t%s\t%s\t%s\t%lld\t%s\t%s",
		co->httponly ? "#HttpOnly_" : "",
		(co->tailmatch && co->domain && co->domain[0] != '.') ? "." : "",
		co->domain ? co->domain : "unknown",
		co->tailmatch ? "TRUE" : "FALSE",
		co->path ? co->path : "/",
		co->secure ? "TRUE" : "FALSE",
		co->expires,
		co->name,
		co->value ? co->value : "");
}

static int cookie_output(struct CookieInfo *c, const char *dumphere)
{
	::Cookie *co;
	FILE *out;
	bool use_stdout = false;

	if ((NULL == c) || (0 == c->numcookies))
		return 0;

	if (curl_strequal("-", dumphere)) {
		out = stdout;
		use_stdout = true;
	} else {
		out = fopen(dumphere, "w");
		if (!out)
			return 1;
	}

	fputs("# Netscape HTTP Cookie File\n"
	      "# http://curl.haxx.se/rfc/cookie_spec.html\n"
	      "# This file was generated by libcurl! Edit at your own risk.\n\n",
	      out);
	co = c->cookies;

	while (co) {
		char *format_ptr = get_netscape_format(co);
		if (format_ptr == NULL) {
			fprintf(out, "#\n# Fatal libcurl error\n");
			if (!use_stdout)
				fclose(out);
			return 1;
		}
		fprintf(out, "%s\n", format_ptr);
		free(format_ptr);
		co = co->next;
	}

	if (!use_stdout)
		fclose(out);

	return 0;
}

struct curl_slist *Curl_cookie_list(struct SessionHandle *data)
{
	struct curl_slist *list = NULL;
	struct curl_slist *beg;
	::Cookie *c;
	char *line;

	if ((data->cookies == NULL) || (data->cookies->numcookies == 0))
		return NULL;

	c = data->cookies->cookies;

	while (c) {
		line = get_netscape_format(c);
		if (!line) {
			slist_free_all(list);
			return NULL;
		}
		beg = slist_append(list, line);
		free(line);
		if (!beg) {
			slist_free_all(list);
			return NULL;
		}
		list = beg;
		c = c->next;
	}

	return list;
}

void Curl_flush_cookies(struct SessionHandle *data, int cleanup)
{
	if (data->set.cookiejar) {
		if (data->change.cookielist)
			Curl_cookie_loadfiles(data);

		share_lock(data, CURL_LOCK_DATA_COOKIE, CURL_LOCK_ACCESS_SINGLE);
		cookie_output(data->cookies, data->set.cookiejar);
	} else {
		if (cleanup && data->change.cookielist) {
			slist_free_all(data->change.cookielist);
			data->change.cookielist = NULL;
		}
		share_lock(data, CURL_LOCK_DATA_COOKIE, CURL_LOCK_ACCESS_SINGLE);
	}

	if (cleanup && (!data->share || (data->cookies != data->share->cookies)))
		Curl_cookie_cleanup(data->cookies);

	share_unlock(data, CURL_LOCK_DATA_COOKIE);
}

} // namespace Manx
