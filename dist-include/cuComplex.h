struct cuFloatComplex {
	float x;
	float y;
};
struct cuDoubleComplex {
	double x;
	double y;
};

__device__ cuFloatComplex cuConjf(const cuFloatComplex &);
__device__ cuDoubleComplex cuConj(const cuDoubleComplex &);
__device__ cuFloatComplex cuCmulf(const cuFloatComplex &, const cuFloatComplex &);
__device__ cuDoubleComplex cuCmul(const cuDoubleComplex &, const cuDoubleComplex &);
__device__ cuFloatComplex make_cuFloatComplex(float, float);
__device__ cuDoubleComplex make_cuDoubleComplex(double, double);