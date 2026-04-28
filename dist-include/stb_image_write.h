#pragma once

int stbi_write_png(const char* filename, int w, int h, int comp,
                    const void* data, int stride_in_bytes);
int stbi_write_bmp(const char* filename, int w, int h, int comp,
                    const void* data);
int stbi_write_tga(const char* filename, int w, int h, int comp,
                    const void* data);
int stbi_write_jpg(const char* filename, int w, int h, int comp,
                    const void* data, int quality);
int stbi_write_hdr(const char* filename, int w, int h, int comp,
                    const float* data);
