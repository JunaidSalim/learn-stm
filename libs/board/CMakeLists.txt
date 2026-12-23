add_library(board STATIC src/board.cpp)
target_include_directories(board PUBLIC include)
target_link_libraries(board PUBLIC STM32_Drivers)

# newlib system calls (_write, _sbrk, ...) are compiled into every app that links board.
# INTERFACE, not part of the static library: libc is linked after board, so the linker
# would skip these objects and fall back to the nosys stubs (the "not implemented" warnings).
target_sources(board INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/syscalls.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/sysmem.c)
