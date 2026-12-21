FROM gcc:13
WORKDIR /app
RUN apt-get update && apt-get install -y libsqlite3-dev && rm -rf /var/lib/apt/lists/*
COPY . .
RUN g++ -O3 -std=c++17 -Iinclude -Ibackend server/main.cpp -lsqlite3 -lpthread -ldl -o hospital_server
CMD ["./hospital_server"]
