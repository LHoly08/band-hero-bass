idf_component_register(
    SRCS "main.cpp" "Utils.cpp" "PeerConfig.cpp" "Contracts.cpp"
    INCLUDE_DIRS 
      "../include"
    REQUIRES 
        esp_adc
        nvs_flash
        esp_wifi
        esp_netif
        freertos
        esp_driver_gpio
        esp_driver_gptimer
        driver
)

set(MAC "000000000000" CACHE STRING "Hub MAC, 12 hex digits")
string(LENGTH "${MAC}" MAC_LENGTH)
if(NOT MAC_LENGTH EQUAL 12 OR NOT MAC MATCHES "^[0-9A-Fa-f]+$")
    message(FATAL_ERROR "MAC must contain exactly 12 hexadecimal digits, without colons")
endif()

target_compile_definitions(${COMPONENT_LIB} PRIVATE BH_MAC=0x${MAC}ULL)

target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_26)
set(BH_CONTRACT_SEMANTIC "enforce" CACHE STRING "GCC contract evaluation semantic")
set_property(CACHE BH_CONTRACT_SEMANTIC PROPERTY STRINGS enforce ignore observe quick_enforce)
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    BH_CONTRACT_HANDLER_ENABLED=$<NOT:$<STREQUAL:${BH_CONTRACT_SEMANTIC},ignore>>
)
target_compile_options(${COMPONENT_LIB} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-freflection>
    $<$<COMPILE_LANGUAGE:CXX>:-fcontracts>
    $<$<COMPILE_LANGUAGE:CXX>:-fcontract-evaluation-semantic=${BH_CONTRACT_SEMANTIC}>
)
