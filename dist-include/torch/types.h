#pragma once

#include <math.h>
#include <vector>
#include <initializer_list>

namespace torch {
  struct TensorOptions {};

  struct IntArrayRef{
    IntArrayRef();
    IntArrayRef(const int64_t* data, size_t size);
    IntArrayRef(std::initializer_list<int64_t> initList);
  };

  struct Scalar {
      Scalar() = default;
      Scalar(int64_t value);
      Scalar(float value);
      Scalar(double value);
      Scalar(bool value);
      bool isComplex() const;
      bool isFloatingPoint() const;
      bool isIntegral() const;
      bool isBoolean() const;
      int64_t toInt() const;
      float toFloat() const;
      double toDouble() const;
      bool toBool() const;
  };

  enum class DeviceType {
      CPU,
      CUDA,
      MKLDNN,
      OPENCL,
      HIP,
      FPGA,
      MSNPU,
      XLA,
      UNKNOWN,
  };

  struct Device {
      Device(DeviceType);
  };

  struct Tensor{
    size_t size(size_t);
    Tensor to(const Device);
    void* data_ptr() const;
    template <typename T> T* data_ptr() const;
  };

  constexpr DeviceType kCUDA = DeviceType::CUDA;
  constexpr DeviceType kCPU = DeviceType::CPU;
  Tensor zeros_like(const Tensor& input);
  Tensor zeros(IntArrayRef size, const TensorOptions& options = {});
  Tensor full(torch::IntArrayRef size, Scalar fill_value, const TensorOptions& options = {});

}
