/* MiniSharp - decoding a picture file into RGBA pixels (lib/image.c, stb_image). */
#ifndef MS_IMAGE_H
#define MS_IMAGE_H

/* RGBA, 4 bytes per pixel, rows from the top; NULL = cannot read or decode (*why says why); free with image_free_pixels */
unsigned char* image_load_file(const char* path, int* w, int* h, const char** why);
void image_free_pixels(unsigned char* px);
/* the PNG file of RGBA pixels (lib/compress.c, the encoder of Png.Encode): *out malloc'd (free it); 0 = out of memory */
#include <stddef.h>
int lib_png_encode(const unsigned char* px, int w, int h, unsigned char** out, size_t* len);
/* the same with a palette: idx = w*h indexes, pal = n RGBA colors (n <= 256) */
int lib_png_encode_indexed(const unsigned char* idx, int w, int h, const unsigned char* pal, int n,
                           unsigned char** out, size_t* len);

#endif
