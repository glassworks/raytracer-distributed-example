FROM mcr.microsoft.com/devcontainers/cpp:1-ubuntu-24.04

# Prefer French Ubuntu mirrors, so that a whole class installing from the school's
# address is not blocked by the main archive. apt tries them in order of priority
# and ends with the official archive. This only changes amd64 images: ARM packages
# (Apple Silicon) come from ports.ubuntu.com, which is left as it is.
RUN printf '%s\tpriority:%s\n' \
        http://fr.archive.ubuntu.com/ubuntu/ 1 \
        http://ftp.free.fr/mirrors/ftp.ubuntu.com/ubuntu/ 2 \
        http://mirror.in2p3.fr/pub/linux/ubuntu/ 3 \
        http://archive.ubuntu.com/ubuntu/ 4 \
        > /etc/apt/french-mirrors.txt \
    && sed -i -E 's#http://(archive|security)\.ubuntu\.com/ubuntu/?#mirror+file:/etc/apt/french-mirrors.txt#' \
        /etc/apt/sources.list.d/ubuntu.sources

RUN apt-get update && export DEBIAN_FRONTEND=noninteractive \
    && apt-get install -y --no-install-recommends \
        cmake clang clangd clang-format gdb git \
    && rm -rf /var/lib/apt/lists/*
