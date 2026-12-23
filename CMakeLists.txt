cmake_minimum_required(VERSION 3.25)
project(CH2PS4 VERSION 0.3.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    # x64-windows-static vcpkg triplet: no separately installed VC runtime for this executable.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/utf-8 /W4 /permissive- /Zc:__cplusplus /EHsc)
endif()
find_package(LibArchive REQUIRED)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
find_package(EXPAT REQUIRED)
add_library(ch2gp4_lib STATIC
    src/common.cpp src/json.cpp src/archive.cpp src/formats.cpp src/dta.cpp
    src/process.cpp src/app.cpp src/midi.cpp src/settings.cpp)
target_include_directories(ch2gp4_lib PUBLIC src)
target_link_libraries(ch2gp4_lib PUBLIC LibArchive::LibArchive OpenSSL::Crypto EXPAT::EXPAT)
add_executable(CH2PS4 src/main.cpp)
target_link_libraries(CH2PS4 PRIVATE ch2gp4_lib)
if(MINGW)
    target_link_options(CH2PS4 PRIVATE -municode)
endif()
install(TARGETS CH2PS4 RUNTIME DESTINATION .)
if(WIN32)
    # Build a small .NET Framework console bridge against the exact bundled DLL.
    # The same .NET Framework runtime already used by the legacy core is required.
    find_program(CH2PS4_CSC NAMES csc.exe
        HINTS "$ENV{WINDIR}/Microsoft.NET/Framework64/v4.0.30319"
              "$ENV{WINDIR}/Microsoft.NET/Framework/v4.0.30319"
        NO_DEFAULT_PATH REQUIRED)
    set(PKG_DLL "${CMAKE_CURRENT_SOURCE_DIR}/core/LibOrbisPkg.dll")
    if(NOT EXISTS "${PKG_DLL}")
        message(FATAL_ERROR "Copy the previously tested core folder before configuring CH2PS4.")
    endif()
    set(PKG_HELPER "${CMAKE_CURRENT_BINARY_DIR}/CH2PS4Pkg.exe")
    # The .NET Framework compiler can misinterpret absolute paths in
    # Visual Studio custom-build commands. Stage both inputs beside the output.
    add_custom_command(OUTPUT "${PKG_HELPER}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/backend/CH2PS4Pkg.cs"
            "${CMAKE_CURRENT_BINARY_DIR}/CH2PS4Pkg.cs"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${PKG_DLL}"
            "${CMAKE_CURRENT_BINARY_DIR}/LibOrbisPkg.dll"
        COMMAND "${CH2PS4_CSC}"
            /nologo /target:exe /platform:x64 /optimize+
            /reference:LibOrbisPkg.dll
            /out:CH2PS4Pkg.exe
            CH2PS4Pkg.cs
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        DEPENDS "${PKG_DLL}"
            "${CMAKE_CURRENT_SOURCE_DIR}/backend/CH2PS4Pkg.cs"
        VERBATIM)
    add_custom_target(pkg_backend ALL DEPENDS "${PKG_HELPER}")
    add_dependencies(CH2PS4 pkg_backend)
    add_executable(CH2PS4GUI WIN32 src/gui.cpp)
    target_compile_definitions(CH2PS4GUI PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
    target_link_libraries(CH2PS4GUI PRIVATE ch2gp4_lib comctl32 shell32 ole32 uuid gdi32 user32)
    enable_language(RC)
    target_sources(CH2PS4GUI PRIVATE src/gui.rc)
    target_include_directories(CH2PS4GUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    if(MINGW)
        target_sources(CH2PS4GUI PRIVATE src/gui_mingw.rc)
        target_link_options(CH2PS4GUI PRIVATE -municode)
    endif()
    install(TARGETS CH2PS4GUI RUNTIME DESTINATION .)
endif()
install(FILES CH2PS4.ini DESTINATION .)
install(DIRECTORY core tools licenses DESTINATION .)
if(WIN32)
    install(PROGRAMS "${PKG_HELPER}" DESTINATION core)
endif()
install(FILES LICENSE DESTINATION .)
install(FILES third-party/Unicode-15.0.txt DESTINATION licenses)
install(FILES README.md CHANGELOG.md RELEASE_NOTES.md THIRD_PARTY_NOTICES.md DESTINATION .)
if(EXISTS "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/share")
    # Preserve upstream copyright notices for every installed package.
    install(DIRECTORY "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/share/"
        DESTINATION licenses FILES_MATCHING PATTERN "copyright" PATTERN "LICENSE*" PATTERN "COPYING*")
endif()
include(CTest)
if(BUILD_TESTING)
    add_executable(mock_backend tests/mock_backend.cpp)
    target_link_libraries(mock_backend PRIVATE ch2gp4_lib)
    add_executable(native_tests tests/native_tests.cpp)
    target_link_libraries(native_tests PRIVATE ch2gp4_lib)
    if(MINGW)
        target_link_options(mock_backend PRIVATE -municode)
        target_link_options(native_tests PRIVATE -municode)
    endif()
    add_executable(midi_tests tests/midi_tests.cpp)
    target_link_libraries(midi_tests PRIVATE ch2gp4_lib)
    add_executable(settings_tests tests/settings_tests.cpp)
    target_link_libraries(settings_tests PRIVATE ch2gp4_lib)
    add_test(NAME settings_suite COMMAND settings_tests)
    add_test(NAME midi_suite COMMAND midi_tests)
    add_test(NAME native_suite COMMAND native_tests $<TARGET_FILE:mock_backend>)
    add_test(NAME cli_version COMMAND CH2PS4 --version)
    set_tests_properties(cli_version PROPERTIES PASS_REGULAR_EXPRESSION "0.3.0-alpha.2")
endif()
