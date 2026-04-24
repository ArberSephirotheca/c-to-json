FROM ubuntu:24.04

# https://serverfault.com/a/1016972
ARG DEBIAN_FRONTEND="noninteractive"
ENV TZ="America/New_York"

# llvm-23 is not in Ubuntu 24.04's repos. It's the current development head
# on apt.llvm.org, which lives in the unversioned `llvm-toolchain-noble`
# suite (there is no `llvm-toolchain-noble-23` line yet).
RUN apt-get update && \
    apt-get install -y --no-install-recommends \
      ca-certificates gnupg wget lsb-release && \
    wget -qO- https://apt.llvm.org/llvm-snapshot.gpg.key \
      | gpg --dearmor -o /usr/share/keyrings/llvm.gpg && \
    echo "deb [signed-by=/usr/share/keyrings/llvm.gpg] http://apt.llvm.org/noble/ llvm-toolchain-noble main" \
      > /etc/apt/sources.list.d/llvm-23.list && \
    apt-get update && \
    apt-get install -y \
      llvm-23-dev \
      libclang-23-dev \
      libpolly-23-dev \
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
    update-alternatives --install /usr/bin/llvm-config llvm-config /usr/bin/llvm-config-23 200 && \
    rm -rf /var/lib/apt/lists/* /tmp/* /var/tmp/*
