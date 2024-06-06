FROM dockcross/windows-static-x64
RUN mkdir -p /build
ADD . /build
RUN cd /build && \
  make && make install
