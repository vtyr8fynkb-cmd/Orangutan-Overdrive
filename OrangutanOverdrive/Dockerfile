FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN dpkg --add-architecture arm64 \
 && apt-get update \
 && apt-get install -y --no-install-recommends \
      g++-aarch64-linux-gnu make pkg-config zip libsdl2-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
