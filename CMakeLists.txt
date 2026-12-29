cmake_minimum_required(VERSION 3.24)
project(bangladesh LANGUAGES CXX)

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

add_library(bangladesh STATIC
    include/bangladesh/bangladesh.hpp

    include/bangladesh/buffer.hpp
    include/bangladesh/compute.hpp
    include/bangladesh/device.hpp
    include/bangladesh/window.hpp
    include/bangladesh/types.hpp
    include/bangladesh/image.hpp

    src/buffer.cpp

    src/compute.cpp
    src/compute_internal.hpp

    src/device.cpp
    src/device_internal.hpp

    src/window.cpp
    src/window_internal.hpp

    src/image.cpp 
    src/image_internal.hpp

    src/vk_utils.hpp
)

add_library(bangladesh::bangladesh ALIAS bangladesh)

target_include_directories(bangladesh
    PUBLIC  "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"      
)

target_compile_features(bangladesh PUBLIC cxx_std_23)

target_link_libraries(bangladesh PRIVATE
    Vulkan::Vulkan
    Vulkan::volk
    Vulkan::shaderc_combined
    SDL3::SDL3
)

option(BANGLADESH_BUILD_EXAMPLES "Build example programs" ${PROJECT_IS_TOP_LEVEL})

if (BANGLADESH_BUILD_EXAMPLES)

    add_executable(triangle examples/triangle/main.cpp)
    target_link_libraries(triangle PRIVATE bangladesh::bangladesh)
    if(WIN32)
        add_custom_command(TARGET triangle POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:triangle>
                $<TARGET_FILE_DIR:triangle>
            COMMAND_EXPAND_LISTS
        )
    endif()
    add_custom_command(TARGET triangle POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/triangle/shaders"
            "$<TARGET_FILE_DIR:triangle>/shaders"
    )

    add_executable(game_of_life examples/game_of_life/main.cpp)
    target_link_libraries(game_of_life PRIVATE bangladesh::bangladesh)
    if(WIN32)
        add_custom_command(TARGET game_of_life POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:game_of_life>
                $<TARGET_FILE_DIR:game_of_life>
            COMMAND_EXPAND_LISTS
        )
    endif()
    add_custom_command(TARGET game_of_life POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/game_of_life/shaders"
            "$<TARGET_FILE_DIR:game_of_life>/shaders"
    )
endif()