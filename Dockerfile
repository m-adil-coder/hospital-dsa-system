FROM gcc:13
WORKDIR /app
RUN apt-get update && apt-get install -y libsqlite3-dev libpq-dev && rm -rf /var/lib/apt/lists/*
COPY . .
RUN [ -d frontend ] || ln -s . frontend
RUN g++ -O3 -std=c++17 -DUSE_POSTGRES -I. -I/usr/include/postgresql main.cpp -lpq -lsqlite3 -lpthread -ldl -o hospital_server || \
    g++ -O3 -std=c++17 -DUSE_POSTGRES -Iinclude -Ibackend -I/usr/include/postgresql server/main.cpp -lpq -lsqlite3 -lpthread -ldl -o hospital_server
CMD ["./hospital_server"]
