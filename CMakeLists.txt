cmake_minimum_required(VERSION 3.20)
project(emucpp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Ruta de SDL3 (se puede cambiar al configurar: -DSDL3_ROOT=...)
set(SDL3_ROOT "C:/SDL3-devel-3.4.20-mingw/SDL3-3.4.20/x86_64-w64-mingw32"
    CACHE PATH "Raiz de SDL3 (include/lib/bin)")

add_executable(esp32 esp32.cpp)
target_include_directories(esp32 PRIVATE "${SDL3_ROOT}/include")
target_link_directories(esp32 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(esp32 PRIVATE mingw32 SDL3)

add_executable(pic16 pic16.cpp)
target_include_directories(pic16 PRIVATE "${SDL3_ROOT}/include")
target_link_directories(pic16 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(pic16 PRIVATE mingw32 SDL3)

add_executable(r3v1 r3v1.cpp)
target_include_directories(r3v1 PRIVATE "${SDL3_ROOT}/include")
target_link_directories(r3v1 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(r3v1 PRIVATE mingw32 SDL3)

add_executable(esp32w esp32w.cpp)
target_include_directories(esp32w PRIVATE "${SDL3_ROOT}/include")
target_link_directories(esp32w PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(esp32w PRIVATE mingw32 SDL3)

# El nucleo (sim.h / esp32w_core.h) no depende de SDL: tests sin librerias.
add_executable(test_sim test_sim.cpp)
enable_testing()
add_test(NAME blink_regression COMMAND test_sim WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(test_esp32w test_esp32w.cpp)
add_test(NAME esp32w_blink_regression COMMAND test_esp32w WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(test_pic16 test_pic16.cpp)
target_include_directories(test_pic16 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${SDL3_ROOT}/include")
target_link_directories(test_pic16 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(test_pic16 PRIVATE mingw32 SDL3)
add_test(NAME pic16_regression COMMAND test_pic16 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(test_r3 test_r3.cpp)
target_include_directories(test_r3 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${SDL3_ROOT}/include")
target_link_directories(test_r3 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(test_r3 PRIVATE mingw32 SDL3)
add_test(NAME arduino_r3_regression COMMAND test_r3 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

add_custom_command(TARGET esp32 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${SDL3_ROOT}/bin/SDL3.dll" "$<TARGET_FILE_DIR:esp32>")
add_custom_command(TARGET pic16 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${SDL3_ROOT}/bin/SDL3.dll" "$<TARGET_FILE_DIR:pic16>")
add_custom_command(TARGET r3v1 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${SDL3_ROOT}/bin/SDL3.dll" "$<TARGET_FILE_DIR:r3v1>")
add_custom_command(TARGET esp32w POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${SDL3_ROOT}/bin/SDL3.dll" "$<TARGET_FILE_DIR:esp32w>")
