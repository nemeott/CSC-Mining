# ns-3.24.1 + Aldalbahias/VLC module
#
# Ubuntu 16.04 is used deliberately: ns-3.24's waf-based build expects
# Python 2 and predates the CMake-based ns-3 build system, so a modern
# base image (18.04+) will fight you on toolchain versions.
#
# Build:
#   docker build -t ns3-vlc .
#
# Run (interactive shell inside the built ns-3 tree):
#   docker run -it --rm -v "$(pwd)/results:/opt/ns-3.24.1/results" ns3-vlc
#
# Once inside the container, run an example with e.g.:
#   ./waf --run scratch/simple_vlc_link
#   ./waf --run scratch/VPPMtest_reference

FROM ubuntu:16.04

ENV DEBIAN_FRONTEND=noninteractive

# ---- 1. System / build dependencies ----
# 'python' on 16.04 resolves to Python 2.7, which is what ns-3.24's waf
# scripts require.
RUN apt-get update && apt-get install -y \
    gcc g++ python python-dev \
    mercurial git bzr \
    cmake p7zip-full unzip wget bzip2 \
    qt4-dev-tools \
    libsqlite3-dev libxml2 libxml2-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /opt

# ---- 2. Download and build ns-3.24.1 (ns-allinone) ----
# If this URL has moved, check https://www.nsnam.org/releases/ for the
# current link to the 3.24.1 (or 3.24) allinone tarball and substitute it.
RUN wget -q https://www.nsnam.org/releases/ns-allinone-3.24.1.tar.bz2 \
    && tar xjf ns-allinone-3.24.1.tar.bz2 \
    && rm ns-allinone-3.24.1.tar.bz2

WORKDIR /opt/ns-allinone-3.24.1

RUN python ./build.py --enable-examples --enable-tests

# ---- 3. Fetch the VLC module source from GitHub ----
WORKDIR /opt
RUN wget -q https://github.com/Aldalbahias/VLC/archive/refs/heads/master.zip -O vlc.zip \
    && unzip -q vlc.zip \
    && mv VLC-master vlc-src

# ---- 4. Generate the module skeleton, then overlay the real files ----
WORKDIR /opt/ns-allinone-3.24.1/ns-3.24.1/src

# create-module.py scaffolds src/vlcnew/{model,helper,examples,test,wscript}
# with placeholder content — we blow those placeholders away and replace
# them with the actual module source pulled from GitHub.
RUN python ./create-module.py vlcnew \
    && rm -rf vlcnew/model/* vlcnew/helper/* vlcnew/examples/* vlcnew/test/* vlcnew/wscript \
    && cp -r /opt/vlc-src/model/*    vlcnew/model/    2>/dev/null || true \
    && cp -r /opt/vlc-src/helper/*   vlcnew/helper/   2>/dev/null || true \
    && cp -r /opt/vlc-src/examples/* vlcnew/examples/ 2>/dev/null || true \
    && cp -r /opt/vlc-src/test/*     vlcnew/test/     2>/dev/null || true \
    && cp /opt/vlc-src/wscript       vlcnew/wscript

# ---- 5. Copy example scripts into scratch/ ----
WORKDIR /opt/ns-allinone-3.24.1/ns-3.24.1
COPY examples/simple_vlc_link.cc      scratch/simple_vlc_link.cc
COPY examples/VPPMtest_reference.cc   scratch/VPPMtest_reference.cc

# ---- 6. Build ns-3 with the vlcnew module included ----
# NOTE: the upstream repo has an open, unresolved GitHub issue titled
# "error will ./waf build" (github.com/Aldalbahias/VLC/issues/4) — if this
# step fails, that issue thread is the first place to check, and you may
# need to patch a header/include path in src/vlcnew by hand.
RUN ./waf configure --enable-examples --enable-tests \
    && ./waf build

RUN mkdir -p results
WORKDIR /opt/ns-allinone-3.24.1/ns-3.24.1

CMD ["/bin/bash"]
