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
