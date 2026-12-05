/* unofficial gameplaySP kai
 *
 * Copyright (C) 2006 Exophase <exophase@gmail.com>
 * Copyright (C) 2007 takka <takka@tfact.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 */

#include "common.h"
#include <pspiofilemgr.h>


#define PSP_ALL_BUTTON_MASK 0xFFFF

#define BUTTON_REPEAT_START    200000
#define BUTTON_REPEAT_CONTINUE 50000

#define PSP_CTRL_ANALOG_UP    (1 << 28)
#define PSP_CTRL_ANALOG_DOWN  (1 << 29)
#define PSP_CTRL_ANALOG_LEFT  (1 << 30)
#define PSP_CTRL_ANALOG_RIGHT (1 << 31)


static int (*__sceCtrlPeekBufferPositive)(SceCtrlData *pad_data, int count);
static int (*__sceCtrlReadBufferPositive)(SceCtrlData *pad_data, int count);

u32 key = 0;

u32 ALIGN_DATA gamepad_config_map[16] =
{
  BUTTON_ID_MENU,
  BUTTON_ID_A,
  BUTTON_ID_B,
  BUTTON_ID_START,
  BUTTON_ID_L,
  BUTTON_ID_R,
  BUTTON_ID_DOWN,
  BUTTON_ID_LEFT,
  BUTTON_ID_UP,
  BUTTON_ID_RIGHT,
  BUTTON_ID_SELECT,
  BUTTON_ID_START,
  BUTTON_ID_UP,
  BUTTON_ID_DOWN,
  BUTTON_ID_LEFT,
  BUTTON_ID_RIGHT
};

const u32 ALIGN_DATA button_psp_mask_to_config[] =
{
  PSP_CTRL_TRIANGLE,
  PSP_CTRL_CIRCLE,
  PSP_CTRL_CROSS,
  PSP_CTRL_SQUARE,
  PSP_CTRL_LTRIGGER,
  PSP_CTRL_RTRIGGER,
  PSP_CTRL_DOWN,
  PSP_CTRL_LEFT,
  PSP_CTRL_UP,
  PSP_CTRL_RIGHT,
  PSP_CTRL_SELECT,
  PSP_CTRL_START,
  PSP_CTRL_ANALOG_UP,
  PSP_CTRL_ANALOG_DOWN,
  PSP_CTRL_ANALOG_LEFT,
  PSP_CTRL_ANALOG_RIGHT
};

const u32 ALIGN_DATA button_id_to_gba_mask[] =
{
  BUTTON_UP,
  BUTTON_DOWN,
  BUTTON_LEFT,
  BUTTON_RIGHT,
  BUTTON_A,
  BUTTON_B,
  BUTTON_L,
  BUTTON_R,
  BUTTON_START,
  BUTTON_SELECT,
  BUTTON_NONE,
  BUTTON_NONE,
  BUTTON_NONE,
  BUTTON_NONE
};

typedef enum
{
  BUTTON_NOT_HELD,
  BUTTON_HELD_INITIAL,
  BUTTON_HELD_REPEAT
} BUTTON_REPEAT_STATE_TYPE;

BUTTON_REPEAT_STATE_TYPE button_repeat_state = BUTTON_NOT_HELD;
u32 button_repeat = 0;
GUI_ACTION_TYPE cursor_repeat = CURSOR_NONE;

#define BUTTON_REPEAT_MASK \
 (PSP_CTRL_UP | PSP_CTRL_RIGHT | PSP_CTRL_DOWN | PSP_CTRL_LEFT | PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)

u32 last_buttons = 0;
u32 button_repeat_timestamp;

u32 rapidfire_flag = 1;

u32 enable_tilt_sensor = 0;
u32 tilt_sensorX = 0x800;
u32 tilt_sensorY = 0x800;

static void trigger_key(u32 key);


static void trigger_key(u32 key)
{
  u16 p1_cnt = pIO_REG(REG_P1CNT);

  if (((p1_cnt & 0x4000) != 0) || (reg[CPU_HALT_STATE] == CPU_STOP))
  {
    u16 key_intersection = (p1_cnt & key) & 0x3FF;

    if ((p1_cnt & 0x8000) != 0)
    {
      if (key_intersection == (p1_cnt & 0x3FF))
        pIO_REG(REG_IF) |= IRQ_KEYPAD;
    }
    else
    {
      if (key_intersection != 0)
        pIO_REG(REG_IF) |= IRQ_KEYPAD;
    }
  }
}


u32 get_pad_input(u32 mask)
{
  if (__sceCtrlPeekBufferPositive)
  {
    SceCtrlData ctrl_data;
    (*__sceCtrlPeekBufferPositive)(&ctrl_data, 1);
    return ctrl_data.Buttons & mask;
  }

  return 0;
}


GUI_ACTION_TYPE get_gui_input(void)
{
  SceCtrlData ctrl_data;
  GUI_ACTION_TYPE new_button = CURSOR_NONE;

  u32 new_buttons;
  u32 analog_sensitivity = 20 + (option_analog_sensitivity * 10);
  u32 inv_analog_sensitivity = 255 - analog_sensitivity;

  sceCtrlReadBufferPositive(&ctrl_data, 1);

  if ((option_enable_analog != 0) && ((ctrl_data.Buttons & PSP_CTRL_HOLD) == 0))
  {
    if (ctrl_data.Lx < analog_sensitivity)
      ctrl_data.Buttons |= PSP_CTRL_LEFT;

    if (ctrl_data.Lx > inv_analog_sensitivity)
      ctrl_data.Buttons |= PSP_CTRL_RIGHT;

    if (ctrl_data.Ly < analog_sensitivity)
      ctrl_data.Buttons |= PSP_CTRL_UP;

    if (ctrl_data.Ly > inv_analog_sensitivity)
      ctrl_data.Buttons |= PSP_CTRL_DOWN;
  }

  ctrl_data.Buttons &= PSP_ALL_BUTTON_MASK;

  new_buttons = (last_buttons ^ ctrl_data.Buttons) & ctrl_data.Buttons;
  last_buttons = ctrl_data.Buttons;

  if ((new_buttons & PSP_CTRL_RTRIGGER) != 0)
    new_button = CURSOR_RTRIGGER;

  if ((new_buttons & PSP_CTRL_LTRIGGER) != 0)
    new_button = CURSOR_LTRIGGER;

  if ((new_buttons & PSP_CTRL_LEFT) != 0)
    new_button = CURSOR_LEFT;

  if ((new_buttons & PSP_CTRL_RIGHT) != 0)
    new_button = CURSOR_RIGHT;

  if ((new_buttons & PSP_CTRL_UP) != 0)
    new_button = CURSOR_UP;

  if ((new_buttons & PSP_CTRL_DOWN) != 0)
    new_button = CURSOR_DOWN;

  if ((new_buttons & PSP_CTRL_START) != 0)
    new_button = CURSOR_SELECT;

  if ((new_buttons & PSP_CTRL_CIRCLE) != 0)
    new_button = CURSOR_SELECT;

  if ((new_buttons & PSP_CTRL_CROSS) != 0)
    new_button = CURSOR_EXIT;

  if ((new_buttons & PSP_CTRL_SQUARE) != 0)
    new_button = CURSOR_BACK;

  if (new_button != CURSOR_NONE)
  {
    button_repeat_timestamp = ctrl_data.TimeStamp;
    button_repeat_state = BUTTON_HELD_INITIAL;
    button_repeat = new_buttons & BUTTON_REPEAT_MASK;
    cursor_repeat = new_button;
  }
  else
  {
    if ((ctrl_data.Buttons & button_repeat) != 0)
    {
      u32 new_ticks = ctrl_data.TimeStamp;

      if (button_repeat_state == BUTTON_HELD_INITIAL)
      {
        if ((new_ticks - button_repeat_timestamp) > BUTTON_REPEAT_START)
        {
          new_button = cursor_repeat;
          button_repeat_timestamp = new_ticks;
          button_repeat_state = BUTTON_HELD_REPEAT;
        }
      }

      if (button_repeat_state == BUTTON_HELD_REPEAT)
      {
        if ((new_ticks - button_repeat_timestamp) > BUTTON_REPEAT_CONTINUE)
        {
          new_button = cursor_repeat;
          button_repeat_timestamp = new_ticks;
        }
      }
    }
  }

  return new_button;
}

GUI_ACTION_TYPE get_gui_input_fs_hold(u32 button_id)
{
  GUI_ACTION_TYPE new_button = get_gui_input();

  if ((last_buttons & button_psp_mask_to_config[button_id]) == 0)
    return CURSOR_BACK;

  return new_button;
}


#define MACRO_SLOTS      2
#define MACRO_MAX_MOVES  24
#define MACRO_SEQ_MAX    (MACRO_MAX_MOVES * 2 + 16)

typedef struct
{
  u8 path[MACRO_MAX_MOVES];
  u8 len;
  s8 row;
  s8 col;
  u8 assigned;
} MacroSlot;

typedef struct
{
  u16 mask;
  u8 frames;
} MacroStep;

static MacroSlot macro_slots[MACRO_SLOTS];
static u8  nav_path[MACRO_MAX_MOVES];
static u8  nav_len = 0;
static int inv_open = 0;
static int macro_active = 0;
static MacroStep macro_seq[MACRO_SEQ_MAX];
static int macro_seq_len = 0;
static int macro_seq_pos = 0;
static int macro_wait = 0;
static u16 macro_cur_mask = 0;
static int macro_loaded = 0;

static void macro_save(void)
{
  char path[MAX_PATH];
  char buf[512];
  int len = 0;
  SceUID fd;
  int slot;

  snprintf(path, sizeof(path), "%szelda_slots.cfg", main_path);

  for (slot = 0; slot < MACRO_SLOTS; slot++)
  {
    MacroSlot *m = &macro_slots[slot];
    int i;

    len += snprintf(buf + len, sizeof(buf) - len, "Z%d=%d,%d,", slot + 1, m->row, m->col);

    if (m->len == 0)
      len += snprintf(buf + len, sizeof(buf) - len, "-");
    else
      for (i = 0; i < m->len; i++)
        len += snprintf(buf + len, sizeof(buf) - len, "%c", m->path[i]);

    len += snprintf(buf + len, sizeof(buf) - len, "\n");
  }

  fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);

  if (fd >= 0)
  {
    sceIoWrite(fd, buf, len);
    sceIoClose(fd);
  }
}

static void macro_load(void)
{
  char path[MAX_PATH];
  char buf[512];
  SceUID fd;
  int n;
  int slot;

  snprintf(path, sizeof(path), "%szelda_slots.cfg", main_path);

  fd = sceIoOpen(path, PSP_O_RDONLY, 0);
  if (fd < 0)
    return;

  n = sceIoRead(fd, buf, sizeof(buf) - 1);
  sceIoClose(fd);

  if (n <= 0)
    return;

  buf[n] = 0;

  for (slot = 0; slot < MACRO_SLOTS; slot++)
  {
    char key[4];
    char moves[MACRO_MAX_MOVES + 1];
    char *p;
    int row, col;

    snprintf(key, sizeof(key), "Z%d=", slot + 1);
    p = strstr(buf, key);
    if (p == NULL)
      continue;

    p += 3;
    moves[0] = 0;

    if (sscanf(p, "%d,%d,%24s", &row, &col, moves) >= 2)
    {
      MacroSlot *m = &macro_slots[slot];
      int i;

      m->row = (s8)row;
      m->col = (s8)col;
      m->len = 0;

      for (i = 0; moves[i] != 0 && m->len < MACRO_MAX_MOVES; i++)
      {
        if (moves[i] == 'U' || moves[i] == 'D' ||
            moves[i] == 'L' || moves[i] == 'R')
          m->path[m->len++] = (u8)moves[i];
      }

      m->assigned = 1;
    }
  }
}

static void macro_load_once(void)
{
  if (macro_loaded == 0)
  {
    memset(macro_slots, 0, sizeof(macro_slots));
    macro_load();
    macro_loaded = 1;
  }
}

static void macro_add_nav(char dir)
{
  if (nav_len < MACRO_MAX_MOVES)
    nav_path[nav_len++] = (u8)dir;
}

static void macro_assign(int slot)
{
  MacroSlot *m = &macro_slots[slot];
  int row = 0, col = 0;
  int i;

  m->len = nav_len;
  memcpy(m->path, nav_path, nav_len);

  for (i = 0; i < nav_len; i++)
  {
    switch (nav_path[i])
    {
      case 'U': row--; break;
      case 'D': row++; break;
      case 'L': col--; break;
      case 'R': col++; break;
    }
  }

  m->row = (s8)row;
  m->col = (s8)col;
  m->assigned = 1;

  macro_save();

  snprintf(overlay_text, 16, "SLOT %d SET", slot + 1);
  overlay_frames = 120;
}

static void macro_build(int slot)
{
  MacroSlot *m = &macro_slots[slot];
  int n = 0;
  int i;

  macro_seq[n].mask = BUTTON_START; macro_seq[n++].frames = 3;
  macro_seq[n].mask = 0;            macro_seq[n++].frames = 3;

  for (i = 0; i < m->len; i++)
  {
    u16 mask = 0;

    switch (m->path[i])
    {
      case 'U': mask = BUTTON_UP;    break;
      case 'D': mask = BUTTON_DOWN;  break;
      case 'L': mask = BUTTON_LEFT;  break;
      case 'R': mask = BUTTON_RIGHT; break;
    }

    macro_seq[n].mask = mask; macro_seq[n++].frames = 3;
    macro_seq[n].mask = 0;    macro_seq[n++].frames = 3;
  }

  macro_seq[n].mask = BUTTON_B;     macro_seq[n++].frames = 3;
  macro_seq[n].mask = 0;            macro_seq[n++].frames = 3;
  macro_seq[n].mask = BUTTON_START; macro_seq[n++].frames = 3;
  macro_seq[n].mask = 0;            macro_seq[n++].frames = 3;
  macro_seq[n].mask = BUTTON_B;     macro_seq[n++].frames = 3;
  macro_seq[n].mask = 0;            macro_seq[n++].frames = 3;

  macro_seq_len = n;
  macro_seq_pos = 0;
  macro_wait = 0;
  macro_cur_mask = 0;
  macro_active = 1;
}

static void macro_start(int slot)
{
  if (macro_active != 0)
    return;

  if (macro_slots[slot].assigned == 0)
    return;

  macro_build(slot);
  inv_open = 0;
}

static u16 macro_frame_buttons(void)
{
  if (macro_active == 0)
    return 0;

  if (macro_seq_pos >= macro_seq_len)
  {
    macro_active = 0;
    return 0;
  }

  if (macro_wait == 0)
  {
    macro_cur_mask = macro_seq[macro_seq_pos].mask;
    macro_wait = macro_seq[macro_seq_pos].frames;
    macro_seq_pos++;
  }

  macro_wait--;

  return macro_cur_mask;
}

static void toggle_fast_forward(void)
{
  fast_forward_active ^= 1;
  synchronize_flag = fast_forward_active ? 0 : 1;
  sound_pause = fast_forward_active ? 1 : 0;
  ff_indicator_frames = 180;
}

u32 update_input(void)
{
  SceCtrlData ctrl_data = { 0, };
  u32 buttons;
  u32 non_repeat_buttons;
  u32 button_id = 0;
  u32 i;
  u32 new_key = 0;
  u32 analog_sensitivity = 20 + (option_analog_sensitivity * 10);
  u32 inv_analog_sensitivity = 255 - analog_sensitivity;

  tilt_sensorX = 0x800;
  tilt_sensorY = 0x800;

  if (__sceCtrlPeekBufferPositive)
    (*__sceCtrlPeekBufferPositive)(&ctrl_data, 1);

  {
    static u32 scale_toggle_hold = 0;

    if ((ctrl_data.Buttons & (PSP_CTRL_SELECT | PSP_CTRL_RIGHT)) ==
        (PSP_CTRL_SELECT | PSP_CTRL_RIGHT))
    {
      if (scale_toggle_hold == 0)
      {
        scale_toggle_hold = 1;
        option_screen_scale = (option_screen_scale == SCALED_FULL_GU) ?
                              SCALED_USER : SCALED_FULL_GU;
        video_resolution_small();
      }
    }
    else
    {
      scale_toggle_hold = 0;
    }
  }

  macro_load_once();

  {
    static u32 ff_toggle_hold = 0;

    if ((ctrl_data.Buttons & (PSP_CTRL_SELECT | PSP_CTRL_RTRIGGER)) ==
        (PSP_CTRL_SELECT | PSP_CTRL_RTRIGGER))
    {
      if (ff_toggle_hold == 0)
      {
        ff_toggle_hold = 1;
        toggle_fast_forward();
      }
    }
    else
    {
      ff_toggle_hold = 0;
    }
  }

  buttons = ctrl_data.Buttons & 0x0003FFFF;

  if ((option_enable_analog != 0) && ((ctrl_data.Buttons & PSP_CTRL_HOLD) == 0))
  {
    if (enable_tilt_sensor != 0)
    {
      if ((ctrl_data.Lx < analog_sensitivity) || (ctrl_data.Lx > inv_analog_sensitivity))
      {
        tilt_sensorX = (0xFF - ctrl_data.Lx) << 4;
      }

      if ((ctrl_data.Ly < analog_sensitivity) || (ctrl_data.Ly > inv_analog_sensitivity))
      {
        tilt_sensorY = (0xFF - ctrl_data.Ly) << 4;
      }
    }
    else
    {
      if (ctrl_data.Lx < analog_sensitivity)
        buttons |= PSP_CTRL_ANALOG_LEFT;

      if (ctrl_data.Lx > inv_analog_sensitivity)
        buttons |= PSP_CTRL_ANALOG_RIGHT;

      if (ctrl_data.Ly < analog_sensitivity)
        buttons |= PSP_CTRL_ANALOG_UP;

      if (ctrl_data.Ly > inv_analog_sensitivity)
        buttons |= PSP_CTRL_ANALOG_DOWN;
    }
  }

  non_repeat_buttons = (last_buttons ^ buttons) & buttons;
  last_buttons = buttons;

  {
    u32 select_now = buttons & PSP_CTRL_SELECT;

    if ((select_now != 0) && ((non_repeat_buttons & PSP_CTRL_LTRIGGER) != 0))
    {
      savedata_open_save();
      last_buttons = buttons;
      key = 0;
      pIO_REG(REG_P1) = 0x3FF;
      return 0;
    }

    if ((select_now != 0) && ((non_repeat_buttons & PSP_CTRL_DOWN) != 0))
    {
      savedata_open_load();
      last_buttons = buttons;
      key = 0;
      pIO_REG(REG_P1) = 0x3FF;
      return 0;
    }
  }

  {
    u32 macro_edges = non_repeat_buttons & (PSP_CTRL_TRIANGLE | PSP_CTRL_SQUARE);
    u32 select_held = buttons & PSP_CTRL_SELECT;

    if ((non_repeat_buttons & PSP_CTRL_START) != 0)
    {
      inv_open ^= 1;

      if (inv_open != 0)
        nav_len = 0;
    }

    if ((inv_open != 0) && (macro_active == 0))
    {
      if ((non_repeat_buttons & PSP_CTRL_UP) != 0)
        macro_add_nav('U');
      else if ((non_repeat_buttons & PSP_CTRL_DOWN) != 0)
        macro_add_nav('D');
      else if ((non_repeat_buttons & PSP_CTRL_LEFT) != 0)
        macro_add_nav('L');
      else if ((non_repeat_buttons & PSP_CTRL_RIGHT) != 0)
        macro_add_nav('R');
    }

    if ((inv_open != 0) && (select_held != 0) && (macro_edges != 0))
    {
      if ((macro_edges & PSP_CTRL_TRIANGLE) != 0)
        macro_assign(0);

      if ((macro_edges & PSP_CTRL_SQUARE) != 0)
        macro_assign(1);
    }
    else if ((inv_open == 0) && (macro_active == 0) && (select_held == 0))
    {
      if ((macro_edges & PSP_CTRL_TRIANGLE) != 0)
        macro_start(0);

      if ((macro_edges & PSP_CTRL_SQUARE) != 0)
        macro_start(1);
    }

    buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_SQUARE);
    non_repeat_buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_SQUARE);

    if (select_held != 0)
    {
      buttons &= ~(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER);
      non_repeat_buttons &= ~(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER);

      if ((macro_edges != 0) ||
          ((ctrl_data.Buttons & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) != 0))
      {
        buttons &= ~PSP_CTRL_SELECT;
        non_repeat_buttons &= ~PSP_CTRL_SELECT;
      }
    }
  }

  for (i = 0; i < 16; i++)
  {
    if ((non_repeat_buttons & button_psp_mask_to_config[i]) != 0)
    {
      switch (gamepad_config_map[i])
      {
        case BUTTON_ID_MENU:
          return menu();

        case BUTTON_ID_LOADSTATE:
          action_loadstate();
          return 1;

        case BUTTON_ID_SAVESTATE:
          action_savestate();
          return 0;

        case BUTTON_ID_FASTFORWARD:
          toggle_fast_forward();
          return 0;

        case BUTTON_ID_FPS:
          psp_fps_debug ^= 1;
          return 0;
      }
    }

    if ((buttons & button_psp_mask_to_config[i]) != 0)
    {
      button_id = gamepad_config_map[i];

      if (button_id < BUTTON_ID_MENU)
      {
        new_key |= button_id_to_gba_mask[button_id];
      }
      else
      {
        if ((button_id >= BUTTON_ID_RAPIDFIRE_A) && (button_id <= BUTTON_ID_RAPIDFIRE_R))
        {
          rapidfire_flag ^= 1;

          if (rapidfire_flag != 0)
          {
            new_key |= button_id_to_gba_mask[button_id - BUTTON_ID_RAPIDFIRE_A + BUTTON_ID_A];
          }
          else
          {
            new_key &= ~button_id_to_gba_mask[button_id - BUTTON_ID_RAPIDFIRE_A + BUTTON_ID_A];
          }
        }
      }
    }
  }

  if (macro_active != 0)
    new_key = macro_frame_buttons();

  if ((new_key | key) != key)
    trigger_key(new_key);

  key = new_key;
  pIO_REG(REG_P1) = (~key) & 0x3FF;

  return 0;
}


void init_input(void)
{
  sceCtrlSetSamplingCycle(0);
  sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

  __sceCtrlPeekBufferPositive = sceCtrlPeekBufferPositive;
  __sceCtrlReadBufferPositive = sceCtrlReadBufferPositive;
}

void init_input_kernel(void)
{
  kuCtrlSetSamplingCycle(0);
  kuCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

  __sceCtrlPeekBufferPositive = kuCtrlPeekBufferPositive;
  __sceCtrlReadBufferPositive = kuCtrlReadBufferPositive;
}


// type = READ / WRITE_MEM
#define INPUT_SAVESTATE_BODY(type)                                            \
{                                                                             \
  FILE_##type##_VARIABLE(savestate_file, key);                                \
}                                                                             \

void input_read_savestate(SceUID savestate_file)
{
  INPUT_SAVESTATE_BODY(READ);
}

void input_write_mem_savestate(SceUID savestate_file)
{
  INPUT_SAVESTATE_BODY(WRITE_MEM);
}

