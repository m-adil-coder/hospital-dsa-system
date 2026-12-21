FROM gcc:13
WORKDIR /app
COPY . .
RUN gcc -O2 -c include/sqlite3.c -o sqlite3.o && g++ -O3 -std=c++17 -Iinclude -Ibackend server/main.cpp sqlite3.o -lpthread -ldl -o hospital_server
CMD ["./hospital_server"]
