set(BOOT_TARGET incv3_boot)

set(BOOT_SOURCES_CXX
    src/mainboot1.cpp
    src/buslogic.cpp
    src/flasher.cpp
    src/sectorsholder.cpp
    src/renewlogic.cpp
    src/modbusconstant.cpp
    src/testabilities.cpp
    src/cr_startup_lpc82x_boot.cpp
    src/cr_cpp_config_boot.cpp
)

# Загрузчик не использует lmul.s (нет 64-бит математики)
set(BOOT_SHARED_ASM
    ${SHARED_DIR}/system/aeabi_romdiv_patch.s
)

set(BOOT_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/linker/boot1spur_Release.ld)

add_executable(${BOOT_TARGET}
    ${SHARED_SOURCES_C}
    ${SHARED_SOURCES_CXX}
    ${BOOT_SHARED_ASM}
    ${BOOT_SOURCES_CXX}
)

# Загрузчик собираем с -Os (optimize for size) -- 9 КБ лимит
target_compile_options(${BOOT_TARGET} PRIVATE -Os)

target_include_directories(${BOOT_TARGET} PRIVATE
    ${SHARED_INCLUDES}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(${BOOT_TARGET} PRIVATE
    ${COMMON_DEFS}
    REDUCE_UART_PRINTF
)

target_link_options(${BOOT_TARGET} PRIVATE
    ${COMMON_LINK_FLAGS}
    -T${BOOT_LINKER_SCRIPT}
    -L${CMAKE_CURRENT_SOURCE_DIR}/linker
    -Wl,-Map=${BOOT_TARGET}.map
)

add_custom_command(TARGET ${BOOT_TARGET} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${BOOT_TARGET}> ${BOOT_TARGET}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${BOOT_TARGET}>
    COMMENT "Generating ${BOOT_TARGET}.bin"
)
