# syntax=docker/dockerfile:1

# ---- build stage: full toolchain, discarded after build ----
FROM debian:bookworm AS build

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build pkg-config \
    libssl-dev libpq-dev libhiredis-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY CMakeLists.txt ./
COPY Kung-Fu-Chess ./Kung-Fu-Chess
COPY Kung-Fu-Chess.Server ./Kung-Fu-Chess.Server
COPY Kung-Fu-Chess.Gateway ./Kung-Fu-Chess.Gateway
COPY third_party ./third_party

RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build --target kfc_server -j "$(nproc)"

# ---- runtime stage: just the binary + whatever it actually links against ----
FROM debian:bookworm-slim AS runtime

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates libssl3 libpq5 libhiredis0.14 \
    && rm -rf /var/lib/apt/lists/*

COPY --from=build /src/build/Kung-Fu-Chess.Server/kfc_server /usr/local/bin/kfc_server

EXPOSE 9002
ENTRYPOINT ["/usr/local/bin/kfc_server"]
