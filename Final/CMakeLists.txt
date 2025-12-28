# ESP-IDF项目根目录CMakeLists.txt
# 这是ESP-IDF项目的入口文件，告诉构建系统这是一个ESP-IDF项目

cmake_minimum_required(VERSION 3.16)

# 包含ESP-IDF的构建系统
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# 定义项目名称
project(smart_display)

