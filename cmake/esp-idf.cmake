# Shared ESP-IDF project setup. Keep project() in the board directory so
# IDF resolves sdkconfig defaults, partitions and main.cpp against that board.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../platforms/common/esp-idf")
set(COMPONENTS esp-idf)
set(PROJECT_VER "0.5.16-dev")
option(EVENINGOS_VFS "Enable the board filesystem" ON)
option(EVENINGOS_FLASH "Mount LittleFS alongside RAM storage" ON)
if(EVENINGOS_VFS AND EVENINGOS_FLASH)
  # Keep a previous RAM-only sdkconfig intact when switching profiles.
  set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig.flash")
  set(SDKCONFIG_DEFAULTS "sdkconfig.defaults;flash.defaults")
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
