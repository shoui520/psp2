/*
 * newsos_run.c - Tiny MIPS-I (R3000 + R3010) Big-Endian ECOFF User-Mode Runner
 * for Sony NEWS-OS 4.2.1R MIPS RISCompiler cc2.11 (POPS PSX BIOS toolchain).
 *
 * Loads MIPSEB ZMAGIC ECOFF binaries (magic 0x0160) and bridges the small set
 * of 4.3BSD / NEWS-OS 4.2 syscalls (1000 + BSD syscall number) used by
 * driver2.11, cpp2.11, ccom2.11, uopt2.11, ugen2.11, as02.11, as12.11, ld2.11,
 * and dis2.11 to the host POSIX OS.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <sys/uio.h>
#include <math.h>

#define TEXT_BASE  0x00400000u
#define TEXT_SIZE  0x00400000u
#define DATA_BASE  0x10000000u
#define DATA_SIZE  0x04000000u
#define STACK_BASE 0x7f000000u
#define STACK_SIZE 0x01000000u

static uint8_t *mem_text;
static uint8_t *mem_data;
static uint8_t *mem_stack;
static uint32_t cur_brk;
static const char *g_sysroot = NULL;
static const char *g_self_exe = NULL;

static inline uint8_t *translate(uint32_t addr) {
    if (addr >= TEXT_BASE && addr < TEXT_BASE + TEXT_SIZE)
        return mem_text + (addr - TEXT_BASE);
    if (addr >= DATA_BASE && addr < DATA_BASE + DATA_SIZE)
        return mem_data + (addr - DATA_BASE);
    if (addr >= STACK_BASE && addr < STACK_BASE + STACK_SIZE)
        return mem_stack + (addr - STACK_BASE);
    fprintf(stderr, "[newsos_run] bad address 0x%08x\n", addr);
    exit(127);
}

static inline uint8_t  rd8 (uint32_t a) { return *translate(a); }
static inline uint16_t rd16(uint32_t a) { uint8_t *p = translate(a); return ((uint16_t)p[0] << 8) | p[1]; }
static inline uint32_t rd32(uint32_t a) { uint8_t *p = translate(a); return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static inline void wr8 (uint32_t a, uint8_t  v) { *translate(a) = v; }
static inline void wr16(uint32_t a, uint16_t v) { uint8_t *p = translate(a); p[0] = v >> 8; p[1] = v; }
static inline void wr32(uint32_t a, uint32_t v) { uint8_t *p = translate(a); p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

static uint32_t gpr[32];
static uint32_t hi, lo;
static uint32_t fpr[32];
static uint32_t fcr31;
static int fcc;

static inline double get_f64(int r) {
    uint64_t bits = ((uint64_t)fpr[r & ~1] << 32) | fpr[(r & ~1) + 1];
    double d; memcpy(&d, &bits, 8); return d;
}
static inline void set_f64(int r, double d) {
    uint64_t bits; memcpy(&bits, &d, 8);
    fpr[r & ~1] = (uint32_t)(bits >> 32);
    fpr[(r & ~1) + 1] = (uint32_t)bits;
}
static inline float get_f32(int r) {
    float f; memcpy(&f, &fpr[r], 4); return f;
}
static inline void set_f32(int r, float f) {
    memcpy(&fpr[r], &f, 4);
}

static void map_path(const char *guest, char *out, size_t outsz) {
    if (g_sysroot && (strncmp(guest, "/usr/", 5) == 0 || strncmp(guest, "/lib/", 5) == 0 || strncmp(guest, "/bin/", 5) == 0)) {
        snprintf(out, outsz, "%s%s", g_sysroot, guest);
    } else {
        snprintf(out, outsz, "%s", guest);
    }
}

static void read_cstr(uint32_t addr, char *buf, size_t sz) {
    size_t i = 0;
    while (i + 1 < sz) {
        uint8_t c = rd8(addr + (uint32_t)i);
        buf[i++] = (char)c;
        if (c == 0) return;
    }
    buf[sz - 1] = 0;
}

static void write_newsos_stat(uint32_t addr, const struct stat *st) {
    uint8_t *p = translate(addr);
    memset(p, 0, 64);
    wr16(addr + 0, (uint16_t)st->st_dev);
    wr32(addr + 4, (uint32_t)st->st_ino);
    wr16(addr + 8, (uint16_t)st->st_mode);
    wr16(addr + 10, (uint16_t)st->st_nlink);
    wr16(addr + 12, (uint16_t)st->st_uid);
    wr16(addr + 14, (uint16_t)st->st_gid);
    wr16(addr + 16, (uint16_t)st->st_rdev);
    wr32(addr + 20, (uint32_t)st->st_size);
    wr32(addr + 24, (uint32_t)st->st_atime);
    wr32(addr + 32, (uint32_t)st->st_mtime);
    wr32(addr + 40, (uint32_t)st->st_ctime);
    wr32(addr + 48, (uint32_t)st->st_blksize);
    wr32(addr + 52, (uint32_t)st->st_blocks);
}

static int map_open_flags(int gflags) {
    int h = gflags & 3;
    if (gflags & 0x0008) h |= O_APPEND;
    if (gflags & 0x0200) h |= O_CREAT;
    if (gflags & 0x0400) h |= O_TRUNC;
    if (gflags & 0x0800) h |= O_EXCL;
    return h;
}

static int do_syscall(uint32_t *out_npc, uint32_t *out_nn) {
    uint32_t num = gpr[2];
    if (num >= 1000) num -= 1000;
    uint32_t a0 = gpr[4], a1 = gpr[5], a2 = gpr[6];
    int64_t ret = 0;
    int err = 0;

    switch (num) {
    case 1: /* exit */
        exit((int)a0);
    case 2: /* fork */
    case 66: /* vfork */ {
        pid_t pid = fork();
        if (pid < 0) { err = errno; break; }
        if (pid == 0) { gpr[2] = 0; gpr[3] = 1; gpr[7] = 0; return 0; }
        gpr[2] = (uint32_t)pid; gpr[3] = 0; gpr[7] = 0; return 0;
    }
    case 3: /* read */ {
        ssize_t r = read((int)a0, translate(a1), (size_t)a2);
        if (r < 0) err = errno; else ret = r;
        break;
    }
    case 4: /* write */ {
        ssize_t r = write((int)a0, translate(a1), (size_t)a2);
        if (r < 0) err = errno; else ret = r;
        break;
    }
    case 5: /* open */ {
        char gp[1024], hp[1024];
        read_cstr(a0, gp, sizeof(gp));
        map_path(gp, hp, sizeof(hp));
        int fd = open(hp, map_open_flags((int)a1), (mode_t)(a2 ? a2 : 0666));
        if (fd < 0) err = errno; else ret = fd;
        break;
    }
    case 6: /* close */ {
        if (close((int)a0) < 0) err = errno; else ret = 0;
        break;
    }
    case 7: /* wait4 */
    case 84: /* wait */ {
        int status = 0;
        pid_t p = (num == 7) ? wait4((pid_t)(int32_t)a0, &status, (int)a2, NULL) : wait(&status);
        if (p < 0) { err = errno; break; }
        if (num == 7 && a1) wr32(a1, (uint32_t)status);
        if (num == 84 && a0) wr32(a0, (uint32_t)status);
        gpr[2] = (uint32_t)p; gpr[3] = (uint32_t)status; gpr[7] = 0;
        return 0;
    }
    case 8: /* creat */ {
        char gp[1024], hp[1024];
        read_cstr(a0, gp, sizeof(gp));
        map_path(gp, hp, sizeof(hp));
        int fd = open(hp, O_WRONLY | O_CREAT | O_TRUNC, (mode_t)(a1 ? a1 : 0666));
        if (fd < 0) err = errno; else ret = fd;
        break;
    }
    case 10: /* unlink */ {
        char gp[1024], hp[1024];
        read_cstr(a0, gp, sizeof(gp));
        map_path(gp, hp, sizeof(hp));
        if (unlink(hp) < 0) err = errno; else ret = 0;
        break;
    }
    case 11: /* execv */
    case 59: /* execve */ {
        char gp[1024], hp[1024];
        read_cstr(a0, gp, sizeof(gp));
        map_path(gp, hp, sizeof(hp));
        char *hargv[256];
        int n = 0;
        hargv[n++] = (char *)g_self_exe;
        if (g_sysroot) { hargv[n++] = "-r"; hargv[n++] = (char *)g_sysroot; }
        hargv[n++] = hp;
        uint32_t ap = a1;
        int idx = 0;
        while (n < 254) {
            uint32_t sptr = rd32(ap);
            if (!sptr) break;
            if (idx > 0) {
                char tmp[1024];
                read_cstr(sptr, tmp, sizeof(tmp));
                hargv[n++] = strdup(tmp);
            }
            ap += 4; idx++;
        }
        hargv[n] = NULL;
        execv(g_self_exe, hargv);
        err = errno;
        break;
    }
    case 17: /* obreak (brk) */ {
        if (a0 >= DATA_BASE && a0 < DATA_BASE + DATA_SIZE) {
            cur_brk = a0;
            ret = 0;
        } else {
            err = ENOMEM;
        }
        break;
    }
    case 19: /* lseek */ {
        off_t r = lseek((int)a0, (off_t)(int32_t)a1, (int)a2);
        if (r < 0) err = errno; else ret = r;
        break;
    }
    case 20: /* getpid */ ret = getpid(); break;
    case 33: /* access */ {
        char gp[1024], hp[1024];
        read_cstr(a0, gp, sizeof(gp));
        map_path(gp, hp, sizeof(hp));
        if (access(hp, (int)a1) < 0) err = errno; else ret = 0;
        break;
    }
    case 37: /* kill */ ret = 0; break;
    case 38: /* stat */
    case 40: /* lstat */ {
        char gp[1024], hp[1024];
        read_cstr(a0, gp, sizeof(gp));
        map_path(gp, hp, sizeof(hp));
        struct stat st;
        if ((num == 38 ? stat(hp, &st) : lstat(hp, &st)) < 0) err = errno;
        else { write_newsos_stat(a1, &st); ret = 0; }
        break;
    }
    case 54: /* ioctl */ err = ENOTTY; break;
    case 60: /* umask */ ret = umask((mode_t)a0); break;
    case 62: /* fstat */ {
        struct stat st;
        if (fstat((int)a0, &st) < 0) err = errno;
        else { write_newsos_stat(a1, &st); ret = 0; }
        break;
    }
    case 64: /* getpagesize */ ret = 4096; break;
    case 81: /* getpgrp */ ret = getpgrp(); break;
    case 83: /* setitimer */ ret = 0; break;
    case 89: /* getdtablesize */ ret = 64; break;
    case 90: /* dup2 */ {
        int r = dup2((int)a0, (int)a1);
        if (r < 0) err = errno; else ret = r;
        break;
    }
    case 103: /* sigreturn */ {
        uint32_t sc = a0;
        uint32_t new_pc = rd32(sc + 8);
        for (int i = 1; i < 32; i++) gpr[i] = rd32(sc + 12 + i * 4);
        lo = rd32(sc + 140);
        hi = rd32(sc + 144);
        if (rd32(sc + 148)) {
            for (int i = 0; i < 32; i++) fpr[i] = rd32(sc + 152 + i * 4);
            fcr31 = rd32(sc + 280);
        }
        *out_npc = new_pc;
        *out_nn  = new_pc + 4;
        return 1;
    }
    case 108: /* sigvec */
    case 109: /* sigblock */
    case 110: /* sigsetmask */
    case 111: /* sigpause */
        ret = 0; break;
    case 112: /* sigstack */
        if (a1) { wr32(a1, 0); wr32(a1 + 4, 0); }
        ret = 0; break;
    case 116: /* gettimeofday */ {
        struct timeval tv; gettimeofday(&tv, NULL);
        if (a0) { wr32(a0, (uint32_t)tv.tv_sec); wr32(a0 + 4, (uint32_t)tv.tv_usec); }
        if (a1) { wr32(a1, 0); wr32(a1 + 4, 0); }
        ret = 0; break;
    }
    case 117: /* getrusage */ {
        if (a1) memset(translate(a1), 0, 72);
        ret = 0; break;
    }
    case 121: /* writev */ {
        struct iovec iov[64];
        int cnt = (int)a2;
        if (cnt > 64) cnt = 64;
        for (int i = 0; i < cnt; i++) {
            uint32_t base = rd32(a1 + i * 8);
            uint32_t len  = rd32(a1 + i * 8 + 4);
            iov[i].iov_base = translate(base);
            iov[i].iov_len  = len;
        }
        ssize_t r = writev((int)a0, iov, cnt);
        if (r < 0) err = errno; else ret = r;
        break;
    }
    case 128: /* rename */ {
        char g0[1024], g1[1024], h0[1024], h1[1024];
        read_cstr(a0, g0, sizeof(g0)); read_cstr(a1, g1, sizeof(g1));
        map_path(g0, h0, sizeof(h0)); map_path(g1, h1, sizeof(h1));
        if (rename(h0, h1) < 0) err = errno; else ret = 0;
        break;
    }
    case 152: /* sysnews */ ret = 0; break;
    default:
        fprintf(stderr, "[newsos_run] unhandled syscall %u (a0=%x a1=%x a2=%x)\n", num, a0, a1, a2);
        err = ENOSYS;
        break;
    }

    if (err) {
        gpr[2] = (uint32_t)err;
        gpr[7] = 1;
    } else {
        gpr[2] = (uint32_t)ret;
        gpr[7] = 0;
    }
    return 0;
}

static uint32_t load_ecoff(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(127); }
    fseek(f, 0, SEEK_END);
    size_t fsz = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(fsz);
    if (!buf || fread(buf, 1, fsz, f) != fsz) { perror("fread"); exit(127); }
    fclose(f);

    uint16_t magic  = (buf[0] << 8) | buf[1];
    uint16_t nscns  = (buf[2] << 8) | buf[3];
    uint16_t opthdr = (buf[16] << 8) | buf[17];
    if (magic != 0x0160) {
        fprintf(stderr, "[newsos_run] %s: not MIPSEB ECOFF (magic=%04x)\n", path, magic);
        exit(127);
    }
    uint32_t entry = ((uint32_t)buf[20+16]<<24)|((uint32_t)buf[20+17]<<16)|((uint32_t)buf[20+18]<<8)|buf[20+19];

    uint32_t max_data_end = DATA_BASE;
    size_t soff = 20 + opthdr;
    for (int i = 0; i < nscns; i++) {
        uint32_t vaddr  = ((uint32_t)buf[soff+12]<<24)|((uint32_t)buf[soff+13]<<16)|((uint32_t)buf[soff+14]<<8)|buf[soff+15];
        uint32_t size   = ((uint32_t)buf[soff+16]<<24)|((uint32_t)buf[soff+17]<<16)|((uint32_t)buf[soff+18]<<8)|buf[soff+19];
        uint32_t scnptr = ((uint32_t)buf[soff+20]<<24)|((uint32_t)buf[soff+21]<<16)|((uint32_t)buf[soff+22]<<8)|buf[soff+23];
        if (size > 0 && vaddr != 0) {
            if (scnptr != 0) memcpy(translate(vaddr), buf + scnptr, size);
            else memset(translate(vaddr), 0, size);
            if (vaddr >= DATA_BASE && vaddr + size > max_data_end)
                max_data_end = vaddr + size;
        }
        soff += 40;
    }
    cur_brk = (max_data_end + 0xfffu) & ~0xfffu;
    free(buf);
    return entry;
}

static uint32_t setup_stack(int argc, char **argv, char **envp) {
    uint32_t sp = STACK_BASE + STACK_SIZE - 0x4000;
    uint32_t strp = sp + 0x1000;
    uint32_t argv_ptrs[256], envp_ptrs[256];
    int envc = 0;
    for (int i = 0; i < argc && i < 255; i++) {
        size_t l = strlen(argv[i]) + 1;
        memcpy(translate(strp), argv[i], l);
        argv_ptrs[i] = strp;
        strp += (uint32_t)((l + 3) & ~3u);
    }
    for (int i = 0; envp[i] && i < 255; i++) {
        size_t l = strlen(envp[i]) + 1;
        memcpy(translate(strp), envp[i], l);
        envp_ptrs[envc++] = strp;
        strp += (uint32_t)((l + 3) & ~3u);
    }
    uint32_t p = sp;
    wr32(p, (uint32_t)argc); p += 4;
    for (int i = 0; i < argc; i++) { wr32(p, argv_ptrs[i]); p += 4; }
    wr32(p, 0); p += 4;
    for (int i = 0; i < envc; i++) { wr32(p, envp_ptrs[i]); p += 4; }
    wr32(p, 0);
    return sp;
}

static void run_cpu(uint32_t pc) {
    uint32_t next_pc = pc + 4;
    for (;;) {
        gpr[0] = 0;
        uint32_t w = rd32(pc);
        uint32_t npc = next_pc;
        uint32_t nn = npc + 4;

        uint32_t op = w >> 26;
        uint32_t rs = (w >> 21) & 31;
        uint32_t rt = (w >> 16) & 31;
        uint32_t rd = (w >> 11) & 31;
        uint32_t sh = (w >> 6) & 31;
        uint32_t fn = w & 63;
        int32_t simm = (int16_t)(w & 0xffff);
        uint32_t uimm = w & 0xffff;

        switch (op) {
        case 0:
            switch (fn) {
            case 0x00: gpr[rd] = gpr[rt] << sh; break;
            case 0x02: gpr[rd] = gpr[rt] >> sh; break;
            case 0x03: gpr[rd] = (uint32_t)((int32_t)gpr[rt] >> sh); break;
            case 0x04: gpr[rd] = gpr[rt] << (gpr[rs] & 31); break;
            case 0x06: gpr[rd] = gpr[rt] >> (gpr[rs] & 31); break;
            case 0x07: gpr[rd] = (uint32_t)((int32_t)gpr[rt] >> (gpr[rs] & 31)); break;
            case 0x08: nn = gpr[rs]; break;
            case 0x09: { uint32_t t = gpr[rs]; gpr[rd] = pc + 8; nn = t; break; }
            case 0x0c: do_syscall(&npc, &nn); break;
            case 0x0d: fprintf(stderr, "[newsos_run] break %u at 0x%08x\n", (w>>6)&0xfffff, pc); exit(126);
            case 0x10: gpr[rd] = hi; break;
            case 0x11: hi = gpr[rs]; break;
            case 0x12: gpr[rd] = lo; break;
            case 0x13: lo = gpr[rs]; break;
            case 0x18: { int64_t r = (int64_t)(int32_t)gpr[rs] * (int64_t)(int32_t)gpr[rt]; lo = (uint32_t)r; hi = (uint32_t)(r >> 32); break; }
            case 0x19: { uint64_t r = (uint64_t)gpr[rs] * (uint64_t)gpr[rt]; lo = (uint32_t)r; hi = (uint32_t)(r >> 32); break; }
            case 0x1a: if (gpr[rt]) { int32_t a = (int32_t)gpr[rs], b = (int32_t)gpr[rt]; if (a == INT32_MIN && b == -1) { lo = (uint32_t)INT32_MIN; hi = 0; } else { lo = (uint32_t)(a / b); hi = (uint32_t)(a % b); } } break;
            case 0x1b: if (gpr[rt]) { lo = gpr[rs] / gpr[rt]; hi = gpr[rs] % gpr[rt]; } break;
            case 0x20: case 0x21: gpr[rd] = gpr[rs] + gpr[rt]; break;
            case 0x22: case 0x23: gpr[rd] = gpr[rs] - gpr[rt]; break;
            case 0x24: gpr[rd] = gpr[rs] & gpr[rt]; break;
            case 0x25: gpr[rd] = gpr[rs] | gpr[rt]; break;
            case 0x26: gpr[rd] = gpr[rs] ^ gpr[rt]; break;
            case 0x27: gpr[rd] = ~(gpr[rs] | gpr[rt]); break;
            case 0x2a: gpr[rd] = ((int32_t)gpr[rs] < (int32_t)gpr[rt]) ? 1 : 0; break;
            case 0x2b: gpr[rd] = (gpr[rs] < gpr[rt]) ? 1 : 0; break;
            default: fprintf(stderr, "[newsos_run] bad special %02x at %08x\n", fn, pc); exit(125);
            }
            break;
        case 1:
            switch (rt) {
            case 0: if ((int32_t)gpr[rs] < 0) nn = npc + (uint32_t)(simm << 2); break;
            case 1: if ((int32_t)gpr[rs] >= 0) nn = npc + (uint32_t)(simm << 2); break;
            case 16: gpr[31] = pc + 8; if ((int32_t)gpr[rs] < 0) nn = npc + (uint32_t)(simm << 2); break;
            case 17: gpr[31] = pc + 8; if ((int32_t)gpr[rs] >= 0) nn = npc + (uint32_t)(simm << 2); break;
            default: fprintf(stderr, "[newsos_run] bad regimm %u at %08x\n", rt, pc); exit(125);
            }
            break;
        case 2: nn = (npc & 0xf0000000u) | ((w & 0x03ffffffu) << 2); break;
        case 3: gpr[31] = pc + 8; nn = (npc & 0xf0000000u) | ((w & 0x03ffffffu) << 2); break;
        case 4: if (gpr[rs] == gpr[rt]) nn = npc + (uint32_t)(simm << 2); break;
        case 5: if (gpr[rs] != gpr[rt]) nn = npc + (uint32_t)(simm << 2); break;
        case 6: if ((int32_t)gpr[rs] <= 0) nn = npc + (uint32_t)(simm << 2); break;
        case 7: if ((int32_t)gpr[rs] > 0) nn = npc + (uint32_t)(simm << 2); break;
        case 8: case 9: gpr[rt] = gpr[rs] + (uint32_t)simm; break;
        case 10: gpr[rt] = ((int32_t)gpr[rs] < simm) ? 1 : 0; break;
        case 11: gpr[rt] = (gpr[rs] < (uint32_t)simm) ? 1 : 0; break;
        case 12: gpr[rt] = gpr[rs] & uimm; break;
        case 13: gpr[rt] = gpr[rs] | uimm; break;
        case 14: gpr[rt] = gpr[rs] ^ uimm; break;
        case 15: gpr[rt] = uimm << 16; break;
        case 17: {
            uint32_t fs = rd, fd = sh, ft = rt;
            switch (rs) {
            case 0: gpr[rt] = fpr[fs]; break;
            case 2: gpr[rt] = (fs == 31) ? fcr31 : 0; break;
            case 4: fpr[fs] = gpr[rt]; break;
            case 6: if (fs == 31) fcr31 = gpr[rt]; break;
            case 8:
                if ((rt == 0 && !fcc) || (rt == 1 && fcc))
                    nn = npc + (uint32_t)(simm << 2);
                break;
            case 16: {
                float a = get_f32(fs), b = get_f32(ft);
                switch (fn) {
                case 0: set_f32(fd, a + b); break;
                case 1: set_f32(fd, a - b); break;
                case 2: set_f32(fd, a * b); break;
                case 3: set_f32(fd, a / b); break;
                case 5: set_f32(fd, fabsf(a)); break;
                case 6: fpr[fd] = fpr[fs]; break;
                case 7: set_f32(fd, -a); break;
                case 33: set_f64(fd, (double)a); break;
                case 36: fpr[fd] = (uint32_t)(int32_t)a; break;
                default:
                    if ((fn & 0x30) == 0x30) {
                        int lt = (a < b), eq = (a == b), un = isnan(a) || isnan(b);
                        fcc = ((fn & 4) && lt) || ((fn & 2) && eq) || ((fn & 1) && un);
                    } else { fprintf(stderr, "[newsos_run] bad cop1.s fn %u at %08x\n", fn, pc); exit(125); }
                }
                break;
            }
            case 17: {
                double a = get_f64(fs), b = get_f64(ft);
                switch (fn) {
                case 0: set_f64(fd, a + b); break;
                case 1: set_f64(fd, a - b); break;
                case 2: set_f64(fd, a * b); break;
                case 3: set_f64(fd, a / b); break;
                case 5: set_f64(fd, fabs(a)); break;
                case 6: set_f64(fd, a); break;
                case 7: set_f64(fd, -a); break;
                case 32: set_f32(fd, (float)a); break;
                case 36: fpr[fd] = (uint32_t)(int32_t)a; break;
                default:
                    if ((fn & 0x30) == 0x30) {
                        int lt = (a < b), eq = (a == b), un = isnan(a) || isnan(b);
                        fcc = ((fn & 4) && lt) || ((fn & 2) && eq) || ((fn & 1) && un);
                    } else { fprintf(stderr, "[newsos_run] bad cop1.d fn %u at %08x\n", fn, pc); exit(125); }
                }
                break;
            }
            case 20: {
                int32_t a = (int32_t)fpr[fs];
                if (fn == 32) set_f32(fd, (float)a);
                else if (fn == 33) set_f64(fd, (double)a);
                else { fprintf(stderr, "[newsos_run] bad cop1.w fn %u at %08x\n", fn, pc); exit(125); }
                break;
            }
            default: fprintf(stderr, "[newsos_run] bad cop1 rs %u at %08x\n", rs, pc); exit(125);
            }
            break;
        }
        case 32: gpr[rt] = (uint32_t)(int32_t)(int8_t)rd8(gpr[rs] + (uint32_t)simm); break;
        case 33: gpr[rt] = (uint32_t)(int32_t)(int16_t)rd16(gpr[rs] + (uint32_t)simm); break;
        case 34: {
            uint32_t a = gpr[rs] + (uint32_t)simm;
            uint32_t v = rd32(a & ~3u);
            int s = (a & 3) * 8;
            uint32_t mask = (s == 0) ? 0u : (0xffffffffu >> (32 - s));
            gpr[rt] = (gpr[rt] & mask) | (v << s);
            break;
        }
        case 35: gpr[rt] = rd32(gpr[rs] + (uint32_t)simm); break;
        case 36: gpr[rt] = rd8(gpr[rs] + (uint32_t)simm); break;
        case 37: gpr[rt] = rd16(gpr[rs] + (uint32_t)simm); break;
        case 38: {
            uint32_t a = gpr[rs] + (uint32_t)simm;
            uint32_t v = rd32(a & ~3u);
            int s = (3 - (a & 3)) * 8;
            uint32_t mask = (s == 0) ? 0u : (0xffffffffu << (32 - s));
            gpr[rt] = (gpr[rt] & mask) | (v >> s);
            break;
        }
        case 40: wr8(gpr[rs] + (uint32_t)simm, (uint8_t)gpr[rt]); break;
        case 41: wr16(gpr[rs] + (uint32_t)simm, (uint16_t)gpr[rt]); break;
        case 42: {
            uint32_t a = gpr[rs] + (uint32_t)simm;
            uint32_t v = rd32(a & ~3u);
            int s = (a & 3) * 8;
            uint32_t mask = (s == 0) ? 0u : (0xffffffffu << (32 - s));
            wr32(a & ~3u, (v & mask) | (gpr[rt] >> s));
            break;
        }
        case 43: wr32(gpr[rs] + (uint32_t)simm, gpr[rt]); break;
        case 46: {
            uint32_t a = gpr[rs] + (uint32_t)simm;
            uint32_t v = rd32(a & ~3u);
            int s = (3 - (a & 3)) * 8;
            uint32_t mask = (s == 0) ? 0u : (0xffffffffu >> (32 - s));
            wr32(a & ~3u, (v & mask) | (gpr[rt] << s));
            break;
        }
        case 49: fpr[rt] = rd32(gpr[rs] + (uint32_t)simm); break;
        case 57: wr32(gpr[rs] + (uint32_t)simm, fpr[rt]); break;
        default:
            fprintf(stderr, "[newsos_run] bad opcode %u (w=%08x) at 0x%08x\n", op, w, pc);
            exit(125);
        }

        pc = npc;
        next_pc = nn;
    }
}

int main(int argc, char **argv, char **envp) {
    g_self_exe = argv[0];
    int argi = 1;
    if (argi + 2 <= argc && strcmp(argv[argi], "-r") == 0) {
        g_sysroot = argv[argi + 1];
        argi += 2;
    }
    if (argi >= argc) {
        fprintf(stderr, "Usage: %s [-r sysroot] <ecoff_binary> [args...]\n", argv[0]);
        return 1;
    }
    mem_text  = calloc(1, TEXT_SIZE);
    mem_data  = calloc(1, DATA_SIZE);
    mem_stack = calloc(1, STACK_SIZE);

    uint32_t entry = load_ecoff(argv[argi]);
    gpr[29] = setup_stack(argc - argi, argv + argi, envp);
    run_cpu(entry);
    return 0;
}
