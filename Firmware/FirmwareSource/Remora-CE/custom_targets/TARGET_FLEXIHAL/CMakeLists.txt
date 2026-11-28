# FlexiHAL (STM32F446RE, 25 MHz HSE) custom target for Mbed CE
add_library(mbed-flexihal INTERFACE)

target_sources(mbed-flexihal
    INTERFACE
        PeripheralPins.c
)

target_include_directories(mbed-flexihal
    INTERFACE
        .
)

target_link_libraries(mbed-flexihal INTERFACE mbed-stm32f446xe)
