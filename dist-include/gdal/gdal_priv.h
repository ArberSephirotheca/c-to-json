#pragma once

/* Minimal GDAL stub for HeCBench's stsg-cuda. The kernels live in
 * separate .cu files; main.cu only opens GDAL datasets and reads
 * raster bands. We just need the type/function declarations. */

#include <stddef.h>

typedef enum {
  GDT_Unknown = 0,
  GDT_Byte = 1,
  GDT_UInt16 = 2,
  GDT_Int16 = 3,
  GDT_UInt32 = 4,
  GDT_Int32 = 5,
  GDT_Float32 = 6,
  GDT_Float64 = 7,
  GDT_CInt16 = 8,
  GDT_CInt32 = 9,
  GDT_CFloat32 = 10,
  GDT_CFloat64 = 11,
} GDALDataType;

typedef enum {
  GA_ReadOnly = 0,
  GA_Update = 1,
} GDALAccess;

typedef enum {
  GF_Read = 0,
  GF_Write = 1,
} GDALRWFlag;

typedef enum {
  CE_None = 0,
  CE_Debug = 1,
  CE_Warning = 2,
  CE_Failure = 3,
  CE_Fatal = 4,
} CPLErr;

class GDALRasterBand;
class GDALDataset;
class GDALDriver;

class GDALRasterBand {
public:
    int GetXSize();
    int GetYSize();
    GDALDataType GetRasterDataType();
    CPLErr RasterIO(GDALRWFlag, int, int, int, int,
                    void*, int, int, GDALDataType,
                    int, int);
};

class GDALDataset {
public:
    int GetRasterXSize();
    int GetRasterYSize();
    int GetRasterCount();
    GDALRasterBand *GetRasterBand(int);
    /* stsg-cuda calls RasterIO directly on the dataset; real GDAL
     * exposes it on both GDALDataset and GDALRasterBand. */
    CPLErr RasterIO(GDALRWFlag, int, int, int, int,
                    void*, int, int, GDALDataType,
                    int, int*, int, int, int);
    static void operator delete(void*);
};

class GDALDriver {
public:
    GDALDataset *Create(const char*, int, int, int, GDALDataType, char**);
};

void GDALAllRegister();
GDALDataset *GDALOpen(const char *pszFilename, GDALAccess eAccess);
void GDALClose(GDALDataset *);
GDALDriver *GetGDALDriverManager();
