FROM ubuntu:22.04

# https://serverfault.com/a/1016972
ARG DEBIAN_FRONTEND="noninteractive"
ENV TZ="America/New_York"
RUN apt-get update && \
    apt-get install -y \
      llvm-dev \
      libclang-dev \
      build-essential \
      zlib1g-dev \
      m4 \
      git \
      lld \
      ninja-build \
      cmake \
      upx-ucl \
      python3 && \
    apt-get clean && \
    rm -rf /var/lib/apt/lists/* /tmp/* /var/tmp/*
