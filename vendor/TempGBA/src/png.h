/***************************************************************************

    png.c

    PSP PNG format image I/O functions. (based on M.A.M.E. PNG functions)

***************************************************************************/

#ifndef PSP_PNG_H
#define PSP_PNG_H

int save_png(const char *path, u16 *screen_image);
int save_png_ex(const char *path, u16 *screen_image, int width, int height, int pitch);

#endif /* PSP_PNG_H */
