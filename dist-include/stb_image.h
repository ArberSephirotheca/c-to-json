#pragma once

unsigned char* stbi_load(const char* filename, int* x, int* y,
                          int* channels_in_file, int desired_channels);
unsigned char* stbi_load_from_memory(const unsigned char* buffer, int len,
                                      int* x, int* y,
                                      int* channels_in_file,
                                      int desired_channels);
float* stbi_loadf(const char* filename, int* x, int* y,
                   int* channels_in_file, int desired_channels);
void stbi_image_free(void* retval_from_stbi_load);
const char* stbi_failure_reason(void);
int stbi_info(const char* filename, int* x, int* y, int* comp);
