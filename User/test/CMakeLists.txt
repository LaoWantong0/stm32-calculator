# PC 单元测试构建描述（CMake + CTest）
# ---------------------------------------------------------------
# 只编译 User/ 下的纯逻辑与带 PC 桩的模块，不参与 Keil 固件构建。
# 用法（工程根目录）：
#   cmake -S User/test -B build/test -G Ninja
#   cmake --build build/test
#   ctest --test-dir build/test --output-on-failure
#
# 也兼容 MinGW Makefiles：
#   cmake -S User/test -B build/test -G "MinGW Makefiles"
#   cmake --build build/test
#   ctest --test-dir build/test --output-on-failure

cmake_minimum_required(VERSION 3.20)
project(calculator_pc_tests LANGUAGES C)

enable_testing()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(USER_DIR     "${CMAKE_CURRENT_LIST_DIR}/..")
set(PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")

# 包含顺序与原 run_tests.ps1 一致：
# test/ 放最后，它的桩 stm32f10x.h 才会优先于真实硬件头被找到。
set(TEST_INCLUDE_DIRS
    "${USER_DIR}/App"
    "${USER_DIR}/Core"
    "${USER_DIR}/Input"
    "${USER_DIR}/BSP"
    "${USER_DIR}/UI"
    "${USER_DIR}/System"
    "${USER_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}"
)

# 加一个测试程序：源码 -> 可执行文件 -> 注册到 CTest。
# 工作目录固定为工程根目录，test_ui.c 里的 "User/test/out_ui_*.bmp" 相对路径保持原样。
function(add_pc_test name)
    add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE ${TEST_INCLUDE_DIRS})
    if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${name} PRIVATE -Wall)
    endif()
    if (NOT MSVC)
        target_link_libraries(${name} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES WORKING_DIRECTORY "${PROJECT_ROOT}")
endfunction()

# ---------------------------------------------------------------- Core
add_pc_test(test_calculator
    "${USER_DIR}/Core/Calculator.c"
    "${CMAKE_CURRENT_LIST_DIR}/test_calculator.c"
)

add_pc_test(test_fnkey
    "${USER_DIR}/Core/Calculator.c"
    "${USER_DIR}/Core/FnKey.c"
    "${CMAKE_CURRENT_LIST_DIR}/test_fnkey.c"
)

add_pc_test(test_keylogic
    "${USER_DIR}/Input/KeyLogic.c"
    "${CMAKE_CURRENT_LIST_DIR}/test_keylogic.c"
)

add_pc_test(test_uilayout
    "${USER_DIR}/UI/UiLayout.c"
    "${CMAKE_CURRENT_LIST_DIR}/test_uilayout.c"
)

# ---------------------------------------------------------------- UI（内存假屏）
add_pc_test(test_ui
    "${USER_DIR}/UI/Ui.c"
    "${USER_DIR}/UI/UiLayout.c"
    "${USER_DIR}/UI/Font.c"
    "${CMAKE_CURRENT_LIST_DIR}/lcd_pc.c"
    "${CMAKE_CURRENT_LIST_DIR}/test_ui.c"
)

# ---------------------------------------------------------------- App（串口/屏幕/按键桩）
add_pc_test(test_app_cmd
    "${USER_DIR}/App/app_cmd.c"
    "${USER_DIR}/Core/Calculator.c"
    "${CMAKE_CURRENT_LIST_DIR}/stub_app_io.c"
    "${CMAKE_CURRENT_LIST_DIR}/test_app_cmd.c"
)

add_pc_test(test_app_exec
    "${USER_DIR}/App/app_exec.c"
    "${USER_DIR}/App/app_cmd.c"
    "${USER_DIR}/Core/Calculator.c"
    "${USER_DIR}/Core/FnKey.c"
    "${CMAKE_CURRENT_LIST_DIR}/stub_app_io.c"
    "${CMAKE_CURRENT_LIST_DIR}/test_app_exec.c"
)

add_pc_test(test_app_layer
    "${USER_DIR}/App/app_layer.c"
    "${CMAKE_CURRENT_LIST_DIR}/stub_app_io.c"
    "${CMAKE_CURRENT_LIST_DIR}/test_app_layer.c"
)

add_pc_test(test_app_input
    "${USER_DIR}/App/app_input.c"
    "${USER_DIR}/App/app_exec.c"
    "${USER_DIR}/App/app_cmd.c"
    "${USER_DIR}/App/app_layer.c"
    "${USER_DIR}/App/app_help.c"
    "${USER_DIR}/Core/Calculator.c"
    "${USER_DIR}/Core/FnKey.c"
    "${CMAKE_CURRENT_LIST_DIR}/stub_app_io.c"
    "${CMAKE_CURRENT_LIST_DIR}/test_app_input.c"
)
