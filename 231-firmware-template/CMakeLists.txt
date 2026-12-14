cmake_minimum_required(VERSION 3.15)

set(PICO_BOARD pico)
set(PICO_PLATFORM rp2040)

include(pico_sdk_import.cmake)

project(231_firmware_template)

pico_sdk_init()

add_compile_options(-Wall)

add_subdirectory(../libs ${CMAKE_BINARY_DIR}/libs)
target_compile_definitions(profiling PUBLIC PROFILING_ENABLED=1)

add_executable(${PROJECT_NAME}
    main.c
    led-task/led-task.c
    button-task/button-task.c
    pi-task/pi-task.c
    api/api.c
)

target_include_directories(${PROJECT_NAME} PRIVATE
    .
    led-task
    button-task
    pi-task
    api
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    pico_stdlib
    stdio_text_protocol
    systime
    profiling
    device
    logging
)

pico_enable_stdio_usb(${PROJECT_NAME} 1)
pico_enable_stdio_uart(${PROJECT_NAME} 0)

pico_add_extra_outputs(${PROJECT_NAME})
