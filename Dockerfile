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
RUN mkdir -p /root/.jieli && \
    if [ -f toolchain.tar.xz ]; then \
        tar -xf toolchain.tar.xz -C /root/.jieli && \
        TC=$(ls -d /root/.jieli/jieli-linux-toolchains-* 2>/dev/null | sort | tail -1) && \
        if [ -n "$TC" ]; then \
            ln -sfn "$(basename "$TC")" /root/.jieli/toolchain && \
            echo "✓ Toolchain extracted and linked"; \
        else \
            echo "⚠ Toolchain extracted but folder not found"; \
        fi; \
    else \
        echo "⚠ toolchain.tar.xz not found"; \
    fi

# Copy AC79 SDK from build context (if present)
RUN if [ -d fw-AC79_AIoT_SDK ]; then \
        cp -r fw-AC79_AIoT_SDK /root/ac79 && \
        echo "✓ SDK copied"; \
    else \
        echo "⚠ fw-AC79_AIoT_SDK not found in build context"; \
    fi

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
