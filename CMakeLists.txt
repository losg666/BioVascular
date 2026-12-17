cmake_minimum_required(VERSION 3.24)
project(BioVascular VERSION 0.1.0 LANGUAGES CXX)

include(CTest)
include(FetchContent)
option(BIOVASCULAR_BUILD_DESKTOP "Build the Qt and VTK desktop application" ON)

add_library(BioVascularCore STATIC
    core/MeshData.h
    core/MeshValidation.h core/MeshValidation.cpp
    core/MeshQuality.h core/MeshQuality.cpp
    core/BernsteinBasis.h core/BernsteinBasis.cpp
    core/TetrahedronGeometry.h
    core/TetrahedronGeometry.cpp
)
target_compile_features(BioVascularCore PUBLIC cxx_std_20)
target_include_directories(BioVascularCore PUBLIC core)

find_package(Eigen3 3.4 QUIET CONFIG)
if(Eigen3_FOUND)
    target_link_libraries(BioVascularCore PUBLIC Eigen3::Eigen)
else()
    FetchContent_Declare(eigen
        URL https://gitlab.com/libeigen/eigen/-/archive/3.4.0/eigen-3.4.0.zip
        URL_HASH SHA256=eba3f3d414d2f8cba2919c78ec6daab08fc71ba2ba4ae502b7e5d4d99fc02cda
        SOURCE_SUBDIR headers_only
    )
    FetchContent_MakeAvailable(eigen)
    target_include_directories(BioVascularCore SYSTEM PUBLIC "${eigen_SOURCE_DIR}")
endif()

if(BIOVASCULAR_BUILD_DESKTOP)
    find_package(VTK 9.2 REQUIRED COMPONENTS
        CommonCore CommonDataModel GUISupportQt InteractionStyle RenderingCore RenderingOpenGL2
    )
    find_package(Qt${VTK_QT_VERSION} REQUIRED COMPONENTS Widgets)
    add_executable(BioVascular app/main.cpp)
    target_link_libraries(BioVascular PRIVATE BioVascularCore Qt${VTK_QT_VERSION}::Widgets ${VTK_LIBRARIES})
    vtk_module_autoinit(TARGETS BioVascular MODULES ${VTK_LIBRARIES})
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT BioVascular)
    set_property(TARGET BioVascular PROPERTY VS_DEBUGGER_ENVIRONMENT
        "PATH=$<TARGET_FILE_DIR:Qt${VTK_QT_VERSION}::Core>;$<TARGET_FILE_DIR:VTK::CommonCore>;%PATH%")
endif()

if(BUILD_TESTING)
    find_package(GTest QUIET CONFIG)
    if(NOT GTest_FOUND)
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        set(BUILD_GMOCK OFF CACHE BOOL "")
        FetchContent_Declare(googletest
            URL https://codeload.github.com/google/googletest/zip/refs/tags/v1.16.0
            URL_HASH SHA256=a9607c9215866bd425a725610c5e0f739eeb50887a57903df48891446ce6fb3c
        )
        FetchContent_MakeAvailable(googletest)
    endif()
    add_executable(BioVascularTests tests/TestTetrahedronGeometry.cpp tests/TestMesh.cpp)
    target_link_libraries(BioVascularTests PRIVATE BioVascularCore GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(BioVascularTests)
endif()
