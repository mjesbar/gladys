docker run -d --rm \
  --name gladys-db \
  -p 8080:8080 \
  -v $HOME/.local/share/Gladys:/data \
  ghcr.io/coleifer/sqlite-web:latest \
  /data/history.db
