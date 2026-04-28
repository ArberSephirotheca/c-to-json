#pragma once

/* Minimal stub for the bitmap_image.hpp third-party header used by
 * HeCBench's sad-cuda. Just enough to make the host parsing succeed —
 * the kernels are in main.cu and don't touch this type. */

#include <stddef.h>

struct rgb_t {
    unsigned char red;
    unsigned char green;
    unsigned char blue;
};

class bitmap_image {
public:
    bitmap_image();
    bitmap_image(const char*);
    int width() const;
    int height() const;
    void get_pixel(int x, int y, rgb_t& colors);
    void get_pixel(int x, int y, unsigned char& r, unsigned char& g, unsigned char& b);
    bool save_image(const char*) const;
    void set_pixel(int x, int y, const rgb_t&);
    void set_pixel(int x, int y, unsigned char r, unsigned char g, unsigned char b);
    bool operator!() const;
    operator bool() const;
};
