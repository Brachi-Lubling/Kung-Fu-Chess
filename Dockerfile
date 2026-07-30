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
COPY Kung-Fu-Chess.Auth ./Kung-Fu-Chess.Auth
COPY third_party ./third_party

RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build --target kfc_server kfc_gateway kfc_auth -j "$(nproc)"

# ---- runtime stage: Shard. No client-facing port at all -- it only ever talks to a
# Gateway over Redis (see Kung-Fu-Chess.Server/src/main.cpp, which now requires
# REDIS_URL and never opens a socket in production). ----
FROM debian:bookworm-slim AS runtime

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates libssl3 libpq5 libhiredis0.14 \
    && rm -rf /var/lib/apt/lists/*

COPY --from=build /src/build/Kung-Fu-Chess.Server/kfc_server /usr/local/bin/kfc_server

ENTRYPOINT ["/usr/local/bin/kfc_server"]

# ---- runtime stage: Gateway. The one client-facing service; needs only hiredis
# (ldd-verified) -- it never links AccountStore/libpq/OpenSSL at all. ----
FROM debian:bookworm-slim AS gateway

RUN apt-get update && apt-get install -y --no-install-recommends \
    libhiredis0.14 \
    && rm -rf /var/lib/apt/lists/*

COPY --from=build /src/build/Kung-Fu-Chess.Gateway/kfc_gateway /usr/local/bin/kfc_gateway

EXPOSE 9002
ENTRYPOINT ["/usr/local/bin/kfc_gateway"]

# ---- runtime stage: Auth service. Owns the one real AccountStore backend left in the
# system -- needs the same libssl3/libpq5/libhiredis0.14 as the Shard runtime stage, since
# it links kfc_core (Sqlite/PostgresAccountStore + hiredis-based RedisRequestServer). No
# client-facing port at all -- only ever reachable via Redis, like the Shard. ----
FROM debian:bookworm-slim AS auth

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates libssl3 libpq5 libhiredis0.14 \
    && rm -rf /var/lib/apt/lists/*

COPY --from=build /src/build/Kung-Fu-Chess.Auth/kfc_auth /usr/local/bin/kfc_auth

ENTRYPOINT ["/usr/local/bin/kfc_auth"]
