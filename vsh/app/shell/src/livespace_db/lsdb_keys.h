/*
 * The application parameter keys of SceLsdb and the shell: FNV-1a hashes of the parameters'
 * names, computed at start in every file that includes this header (Sony's header defines them
 * static: each file's static initializer computes all seven).
 */
#ifndef LSDB_KEYS_H
#define LSDB_KEYS_H

#ifdef LSDB_KEYS_DIRECT
template<int N>
struct LsdbKeyHasher {
	static inline unsigned int Hash(const char *name)
	{
		return (LsdbKeyHasher<N - 1>::Hash(name) ^ (unsigned char)name[N - 1]) * 16777619u;
	}
};

template<>
struct LsdbKeyHasher<1> {
	static inline unsigned int Hash(const char *name)
	{
		return ((unsigned char)name[0] ^ 2166136261u) * 16777619u;
	}
};

#define LSDB_KEY_HASH(s) LsdbKeyHasher<(int)(sizeof(s) - 1)>::Hash(s)
#else
template<int N>
struct LsdbKeyHasher {
	static inline unsigned int Hash(const char *name)
	{
		return (LsdbKeyHasher<N - 1>::Hash(name) ^ (unsigned char)name[N - 1]) * 16777619u;
	}
};

template<>
struct LsdbKeyHasher<0> {
	static inline unsigned int Hash(const char *name)
	{
		return 2166136261u;
	}
};

template<int N>
__attribute__((noinline)) inline unsigned int LsdbKeyHash(const char (&name)[N])
{
	return LsdbKeyHasher<N - 1>::Hash(name);
}

#define LSDB_KEY_HASH(s) LsdbKeyHash(s)
#endif

#ifndef SHELL_SKIP_LSDB_KEYS_INIT
#ifndef SHELL_LSDB_KEYS_VAR
#define SHELL_LSDB_KEYS_VAR s_lsdbKeys
#endif
static struct {
	unsigned int liveareaPath;
	unsigned int ctime;
	unsigned int lltime;
	unsigned int promoteAttr;
	unsigned int upStatus;
	unsigned int libLocation;
	unsigned int appconf;
} SHELL_LSDB_KEYS_VAR = {
	LSDB_KEY_HASH("#_livearea_path"),
	LSDB_KEY_HASH("#_ctime"),
	LSDB_KEY_HASH("#_lltime"),
	LSDB_KEY_HASH("#_promote_attr"),
	LSDB_KEY_HASH("#_up_status"),
	LSDB_KEY_HASH("#LIBLOCATION"),
	LSDB_KEY_HASH("#appconf"),
};
#endif

#endif
