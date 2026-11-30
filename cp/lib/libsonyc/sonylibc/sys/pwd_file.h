/*
 * The sizes of the library's storage for an entry of the password files.
 */
#ifndef _SONYLIBC_SYS_PWD_FILE_H_
#define _SONYLIBC_SYS_PWD_FILE_H_

#define PW_LINE_SIZE	1024	/* a line of the file */
#define SP_LINE_SIZE	4096	/* a line of the shadow file */
#define PW_NAME_SIZE	17	/* a user name and its end */
#define PW_PASSWD_SIZE	128	/* an encrypted password */
#define PW_NUMBER_SIZE	17	/* a number's digits */
#define PW_UID_TEXT_SIZE	10	/* a number's digits where a user's number is looked for */
#define PW_GECOS_SIZE	17	/* the general information kept */
#define PW_PATH_SIZE	4096	/* a home directory, a shell */
#define PW_PATH_CLEARED	128	/* what of a path's storage is cleared before a search */

#endif /* _SONYLIBC_SYS_PWD_FILE_H_ */
