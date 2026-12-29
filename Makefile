.PHONY: all run test sim clean consumer
PRODUCT ?= EveningOS
PROMPT ?= evening@device:/$
export EVENINGOS_MAKE_PRODUCT := $(value PRODUCT)
export EVENINGOS_MAKE_PROMPT := $(value PROMPT)
BRAND = -DEVENINGOS_PRODUCT="$$EVENINGOS_MAKE_PRODUCT" -DEVENINGOS_PROMPT="$$EVENINGOS_MAKE_PROMPT"
all:
	cmake --preset linux $(BRAND)
	cmake --build --preset linux --parallel 4
run: all
	./build/eveningos
test: all consumer
	ctest --preset linux
sim:
	cmake --preset sim $(BRAND)
	cmake --build --preset sim --parallel 4
	ctest --preset sim
consumer:
	cmake -S tests/consumer -B build/consumer $(BRAND)
	cmake --build build/consumer
	./build/consumer/example
clean:
	cmake -E rm -rf build

.PHONY: coverage
coverage:
	cmake -S . -B build/coverage -DEVENINGOS_SIM=ON -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_FLAGS="--coverage -O0"
	find build/coverage -type f \( -name '*.gcno' -o -name '*.gcda' \) -delete
	cmake --build build/coverage --clean-first --parallel 4
	ctest --test-dir build/coverage --output-on-failure
	python3 tests/line_coverage.py build/coverage
