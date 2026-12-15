FROM ubuntu:22.04
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates make gawk perl python3 file bc \
    libxml2 libncurses5 libstdc++6 libcurl4 strace unzip zip xz-utils \
    qemu-utils dosfstools mtools
WORKDIR /work
