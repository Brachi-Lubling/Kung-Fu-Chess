# Kubernetes manifests

Maps every `docker-compose.yml` service to the cluster. See the Dockerfile's 4 build
targets (`runtime`, `gateway`, `auth`, `matchmaker`) -- each needs to be built and pushed
to a registry your cluster can pull from before `kubectl apply` will work, since these
manifests reference placeholder image names:

```
docker build --target runtime    -t <registry>/kfc-shard:latest .
docker build --target gateway    -t <registry>/kfc-gateway:latest .
docker build --target auth       -t <registry>/kfc-auth:latest .
docker build --target matchmaker -t <registry>/kfc-matchmaker:latest .
docker push <registry>/kfc-shard:latest
docker push <registry>/kfc-gateway:latest
docker push <registry>/kfc-auth:latest
docker push <registry>/kfc-matchmaker:latest
```

Then update the `image:` line in `shard.yaml`/`gateway.yaml`/`auth.yaml`/`matchmaker.yaml`
to match, and apply:

```
kubectl apply -k k8s/
```

Before applying to any real (non-throwaway) cluster: replace `secret.yaml`'s plaintext
values -- see the warning comment at the top of that file.

## Trying it locally against `kind`, no registry needed

`../k8s-kind/` is a small overlay for smoke-testing this whole manifest set on a local
[`kind`](https://kind.sigs.k8s.io/) cluster without touching a real registry at all --
`kind load docker-image` puts a locally-built image straight into the cluster's
containerd, so there's nothing to push:

```
kind create cluster --name kfc
docker build --target runtime    -t kungfuchess/kfc-shard:latest .
docker build --target gateway    -t kungfuchess/kfc-gateway:latest .
docker build --target auth       -t kungfuchess/kfc-auth:latest .
docker build --target matchmaker -t kungfuchess/kfc-matchmaker:latest .
docker pull redis:7-alpine && docker pull postgres:16-alpine   # if not already local
kind load docker-image kungfuchess/kfc-shard:latest kungfuchess/kfc-gateway:latest \
  kungfuchess/kfc-auth:latest kungfuchess/kfc-matchmaker:latest \
  redis:7-alpine postgres:16-alpine --name kfc
kubectl apply -k ../k8s-kind/
kubectl -n kungfuchess get pods -w   # first CrashLoopBackOff cycle while redis/postgres
                                      # start is expected -- no readiness probes exist
                                      # (see shard.yaml/auth.yaml's comments), same
                                      # "container running = ready" fallback compose uses
kubectl -n kungfuchess port-forward svc/kfc-gateway 19002:9002
```

Verified end-to-end this way (2026-07-31): a real client register -> play -> matched
(same room, opposite colors) -> snapshot broadcast round trip through
`ws://127.0.0.1:19002/`, i.e. the actual client -> Gateway -> Redis -> Shard -> Redis RPC
-> Auth/Matchmaker -> Postgres/in-memory -> back chain, running as real pods on a real
(if local) Kubernetes API server -- not just `kubectl kustomize` rendering.
