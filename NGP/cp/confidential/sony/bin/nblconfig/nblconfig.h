/*
 * nblconfig.h - the boot config's operations (nblconfig_lib.c) and the platform's
 * implementation of them (nblconfig_linux.c)
 */
#ifndef NBLCONFIG_H
#define NBLCONFIG_H

/* the operations' errors */
#define NBLCONFIG_EOPEN			(-1)	/* the device does not open */
#define NBLCONFIG_EINVAL		(-2)
#define NBLCONFIG_EBOOTDONE		(-3)
#define NBLCONFIG_EKSEL			(-4)
#define NBLCONFIG_ESHOW			(-6)

#define NBLCONFIG_BOOTSTAT_BOOTING	1
#define NBLCONFIG_BOOTSTAT_BOOTDONE	2

#define NBLCONFIG_KSEL_RECOVERY		1
#define NBLCONFIG_KSEL_NORMAL		2

/* the boot config, as nblconfig shows it */
struct nblconfig {
	int bootstat;		/* NBLCONFIG_BOOTSTAT_* */
	int ksel;		/* NBLCONFIG_KSEL_* */
	int retry_count;
};

struct nblconfig_ops {
	int (*bootdone)(void);
	int (*ksel)(int ksel);
	int (*show)(struct nblconfig *config);
};

extern struct nblconfig_ops nblconfig_ops;
extern const char *const nblconfig_version;

int nblconfig_bootdone(void);
int nblconfig_ksel(int ksel);
int nblconfig_show(struct nblconfig *config);

#endif /* NBLCONFIG_H */
