#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psputility.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("ZeldaMinishLauncher", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(2048);

#define APP_DIR_FALLBACK   "ms0:/PSP/GAME/ZeldaMinishCap"
#define MAX_CANDIDATES     8
#define GBA_HEADER_SIZE    0xC0
#define SAVEDATA_RESERVE   (2048 * 1024)

typedef enum {
    VERDICT_INVALID = 0,
    VERDICT_SIZE_ONLY,
    VERDICT_TITLE,
    VERDICT_EXACT
} Verdict;

typedef struct {
    char path[256];
    char title[13];
    char code[5];
    unsigned int size;
    unsigned char hdr_ok;
    unsigned char checksum_ok;
    Verdict verdict;
} RomInfo;

static int exit_callback(int arg1, int arg2, void *common)
{
    (void)arg1;
    (void)arg2;
    (void)common;
    sceKernelExitGame();
    return 0;
}

static int callback_thread(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static void setup_callbacks(void)
{
    int thid = sceKernelCreateThread("update_thread", callback_thread,
                                     0x11, 0xFA0, 0, 0);
    if (thid >= 0)
        sceKernelStartThread(thid, 0, 0);
}

static int ci_contains(const char *hay, const char *needle)
{
    size_t nl = strlen(needle);
    if (nl == 0)
        return 1;
    for (const char *p = hay; *p; ++p) {
        size_t i = 0;
        while (i < nl && p[i] &&
               tolower((unsigned char)p[i]) ==
               tolower((unsigned char)needle[i]))
            i++;
        if (i == nl)
            return 1;
    }
    return 0;
}

static int gba_checksum_ok(const unsigned char *hdr)
{
    unsigned int sum = 0;
    for (int i = 0xA0; i <= 0xBC; i++)
        sum += hdr[i];
    return ((sum + 0x19) & 0xFF) == 0;
}

static void clean_title(const unsigned char *raw, char out[13])
{
    int n = 0;
    for (int i = 0; i < 12; i++) {
        unsigned char c = raw[i];
        if (c == 0)
            break;
        out[n++] = (c >= 32 && c < 127) ? (char)c : '.';
    }
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '.'))
        n--;
    out[n] = 0;
}

static Verdict classify(const RomInfo *ri)
{
    if (strcmp(ri->code, "BZME") == 0 ||
        strcmp(ri->code, "BZMP") == 0 ||
        strcmp(ri->code, "BZMJ") == 0)
        return VERDICT_EXACT;

    if (ci_contains(ri->title, "ZELDA") &&
        (ci_contains(ri->title, "MINISH") || ci_contains(ri->title, "CAP") ||
         ci_contains(ri->title, "MC")))
        return VERDICT_TITLE;

    if (ri->size == 16u * 1024u * 1024u ||
        ri->size == 32u * 1024u * 1024u)
        return VERDICT_SIZE_ONLY;

    return VERDICT_INVALID;
}

static int read_rom_info(const char *path, RomInfo *ri)
{
    unsigned char hdr[GBA_HEADER_SIZE];

    memset(ri, 0, sizeof(*ri));

    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0)
        return 0;

    int n = sceIoRead(fd, hdr, GBA_HEADER_SIZE);
    SceOff sz = sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoClose(fd);

    if (n < GBA_HEADER_SIZE || sz < 0)
        return 0;

    snprintf(ri->path, sizeof(ri->path), "%s", path);
    clean_title(hdr + 0xA0, ri->title);

    memcpy(ri->code, hdr + 0xAC, 4);
    ri->code[4] = 0;
    for (int i = 0; i < 4; i++)
        if (!isprint((unsigned char)ri->code[i]))
            ri->code[i] = '.';

    ri->size = (unsigned int)sz;
    ri->checksum_ok = (unsigned char)gba_checksum_ok(hdr);
    ri->hdr_ok = (hdr[0xB3] == 0x96) || ri->checksum_ok;
    ri->verdict = classify(ri);
    return 1;
}

static int has_gba_ext(const char *name)
{
    size_t n = strlen(name);
    if (n <= 4 || name[n - 4] != '.')
        return 0;
    return tolower((unsigned char)name[n - 3]) == 'g' &&
           tolower((unsigned char)name[n - 2]) == 'b' &&
           tolower((unsigned char)name[n - 1]) == 'a';
}

static int scan_dir(const char *dir, RomInfo *list, int *count, int max)
{
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return -1;

    SceIoDirent ent;
    while (*count < max) {
        memset(&ent, 0, sizeof(ent));
        if (sceIoDread(dfd, &ent) <= 0)
            break;

        if (ent.d_stat.st_mode & FIO_S_IFDIR)
            continue;
        if (!has_gba_ext(ent.d_name))
            continue;

        char full[256];
        snprintf(full, sizeof(full), "%s/%s", dir, ent.d_name);

        RomInfo ri;
        if (read_rom_info(full, &ri))
            list[(*count)++] = ri;
    }

    sceIoDclose(dfd);
    return 0;
}

static void app_directory(int argc, char **argv, char *out, size_t cap)
{
    out[0] = 0;

    if (argc > 0 && argv[0]) {
        strncpy(out, argv[0], cap - 1);
        out[cap - 1] = 0;
        char *slash = strrchr(out, '/');
        if (slash)
            *slash = 0;
    }

    if (strncmp(out, "ms0:", 4) != 0 && strncmp(out, "ef0:", 4) != 0) {
        strncpy(out, APP_DIR_FALLBACK, cap - 1);
        out[cap - 1] = 0;
    }
}

static const char *verdict_name(Verdict v)
{
    switch (v) {
    case VERDICT_EXACT:     return "EXACT";
    case VERDICT_TITLE:     return "TITLE";
    case VERDICT_SIZE_ONLY: return "SIZE";
    default:                return "INVALID";
    }
}

static int best_candidate(const RomInfo *list, int count)
{
    int best = -1;
    for (int i = 0; i < count; i++)
        if (best < 0 || list[i].verdict > list[best].verdict)
            best = i;
    return best;
}

static void print_rom_line(const RomInfo *ri, int index)
{
    char sizebuf[16];
    if (ri->size >= 1024u * 1024u)
        snprintf(sizebuf, sizeof(sizebuf), "%u.%u MB",
                 ri->size / (1024u * 1024u),
                 (ri->size % (1024u * 1024u)) * 10u / (1024u * 1024u));
    else
        snprintf(sizebuf, sizeof(sizebuf), "%u KB", ri->size / 1024u);

    pspDebugScreenPrintf("[%d] %-7s %-6s %-4s %-12s %s\n",
                         index + 1,
                         verdict_name(ri->verdict),
                         ri->checksum_ok ? "OK" : "FIX",
                         ri->code,
                         ri->title,
                         sizebuf);
    pspDebugScreenPrintf("    %s\n", ri->path);
}

static void draw_frame(void)
{
    pspDebugScreenSetBackColor(0x00201008);
    pspDebugScreenSetTextColor(0x00FFFFFF);
    pspDebugScreenClear();
    pspDebugScreenSetXY(0, 0);

    pspDebugScreenPrintf("============================================================\n");
    pspDebugScreenPrintf("   THE LEGEND OF ZELDA : THE MINISH CAP\n");
    pspDebugScreenPrintf("   PSP NATIVE LAUNCHER  -  MODULE 1 : ROM CHECK\n");
    pspDebugScreenPrintf("============================================================\n");
    pspDebugScreenPrintf("\n");
}

int main(int argc, char *argv[])
{
    setup_callbacks();
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    char appdir[256];
    app_directory(argc, argv, appdir, sizeof(appdir));

    RomInfo list[MAX_CANDIDATES];
    int count = 0;
    int scanned_app = 0;
    int scanned_rom = 0;
    int best = -1;

    for (;;) {
        count = 0;
        scanned_app = 0;
        scanned_rom = 0;

        scan_dir(appdir, list, &count, MAX_CANDIDATES);
        scanned_app = 1;

        char romdir[300];
        snprintf(romdir, sizeof(romdir), "%s/rom", appdir);
        if (scan_dir(romdir, list, &count, MAX_CANDIDATES) == 0)
            scanned_rom = 1;

        best = best_candidate(list, count);

        draw_frame();

        int free_now = sceKernelTotalFreeMemSize();
        int max_blk = sceKernelMaxFreeMemSize();

        pspDebugScreenPrintf("APP DIR : %s\n", appdir);
        pspDebugScreenPrintf("SCAN    : app=%s  rom=%s\n",
                             scanned_app ? "yes" : "no",
                             scanned_rom ? "yes" : "no");
        pspDebugScreenPrintf("RAM     : free %d KB  largest block %d KB\n",
                             free_now / 1024, max_blk / 1024);
        pspDebugScreenPrintf("RESERVE : %d KB kept for sceUtilitySavedata\n",
                             SAVEDATA_RESERVE / 1024);
        pspDebugScreenPrintf("AFTER   : %d KB would stay free\n",
                             (free_now - SAVEDATA_RESERVE) / 1024);
        pspDebugScreenPrintf("\n");

        if (count == 0) {
            pspDebugScreenSetTextColor(0x006060FF);
            pspDebugScreenPrintf("NO .gba FILE FOUND\n\n");
            pspDebugScreenSetTextColor(0x00FFFFFF);
            pspDebugScreenPrintf("Put your legally dumped ROM here:\n");
            pspDebugScreenPrintf("  %s/rom/\n", appdir);
            pspDebugScreenPrintf("or next to EBOOT.PBP:\n");
            pspDebugScreenPrintf("  %s/\n\n", appdir);
            pspDebugScreenPrintf("Any *.gba name is accepted.\n");
            pspDebugScreenPrintf("Checked: BZME / BZMP / BZMJ headers,\n");
            pspDebugScreenPrintf("ZELDA MINISH title, 16/32 MB images.\n");
        } else {
            pspDebugScreenPrintf("CANDIDATES : %d\n\n", count);
            for (int i = 0; i < count; i++)
                print_rom_line(&list[i], i);

            pspDebugScreenPrintf("\n");
            if (list[best].verdict == VERDICT_INVALID) {
                pspDebugScreenSetTextColor(0x006060FF);
                pspDebugScreenPrintf("BEST MATCH REJECTED: not a Minish Cap image\n");
            } else if (list[best].verdict == VERDICT_SIZE_ONLY) {
                pspDebugScreenSetTextColor(0x0000D0FF);
                pspDebugScreenPrintf("TRANSLATION/HACK ACCEPTED (16/32 MB match)\n");
                pspDebugScreenPrintf("ROM READY: %s\n", list[best].path);
            } else if (list[best].verdict == VERDICT_TITLE) {
                pspDebugScreenSetTextColor(0x0000D0FF);
                pspDebugScreenPrintf("TRANSLATION/HACK ACCEPTED (title match)\n");
                pspDebugScreenPrintf("ROM READY: %s\n", list[best].path);
            } else {
                pspDebugScreenSetTextColor(0x0000FF80);
                pspDebugScreenPrintf("ROM READY: %s\n", list[best].path);
            }
            pspDebugScreenSetTextColor(0x00FFFFFF);
        }

        pspDebugScreenPrintf("\n------------------------------------------------------------\n");
        pspDebugScreenPrintf("X = rescan    START = exit\n");

        SceCtrlData pad;
        unsigned int old = 0;
        int leave = 0;
        for (;;) {
            sceCtrlReadBufferPositive(&pad, 1);
            unsigned int pressed = pad.Buttons & ~old;
            old = pad.Buttons;

            if (pressed & PSP_CTRL_START) {
                leave = 1;
                break;
            }
            if (pressed & PSP_CTRL_CROSS)
                break;

            sceKernelDelayThread(20000);
        }

        if (leave)
            break;
    }

    sceKernelExitGame();
    return 0;
}
