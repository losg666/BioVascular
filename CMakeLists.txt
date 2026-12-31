cmake_minimum_required(VERSION 3.24)
project(BioVascular VERSION 1.1.0 LANGUAGES CXX)

include(CTest)
include(FetchContent)
option(BIOVASCULAR_BUILD_MFEM "Build MFEM elasticity, flow and electromagnetics" OFF)
option(BIOVASCULAR_BUILD_DESKTOP "Build the Qt and VTK desktop application" ON)
option(BIOVASCULAR_TEST_DESKTOP "Run UI tests on a desktop with OpenGL" OFF)
option(BIOVASCULAR_BUILD_BENCHMARK "Build the synthetic tube benchmark" OFF)

add_library(BioVascularCore STATIC
    core/MeshData.h
    core/SectionArea.h core/SectionArea.cpp
    core/TubeSample.h core/TubeSample.cpp
    core/CenterlineVessel.h core/CenterlineVessel.cpp
    core/BranchSample.h core/BranchSample.cpp
    core/MeshValidation.h core/MeshValidation.cpp core/VesselMesh.h core/VesselMesh.cpp
    core/MeshQuality.h core/MeshQuality.cpp
    core/BernsteinBasis.h core/BernsteinBasis.cpp
    core/TetrahedronGeometry.h
    core/TetrahedronGeometry.cpp
)
target_compile_features(BioVascularCore PUBLIC cxx_std_20)
target_include_directories(BioVascularCore PUBLIC core)

add_library(BioVascularMorph STATIC
    core/MeshRegions.h core/MeshRegions.cpp
    core/TubeMorph.h core/TubeMorph.cpp
    core/FfdCage.h core/FfdCage.cpp
)
target_link_libraries(BioVascularMorph PUBLIC BioVascularCore)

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

if(BIOVASCULAR_BUILD_MFEM)
    find_package(MFEM CONFIG REQUIRED)
    if(NOT MFEM_USE_DOUBLE)
        message(FATAL_ERROR "BioVascular requires double precision MFEM")
    endif()
    add_library(BioVascularSolid STATIC solver/TubeElasticity.cpp solver/TubeElasticity.h
        solver/TubeHyperelastic.cpp solver/TubeHyperelastic.h
        solver/TubeFlow.cpp solver/TubeFlow.h solver/PressureCycle.h solver/TubeCoupling.cpp solver/TubeCoupling.h
        solver/TubeElectromagnetics.cpp solver/TubeElectromagnetics.h)
    target_include_directories(BioVascularSolid PUBLIC solver)
    target_link_libraries(BioVascularSolid PUBLIC BioVascularCore mfem)
endif()

if(BIOVASCULAR_BUILD_BENCHMARK)
    add_executable(TubeBenchmark tools/TubeBenchmark.cpp)
    target_link_libraries(TubeBenchmark PRIVATE BioVascularMorph)
endif()

if(BIOVASCULAR_BUILD_DESKTOP)
    if(BIOVASCULAR_BUILD_MFEM)
        set(solid_vtk RenderingAnnotation)
    endif()
    find_package(VTK 9.2 REQUIRED COMPONENTS
        CommonCore CommonDataModel GUISupportQt InteractionStyle RenderingCore RenderingOpenGL2
        IOGeometry IOXML InteractionWidgets ${solid_vtk}
    )
    find_package(Qt${VTK_QT_VERSION} REQUIRED COMPONENTS Widgets Network LinguistTools)
    set(catalog "${CMAKE_CURRENT_SOURCE_DIR}/translations/BioVascular_zh_CN.ts")
    set(qm "${CMAKE_CURRENT_BINARY_DIR}/BioVascular_zh_CN.qm")
    configure_file(translations/BioVascular.qrc BioVascular.qrc COPYONLY)
    add_custom_target(update_translations
        COMMAND Qt${VTK_QT_VERSION}::lupdate app -no-obsolete -locations relative -ts "${catalog}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
    add_custom_command(OUTPUT "${qm}"
        COMMAND Qt${VTK_QT_VERSION}::lrelease "${catalog}" -qm "${qm}"
        DEPENDS "${catalog}" VERBATIM)
    add_custom_command(OUTPUT qrc_BioVascular.cpp
        COMMAND Qt${VTK_QT_VERSION}::rcc -name BioVascular -o qrc_BioVascular.cpp BioVascular.qrc
        DEPENDS "${qm}" "${CMAKE_CURRENT_BINARY_DIR}/BioVascular.qrc" VERBATIM)
    add_library(BioVascularTranslations OBJECT qrc_BioVascular.cpp)
    add_library(BioVascularIO STATIC io/VtkMesh.cpp io/VtkMesh.h io/ThinVolume.cpp io/ThinVolume.h)
    target_include_directories(BioVascularIO PUBLIC io)
    target_link_libraries(BioVascularIO PUBLIC BioVascularCore VTK::IOGeometry VTK::IOXML)
    add_library(SimVascular MODULE io/CaseLoader.h io/SimVascular.cpp)
    target_link_libraries(SimVascular PRIVATE BioVascularIO Qt${VTK_QT_VERSION}::Core)
    set_target_properties(SimVascular PROPERTIES AUTOMOC ON LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/loaders" PREFIX "")
    add_library(BioVascularUI STATIC app/MainWindow.h app/MainWindow.cpp app/ThinVolumeDialog.cpp
        app/Workbench.h app/PluginManager.cpp app/PluginManager.h
        app/Translation.h app/Translation.cpp
        app/MoveNodes.h app/MoveNodes.cpp
        app/QtCompat.h app/QualityHistogram.h app/QualityHistogram.cpp)
    target_include_directories(BioVascularUI PUBLIC app)
    target_link_libraries(BioVascularUI PUBLIC BioVascularIO Qt${VTK_QT_VERSION}::Widgets ${VTK_LIBRARIES})
    add_executable(BioVascular app/main.cpp)
    add_dependencies(BioVascular SimVascular)
    if(BIOVASCULAR_BUILD_MFEM)
        add_library(PulseProject STATIC app/PulseProject.cpp app/PulseProject.h)
        target_include_directories(PulseProject PUBLIC app)
        target_link_libraries(PulseProject PUBLIC BioVascularSolid Qt${VTK_QT_VERSION}::Core)
        add_executable(PulseWorker app/PulseWorker.cpp)
        target_link_libraries(PulseWorker PRIVATE PulseProject)
        add_executable(CaseBenchmark tools/CaseBenchmark.cpp)
        target_link_libraries(CaseBenchmark PRIVATE BioVascularSolid BioVascularIO Qt${VTK_QT_VERSION}::Core)
        add_dependencies(CaseBenchmark SimVascular)
    endif()
    # Qt 5 moc embeds the IID from Workbench.h in each plugin's metadata.
    set(CMAKE_AUTOMOC_DEPEND_FILTERS "Workbench.h" [=[#include[ \t]+"(Workbench.h)"]=])
    add_library(Morph MODULE app/Workbench.h app/MorphPlugin.cpp app/MorphPage.cpp app/MorphPage.h
        app/CageView.h app/CageView.cpp app/Translation.cpp)
    set_target_properties(Morph PROPERTIES AUTOMOC ON
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/workbenches")
    target_link_libraries(Morph PRIVATE BioVascularMorph Qt${VTK_QT_VERSION}::Widgets ${VTK_LIBRARIES})
    vtk_module_autoinit(TARGETS Morph MODULES ${VTK_LIBRARIES})
    add_dependencies(BioVascular Morph)
    add_library(BioVascularMCP MODULE app/Workbench.h app/McpPlugin.cpp app/McpTools.cpp app/McpTools.h)
    set_target_properties(BioVascularMCP PROPERTIES AUTOMOC ON
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/workbenches")
    target_link_libraries(BioVascularMCP PRIVATE BioVascularCore Qt${VTK_QT_VERSION}::Widgets Qt${VTK_QT_VERSION}::Network)
    add_dependencies(BioVascular BioVascularMCP)
    if(BIOVASCULAR_BUILD_MFEM)
        add_library(Multiphysics MODULE app/Workbench.h app/MultiphysicsPlugin.cpp
            app/SolidPages.cpp app/SolidPages.h app/SimulationControl.cpp app/PulseBoundary.cpp app/CasePage.cpp app/Translation.cpp
            app/MagneticScan.cpp app/MagneticScan.h app/CenterlineEditor.cpp app/CenterlineEditor.h)
        set_target_properties(Multiphysics PROPERTIES AUTOMOC ON
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/workbenches")
        add_dependencies(Multiphysics PulseWorker)
        target_link_libraries(Multiphysics PRIVATE PulseProject BioVascularSolid BioVascularIO
            Qt${VTK_QT_VERSION}::Widgets ${VTK_LIBRARIES})
        vtk_module_autoinit(TARGETS Multiphysics MODULES ${VTK_LIBRARIES})
        add_dependencies(BioVascular Multiphysics)
        get_target_property(mfem_type mfem TYPE)
        if(WIN32 AND mfem_type STREQUAL "SHARED_LIBRARY")
            add_custom_command(TARGET BioVascular POST_BUILD COMMAND ${CMAKE_COMMAND} -E
                copy_if_different "$<TARGET_FILE:mfem>" "$<TARGET_FILE_DIR:BioVascular>")
        endif()
    endif()
    target_link_libraries(BioVascular PRIVATE BioVascularUI BioVascularTranslations)
    vtk_module_autoinit(TARGETS BioVascularUI BioVascular MODULES ${VTK_LIBRARIES})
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
    add_executable(BioVascularTests tests/TestTetrahedronGeometry.cpp tests/TestMesh.cpp tests/TestTube.cpp)
    target_link_libraries(BioVascularTests PRIVATE BioVascularMorph GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(BioVascularTests)
    if(BIOVASCULAR_BUILD_MFEM)
        add_executable(SolidTests tests/TestSolid.cpp)
        target_link_libraries(SolidTests PRIVATE BioVascularSolid BioVascularMorph GTest::gtest_main)
        add_test(NAME Solid COMMAND SolidTests)
        set_tests_properties(Solid PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:mfem>")
    endif()
    if(BIOVASCULAR_BUILD_DESKTOP)
        if(BIOVASCULAR_BUILD_MFEM)
            add_executable(ProjectTests tests/TestProject.cpp)
            target_link_libraries(ProjectTests PRIVATE PulseProject GTest::gtest)
            add_dependencies(ProjectTests PulseWorker)
            add_test(NAME Project COMMAND ProjectTests)
            set_tests_properties(Project PROPERTIES ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:mfem>;PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt${VTK_QT_VERSION}::Core>")
        endif()
        add_executable(CaseLoaderTests tests/TestCaseLoader.cpp)
        target_link_libraries(CaseLoaderTests PRIVATE BioVascularIO Qt${VTK_QT_VERSION}::Core GTest::gtest)
        add_dependencies(CaseLoaderTests SimVascular)
        add_test(NAME CaseLoader COMMAND CaseLoaderTests)
        set_tests_properties(CaseLoader PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:VTK::CommonCore>;PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt${VTK_QT_VERSION}::Core>")
        add_executable(BioVascularIOTests tests/TestVtkMesh.cpp)
        target_link_libraries(BioVascularIOTests PRIVATE BioVascularIO GTest::gtest_main)
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/io-tests")
        add_test(NAME MeshIO COMMAND BioVascularIOTests WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/io-tests")
        set_tests_properties(MeshIO PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:VTK::CommonCore>")
        if(BIOVASCULAR_BUILD_MFEM)
            target_link_libraries(BioVascularIOTests PRIVATE BioVascularSolid)
            target_compile_definitions(BioVascularIOTests PRIVATE BIOVASCULAR_BUILD_MFEM)
            set_property(TEST MeshIO APPEND PROPERTY ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:mfem>")
        endif()
        if(BIOVASCULAR_TEST_DESKTOP)
            add_executable(DesktopTests tests/TestDesktop.cpp)
            add_dependencies(DesktopTests Morph)
            target_compile_options(DesktopTests PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
            target_link_libraries(DesktopTests PRIVATE BioVascularUI BioVascularTranslations GTest::gtest)
            vtk_module_autoinit(TARGETS DesktopTests MODULES ${VTK_LIBRARIES})
            add_test(NAME Desktop COMMAND DesktopTests)
            set_tests_properties(Desktop PROPERTIES TIMEOUT 360 ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:VTK::CommonCore>;PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt${VTK_QT_VERSION}::Core>")
            if(BIOVASCULAR_BUILD_MFEM)
                add_dependencies(DesktopTests Multiphysics SimVascular)
                target_compile_definitions(DesktopTests PRIVATE BIOVASCULAR_BUILD_MFEM)
                target_sources(DesktopTests PRIVATE app/MagneticScan.cpp)
                set_property(TEST Desktop APPEND PROPERTY ENVIRONMENT_MODIFICATION
                    "OMP_NUM_THREADS=set:2"
                    "PATH=path_list_prepend:$<TARGET_FILE_DIR:mfem>")
            endif()
        endif()
    endif()
endif()
