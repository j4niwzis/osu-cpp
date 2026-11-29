cmake_minimum_required(VERSION 4.3.4 FATAL_ERROR)

include(${CMAKE_CURRENT_LIST_DIR}/../cmake/import-std.cmake)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_EXTENSIONS OFF)

# Every find_package below is answered by this: from the system when the
# system has it and it will do, and built from a pinned source when it will
# not. It has to be named before project(), because that is the only way a
# dependency provider may be installed.
set(CMAKE_PROJECT_TOP_LEVEL_INCLUDES
    ${CMAKE_CURRENT_LIST_DIR}/../cmake/get_cme.cmake)

project(osu_client LANGUAGES C CXX)

# Whether the answer to every find_package below is actually installed.
#
# CMAKE_PROJECT_TOP_LEVEL_INCLUDES is read by the top-level project() call
# and by no other, so a build configured from somewhere else -- or with the
# variable set after project() -- has no provider and no sign of it: every
# find_package quietly falls back to whatever the machine happens to have,
# and the first library the machine has in a shape this project does not
# expect is what finally says something, about the library rather than
# about this.
if(NOT COMMAND cme_provider)
  message(FATAL_ERROR
    "cmake-everywhere is not installed in this build, so nothing answers "
    "find_package. CMAKE_PROJECT_TOP_LEVEL_INCLUDES is only read by the "
    "top-level project() call: configure this directory, or the repository "
    "root, and not a subdirectory of either.")
endif()

# Where the standard library's module metadata is, as a path.
#
# CMake asks the compiler for libc++.modules.json when it works out what the
# compiler can do, and records the answer -- which for a cross toolchain is
# the bare name, because that question was asked without this build's
# sysroot and target. The generator then cannot open it, and says so at the
# end of the configuration, about a file rather than about the question.
#
# The compiler answers correctly when it is asked properly, so it is.
if(CMAKE_CXX_STDLIB_MODULES_JSON
   AND NOT IS_ABSOLUTE "${CMAKE_CXX_STDLIB_MODULES_JSON}")
  set(osu_modules_json_flags "")
  if(CMAKE_CXX_COMPILER_TARGET)
    list(APPEND osu_modules_json_flags "--target=${CMAKE_CXX_COMPILER_TARGET}")
  endif()
  if(CMAKE_SYSROOT)
    list(APPEND osu_modules_json_flags "--sysroot=${CMAKE_SYSROOT}")
  endif()
  execute_process(
    COMMAND "${CMAKE_CXX_COMPILER}" ${osu_modules_json_flags}
            "-print-file-name=${CMAKE_CXX_STDLIB_MODULES_JSON}"
    OUTPUT_VARIABLE osu_modules_json OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
  if(EXISTS "${osu_modules_json}")
    set(CMAKE_CXX_STDLIB_MODULES_JSON "${osu_modules_json}")
    message(STATUS "import std: ${CMAKE_CXX_STDLIB_MODULES_JSON}")
  endif()
endif()

include(GNUInstallDirs)

# ---- Options ----

option(ENABLE_TEST_COVERAGE "Enable test coverage" OFF)
option(TEST_INSTALLED_VERSION "Test the version found by find_package" OFF)

# --- Import tools ----

include(../cmake/tools.cmake)

# ---- Dependencies ----

include(../cmake/CPM.cmake)

include(${CMAKE_CURRENT_LIST_DIR}/dependencies.cmake)

if(TEST_INSTALLED_VERSION)
  find_package(osucpp REQUIRED)
else()
  CPMAddPackage(NAME osucpp SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/..)
endif()

# skiff, the UI framework, and skiff-framework, which hosts it: the window
# (SDL3, Skia on GL or on the CPU), the program's tree in it and the hooks
# the game drives it by (SKIFF_APP_WINDOW). The interface is written in
# skiff.ui's combinators over a model; the game draws its own pictures (the
# play) into the scene's canvas. Pinned, so that moving to a newer skiff is a
# visible change here. skiff and skiff-widgets are pinned where the framework
# pins them; the framework at its osu-window-hooks branch, which forwards the
# hooks this client needs (a frame, raw input, how frames are made).
#
# OSU_SKIFF_SOURCE_DIR, OSU_SKIFF_WIDGETS_SOURCE_DIR and
# OSU_SKIFF_FRAMEWORK_SOURCE_DIR still name a checkout to build instead, for
# a build with no network.
set(OSU_SKIFF_SOURCE_DIR "" CACHE PATH
  "Existing skiff checkout; avoids fetching it during offline builds")
set(OSU_SKIFF_WIDGETS_SOURCE_DIR "" CACHE PATH
  "Existing skiff-widgets checkout; avoids fetching it during offline builds")
set(OSU_SKIFF_FRAMEWORK_SOURCE_DIR "" CACHE PATH
  "Existing skiff-framework checkout; avoids fetching it during offline builds")

if(OSU_SKIFF_SOURCE_DIR)
  cme_declare_port(NAME skiff PROVIDES skiff
                   SOURCE_DIR "${OSU_SKIFF_SOURCE_DIR}")
else()
  cme_declare_port(
    NAME skiff
    PROVIDES skiff
    GITHUB_REPOSITORY j4niwzis/skiff
    GIT_TAG 0d89844d1d20fa9f5aebff0906ee605a78ec6549
    VERSION 0.1.0
  )
endif()
if(OSU_SKIFF_WIDGETS_SOURCE_DIR)
  cme_declare_port(NAME skiff-widgets PROVIDES skiff-widgets skiff_widgets
                   SOURCE_DIR "${OSU_SKIFF_WIDGETS_SOURCE_DIR}")
else()
  cme_declare_port(
    NAME skiff-widgets
    PROVIDES skiff-widgets skiff_widgets
    GITHUB_REPOSITORY j4niwzis/skiff-widgets
    GIT_TAG dac8d83075919326fb823a18d89aa14d41709617
    VERSION 0.1.0
  )
endif()
if(OSU_SKIFF_FRAMEWORK_SOURCE_DIR)
  cme_declare_port(NAME skiff-framework PROVIDES skiff-framework skiff_framework
                   SOURCE_DIR "${OSU_SKIFF_FRAMEWORK_SOURCE_DIR}")
else()
  cme_declare_port(
    NAME skiff-framework
    PROVIDES skiff-framework skiff_framework
    GITHUB_REPOSITORY j4niwzis/skiff-framework
    GIT_TAG 007cee4d236b0e191b903a230aa9421233172bb6
    VERSION 0.1.0
  )
endif()

# What of the framework is wanted: skiff.app with the canvas, in the window
# -- not the site, the page served live, requests, the browser's storage or
# the page written out with its model, none of which a native game uses.
set(SKIFF_FRAMEWORK_APP ON CACHE BOOL "" FORCE)
set(SKIFF_FRAMEWORK_CANVAS ON CACHE BOOL "" FORCE)
set(SKIFF_FRAMEWORK_WINDOW ON CACHE BOOL "" FORCE)
set(SKIFF_FRAMEWORK_SITE OFF CACHE BOOL "" FORCE)
set(SKIFF_FRAMEWORK_NET OFF CACHE BOOL "" FORCE)
set(SKIFF_FRAMEWORK_STORE OFF CACHE BOOL "" FORCE)
set(SKIFF_FRAMEWORK_LIVE OFF CACHE BOOL "" FORCE)
set(SKIFF_FRAMEWORK_SSR OFF CACHE BOOL "" FORCE)

find_package(skiff-widgets REQUIRED)
find_package(skiff-framework REQUIRED)

# ---- Create binary ----

# Platform implementations are source overlays. For foo.cc, a matching
# foo_android.cc, foo_web.cc, foo_wasi.cc or foo_freedesktop.cc replaces the
# common file on that platform. A suffixed file may also stand alone when
# there is no common fallback. Keeping the choice here avoids platform ifdefs
# throughout the client and symlinks that packagers may copy incorrectly.
set(OSU_PLATFORM_VARIANT_PATTERN
  "android|web|wasi|freedesktop|windows|macos")
if(ANDROID)
  set(OSU_PLATFORM_SUFFIX android)
elseif(EMSCRIPTEN_BUILD)
  set(OSU_PLATFORM_SUFFIX web)
elseif(CMAKE_SYSTEM_NAME STREQUAL "WASI")
  set(OSU_PLATFORM_SUFFIX wasi)
elseif(UNIX AND NOT APPLE)
  # The conventional Wayland/X11, D-Bus and xdg ecosystem. This includes
  # glibc and musl desktops, Flatpak, Click and postmarketOS, not Android.
  set(OSU_PLATFORM_SUFFIX freedesktop)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  set(OSU_PLATFORM_SUFFIX windows)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  set(OSU_PLATFORM_SUFFIX macos)
else()
  # The unsuffixed source is the generic implementation.
  set(OSU_PLATFORM_SUFFIX "")
endif()

file(GLOB_RECURSE all_cpp_sources CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc")
set(common_cpp_sources ${all_cpp_sources})
list(FILTER common_cpp_sources EXCLUDE REGEX
  "_(${OSU_PLATFORM_VARIANT_PATTERN})(_(${OSU_PLATFORM_VARIANT_PATTERN}))*\\.cc$")
# Implementation pieces live below platform/<variant>/. They are not public
# overlays and only the selected platform's directory enters the target.
list(FILTER common_cpp_sources EXCLUDE REGEX
  "/platform/(${OSU_PLATFORM_VARIANT_PATTERN})/")

set(selected_cpp_sources)
foreach(source IN LISTS common_cpp_sources)
  get_filename_component(source_dir "${source}" DIRECTORY)
  get_filename_component(source_name "${source}" NAME_WE)
  if(OSU_PLATFORM_SUFFIX)
    set(overlay "${source_dir}/${source_name}_${OSU_PLATFORM_SUFFIX}.cc")
  else()
    set(overlay "")
  endif()
  if(overlay AND EXISTS "${overlay}")
    list(APPEND selected_cpp_sources "${overlay}")
  else()
    list(APPEND selected_cpp_sources "${source}")
  endif()
endforeach()

# Also admit platform-only implementation files without a common foo.cc. A
# filename may list multiple alternatives, for example
# foo_freedesktop_web.cc, and is selected when any suffix matches.
foreach(source IN LISTS all_cpp_sources)
  if(OSU_PLATFORM_SUFFIX AND
     source MATCHES "_(${OSU_PLATFORM_VARIANT_PATTERN})(_(${OSU_PLATFORM_VARIANT_PATTERN}))*\\.cc$" AND
     source MATCHES "(^|_)${OSU_PLATFORM_SUFFIX}(_|\\.cc$)")
    list(APPEND selected_cpp_sources "${source}")
  endif()
endforeach()
list(REMOVE_DUPLICATES selected_cpp_sources)

if(OSU_PLATFORM_SUFFIX)
  file(GLOB_RECURSE platform_implementation_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/${OSU_PLATFORM_SUFFIX}/*.cc")
  list(APPEND selected_cpp_sources ${platform_implementation_sources})
endif()


list(REMOVE_DUPLICATES selected_cpp_sources)

set(module_sources ${selected_cpp_sources})
if(EMSCRIPTEN_BUILD)
  # Browser fetch replaces the native Beast socket transport.
  list(FILTER module_sources EXCLUDE REGEX "beast\\.cc$")
endif()

set(main_source "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cc")
if(OSU_PLATFORM_SUFFIX)
  set(main_overlay
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main_${OSU_PLATFORM_SUFFIX}.cc")
else()
  set(main_overlay "")
endif()
if(main_overlay AND EXISTS "${main_overlay}")
  set(main_source "${main_overlay}")
endif()
list(REMOVE_ITEM module_sources "${main_source}")

if(EMSCRIPTEN_BUILD)
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fexceptions -pthread -msimd128")
endif()
if(ANDROID)
  set(OSU_ANDROID_NATIVE_APP_GLUE_DIR "" CACHE PATH
    "Directory containing android_native_app_glue.c")
  set(native_app_glue
    "${OSU_ANDROID_NATIVE_APP_GLUE_DIR}/android_native_app_glue.c")
  if(NOT EXISTS "${native_app_glue}")
    message(FATAL_ERROR
      "Set OSU_ANDROID_NATIVE_APP_GLUE_DIR to the native_app_glue sources")
  endif()
  add_library(${PROJECT_NAME} SHARED
    ${module_sources} ${main_source} "${native_app_glue}")
  target_include_directories(${PROJECT_NAME} PRIVATE
    "${OSU_ANDROID_NATIVE_APP_GLUE_DIR}")
  # The one function in this library that Android looks up by name.
  #
  # A build that hides its symbols by default hides this one too, and a
  # hidden symbol is not in the dynamic table at all -- no linker option
  # exports it back, because hidden is a statement about the table rather
  # than about what is kept. So the file that defines it is compiled as
  # visible; everything else this library is made of stays hidden, which is
  # the point.
  set_source_files_properties("${native_app_glue}" PROPERTIES
    COMPILE_OPTIONS "-fvisibility=default")
  target_link_options(${PROJECT_NAME} PRIVATE
    "LINKER:-u,ANativeActivity_onCreate"
    "LINKER:--no-undefined")
else()
  add_executable(${PROJECT_NAME} ${module_sources} ${main_source})
endif()

target_sources(${PROJECT_NAME} PUBLIC FILE_SET CXX_MODULES FILES ${module_sources})

# Only this project's own. Every library below arrives as a target that
# carries its own headers, which is the difference between a name and a
# path: a target cannot be found in the wrong place.
target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# C++26, as skiff-framework's modules are: a module is read under the
# flags it was compiled with.
set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 26)

# Where the bundled assets end up, so the client can find them when installed
# and when run straight from the build tree.
target_compile_definitions(${PROJECT_NAME} PRIVATE
  OSU_CLIENT_DATADIR="${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/osu_client"
  OSU_CLIENT_SOURCE_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)


# ---- Link ----
#
# skiff as well as skiff::widgets, because this client imports skiff's own
# modules -- import skia, import scene -- and a target that imports a module
# links the library that provides it. Through the widgets alone it worked
# only while skiff was built here: a library taken from the store is an
# imported target, and CMake synthesises its module sources for the targets
# that link it, not for the targets that link those.

if(EMSCRIPTEN_BUILD)
  target_link_libraries(${PROJECT_NAME}
    osucpp::osucpp
    skiff::widgets
    skiff::skiff
    Skia::skia
    libzip::zip
    SndFile::sndfile
    MPG123::libmpg123
    LibLZMA::LibLZMA
    Boost::json
    openal
  )
elseif(ANDROID)
  find_library(CXX_LIBRARY NAMES c++ REQUIRED)
  find_library(CXXABI_LIBRARY NAMES c++abi REQUIRED)
  find_library(UNWIND_LIBRARY NAMES unwind REQUIRED)
  # The toolchain file may already have asked, in which case it knows better
  # than anything reconstructed here.
  if(NOT COMPILER_RT_LIBRARY AND MANDK_BUILTINS)
    set(COMPILER_RT_LIBRARY "${MANDK_BUILTINS}")
  endif()
  # Otherwise: which file clang would link its builtins from, asked of clang
  # with the flags that link, not only the flags that compile. -rtlib is a
  # link flag, and a clang built to default to libgcc -- which apt.llvm.org's
  # is -- answers this question about libgcc unless told otherwise, naming a
  # file no Android sysroot has. Not -print-resource-dir either: that answers
  # about the clang installation, and the runtime for this target was built
  # and put somewhere else by whoever made the toolchain.
  if(NOT COMPILER_RT_LIBRARY)
    separate_arguments(OSU_ANDROID_RT_FLAGS UNIX_COMMAND
      "${CMAKE_C_FLAGS} ${CMAKE_EXE_LINKER_FLAGS}")
    execute_process(
      COMMAND "${CMAKE_C_COMPILER}" ${OSU_ANDROID_RT_FLAGS}
              --target=${CMAKE_C_COMPILER_TARGET}
              --sysroot=${CMAKE_SYSROOT} -rtlib=compiler-rt
              -print-libgcc-file-name
      OUTPUT_VARIABLE OSU_ANDROID_RT_ANSWER
      OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    set(COMPILER_RT_LIBRARY "${OSU_ANDROID_RT_ANSWER}")
  endif()
  # The architecture is the one being built for, not the one this was
  # written on.
  set(OSU_ANDROID_RT_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
  if(CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
    set(OSU_ANDROID_RT_ARCH aarch64)
  elseif(CMAKE_ANDROID_ARCH_ABI STREQUAL "armeabi-v7a")
    set(OSU_ANDROID_RT_ARCH arm)
  elseif(CMAKE_ANDROID_ARCH_ABI)
    set(OSU_ANDROID_RT_ARCH "${CMAKE_ANDROID_ARCH_ABI}")
  endif()
  # And the old way, for a toolchain whose clang answers with something
  # that is not there: a resource directory and the name inside it.
  if(NOT COMPILER_RT_LIBRARY OR NOT EXISTS "${COMPILER_RT_LIBRARY}")
    set(COMPILER_RT_LIBRARY
      "${OSU_ANDROID_RESOURCE_DIR}/lib/linux/libclang_rt.builtins-${OSU_ANDROID_RT_ARCH}-android.a")
  endif()
  if(NOT EXISTS "${COMPILER_RT_LIBRARY}")
    message(FATAL_ERROR
      "Android compiler-rt not found: \"${COMPILER_RT_LIBRARY}\".\n"
      "  the toolchain file says MANDK_BUILTINS is \"${MANDK_BUILTINS}\"\n"
      "  ${CMAKE_C_COMPILER} answers -print-libgcc-file-name with "
      "\"${OSU_ANDROID_RT_ANSWER}\"\n"
      "  the name built from OSU_ANDROID_RESOURCE_DIR "
      "\"${OSU_ANDROID_RESOURCE_DIR}\" is what is left when both are empty\n"
      "Pass COMPILER_RT_LIBRARY to say it outright.")
  endif()
  target_link_libraries(${PROJECT_NAME}
    osucpp::osucpp
    skiff::app_window
    skiff::framework
    skiff::window
    skiff::widgets
    skiff::skiff
    Threads::Threads
    OpenAL::OpenAL
    Skia::skia
    libzip::zip
    SndFile::sndfile
    MPG123::libmpg123
    Boost::asio_core Boost::beast Boost::json
    ${CXX_LIBRARY} ${CXXABI_LIBRARY} ${UNWIND_LIBRARY}
    ${COMPILER_RT_LIBRARY}
    ${ANDROID_LIBRARY} ${NATIVEWINDOW_LIBRARY}
    ${EGL_LIBRARY} ${GLES_LIBRARY} ${LOG_LIBRARY}
    m dl c
  )
  include(../cmake/android-apk.cmake)
  osu_add_android_apk(${PROJECT_NAME})
else()
  target_link_libraries(${PROJECT_NAME}
    osucpp::osucpp
    skiff::app_window
    skiff::framework
    skiff::window
    skiff::widgets
    skiff::skiff
    Threads::Threads
    OpenAL::OpenAL
    Skia::skia
    libzip::zip
    SndFile::sndfile
    MPG123::libmpg123
    Boost::asio_core Boost::beast Boost::json
    OpenSSL::SSL
    OpenSSL::Crypto
    ${CMAKE_DL_LIBS}
  )
endif()


# Video export through libavcodec, when OSU_VIDEO_LIBAV asked for FFmpeg in
# dependencies.cmake.
if(OSU_VIDEO_LIBAV)
  target_compile_definitions(${PROJECT_NAME} PRIVATE OSU_VIDEO_LIBAV=1)
  target_link_libraries(${PROJECT_NAME}
    FFmpeg::avcodec FFmpeg::avformat FFmpeg::avutil
    FFmpeg::swscale FFmpeg::swresample)
endif()

# Debug information for the module libraries, which clang 22 cannot always
# produce.
#
# Compiling skiff's text node with -g crashes the frontend outright --
# "clang frontend command failed with exit code 139", inside a module
# interface unit. The information is worth having when it can be had, so
# this is a switch rather than a removal, and it names what it is for.
option(OSU_MODULE_DEBUG_INFO
  "Compile this project's module libraries with debug information" OFF)
if(NOT OSU_MODULE_DEBUG_INFO)
  foreach(osu_module_target skiff skiff-widgets skiff_framework skiff_framework_window skiff_framework_app_window osucpp ${PROJECT_NAME})
    if(NOT TARGET ${osu_module_target})
      continue()
    endif()
    # A library that came from the store or from the system is not compiled
    # by this build, and how it was compiled is not this build's to change:
    # what is here is an imported target, or an alias for one, and neither
    # takes compile options. Only the ones this build builds are told
    # anything.
    get_target_property(osu_alias ${osu_module_target} ALIASED_TARGET)
    if(osu_alias)
      set(osu_module_target "${osu_alias}")
    endif()
    get_target_property(osu_imported ${osu_module_target} IMPORTED)
    if(osu_imported)
      continue()
    endif()
    target_compile_options(${osu_module_target} PRIVATE
      $<$<COMPILE_LANGUAGE:CXX>:-g0>)
  endforeach()
endif()

# ---- Emscripten-specific options ----

if(EMSCRIPTEN_BUILD)
  set(WASM_PRELOAD_DATA "" CACHE PATH "Directory to preload into emscripten virtual filesystem")

  target_link_options(${PROJECT_NAME} PRIVATE
    "SHELL:-sUSE_GLFW=3"
    "SHELL:-sMAX_WEBGL_VERSION=2"
    "SHELL:-sMIN_WEBGL_VERSION=2"
    "SHELL:-sGL_ASSERTIONS=0"
    "SHELL:-sINITIAL_MEMORY=536870912"
    "SHELL:-sSTACK_SIZE=5MB"
    "SHELL:-sENVIRONMENT=web"
    "SHELL:-pthread"
    "SHELL:-msimd128"
    # ccall among them: the page hands the client the path of an archive it
    # has just written, and a string argument is what ccall is for.
    # getExceptionMessage among them: asking for the helpers by their own
    # setting left them out of the build, and the page that asks what was
    # thrown got nothing. A runtime method that is named is a runtime method
    # that is there.
    "SHELL:-sEXPORTED_RUNTIME_METHODS=['GL','callMain','FS','ccall','getExceptionMessage']"
    "SHELL:-sFETCH"
    "SHELL:-lidbfs.js"
    "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/shell.html"
  )

  if(WASM_PRELOAD_DATA)
    target_link_options(${PROJECT_NAME} PRIVATE
      "SHELL:--preload-file ${WASM_PRELOAD_DATA}@/"
    )
  endif()

  set_target_properties(${PROJECT_NAME} PROPERTIES SUFFIX ".html")
endif()

# ---- Install rules ----


if(ANDROID)
  install(TARGETS ${PROJECT_NAME}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
else()
  install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

# Every face the client draws with travels with it: the UI font, the CJK
# fallbacks, the icon font and the display face for judgements, each under
# SIL OFL 1.1 (the licences sit beside them). Nothing is taken from the
# system, and any extra font dropped in here joins the fallback chain.
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/
  DESTINATION ${CMAKE_INSTALL_DATADIR}/osu_client/fonts
  FILES_MATCHING
    PATTERN "*.ttf" PATTERN "*.otf" PATTERN "*.ttc"
    PATTERN "OFL*.txt" PATTERN "LICENSE*.txt"
)

# Exact upstream legal text displayed before the optional artwork download.
install(FILES
  ${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/WebOsu-CC-BY-NC-4.0.md
  DESTINATION ${CMAKE_INSTALL_DATADIR}/osu_client/licenses
)

if(NOT EMSCRIPTEN_BUILD AND NOT ANDROID)
  install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/io.github.j4niwzis.osu_cpp.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
  )
  install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/io.github.j4niwzis.osu_cpp.metainfo.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
  )
  install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/io.github.j4niwzis.osu_cpp.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
  )
  install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/io.github.j4niwzis.osu_cpp.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages
  )
endif()

# ---- Add osu_clientTests ----

enable_testing()

# ---- code coverage ----

if(ENABLE_TEST_COVERAGE)
  target_compile_options(osu_client INTERFACE -O0 -g -fprofile-arcs -ftest-coverage)
  target_link_options(osu_client INTERFACE -fprofile-arcs -ftest-coverage)
endif()
