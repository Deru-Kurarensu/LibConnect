# Builds and runs the web version of LibConnect.
FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ libsqlite3-dev libpq-dev
WORKDIR /src
COPY include include
COPY src src
RUN g++ -std=c++17 -O2 -Iinclude src/web_main.cpp src/Database.cpp src/Library.cpp src/Benchmark.cpp \
    src/PostgresStore.cpp -I/usr/include/postgresql -o libconnect_web -lsqlite3 -lpq -pthread

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends libsqlite3-0 libpq5 ca-certificates \
    && rm -rf /var/lib/apt/lists/* && useradd --create-home app
WORKDIR /app
COPY --from=build /src/libconnect_web .
COPY web web
USER app
ENV DB_PATH=/home/app/libconnect.db
CMD ["./libconnect_web"]
