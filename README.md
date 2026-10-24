# Kung-Fu Chess

Kung-Fu Chess is a real-time multiplayer chess game: there are no turns, and pieces take
time to travel across the board. Players can move at the same time, jump to evade attacks,
and collide with pieces moving along intersecting paths.

The repository contains a C++20 game engine, a Windows desktop client, automated tests,
and a service-based server that can be run with Docker Compose or deployed to Kubernetes.

## Features

- Real-time chess gameplay with timed movement, jumps, captures, and collision handling.
- A desktop client that connects to the server over WebSockets.
- Multiplayer matchmaking, user accounts, and game-state updates.
- A layered C++ codebase with focused unit tests using doctest.
- Separate Gateway, Shard, Auth, and Matchmaker application services.

## Architecture

```text
Desktop client
     │ WebSocket
     ▼
  Gateway ───── Redis Pub/Sub ───── Game Shard(s)
                                      │
                         ┌────────────┴────────────┐
                         │ Redis request queues    │
                         ▼                         ▼
                       Auth                  Matchmaker
                         │
                         ▼
                    PostgreSQL
```

| Component | Responsibility |
| --- | --- |
| **Gateway** | Accepts client WebSocket connections and routes messages to Shards. |
| **Shard** | Runs authoritative game rooms, processes player commands, and publishes updates. |
| **Auth** | Handles account operations and owns the PostgreSQL connection. |
| **Matchmaker** | Pairs players and allocates games across Shards. |
| **Redis** | Carries messages between services and stores ephemeral routing and handoff data. |
| **PostgreSQL** | Stores durable account and rating data. |

The four application services are separate processes and Docker build targets. Docker Compose
also starts Redis and PostgreSQL, and runs two Shard instances using the same Shard image.
The Matchmaker currently keeps its queue in process memory, so the supplied configuration
runs one Matchmaker instance.

## Technology

- C++20
- WebSocket++ / standalone Asio
- Redis (Hiredis)
- SQLite and PostgreSQL account-store implementations
- doctest
- CMake for the Linux/Docker service build
- Visual Studio/MSBuild for the Windows solution and desktop client
- Docker Compose and Kubernetes manifests

## Run the server with Docker Compose

Prerequisites: Docker with the Compose plugin.

From the repository root:

```sh
docker compose up --build
```

This starts the Gateway on `localhost:9002`, two Shards, Auth, Matchmaker, Redis, and
PostgreSQL. The desktop client connects to the Gateway using WebSockets. Build and run the
Windows client from Visual Studio to play against this local stack.

Stop the stack with:

```sh
docker compose down
```

## Build on Windows

Open `Kung-Fu-Chess.sln` in Visual Studio, select the `x64` platform and a configuration
such as `Debug`, then build the solution. The solution includes the core library, desktop
client, server project, and doctest test runner.

Run the tests by starting the `Kung-Fu-Chess.Tests` project from Visual Studio. The Windows
solution is the development path for the desktop UI and tests; the CMake build is for the
Linux server containers.

## Kubernetes

The `k8s/` directory contains Kubernetes manifests for the application services, Redis, and
PostgreSQL. A local `kind` workflow is documented in [`k8s/README.md`](k8s/README.md).
It describes building and loading the service images, applying the manifests, and
connecting to the Gateway with port-forwarding.

The manifests are a development/local-cluster setup, not a production-ready deployment.
Before using a real cluster, configure real image names and secure secrets, and review the
storage, availability, health-check, and operational requirements. The Matchmaker must
remain at one replica with its current in-memory queue.

## Repository layout

| Path | Contents |
| --- | --- |
| `Kung-Fu-Chess/` | Shared engine, protocol, game-server logic, and service components. |
| `Kung-Fu-Chess.UI/` | Windows desktop client. |
| `Kung-Fu-Chess.Server/` | Game Shard executable entry point. |
| `Kung-Fu-Chess.Gateway/` | Gateway executable entry point. |
| `Kung-Fu-Chess.Auth/` | Authentication service executable entry point. |
| `Kung-Fu-Chess.Matchmaker/` | Matchmaking service executable entry point. |
| `Kung-Fu-Chess.Tests/` | doctest test runner and unit tests. |
| `third_party/` | Vendored dependencies used by the project. |
| `tools/` | Development and end-to-end testing utilities. |
| `k8s/` | Kubernetes manifests and local deployment instructions. |
