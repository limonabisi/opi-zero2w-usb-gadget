# Optional reproducible Linux build environment for local Docker builds
# Usage:
#   docker build -t opi-gadget-builder .
#   docker run --rm -v "$(pwd):/work" -e STORAGE_SIZE_MB=512 opi-gadget-builder

FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
	bash \
	bc \
	binutils \
	bison \
	build-essential \
	bzip2 \
	ca-certificates \
	cpio \
	diffutils \
	file \
	findutils \
	flex \
	g++ \
	gcc \
	git \
	gzip \
	libncurses-dev \
	libssl-dev \
	make \
	patch \
	perl \
	python3 \
	python3-dev \
	python3-setuptools \
	rsync \
	sed \
	tar \
	unzip \
	wget \
	xz-utils \
	&& rm -rf /var/lib/apt/lists/*

# Buildroot refuses to run as root unless FORCE_UNSAFE_CONFIGURE=1; use non-root builder user
RUN useradd -m -s /bin/bash builder
USER builder
WORKDIR /work

ENTRYPOINT ["./build.sh"]
