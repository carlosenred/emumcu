cmake_minimum_required(VERSION 3.20)
project(emucpp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Ruta de SDL3 (se puede cambiar al configurar: -DSDL3_ROOT=...)
set(SDL3_ROOT "C:/SDL3-devel-3.4.20-mingw/SDL3-3.4.20/x86_64-w64-mingw32"
    CACHE PATH "Raiz de SDL3 (include/lib/bin)")

# Una carpeta por emulador: fuentes, firmware y ejecutable juntos.
set(C3_DIR    "${CMAKE_CURRENT_SOURCE_DIR}/esp32-c3")
set(WROOM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/esp32-wroom-32")
set(PIC_DIR   "${CMAKE_CURRENT_SOURCE_DIR}/pic16f84")
set(R3_DIR    "${CMAKE_CURRENT_SOURCE_DIR}/arduino-uno-r3")

# ---------------------------------------------------------------- ESP32-C3
add_executable(esp32 "${C3_DIR}/esp32.cpp")
target_include_directories(esp32 PRIVATE "${SDL3_ROOT}/include")
target_link_directories(esp32 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(esp32 PRIVATE mingw32 SDL3)

# ---------------------------------------------------------- ESP32-WROOM-32
add_executable(esp32w "${WROOM_DIR}/esp32w.cpp")
target_include_directories(esp32w PRIVATE "${WROOM_DIR}" "${SDL3_ROOT}/include")
target_link_directories(esp32w PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(esp32w PRIVATE mingw32 SDL3)

# ---------------------------------------------------------------- PIC16F84
add_executable(pic16 "${PIC_DIR}/pic16.cpp")
target_include_directories(pic16 PRIVATE "${PIC_DIR}" "${SDL3_ROOT}/include")
target_link_directories(pic16 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(pic16 PRIVATE mingw32 SDL3)

# ----------------------------------------------------------- Arduino UNO R3
add_executable(r3v1 "${R3_DIR}/r3v1.cpp")
target_include_directories(r3v1 PRIVATE "${R3_DIR}" "${SDL3_ROOT}/include")
target_link_directories(r3v1 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(r3v1 PRIVATE mingw32 SDL3)

# Los nucleos (sim.h / esp32w_core.h) no dependen de SDL: tests headless.
enable_testing()

add_executable(test_sim "${C3_DIR}/test_sim.cpp")
target_include_directories(test_sim PRIVATE "${C3_DIR}")
add_test(NAME blink_regression COMMAND test_sim WORKING_DIRECTORY "${C3_DIR}")

add_executable(test_esp32w "${WROOM_DIR}/test_esp32w.cpp")
target_include_directories(test_esp32w PRIVATE "${WROOM_DIR}")
add_test(NAME esp32w_blink_regression COMMAND test_esp32w WORKING_DIRECTORY "${WROOM_DIR}")

add_executable(test_pic16 "${PIC_DIR}/test_pic16.cpp")
target_include_directories(test_pic16 PRIVATE "${PIC_DIR}" "${SDL3_ROOT}/include")
target_link_directories(test_pic16 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(test_pic16 PRIVATE mingw32 SDL3)
add_test(NAME pic16_regression COMMAND test_pic16 WORKING_DIRECTORY "${PIC_DIR}")

add_executable(test_r3 "${R3_DIR}/test_r3.cpp")
target_include_directories(test_r3 PRIVATE "${R3_DIR}" "${SDL3_ROOT}/include")
target_link_directories(test_r3 PRIVATE "${SDL3_ROOT}/lib")
target_link_libraries(test_r3 PRIVATE mingw32 SDL3)
add_test(NAME arduino_r3_regression COMMAND test_r3 WORKING_DIRECTORY "${R3_DIR}")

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
