add_executable(dma-speed
    Core/Src/main.cpp
    Core/Src/stm32f1xx_it.cpp
    Core/Src/syscalls.c
    Core/Src/sysmem.c
    startup_stm32f103xb.s)

target_include_directories(dma-speed PRIVATE Core/Inc)

target_link_libraries(dma-speed PRIVATE board)

target_link_options(dma-speed PRIVATE
    -T${CMAKE_CURRENT_SOURCE_DIR}/STM32F103XX_FLASH.ld)

set_target_properties(dma-speed PROPERTIES SUFFIX .elf)
