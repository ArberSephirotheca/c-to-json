FROM registry.gitlab.com/umb-svl/c-to-json/base-ubuntu-22.04

RUN mkdir -p /build
ADD . /build
RUN cd /build && \
  make && \
  make install
