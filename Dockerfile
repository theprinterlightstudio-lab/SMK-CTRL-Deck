# ARBI MIDI Firmware Build Container
#
# Usage:
#   docker build -t arbi-midi-build .
#   docker run --rm -v $(pwd)/build:/app/build arbi-midi-build
#   docker run --rm -v $(pwd)/build:/app/build arbi-midi-build elite
#   docker run --rm -v $(pwd)/build:/app/build arbi-midi-build pro
#   docker run --rm -v $(pwd)/build:/app/build arbi-midi-build mke
#   docker run --rm -v $(pwd)/build:/app/build arbi-midi-build all

FROM ubuntu:22.04

LABEL maintainer="ARBI MIDI Project"
LABEL description="ARBI MIDI Firmware Build Environment"

# Prevent interactive prompts
ENV DEBIAN_FRONTEND=noninteractive

# Install base dependencies
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    wget \
    git \
    python3 \
    python3-pip \
    python3-dev \
    xz-utils \
    tar \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

# Install Python dependencies
RUN pip3 install --no-cache-dir Pillow

# Create build directory
WORKDIR /app

# Copy project files
COPY . /app/

# Download and extract JieLi Toolchain
RUN if [ -f toolchain.tar.xz ]; then \
        mkdir -p /root/.jieli && \
        tar -xf toolchain.tar.xz -C /root/.jieli && \
        echo "✓ Toolchain extracted"; \
    else \
        echo "⚠ toolchain.tar.xz not found"; \
    fi

# Download AC79 SDK (if not present, comment out or add download URL)
# RUN if [ ! -d /root/ac79 ]; then \
#        mkdir -p /root/ac79 && \
#        wget -O /tmp/ac79-sdk.tar.gz https://example.com/ac79-sdk.tar.gz && \
#        tar -xzf /tmp/ac79-sdk.tar.gz -C /root/ac79; \
#    fi

# Set up environment
ENV PYTHON=python3
ENV JIELI_TOOLCHAIN=/root/.jieli/toolchain
ENV AC79_SDK=/root/ac79
ENV PATH=/root/.jieli/toolchain/pi32v2/bin:$PATH

# Create output directory
RUN mkdir -p /app/build

# Build script entrypoint
ENTRYPOINT ["/app/docker-entrypoint.sh"]
CMD ["elite"]
