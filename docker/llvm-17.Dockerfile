FROM ubuntu:24.04

# https://serverfault.com/a/1016972
ARG DEBIAN_FRONTEND="noninteractive"
ENV TZ="America/New_York"
RUN apt-get update && \
    apt-get install -y \
      llvm-17-dev \
      libclang-17-dev \
      libpolly-17-dev \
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
    update-alternatives --install /usr/bin/llvm-config llvm-config /usr/bin/llvm-config-17 200 && \
    rm -rf /var/lib/apt/lists/* /tmp/* /var/tmp/*
