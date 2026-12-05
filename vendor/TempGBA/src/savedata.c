#include "common.h"

#include <psputility.h>
#include <psputility_sysparam.h>
#include <pspgu.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psprtc.h>
#include <pspiofilemgr.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "savedata_icon.h"

#define SAVEDATA_GAME_NAME   "ZELDATMC0"
#define SAVEDATA_DATA_CAP    (768 * 1024)
#define SAVEDATA_MAX_STATE   (768 * 1024)
#define SAVEDATA_MAGIC       0x4154535AU

static void *savedata_reserve = NULL;
static u32 savedata_reserve_size = 0;

static char savedata_names[6][20] =
{
  "0000", "0001", "0002", "0003", "0004", ""
};

static PspUtilitySavedataListSaveNewData savedata_new_data;

static void savedata_free_reserve(void)
{
  if (savedata_reserve != NULL)
  {
    free(savedata_reserve);
    savedata_reserve = NULL;
  }

  savedata_reserve_size = 0;
}

static void savedata_alloc_reserve(void)
{
  static const u32 sizes[] =
  {
    2560 * 1024, 2048 * 1024, 1536 * 1024, 1024 * 1024
  };

  int i;

  savedata_free_reserve();

  for (i = 0; i < 4; i++)
  {
    savedata_reserve = malloc(sizes[i]);

    if (savedata_reserve != NULL)
    {
      savedata_reserve_size = sizes[i];
      return;
    }
  }
}

static int savedata_file_size(const char *path)
{
  SceIoStat stat;

  if (sceIoGetstat(path, &stat) < 0)
    return -1;

  return (int)stat.st_size;
}

static int savedata_read_file(const char *path, void *buffer, int capacity)
{
  SceUID fd;
  int size;

  fd = sceIoOpen(path, PSP_O_RDONLY, 0);

  if (fd < 0)
    return -1;

  size = sceIoRead(fd, buffer, capacity);
  sceIoClose(fd);

  return size;
}

static int savedata_write_file(const char *path, const void *buffer, int size)
{
  SceUID fd;
  int written;

  fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);

  if (fd < 0)
    return -1;

  written = sceIoWrite(fd, buffer, size);
  sceIoClose(fd);

  return written;
}

static void savedata_make_title(char *out, size_t capacity)
{
  ScePspDateTime now;

  sceRtcGetCurrentClockLocalTime(&now);

  snprintf(out, capacity, "Minish Cap %02d.%02d %02d:%02d",
           now.day, now.month, now.hour, now.minute);
}

static int savedata_make_pic(const char *path, u16 *screen)
{
  u16 *shot;
  int x, y;
  int result;

  shot = (u16 *)malloc(480 * 272 * 2);

  if (shot == NULL)
    return -1;

  for (y = 0; y < 272; y++)
  {
    int sy = (y * GBA_SCREEN_HEIGHT) / 272;

    for (x = 0; x < 480; x++)
    {
      int sx = (x * GBA_SCREEN_WIDTH) / 480;
      shot[(y * 480) + x] = screen[(sy * GBA_SCREEN_WIDTH) + sx];
    }
  }

  result = save_png_ex(path, shot, 480, 272, 480);

  free(shot);

  return result;
}

static int savedata_pack_state(const char *raw_path, void *out, int out_cap)
{
  int raw_size = savedata_file_size(raw_path);
  u8 *raw;
  u32 magic = SAVEDATA_MAGIC;
  uLongf compressed;
  int result;

  if ((raw_size <= 0) || (raw_size > SAVEDATA_MAX_STATE))
    return -1;

  raw = (u8 *)malloc(raw_size);

  if (raw == NULL)
    return -1;

  if (savedata_read_file(raw_path, raw, raw_size) != raw_size)
  {
    free(raw);
    return -1;
  }

  memcpy(out, &magic, 4);
  memcpy((u8 *)out + 4, &raw_size, 4);

  compressed = out_cap - 8;

  if (compress2((Bytef *)out + 8, &compressed, raw, raw_size, Z_BEST_SPEED) != Z_OK)
  {
    free(raw);
    return -1;
  }

  free(raw);

  result = 8 + (int)compressed;

  return result;
}

static int savedata_unpack_state(const void *in, int in_size, const char *raw_path)
{
  u32 magic;
  u32 raw_size;
  u8 *raw;
  uLongf raw_len;
  int written;

  if (in_size < 8)
    return -1;

  memcpy(&magic, in, 4);
  memcpy(&raw_size, (const u8 *)in + 4, 4);

  if ((magic != SAVEDATA_MAGIC) || (raw_size == 0) || (raw_size > SAVEDATA_MAX_STATE))
    return -1;

  raw = (u8 *)malloc(raw_size);

  if (raw == NULL)
    return -1;

  raw_len = raw_size;

  if ((uncompress(raw, &raw_len, (const Bytef *)in + 8, in_size - 8) != Z_OK) ||
      (raw_len != raw_size))
  {
    free(raw);
    return -1;
  }

  written = savedata_write_file(raw_path, raw, raw_size);

  free(raw);

  return (written == (int)raw_size) ? 0 : -1;
}

static void savedata_fill_param(SceUtilitySavedataParam *param, int mode,
                                void *data, int data_capacity, int data_size,
                                void *pic, int pic_size, int is_save)
{
  char title[128];

  memset(param, 0, sizeof(SceUtilitySavedataParam));

  param->base.size = sizeof(SceUtilitySavedataParam);

  {
    int language = PSP_SYSTEMPARAM_LANGUAGE_ENGLISH;
    int button_swap = PSP_UTILITY_ACCEPT_CROSS;

    sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &language);
    sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_UNKNOWN, &button_swap);

    param->base.language = language;
    param->base.buttonSwap = button_swap;
  }
  param->base.graphicsThread = 0x11;
  param->base.accessThread = 0x13;
  param->base.fontThread = 0x12;
  param->base.soundThread = 0x10;

  param->mode = mode;
  param->overwrite = 1;
  memcpy(param->key, "QTAK319JQKJ952H", sizeof(param->key));

  strncpy(param->gameName, SAVEDATA_GAME_NAME, sizeof(param->gameName) - 1);
  strncpy(param->saveName, "0000", sizeof(param->saveName) - 1);
  param->saveNameList = savedata_names;

  strncpy(param->fileName, "DATA.BIN", sizeof(param->fileName) - 1);

  param->dataBuf = data;
  param->dataBufSize = data_capacity;
  param->dataSize = data_size;

  savedata_make_title(title, sizeof(title));

  strncpy(param->sfoParam.title, "The Legend of Zelda: The Minish Cap",
          sizeof(param->sfoParam.title) - 1);
  strncpy(param->sfoParam.savedataTitle, title,
          sizeof(param->sfoParam.savedataTitle) - 1);
  strncpy(param->sfoParam.detail, "PSP Edition - native save state",
          sizeof(param->sfoParam.detail) - 1);
  param->sfoParam.parentalLevel = 1;

  param->icon0FileData.buf = (void *)savedata_icon;
  param->icon0FileData.bufSize = SAVEDATA_ICON_SIZE;
  param->icon0FileData.size = SAVEDATA_ICON_SIZE;

  if ((is_save != 0) && (pic != NULL) && (pic_size > 0))
  {
    param->pic1FileData.buf = pic;
    param->pic1FileData.bufSize = pic_size;
    param->pic1FileData.size = pic_size;
  }

  param->icon1FileData.buf = NULL;
  param->snd0FileData.buf = NULL;

  param->newData = NULL;

  if (is_save != 0)
  {
    memset(&savedata_new_data, 0, sizeof(savedata_new_data));
    savedata_new_data.title = "New Save";
    savedata_new_data.icon0.buf = (void *)savedata_icon;
    savedata_new_data.icon0.bufSize = SAVEDATA_ICON_SIZE;
    savedata_new_data.icon0.size = SAVEDATA_ICON_SIZE;

    param->newData = &savedata_new_data;
  }
  param->focus = (is_save != 0) ? PSP_UTILITY_SAVEDATA_FOCUS_FIRSTEMPTY :
                                  PSP_UTILITY_SAVEDATA_FOCUS_LATEST;
}

static void savedata_show_error(int result)
{
  char text[64];
  u64 start;

  snprintf(text, sizeof(text), "SAVEDATA ERROR: %08X", (unsigned int)result);
  start = sceKernelGetSystemTimeWide();

  while ((sceKernelGetSystemTimeWide() - start) < 2000000)
  {
    clear_screen(0);
    print_string(text, X_POS_CENTER, 130, COLOR15_WHITE, BG_NO_FILL);
    flip_screen(1);
  }
}

static int savedata_show_dialog(SceUtilitySavedataParam *param)
{
  int status;
  int init;

  init = sceUtilitySavedataInitStart(param);

  if (init < 0)
    return (param->base.result < 0) ? param->base.result : init;

  for (;;)
  {
    clear_screen(0);

    status = sceUtilitySavedataGetStatus();

    if (status == PSP_UTILITY_DIALOG_VISIBLE)
    {
      sceUtilitySavedataUpdate(1);
    }
    else if (status == PSP_UTILITY_DIALOG_QUIT)
    {
      sceUtilitySavedataShutdownStart();
    }
    else if ((status == PSP_UTILITY_DIALOG_FINISHED) ||
             (status == PSP_UTILITY_DIALOG_NONE))
    {
      break;
    }

    sceDisplayWaitVblankStart();
    flip_screen(0);
  }

  return param->base.result;
}

static void savedata_close_rom(void)
{
  if (gamepak_file_large >= 0)
  {
    sceIoClose(gamepak_file_large);
    gamepak_file_large = -1;
  }
}

static void savedata_reopen_rom(void)
{
  int i;

  if (gamepak_filename_raw[0] == 0)
    return;

  for (i = 0; i < 5; i++)
  {
    gamepak_file_large = sceIoOpen(gamepak_filename_raw, PSP_O_RDONLY, 0);

    if (gamepak_file_large >= 0)
      return;

    sceKernelDelayThread(100 * 1000);
  }
}

static void savedata_open(int mode)
{
  int is_save = (mode == PSP_UTILITY_SAVEDATA_LISTSAVE);
  char state_path[MAX_PATH];
  char pic_path[MAX_PATH];
  void *data_buf = NULL;
  void *icon_buf = NULL;
  void *pic_buf = NULL;
  u16 *screen = NULL;
  int data_size = 0;
  int pic_size = 0;
  int result;
  SceUtilitySavedataParam param;

  sound_pause = 1;
  savedata_free_reserve();

  data_buf = memalign(64, SAVEDATA_DATA_CAP);
  icon_buf = memalign(64, SAVEDATA_ICON_SIZE);

  if ((data_buf == NULL) || (icon_buf == NULL))
    goto done;

  memcpy(icon_buf, savedata_icon, SAVEDATA_ICON_SIZE);

  snprintf(state_path, sizeof(state_path), "%s_zelda_native.svs", dir_state);
  snprintf(pic_path, sizeof(pic_path), "%s_zelda_pic1.png", dir_snap);

  if (is_save != 0)
  {
    screen = copy_screen();

    if (screen == NULL)
      goto done;

    save_state("_zelda_native.svs", screen);

    data_size = savedata_pack_state(state_path, data_buf, SAVEDATA_DATA_CAP);
    sceIoRemove(state_path);

    if (data_size <= 0)
      goto done;

    {
      int aligned = (data_size + 63) & ~63;

      if (aligned <= SAVEDATA_DATA_CAP)
      {
        if (aligned > data_size)
          memset((u8 *)data_buf + data_size, 0, aligned - data_size);

        data_size = aligned;
      }
    }

    if (savedata_make_pic(pic_path, screen) != 0)
    {
      pic_size = 0;
    }
    else
    {
      pic_size = savedata_file_size(pic_path);

      if ((pic_size > 0) && (pic_size < (512 * 1024)))
      {
        pic_buf = memalign(64, pic_size);

        if ((pic_buf == NULL) ||
            (savedata_read_file(pic_path, pic_buf, pic_size) != pic_size))
        {
          free(pic_buf);
          pic_buf = NULL;
          pic_size = 0;
        }
      }

      sceIoRemove(pic_path);
    }

    free(screen);
    screen = NULL;
  }

  if ((pic_buf != NULL) && (sceKernelMaxFreeMemSize() < (1536 * 1024)))
  {
    free(pic_buf);
    pic_buf = NULL;
    pic_size = 0;
  }

  savedata_fill_param(&param, mode, data_buf, SAVEDATA_DATA_CAP,
                      (is_save != 0) ? data_size : SAVEDATA_DATA_CAP,
                      pic_buf, pic_size, is_save);

  param.icon0FileData.buf = icon_buf;
  param.icon0FileData.bufSize = SAVEDATA_ICON_SIZE;
  param.icon0FileData.size = SAVEDATA_ICON_SIZE;
  savedata_new_data.icon0.buf = icon_buf;
  savedata_new_data.icon0.bufSize = SAVEDATA_ICON_SIZE;
  savedata_new_data.icon0.size = SAVEDATA_ICON_SIZE;

  savedata_close_rom();

  result = savedata_show_dialog(&param);

  savedata_reopen_rom();

  if (result < 0)
    savedata_show_error(result);

  if ((is_save == 0) && (result == 0))
  {
    int loaded_size = (int)param.dataSize;

    if (loaded_size <= 8)
    {
      char save_path[256];

      snprintf(save_path, sizeof(save_path), "ms0:/PSP/SAVEDATA/%s%s/DATA.BIN",
               SAVEDATA_GAME_NAME, param.saveName);
      loaded_size = savedata_file_size(save_path);

      if ((loaded_size > 0) && (loaded_size <= SAVEDATA_DATA_CAP))
        savedata_read_file(save_path, data_buf, loaded_size);
    }

    if (loaded_size > 8)
    {
      if (savedata_unpack_state(data_buf, loaded_size, state_path) == 0)
      {
        load_state("_zelda_native.svs");
        sceIoRemove(state_path);
      }
    }
  }

done:
  free(data_buf);
  free(icon_buf);
  free(pic_buf);
  free(screen);

  savedata_alloc_reserve();

  psp_sound_frequency(SOUND_SAMPLES, SOUND_FREQUENCY);
  sound_pause = fast_forward_active ? 1 : 0;

  video_resolution_small();
  flip_screen(1);
}

void savedata_init(void)
{
  savedata_alloc_reserve();
}

void savedata_term(void)
{
  savedata_free_reserve();
}

void savedata_open_save(void)
{
  savedata_open(PSP_UTILITY_SAVEDATA_LISTSAVE);
}

void savedata_open_load(void)
{
  savedata_open(PSP_UTILITY_SAVEDATA_LISTLOAD);
}
