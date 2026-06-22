cmake_minimum_required(VERSION 3.16)
project(incv3stand C CXX ASM)

# ---- MCU / common flags (LPC824, Cortex-M0+, runs on IRC 12 MHz, no SystemInit) ----
set(MCU_FLAGS "-mcpu=cortex-m0 -mthumb")

set(COMMON_DEFS
    __USE_ROMDIVIDE
    CORE_M0PLUS
    __MTB_DISABLE
    __MTB_BUFFER_SIZE=256
    CPP_NO_HEAP
    __LPC82X__
    __LPC824__
    NO_BOARD_LIB
)

set(COMMON_C_FLAGS   "${MCU_FLAGS} -fno-common -fno-builtin -ffunction-sections -fdata-sections")
set(COMMON_CXX_FLAGS "${COMMON_C_FLAGS} -std=c++11 -fno-rtti -fno-exceptions -fno-threadsafe-statics -fno-asynchronous-unwind-tables")

set(CMAKE_C_FLAGS         "${COMMON_C_FLAGS}"   CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS       "${COMMON_CXX_FLAGS}" CACHE STRING "" FORCE)
set(CMAKE_ASM_FLAGS       "${MCU_FLAGS} -x assembler-with-cpp" CACHE STRING "" FORCE)
set(CMAKE_C_FLAGS_RELEASE   "-Os" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS_RELEASE "-Os" CACHE STRING "" FORCE)

set(SHARED_DIR ${CMAKE_SOURCE_DIR}/shared)
set(TARGET incv3stand)

add_executable(${TARGET}
    # ---- stand application ----
    src/main.cpp
    src/spi.cpp
    src/uart0.cpp
    src/log.cpp
    src/ism330dlc.cpp
    src/ism_backend.cpp
    src/params.cpp
    src/proto.cpp
    src/telemetry.cpp
    src/events.cpp
    src/cmd.cpp
    src/store.cpp
    src/led.cpp
    src/rtt/SEGGER_RTT.c
    # ---- LPCOpen chip layer (subset actually used) ----
    ${SHARED_DIR}/lpc_chip_82x/src/chip_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/clock_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/gpio_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/swm_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/iocon_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/syscon_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/sysinit_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/uart_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/iap.c
    # ---- system / startup ----
    ${SHARED_DIR}/system/sysinit.c
    ${SHARED_DIR}/system/cr_startup_lpc82x.cpp
    ${SHARED_DIR}/system/cr_cpp_config.cpp
    ${SHARED_DIR}/system/aeabi_romdiv_patch.s
    ${SHARED_DIR}/system/lmul.s
)

target_include_directories(${TARGET} PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/rtt
    ${SHARED_DIR}
    ${SHARED_DIR}/include
    ${SHARED_DIR}/lpc_chip_82x/inc
)

target_compile_definitions(${TARGET} PRIVATE ${COMMON_DEFS})
target_compile_options(${TARGET} PRIVATE -Wall)

set(LD ${CMAKE_SOURCE_DIR}/linker/stand.ld)
target_link_options(${TARGET} PRIVATE
    -mcpu=cortex-m0 -mthumb
    -nostdlib
    -Wl,--gc-sections
    -Wl,-print-memory-usage
    -Wl,--cref
    -T${LD}
    -L${CMAKE_SOURCE_DIR}/linker
    -Wl,-Map=${TARGET}.map
)

add_custom_command(TARGET ${TARGET} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${TARGET}> ${TARGET}.bin
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:${TARGET}> ${TARGET}.hex
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${TARGET}>
    COMMENT "objcopy -> ${TARGET}.bin / ${TARGET}.hex"
)
