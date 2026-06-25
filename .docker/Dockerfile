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
RUN curl -fsSL -o /tmp/pilrc.tar.gz \
    https://downloads.sourceforge.net/project/pilrc/pilrc/3.2/pilrc-3.2.tar.gz \
 && tar -xzf /tmp/pilrc.tar.gz -C /tmp \
 && cd /tmp/pilrc-3.2 && ./unix/configure && make \
 && cp pilrc /usr/local/bin/pilrc \
 && rm -rf /tmp/pilrc.tar.gz /tmp/pilrc-3.2

WORKDIR /work
