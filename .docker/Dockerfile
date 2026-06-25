FROM --platform=linux/amd64 debian:bookworm

# Build deps for pilrc + general tooling
RUN apt-get update && apt-get install -y --no-install-recommends \
    curl ca-certificates make gcc libc6-dev bison flex \
 && rm -rf /var/lib/apt/lists/*

# prc-tools-remix (m68k-palmos-gcc, build-prc, palmdev-prep)
RUN curl -fsSL -o /tmp/prc.deb \
    https://github.com/jichu4n/prc-tools-remix/releases/download/v2.3.6/prc-tools-remix_2.3.6.bookworm_amd64.deb \
 && (dpkg -i /tmp/prc.deb || (apt-get update && apt-get -fy install)) \
 && rm -f /tmp/prc.deb

# Palm OS SDK 5r3 -> /opt/palmdev, then register with palmdev-prep
RUN mkdir -p /opt/palmdev \
 && curl -fsSL -o /tmp/sdk.tar.gz \
    https://github.com/jichu4n/palm-os-sdk/archive/5.0.3.tar.gz \
 && tar -xzf /tmp/sdk.tar.gz -C /tmp \
 && cp -r /tmp/palm-os-sdk-5.0.3/sdk-5r3 /opt/palmdev/sdk-5r3 \
 && rm -rf /tmp/sdk.tar.gz /tmp/palm-os-sdk-5.0.3 \
 && palmdev-prep

# pilrc 3.2 (resource compiler)
# Patch: bitmap.c declares BITMAPINFOHEADER's biWidth/biHeight/biX/YPelsPerMeter
# as native `long`. On LP64 (64-bit Linux) long=8 bytes, so the struct overlay
# misaligns and biBitCount is read from the wrong offset -> every BMP is
# rejected as "not monochrome". Force those fields to 32-bit (PILRC_ULONG).
RUN curl -fsSL -o /tmp/pilrc.tar.gz \
    https://downloads.sourceforge.net/project/pilrc/pilrc/3.2/pilrc-3.2.tar.gz \
 && tar -xzf /tmp/pilrc.tar.gz -C /tmp \
 && cd /tmp/pilrc-3.2 \
 && sed -i \
    -e 's/^  long biWidth;/  PILRC_ULONG biWidth;/' \
    -e 's/^  long biHeight;/  PILRC_ULONG biHeight;/' \
    -e 's/^  long biXPelsPerMeter;/  PILRC_ULONG biXPelsPerMeter;/' \
    -e 's/^  long biYPelsPerMeter;/  PILRC_ULONG biYPelsPerMeter;/' \
    bitmap.c \
 && ./unix/configure && make \
 && cp pilrc /usr/local/bin/pilrc \
 && rm -rf /tmp/pilrc.tar.gz /tmp/pilrc-3.2

WORKDIR /work
