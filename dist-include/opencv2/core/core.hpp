#pragma once

/* Minimal opencv2 stub for HeCBench projects (e.g. ced-cuda) that
 * include OpenCV headers. We only need cv::Mat, a few constants, and
 * a couple of free functions to make the host-side code parse. */

namespace cv {

class Mat {
public:
    Mat();
    Mat(int rows, int cols, int type);
    Mat(int rows, int cols, int type, void *data);
    int rows;
    int cols;
    unsigned char* data;
    int type() const;
    int channels() const;
    void* ptr(int row = 0);
    const void* ptr(int row = 0) const;
    template <typename T> T* ptr(int row = 0);
    template <typename T> const T* ptr(int row = 0) const;
    bool empty() const;
    void release();
    Mat& operator=(const Mat&);
};

class VideoCapture {
public:
    VideoCapture();
    VideoCapture(int);
    VideoCapture(const char*);
    bool isOpened() const;
    bool open(int);
    bool open(const char*);
    void release();
    VideoCapture& operator>>(Mat&);
};

int waitKey(int delay);
void imshow(const char* winname, const Mat& mat);
Mat imread(const char*, int = 1);
bool imwrite(const char*, const Mat&);
void namedWindow(const char*, int = 1);
void destroyAllWindows();
void cvtColor(const Mat& src, Mat& dst, int code);

} // namespace cv

#define CV_8U   0
#define CV_8S   1
#define CV_16U  2
#define CV_16S  3
#define CV_32S  4
#define CV_32F  5
#define CV_64F  6

#define CV_8UC1   0
#define CV_8UC3   16
#define CV_8UC4   24
#define CV_32FC1  5
#define CV_32FC3  21

#define CV_BGR2GRAY 6
#define CV_GRAY2BGR 8
