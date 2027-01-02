# Model Swap Framework: an OpenRAC native mod (the SDK's template build).
#
#   python3 tools/fetch_sdk.py                     # the SDK sdk.lock pins, into .sdk/
#   cmake -S . -B build -G Ninja
#   cmake --build build
#   python3 .sdk/openrac-mod-sdk-*/tools/package_mod.py build/package/model_swap -o dist
#
# Push a tag v<version> (the manifest's) and the workflow (.github/workflows/build.yml) publishes the
# release the launcher installs from.
cmake_minimum_required(VERSION 3.20)
project(model_swap LANGUAGES C CXX)

# The SDK: the release sdk.lock pins (tools/fetch_sdk.py puts it in .sdk/); OPENRAC_SDK=<dir> (an
# unpacked SDK, or sdk/ in a checkout of OpenRAC) or OpenRACMod_DIR=<dir>/cmake for another.
if(NOT OpenRACMod_DIR)
  if(DEFINED OPENRAC_SDK)
    set(OpenRACMod_DIR "${OPENRAC_SDK}/cmake")
  elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sdk.lock")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/sdk.lock" lock)
    string(JSON sdk_version GET "${lock}" version)
    set(OpenRACMod_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.sdk/openrac-mod-sdk-${sdk_version}/cmake")
    if(NOT EXISTS "${OpenRACMod_DIR}/OpenRACModConfig.cmake")
      message(FATAL_ERROR "No OpenRAC mod SDK ${sdk_version}: run python3 tools/fetch_sdk.py first "
                          "(or pass -DOPENRAC_SDK=<an unpacked SDK>)")
    endif()
  endif()
endif()
find_package(OpenRACMod 1.20 REQUIRED)

openrac_add_mod(model_swap MANIFEST openrac-mod.json SOURCES src/model_swap.c)

# The manifest's "assets" folder (written on the player's computer but for its README, Showroom Silver's
# picture, the installer (Import Looks) and its launchers, and the Slim's Customs page; a release carries only the manifest, the
# library, README/LICENSE and the assets folder), packaged without what a run of the tool leaves in its
# folder (the paths it remembers, its fallback imports).
get_target_property(package_dir model_swap OPENRAC_MOD_PACKAGE_DIR)
set(tool_dir "${package_dir}/assets/Import Looks")
add_custom_command(TARGET model_swap POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_SOURCE_DIR}/assets/README.txt" "${package_dir}/assets/README.txt"
  COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_SOURCE_DIR}/assets/showroom_silver.png" "${package_dir}/assets/showroom_silver.png"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/Import Looks" "${tool_dir}"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/customs" "${package_dir}/assets/customs"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/Installer" "${package_dir}/assets/Installer"
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${tool_dir}/openrac-path.txt" "${tool_dir}/uya-iso.txt" "${tool_dir}/dl-iso.txt" "${tool_dir}/msf-folder.txt"
          "${tool_dir}/tod-path.txt" "${tool_dir}/preview-iso.txt" "${tool_dir}/Model Swap Imports" "${tool_dir}/__pycache__"
  VERBATIM)

# 3.7.0: no build machine's compiler stamp in the ELF libraries (Linux, Android): the C library's start files bring a
# .comment naming the compiler and its system; removed from the library and from its copy in the package.
if(CMAKE_OBJCOPY AND CMAKE_SYSTEM_NAME MATCHES "^(Linux|Android)$")
  add_custom_command(TARGET model_swap POST_BUILD
    COMMAND "${CMAKE_OBJCOPY}" --remove-section=.comment "$<TARGET_FILE:model_swap>"
    COMMAND "${CMAKE_OBJCOPY}" --remove-section=.comment "${package_dir}/lib/${OPENRAC_MOD_PLATFORM}/$<TARGET_FILE_NAME:model_swap>"
    VERBATIM)
endif()
