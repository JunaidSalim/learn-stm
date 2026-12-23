add_executable(timer
    Core/Src/main.cpp
    Core/Src/stm32f1xx_it.cpp
    startup_stm32f103xb.s)

target_include_directories(timer PRIVATE Core/Inc)

target_link_libraries(timer PRIVATE board)

target_link_options(timer PRIVATE
    -T${CMAKE_CURRENT_SOURCE_DIR}/STM32F103XX_FLASH.ld)

set_target_properties(timer PROPERTIES SUFFIX .elf)
