cmake_minimum_required(VERSION 3.24)
project(VulcanLearning)

if(DEFINED ENV{VULKAN_SDK})
    list(APPEND CMAKE_PREFIX_PATH "$ENV{VULKAN_SDK}/cmake")
endif()

find_package(SDL3 REQUIRED)
find_package(Vulkan REQUIRED COMPONENTS volk shaderc_combined)
find_package(glm QUIET)
if(NOT TARGET glm::glm AND DEFINED ENV{VULKAN_SDK} AND EXISTS "$ENV{VULKAN_SDK}/Include/glm/glm.hpp")
    add_library(glm::glm INTERFACE IMPORTED)
    target_include_directories(glm::glm INTERFACE "$ENV{VULKAN_SDK}/Include")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(vulkanapp
    "src/main.cpp"
    "src/application.h"
    "src/application.cpp"
    "src/utils.h"
    "src/utils.cpp")

if(MSVC)
    target_compile_options(vulkanapp PRIVATE /std:c++latest)
endif()

target_link_libraries(vulkanapp PRIVATE
    Vulkan::Vulkan
    Vulkan::volk
    Vulkan::shaderc_combined
    SDL3::SDL3
    glm::glm)

if(WIN32 AND TARGET SDL3::SDL3)
    add_custom_command(TARGET vulkanapp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3>
            $<TARGET_FILE_DIR:vulkanapp>
    )
endif()

add_custom_command(TARGET vulkanapp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders"
        "$<TARGET_FILE_DIR:vulkanapp>/shaders"
)