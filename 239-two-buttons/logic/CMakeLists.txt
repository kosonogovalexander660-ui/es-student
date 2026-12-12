add_library(logic STATIC
    api/api.c
    api/api-callbacks.c
    led-task/led-task.c
    button-task/button-task.c
    pi-task/pi-task.c
)
target_include_directories(logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(logic PUBLIC stdio_text_protocol PRIVATE platform systime device profiling)
