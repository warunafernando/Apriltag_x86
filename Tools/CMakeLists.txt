cmake_minimum_required(VERSION 3.10)
project(AprilTagDebugTools)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find OpenCV
find_package(OpenCV REQUIRED)

# Find Qt5
find_package(Qt5 REQUIRED COMPONENTS Core Widgets)

# Find AprilTag libraries
# Use pkg-config if available (like the main project)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(APRILTAG apriltag)
endif()

# If pkg-config didn't work, try manual find
if(NOT APRILTAG_FOUND)
    find_path(APRILTAG_INCLUDE_DIR apriltag/apriltag.h
        PATHS
        ${CMAKE_SOURCE_DIR}/../src/apriltag_cgpadwick
        /usr/local/include
        /usr/include
    )

    find_library(APRILTAG_LIBRARY
        NAMES apriltag
        PATHS
        ${CMAKE_SOURCE_DIR}/../src/apriltag_cgpadwick
        ${CMAKE_SOURCE_DIR}/../src/apriltags_cuda/build
        /usr/local/lib
        /usr/lib
        /usr/lib/x86_64-linux-gnu
    )
endif()

# Set Qt5 to use MOC automatically
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Try to find CUDA
find_package(CUDA QUIET)

# Include directories
include_directories(
    ${OpenCV_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/../src/apriltags_cuda/tools
    ${CMAKE_SOURCE_DIR}/../src/apriltags_cuda/src
    /home/nav/HuaTengLinuxSDK_V2.1.0.49_250630/linuxSDK_V2.1.0.49_250630/include
    /usr/local/include
    /usr/local/include/apriltag
    /usr/local/include/apriltag/common
)

# Include CUDA directories if available
if(CUDA_FOUND)
    include_directories(
        ${CUDA_INCLUDE_DIRS}
        ${CMAKE_SOURCE_DIR}/../src/apriltags_cuda/build/cccl/libcudacxx/include
        ${CMAKE_SOURCE_DIR}/../src/apriltags_cuda/build/cccl/thrust
        /usr/local/include
        /usr/local/include/apriltag
        /usr/local/include/apriltag/common
    )
endif()

if(APRILTAG_FOUND)
    include_directories(${APRILTAG_INCLUDE_DIRS})
else()
    include_directories(
        ${APRILTAG_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/../src/apriltag_cgpadwick
    )
endif()

# Algorithm classes (compile as CUDA if available)
if(APRILTAG_CUDA_LIBRARY AND CUDA_FOUND)
    enable_language(CUDA)
    set(CMAKE_CUDA_ARCHITECTURES "75;80;86;89;90")
    # Compile fast_apriltag_algorithm.cu as CUDA
    set_source_files_properties(fast_apriltag_algorithm.cu PROPERTIES
        LANGUAGE CUDA
        COMPILE_OPTIONS "-Xcudafe;--diag_suppress=611")
endif()

# AprilTag Debug GUI
# Always use .cu file - compile as CUDA if available, otherwise as C++
if(CUDA_FOUND)
    enable_language(CUDA)
    # Set CUDA architecture (same as apriltags_cuda project)
    set(CMAKE_CUDA_ARCHITECTURES "75;80;86;89;90")
    
    # Check if we can use Fast AprilTag (need apriltags_cuda source files)
    set(APRILTAGS_CUDA_SRC_DIR ${CMAKE_SOURCE_DIR}/../src/apriltags_cuda/src)
    set(APRILTAG_GPU_CU ${APRILTAGS_CUDA_SRC_DIR}/apriltag_gpu.cu)
    set(APRILTAG_DETECT_CU ${APRILTAGS_CUDA_SRC_DIR}/apriltag_detect.cu)
    set(APRILTAG_UTILS_CU ${APRILTAGS_CUDA_SRC_DIR}/apriltag_utils.cu)
    set(CUDA_FRC971_CU ${APRILTAGS_CUDA_SRC_DIR}/cuda_frc971.cu)
    set(LABELING_CU ${APRILTAGS_CUDA_SRC_DIR}/labeling_allegretti_2019_BKE.cu)
    set(POINTS_CU ${APRILTAGS_CUDA_SRC_DIR}/points.cu)
    set(LINE_FIT_CU ${APRILTAGS_CUDA_SRC_DIR}/line_fit_filter.cu)
    set(THRESHOLD_CU ${APRILTAGS_CUDA_SRC_DIR}/threshold.cu)
    
    if(EXISTS ${APRILTAG_GPU_CU} AND EXISTS ${APRILTAG_DETECT_CU} AND EXISTS ${APRILTAG_UTILS_CU})
        # Fast AprilTag source files exist - enable it
        message(STATUS "Fast AprilTag source files found - enabling Fast AprilTag support")
        set(ENABLE_FAST_APRILTAG TRUE)
        
        if(APRILTAG_CUDA_LIBRARY)
            # Use pre-built library if available
            add_executable(apriltag_debug_gui 
                apriltag_debug_gui.cu
                apriltag_algorithm_factory.cu
                cpu_apriltag_algorithm.cpp
                fast_apriltag_algorithm.cu
            )
        else()
            # Compile Fast AprilTag from source
            add_executable(apriltag_debug_gui 
                apriltag_debug_gui.cu
                apriltag_algorithm_factory.cu
                cpu_apriltag_algorithm.cpp
                fast_apriltag_algorithm.cu
                ${APRILTAG_GPU_CU}
                ${APRILTAG_DETECT_CU}
                ${APRILTAG_UTILS_CU}
                ${CUDA_FRC971_CU}
                ${LABELING_CU}
                ${POINTS_CU}
                ${LINE_FIT_CU}
                ${THRESHOLD_CU}
            )
            # Mark CUDA source files
            set(CUDA_SOURCE_FILES 
                ${APRILTAG_GPU_CU}
                ${APRILTAG_DETECT_CU}
                ${APRILTAG_UTILS_CU}
                ${CUDA_FRC971_CU}
                ${LABELING_CU}
                ${POINTS_CU}
                ${LINE_FIT_CU}
                ${THRESHOLD_CU}
            )
            foreach(CUDA_FILE ${CUDA_SOURCE_FILES})
                if(EXISTS ${CUDA_FILE})
                    set_source_files_properties(${CUDA_FILE} PROPERTIES
                        LANGUAGE CUDA
                        COMPILE_OPTIONS "-Xcudafe;--diag_suppress=611;--expt-relaxed-constexpr")
                endif()
            endforeach()
        endif()
        
        set_source_files_properties(apriltag_algorithm_factory.cu PROPERTIES
            LANGUAGE CUDA
            COMPILE_OPTIONS "-Xcudafe;--diag_suppress=611;--expt-relaxed-constexpr")
        set_source_files_properties(fast_apriltag_algorithm.cu PROPERTIES
            LANGUAGE CUDA
            COMPILE_OPTIONS "-Xcudafe;--diag_suppress=611;--expt-relaxed-constexpr")
        set_source_files_properties(apriltag_debug_gui.cu PROPERTIES
            COMPILE_OPTIONS "-Xcudafe;--diag_suppress=611;--expt-relaxed-constexpr")
    else()
        # Fast AprilTag source files not found - disable it
        message(STATUS "Fast AprilTag source files not found - disabling Fast AprilTag support")
        set(ENABLE_FAST_APRILTAG FALSE)
        
        add_executable(apriltag_debug_gui 
            apriltag_debug_gui.cu
            apriltag_algorithm_factory.cpp
            cpu_apriltag_algorithm.cpp
        )
        set_source_files_properties(apriltag_debug_gui.cu PROPERTIES
            LANGUAGE CUDA
            COMPILE_OPTIONS "-Xcudafe;--diag_suppress=611")
    endif()
else()
    # No CUDA - compile .cu file as C++
    add_executable(apriltag_debug_gui 
        apriltag_debug_gui.cu
        apriltag_algorithm_factory.cpp
        cpu_apriltag_algorithm.cpp
    )
    set_source_files_properties(apriltag_debug_gui.cu PROPERTIES LANGUAGE CXX)
    set(ENABLE_FAST_APRILTAG FALSE)
endif()

# Try to find MindVision SDK library
find_library(MVCAMERA_LIBRARY
    NAMES MVSDK CameraApi libCameraApi MVCamera
    PATHS
    /home/nav/HuaTengLinuxSDK_V2.1.0.49_250630/linuxSDK_V2.1.0.49_250630/lib/x64
    /home/nav/HuaTengLinuxSDK_V2.1.0.49_250630/linuxSDK_V2.1.0.49_250630/lib
    /usr/lib
    /usr/local/lib
    /usr/lib/x86_64-linux-gnu
)

if(APRILTAG_FOUND)
    target_link_libraries(apriltag_debug_gui
        ${OpenCV_LIBS}
        ${APRILTAG_LIBRARIES}
        Qt5::Core
        Qt5::Widgets
    )
else()
    target_link_libraries(apriltag_debug_gui
        ${OpenCV_LIBS}
        ${APRILTAG_LIBRARY}
        Qt5::Core
        Qt5::Widgets
    )
endif()

# Link MindVision SDK if found (optional)
if(MVCAMERA_LIBRARY)
    message(STATUS "Found MindVision SDK: ${MVCAMERA_LIBRARY}")
    target_link_libraries(apriltag_debug_gui ${MVCAMERA_LIBRARY})
    target_compile_definitions(apriltag_debug_gui PRIVATE HAVE_MINDVISION_SDK)
else()
    message(STATUS "MindVision SDK library not found. MindVision camera support will be disabled.")
endif()

# Try to find and link CUDA AprilTag library
find_library(APRILTAG_CUDA_LIBRARY
    NAMES apriltag_cuda
    PATHS
    ${CMAKE_SOURCE_DIR}/../src/apriltags_cuda/build
    /usr/local/lib
    /usr/lib
)

# Enable Fast AprilTag if CUDA is found and source files are available
if(CUDA_FOUND AND ENABLE_FAST_APRILTAG)
    message(STATUS "Enabling Fast AprilTag support (compiling from source)")
    
    # Find glog - same as video_visualize_fixed
    find_package(glog QUIET)
    
    # Link CUDA libraries
    # Note: CUDA Driver API (libcuda.so) is needed for primary context management
    find_library(CUDA_DRIVER_LIBRARY cuda PATHS /usr/lib/x86_64-linux-gnu /usr/lib /usr/local/cuda/lib64)
    
    if(APRILTAG_CUDA_LIBRARY)
        # Use pre-built library if available
        message(STATUS "Found CUDA AprilTag library: ${APRILTAG_CUDA_LIBRARY}")
        target_link_libraries(apriltag_debug_gui 
            ${APRILTAG_CUDA_LIBRARY}
            ${CUDA_LIBRARIES}
            ${CUDA_CUDART_LIBRARY}
        )
    else()
        # Compiling from source - just link CUDA runtime
        message(STATUS "Compiling Fast AprilTag from source (no pre-built library)")
        target_link_libraries(apriltag_debug_gui 
            ${CUDA_LIBRARIES}
            ${CUDA_CUDART_LIBRARY}
        )
    endif()
    
    # Link CUDA Driver API if found (for primary context management)
    if(CUDA_DRIVER_LIBRARY)
        target_link_libraries(apriltag_debug_gui ${CUDA_DRIVER_LIBRARY})
    endif()
    
    # Link glog if available (optional, but some CUDA code may use it)
    if(glog_FOUND)
        target_link_libraries(apriltag_debug_gui glog::glog)
    else()
        find_library(GLOG_LIBRARY glog PATHS /usr/lib/x86_64-linux-gnu /usr/lib /usr/local/lib)
        if(GLOG_LIBRARY)
            target_link_libraries(apriltag_debug_gui ${GLOG_LIBRARY})
        endif()
    endif()
    
    # Enable HAVE_CUDA_APRILTAG define
    target_compile_definitions(apriltag_debug_gui PRIVATE HAVE_CUDA_APRILTAG)
    
    message(STATUS "Fast AprilTag support enabled")
else()
    if(NOT CUDA_FOUND)
        message(STATUS "CUDA not found - Fast AprilTag disabled")
    elseif(NOT ENABLE_FAST_APRILTAG)
        message(STATUS "Fast AprilTag source files not found - Fast AprilTag disabled")
    endif()
endif()

# Set output directory
set_target_properties(apriltag_debug_gui PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Test program for camera FPS debugging
add_executable(test_camera_fps test_camera_fps.cpp)
target_link_libraries(test_camera_fps ${OpenCV_LIBS})
set_target_properties(test_camera_fps PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

