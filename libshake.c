#define _GNU_SOURCE
#include <android/log.h>
#include <dlfcn.h>
#include <link.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "SHAKE", __VA_ARGS__)

/* yanig ng camera kapag free throw -- puwedeng baguhin */
#define SHAKE_POWER  0.4f
#define SHAKE_TIME   0.5f
#define SHAKE_EVERY  0.4    /* segundo bago ulitin */
#define CLUTCH_SECS  120.0f /* huling ilang segundo ng quarter = clutch */
#define CLUTCH_MULT  2.0f   /* lakas ng yanig sa clutch */
#define DUNK_POWER   0.9f   /* yanig sa dunk */
#define DUNK_TIME    0.6f

static _Bool (*ft_active)(void);
static int (*in_game)(void);
static void (*start_shake)(float, float);
static _Bool (*dunk_playing)(void);
static float (*time_left)(void);
static unsigned (*real_swap)(void *, void *);

/* on/off: Android/data/<package>/files/shake.cfg  ("1" = on, "0" = off) */
static int enabled = 1;
static void read_cfg(double now) {
    static double last = -10;
    static char path[256];
    if (now - last < 2.0) return;
    last = now;
    if (!path[0]) {
        char pkg[128] = {0};
        FILE *f = fopen("/proc/self/cmdline", "r");
        if (f) { fread(pkg, 1, sizeof pkg - 1, f); fclose(f); }
        snprintf(path, sizeof path, "/sdcard/Android/data/%s/files", pkg);
        mkdir(path, 0770);
        strncat(path, "/shake.cfg", sizeof path - strlen(path) - 1);
        if (access(path, F_OK) && (f = fopen(path, "w"))) { fputs("1", f); fclose(f); }
    }
    FILE *f = fopen(path, "r");
    if (f) { int c = fgetc(f); fclose(f); enabled = (c != '0'); }
}

static unsigned my_swap(void *dpy, void *surf) {
    static double last;
    static _Bool was_dunk;
    if (!ft_active) {
        void *h = dlopen("libnba2k20_clean_opt.so", RTLD_NOW | RTLD_NOLOAD);
        if (h) {
            in_game = dlsym(h, "_Z17Game_IsInProgressv");
            start_shake = dlsym(h, "_ZN13CAMERA_SYSTEM10StartShakeEff");
            ft_active = dlsym(h, "_Z21CWD_IsFreeThrowActivev");
            dunk_playing = dlsym(h, "_Z30Stadium_IsDunkAnimationPlayingv");
            time_left = dlsym(h, "_Z29REF_GetTimeRemainingInQuarterv");
        }
    }
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    double now = ts.tv_sec + ts.tv_nsec / 1e9;
    read_cfg(now);
    if (enabled && start_shake && in_game && in_game()) {
        /* clutch: mas malakas ang yanig sa huling minuto ng quarter */
        float mult = 1.0f;
        if (time_left) { float t = time_left(); if (t > 0 && t < CLUTCH_SECS) mult = CLUTCH_MULT; }
        /* dunk: isang yanig bawat dunk */
        _Bool dunk = dunk_playing && dunk_playing();
        if (dunk && !was_dunk) { start_shake(DUNK_POWER * mult, DUNK_TIME); LOG("dunk shake x%.1f", mult); }
        was_dunk = dunk;
        /* free throw: paulit-ulit na yanig habang nasa linya */
        if (ft_active && ft_active() && now - last >= SHAKE_EVERY) {
            last = now;
            start_shake(SHAKE_POWER * mult, SHAKE_TIME);
            LOG("free throw shake x%.1f", mult);
        }
    }
    return real_swap(dpy, surf);
}

static int hook(struct dl_phdr_info *info, size_t size, void *arg) {
    if (!info->dlpi_name || !strstr(info->dlpi_name, "libnba2k20")) return 0;
    const ElfW(Dyn) *d = 0;
    for (int i = 0; i < info->dlpi_phnum; i++)
        if (info->dlpi_phdr[i].p_type == PT_DYNAMIC)
            d = (const void *)(info->dlpi_addr + info->dlpi_phdr[i].p_vaddr);
    if (!d) return 0;
    const ElfW(Sym) *sym = 0; const char *str = 0;
    ElfW(Rela) *rel = 0; size_t sz = 0;
    for (; d->d_tag != DT_NULL; d++) {
        uintptr_t a = info->dlpi_addr + d->d_un.d_ptr;
        if (d->d_tag == DT_SYMTAB) sym = (const void *)a;
        if (d->d_tag == DT_STRTAB) str = (const void *)a;
        if (d->d_tag == DT_JMPREL) rel = (void *)a;
        if (d->d_tag == DT_PLTRELSZ) sz = d->d_un.d_val;
    }
    if (!sym || !str || !rel) return 0;
    for (size_t i = 0; i < sz / sizeof *rel; i++) {
        if (strcmp(str + sym[ELF64_R_SYM(rel[i].r_info)].st_name, "eglSwapBuffers")) continue;
        void **slot = (void **)(info->dlpi_addr + rel[i].r_offset);
        uintptr_t page = (uintptr_t)slot & ~((uintptr_t)sysconf(_SC_PAGESIZE) - 1);
        if (mprotect((void *)page, sysconf(_SC_PAGESIZE), PROT_READ | PROT_WRITE)) return 1;
        real_swap = (unsigned (*)(void *, void *))*slot;
        *slot = (void *)my_swap;
        LOG("hook OK");
        return 1;
    }
    return 1;
}

__attribute__((constructor)) static void init(void) {
    LOG("libshake loaded");
    dl_iterate_phdr(hook, 0);
}
