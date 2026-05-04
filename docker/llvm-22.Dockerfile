FROM ubuntu:24.04

# https://serverfault.com/a/1016972
ARG DEBIAN_FRONTEND="noninteractive"
ENV TZ="America/New_York"

# llvm-22 is not in Ubuntu 24.04's repos; pull it from apt.llvm.org.
RUN apt-get update && \
    apt-get install -y --no-install-recommends \
      ca-certificates gnupg wget lsb-release && \
    wget -qO- https://apt.llvm.org/llvm-snapshot.gpg.key \
      | gpg --dearmor -o /usr/share/keyrings/llvm.gpg && \
    echo "deb [signed-by=/usr/share/keyrings/llvm.gpg] http://apt.llvm.org/noble/ llvm-toolchain-noble-22 main" \
      > /etc/apt/sources.list.d/llvm-22.list && \
    apt-get update && \
    apt-get install -y \
      llvm-22-dev \
      libclang-22-dev \
      libpolly-22-dev \
      build-essential \
      zlib1g-dev \
      m4 \
      git \
      lld \
      ninja-build \
      cmake \
      pkgconf \
      libzstd-dev \
      upx-ucl \
      python3 && \
    apt-get clean && \
    update-alternatives --install /usr/bin/llvm-config llvm-config /usr/bin/llvm-config-22 200 && \
    rm -rf /var/lib/apt/lists/* /tmp/* /var/tmp/*
