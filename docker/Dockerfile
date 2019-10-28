FROM ubuntu:18.04

ARG VERSION=4066978

# https://llvm.org/docs/CMake.html
# http://lists.llvm.org/pipermail/llvm-dev/2018-September/126279.html
# https://stackoverflow.com/questions/25197570/
ENV LLVM_PARALLEL_LINK_JOBS=1 \
  CMAKE_EXE_LINKER_FLAGS="-Wl,--reduce-memory-overheads,--hash-size=1021" \
  LLVM_USE_SPLIT_DWARF=ON

RUN apt-get update && \
    apt-get install -y \
      curl \
      build-essential \
      m4 \
      git \
      lld \
      ninja-build \
      cmake \
      upx-ucl \
      python && \
    apt-get clean && \
    rm -rf /var/lib/apt/lists/* /tmp/* /var/tmp/*
ADD docker/run.sh /usr/bin/
ADD docker/try-strip.sh /usr/bin
RUN git clone https://github.com/llvm/llvm-project.git && \
    cd /llvm-project && \
    git checkout ${VERSION} -b dev && \
    mkdir build && \
    cd build && \
    cmake -G Ninja ../llvm \
  -DCMAKE_C_FLAGS=-g0 \
	-DLLVM_ENABLE_PROJECTS="clang" \
	-DLLVM_USE_LINKER=gold \
	-DLLVM_TARGETS_TO_BUILD="X86" \
	-DLLVM_BUILD_EXAMPLES=OFF \
  -DLLVM_INCLUDE_EXAMPLES=OFF \
	-DLLVM_BUILD_TESTS=OFF \
	-DLLVM_INCLUDE_TESTS=OFF \
  -DLLVM_ENABLE_BINDINGS=OFF \
  -DLLVM_ENABLE_UNWIND_TABLES=OFF \
	-DLLVM_BUILD_BENCHMARKS=OFF && \
    ninja -j 1 -l 1 && \
    ninja install && \
    rm -rf /llvm-project && \
    run.sh && \
    du -hs /usr/local

