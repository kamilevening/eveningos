.PHONY: all run test sim clean consumer
PRODUCT ?= EveningOS
HISTORY ?= 5
CONFIG ?= ON
VI ?= ON
VI_BUFFER ?= 2048
SCRIPTING ?= ON
LUA ?= OFF
FEATURE_FLAGS = -DEVENINGOS_LUA=$(LUA) -DEVENINGOS_SCRIPTING=$(SCRIPTING) -DEVENINGOS_CONFIG=$(CONFIG) -DEVENINGOS_VI=$(VI) -DEVENINGOS_VI_BUFFER=$(VI_BUFFER)
PROMPT ?= evening@device:/$
export EVENINGOS_MAKE_PRODUCT := $(value PRODUCT)
export EVENINGOS_MAKE_PROMPT := $(value PROMPT)
BRAND = $(FEATURE_FLAGS) -DEVENINGOS_HISTORY_SIZE=$(HISTORY) -DEVENINGOS_PRODUCT="$$EVENINGOS_MAKE_PRODUCT" -DEVENINGOS_PROMPT="$$EVENINGOS_MAKE_PROMPT"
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

# Run after sourcing ESP-IDF's export.sh.
ESP32C3_DIR := platforms/esp32c3
ESP32C3_VFS ?= ON
ESP32C3_FLASH ?= $(ESP32C3_VFS)
ifneq ($(filter-out ON OFF,$(ESP32C3_VFS) $(ESP32C3_FLASH)),)
$(error ESP32C3_VFS and ESP32C3_FLASH accept ON or OFF)
endif
ESP32C3_STATE ?= $(CURDIR)/.eveningos/esp32c3.bin
ESP32C3_BUILD := $(CURDIR)/build/idf/esp32c3
ifeq ($(ESP32C3_VFS)-$(ESP32C3_FLASH),ON-ON)
ESP32C3_SAVE := "$(ESP32C3_STATE)"
else
ESP32C3_BUILD := $(CURDIR)/build/idf/esp32c3-volatile
endif
ESP32C3_PROBE ?= OFF
ESP32C3_IDF = idf.py -D EVENINGOS_RESOURCE_PROBE=$(ESP32C3_PROBE) $(FEATURE_FLAGS) -D EVENINGOS_HISTORY_SIZE=$(HISTORY) -D EVENINGOS_FLASH=$(ESP32C3_FLASH) -D EVENINGOS_VFS=$(ESP32C3_VFS) -C "$(ESP32C3_DIR)" -B "$(ESP32C3_BUILD)"

ESP32C3_RUN = python3 $(ESP32C3_DIR)/qemu.py "$(ESP32C3_BUILD)/qemu_flash.bin"

.PHONY: esp32c3 esp32c3-image esp32c3-qemu esp32c3-size esp32c3-flash esp32c3-test
esp32c3:
	$(ESP32C3_IDF) build
esp32c3-image: esp32c3
	cd "$(ESP32C3_BUILD)" && python3 -m esptool --chip esp32c3 merge_bin -o qemu_flash.bin --fill-flash-size 2MB @flash_args
esp32c3-qemu: esp32c3-image
	$(ESP32C3_RUN) $(ESP32C3_SAVE)
esp32c3-size:
	$(ESP32C3_IDF) size
esp32c3-flash:
	$(ESP32C3_IDF) $(if $(PORT),-p "$(PORT)") flash
esp32c3-test: esp32c3-image
ifeq ($(ESP32C3_PROBE),OFF)
	python3 tests/esp32c3_size.py "$(ESP32C3_BUILD)/eveningos"
endif
	ESP32C3_PROBE=$(ESP32C3_PROBE) LUA=$(LUA) SCRIPTING=$(SCRIPTING) CONFIG=$(CONFIG) VI=$(VI) VI_BUFFER=$(VI_BUFFER) HISTORY=$(HISTORY) python3 tests/esp32c3_boot.py $(ESP32C3_VFS) $(ESP32C3_FLASH) $(ESP32C3_RUN)

# Measure the normal image, then run the probes in a separate QEMU build.
.PHONY: esp32c3-audit
esp32c3-audit: esp32c3
	python3 tests/esp32c3_size.py "$(ESP32C3_BUILD)/eveningos"
	$(MAKE) esp32c3-test ESP32C3_PROBE=ON ESP32C3_BUILD="$(ESP32C3_BUILD)-audit"

# The self-test image has its own SDK configuration, build tree and flash.
ESP32C3_TEST_BUILD := $(CURDIR)/build/esp32c3-tests
.PHONY: esp32c3-common test-all test-profile test-matrix
esp32c3-common:
	idf.py $(FEATURE_FLAGS) -D EVENINGOS_HISTORY_SIZE=$(HISTORY) -C tests/esp32c3 -B "$(ESP32C3_TEST_BUILD)" build
	cd "$(ESP32C3_TEST_BUILD)" && python3 -m esptool --chip esp32c3 merge_bin -o qemu_flash.bin --fill-flash-size 2MB @flash_args
	LUA=$(LUA) python3 tests/esp32c3_common.py $(ESP32C3_DIR)/qemu.py "$(ESP32C3_TEST_BUILD)/qemu_flash.bin"

# Run serially even with make -j. The Linux and simulator presets share their
# build directories across profiles. Finish with the normal Lua-free build.
test-all:
	@python3 tests/summary.py "$(MAKE)" test-matrix

test-matrix:
	$(MAKE) test-profile LUA=ON SCRIPTING=ON VI=ON CONFIG=ON
	$(MAKE) test-profile LUA=OFF SCRIPTING=ON VI=ON CONFIG=ON
	@echo "=== Minimal firmware ==="
	$(MAKE) esp32c3-test LUA=OFF ESP32C3_VFS=OFF ESP32C3_FLASH=OFF ESP32C3_BUILD="$(CURDIR)/build/idf/test-minimal"
	@echo "=== Branding ==="
	sh tests/branding.sh

test-profile:
	@echo "=== Linux (LUA=$(LUA)) ==="
	$(MAKE) test
	@echo "=== FreeRTOS simulator (LUA=$(LUA)) ==="
	$(MAKE) sim
	@echo "=== ESP32-C3 common (LUA=$(LUA)) ==="
	$(MAKE) esp32c3-common
	@echo "=== ESP32-C3 RAM (LUA=$(LUA)) ==="
	$(MAKE) esp32c3-test ESP32C3_VFS=ON ESP32C3_FLASH=OFF ESP32C3_BUILD="$(CURDIR)/build/idf/test-ram-$(LUA)"
	@echo "=== ESP32-C3 flash (LUA=$(LUA)) ==="
	$(MAKE) esp32c3-test ESP32C3_VFS=ON ESP32C3_FLASH=ON ESP32C3_BUILD="$(CURDIR)/build/idf/test-flash-$(LUA)"
