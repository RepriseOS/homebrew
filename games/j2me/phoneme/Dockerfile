FROM debian:bookworm
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential gcc-12-multilib g++-12-multilib g++-arm-linux-gnueabi \
    python3-minimal perl gawk zip unzip git curl ca-certificates \
    && rm -rf /var/lib/apt/lists/*
ARG JDK_SHA=1aaa3dcd00a4fc3cc0a072aae1737f31b4a313ad4a8a4a112f3cb9ca6ceba388
RUN mkdir /opt/jdk7 && curl -fsSL https://cdn.azul.com/zulu/bin/zulu7.24.0.1-ca-jdk7.0.191-linux_x64.tar.gz -o /tmp/jdk.tgz \
    && echo "$JDK_SHA  /tmp/jdk.tgz" | sha256sum -c - \
    && tar -xzf /tmp/jdk.tgz -C /opt/jdk7 --strip-components=1 && rm /tmp/jdk.tgz
ARG PHONEME_REV=d5c6a2f5f46e2e321f270b8a2b2cf29b1abdf7bd
RUN git clone --sparse --filter=blob:none --no-checkout https://github.com/slrmoon/j2me-funkey-rgnano.git /source \
    && cd /source && git sparse-checkout set runtime/cldc runtime/jpeg runtime/midp runtime/pcsl runtime/tools \
    && git checkout --detach "$PHONEME_REV"
COPY arm926.patch /tmp/arm926.patch
RUN git -C /source apply /tmp/arm926.patch
RUN apt-get update && apt-get install -y --no-install-recommends python3 && rm -rf /var/lib/apt/lists/*
ENV JDK_DIR=/opt/jdk7
WORKDIR /port
ENTRYPOINT ["sh", "/port/build-core.sh"]
