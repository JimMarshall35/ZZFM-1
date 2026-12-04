FROM docker.io/emscripten/emsdk:3.1.74
RUN curl -LsSf https://astral.sh/uv/install.sh | sh
ENV PATH="/root/.local/bin:${PATH}"
RUN python3 -m pip install pillow==12.3.0
RUN git clone --depth 1 \
      --branch AC79NN_SDK_V1.2.1_2023-12-13 \
      https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git \
      ~/fw-AC79_AIoT_SDK
WORKDIR /work
COPY fm1-base /work/fm1-base
RUN fm1-base/tools/get_toolchain.sh
RUN fm1-base/tools/setup_toolchain.sh
RUN apt-get update && apt-get install -y libfribidi0