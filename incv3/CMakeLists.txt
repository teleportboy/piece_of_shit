cmake_minimum_required(VERSION 3.16)
project(incv3 C CXX ASM)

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
    IN_ANGLE485
)

set(COMMON_C_FLAGS "${MCU_FLAGS} -fno-common -fno-builtin -ffunction-sections -fdata-sections")
set(COMMON_CXX_FLAGS "${COMMON_C_FLAGS} -std=c++11 -fno-rtti -fno-exceptions -fno-threadsafe-statics -fno-asynchronous-unwind-tables")
set(COMMON_LINK_FLAGS
    -mcpu=cortex-m0 -mthumb
    -nostdlib
    -Wl,--gc-sections
    -Wl,-print-memory-usage
    -Wl,--cref
)

set(CMAKE_C_FLAGS "${COMMON_C_FLAGS}" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS "${COMMON_CXX_FLAGS}" CACHE STRING "" FORCE)
set(CMAKE_ASM_FLAGS "${MCU_FLAGS} -x assembler-with-cpp" CACHE STRING "" FORCE)
set(CMAKE_C_FLAGS_RELEASE "-O2" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS_RELEASE "-O2" CACHE STRING "" FORCE)

set(SHARED_DIR ${CMAKE_SOURCE_DIR}/shared)
set(SHARED_INCLUDES
    ${SHARED_DIR}
    ${SHARED_DIR}/lpc_chip_82x/inc
    ${SHARED_DIR}/include
    ${SHARED_DIR}/uart
    ${SHARED_DIR}/initt
)

set(SHARED_SOURCES_C
    ${SHARED_DIR}/lpc_chip_82x/src/chip_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/clock_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/gpio_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/i2c_common_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/iap.c
    ${SHARED_DIR}/lpc_chip_82x/src/iocon_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/swm_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/syscon_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/sysinit_8xx.c
    ${SHARED_DIR}/lpc_chip_82x/src/uart_8xx.c
    ${SHARED_DIR}/system/crp.c
    ${SHARED_DIR}/system/mtb.c
    ${SHARED_DIR}/system/sysinit.c
    ${SHARED_DIR}/initt/inmux.c
    ${SHARED_DIR}/initt/iocon.c
    ${SHARED_DIR}/initt/swm.c
    ${SHARED_DIR}/wdttool.c
)

set(SHARED_SOURCES_CXX
    ${SHARED_DIR}/uart/uart.cpp
    ${SHARED_DIR}/uart/armuart.cpp
    ${SHARED_DIR}/uart/modbussimple.cpp
)

set(SHARED_SOURCES_ASM
    ${SHARED_DIR}/system/aeabi_romdiv_patch.s
    ${SHARED_DIR}/system/lmul.s
)

add_subdirectory(boot)
add_subdirectory(app)
