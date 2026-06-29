set(APP_TARGET incv3_app)

set(APP_SOURCES_C)

set(APP_SOURCES_CXX
    src/mainAngle2.cpp
    src/anglebus.cpp
    src/angleai.cpp
    src/angleaiproto.cpp
    src/anglecalculator.cpp
    src/angleconfig.cpp
    src/fastmath.cpp
    src/measholder.cpp
    src/modbusangleconsts.cpp
    src/adxl/adxl363.cpp
    src/adxl/adxl363registers.cpp
    src/adxl/adxltypes.cpp
    src/adxl/spilpc.cpp
    src/adxl/commons.cpp
    ${SHARED_DIR}/StrIntFloat.cpp
    ${SHARED_DIR}/uuid.cpp
    ${SHARED_DIR}/system/nanolibutils.cpp
    ${SHARED_DIR}/system/cr_startup_lpc82x.cpp
    ${SHARED_DIR}/system/cr_cpp_config.cpp
)

set(APP_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/linker/incv3_Release.ld)

add_executable(${APP_TARGET}
    ${SHARED_SOURCES_C}
    ${SHARED_SOURCES_CXX}
    ${SHARED_SOURCES_ASM}
    ${APP_SOURCES_C}
    ${APP_SOURCES_CXX}
)

target_include_directories(${APP_TARGET} PRIVATE
    ${SHARED_INCLUDES}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/adxl
)

target_compile_definitions(${APP_TARGET} PRIVATE
    ${COMMON_DEFS}
)

target_compile_options(${APP_TARGET} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:
        -Wextra -pedantic -Wno-vla -Winit-self -Wunreachable-code
        -Wswitch-enum -Wunused -Wundef
        -Wlarger-than=3000 -Wframe-larger-than=512 -Wstack-usage=512
        -Wold-style-cast -Wdouble-promotion -Wshadow
    >
)

target_link_options(${APP_TARGET} PRIVATE
    ${COMMON_LINK_FLAGS}
    -T${APP_LINKER_SCRIPT}
    -L${CMAKE_CURRENT_SOURCE_DIR}/linker
    -Wl,-Map=${APP_TARGET}.map
)

add_custom_command(TARGET ${APP_TARGET} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${APP_TARGET}> ${APP_TARGET}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${APP_TARGET}>
    COMMENT "Generating ${APP_TARGET}.bin"
)
