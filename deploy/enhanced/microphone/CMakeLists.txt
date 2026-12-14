# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT

include(FetchContent)
FetchContent_Declare(aspl
  GIT_REPOSITORY https://github.com/gavv/libASPL.git
  GIT_TAG 633e0f70203edd87d320fc5a3cae901e1363aac5
  SOURCE_SUBDIR src
)
FetchContent_MakeAvailable(aspl)

# This pinned revision ships generated sources. Its optional regeneration
# target declares duplicate empty byproducts, which Ninja rejects.
file(GLOB aspl_sources CONFIGURE_DEPENDS "${aspl_SOURCE_DIR}/src/*.cpp")
add_library(libASPL STATIC ${aspl_sources})
target_include_directories(libASPL SYSTEM PUBLIC "${aspl_SOURCE_DIR}/include")
target_link_libraries(libASPL PUBLIC "-framework CoreFoundation")
target_compile_options(libASPL PRIVATE -Wno-invalid-offsetof)
set_target_properties(libASPL PROPERTIES
  CXX_STANDARD 17
  POSITION_INDEPENDENT_CODE ON
  AUTOMOC OFF
  AUTOUIC OFF
  AUTORCC OFF
)

add_library(DeskflowMicrophone MODULE Driver.cpp)
target_link_libraries(DeskflowMicrophone PRIVATE libASPL "-framework CoreFoundation")
set_target_properties(DeskflowMicrophone PROPERTIES
  PREFIX ""
  SUFFIX ""
  BUNDLE TRUE
  BUNDLE_EXTENSION driver
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/driver"
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist"
)
set(driver_resources "${CMAKE_CURRENT_BINARY_DIR}/driver/DeskflowMicrophone.driver/Contents/Resources")
set(microphone_package "${CMAKE_BINARY_DIR}/deskflow-microphone.pkg")
add_custom_command(
  OUTPUT "${microphone_package}"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${driver_resources}"
  COMMAND "${CMAKE_COMMAND}" -E copy "${aspl_SOURCE_DIR}/LICENSE" "${driver_resources}/libASPL-LICENSE"
  COMMAND "${CMAKE_COMMAND}" -E copy "${aspl_SOURCE_DIR}/LICENSE.apple2012" "${driver_resources}/libASPL-LICENSE.apple2012"
  COMMAND "${CMAKE_COMMAND}" -E copy "${aspl_SOURCE_DIR}/LICENSE.apple2020" "${driver_resources}/libASPL-LICENSE.apple2020"
  COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:DeskflowMicrophone>"
  COMMAND /usr/bin/codesign --verify --strict "$<TARGET_BUNDLE_DIR:DeskflowMicrophone>"
  COMMAND "${CMAKE_COMMAND}" -E env COPYFILE_DISABLE=1 /usr/bin/pkgbuild
    --root "${CMAKE_CURRENT_BINARY_DIR}/driver"
    --scripts "${CMAKE_CURRENT_SOURCE_DIR}/scripts"
    --install-location /Library/Audio/Plug-Ins/HAL
    --identifier org.deskflow.enhanced.microphone
    --version 1.0.0
    "${microphone_package}"
  DEPENDS DeskflowMicrophone "${CMAKE_CURRENT_SOURCE_DIR}/scripts/postinstall"
  VERBATIM
)
add_custom_target(DeskflowMicrophonePackage DEPENDS "${microphone_package}")
