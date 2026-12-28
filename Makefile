.PHONY: all run test sim clean consumer
all:
	cmake --preset linux
	cmake --build --preset linux --parallel 4
run: all
	./build/eveningos
test: all consumer
	ctest --preset linux
sim:
	cmake --preset sim
	cmake --build --preset sim --parallel 4
	ctest --preset sim
consumer:
	cmake -S tests/consumer -B build/consumer
	cmake --build build/consumer
	./build/consumer/example
clean:
	cmake -E rm -rf build
