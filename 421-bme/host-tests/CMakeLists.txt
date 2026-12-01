cmake_minimum_required(VERSION 3.15)
project(bme280_stage1_host_tests C)
set(CMAKE_C_STANDARD 11)
enable_testing()

add_library(bme280_driver STATIC ../../libs/bme280-driver/bme280-driver.c)
target_include_directories(bme280_driver PUBLIC ../../libs/bme280-driver)
add_executable(test_bme280 ../test-bme280.c bme280-model.c)
target_include_directories(test_bme280 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_bme280 PRIVATE bme280_driver)

foreach(scenario init init-wrong-device check-id read-id read-before-init)
    add_test(NAME bme280-stage-1-${scenario} COMMAND test_bme280 ${scenario})
endforeach()
