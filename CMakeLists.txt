cmake_minimum_required(VERSION 3.20)
project(labtool48uxp VERSION 0.8.7 LANGUAGES C)
option(ORIGINAL_IDENTITY_APPLET "Use the verified original U62 serial applet" OFF)
include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(LIBUSB REQUIRED IMPORTED_TARGET libusb-1.0)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4>=4.10)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
 add_compile_definitions(_GNU_SOURCE)
endif()
include(core_sources.cmake)
add_library(LabTool48::core ALIAS labtool48_core)
set_target_properties(labtool48_core PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS NO OUTPUT_NAME labtool48 VERSION ${PROJECT_VERSION} SOVERSION 0)
target_include_directories(labtool48_core PUBLIC c/include)
if(ORIGINAL_IDENTITY_APPLET)
  target_compile_definitions(labtool48_core PRIVATE ORIGINAL_IDENTITY_APPLET=1)
else()
  set(identity_applet "${CMAKE_CURRENT_SOURCE_DIR}/c/applets/identity/identity48_applet.bin")
  file(SHA256 "${identity_applet}" identity_applet_sha256)
  if(NOT identity_applet_sha256 STREQUAL
     "466f0ad659941051578d7e5cb597acb05b455d382f6517e00b4c989254c399b0")
    message(FATAL_ERROR "ZAPPLET binary does not match the audited assembly")
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${identity_applet}")
  file(READ "${identity_applet}" identity_applet_hex HEX)
  string(REGEX MATCHALL ".." identity_applet_bytes "${identity_applet_hex}")
  list(LENGTH identity_applet_bytes identity_applet_size)
  if(NOT identity_applet_size EQUAL 629)
    message(FATAL_ERROR "ZAPPLET binary length is not 629 bytes")
  endif()
  set(identity_applet_initializer "")
  foreach(identity_applet_byte IN LISTS identity_applet_bytes)
    string(APPEND identity_applet_initializer "0x${identity_applet_byte},")
  endforeach()
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/generated/identity_applet_bytes.inc"
       "${identity_applet_initializer}\n")
  target_include_directories(labtool48_core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
endif()
target_link_libraries(labtool48_core PRIVATE PkgConfig::LIBUSB Threads::Threads)
target_compile_definitions(labtool48_core PRIVATE LABTOOL48_BUILDING_LIBRARY LT48_NEW_DEVICE_LIB_INSTALL="${CMAKE_INSTALL_FULL_DATADIR}/labtool48/NewDeviceLib")
add_executable(labtool48 c/apps/cli/main.c)
target_link_libraries(labtool48 PRIVATE LabTool48::core)
find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)
file(GLOB_RECURSE LT48_TOOLBAR_ICONS CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/c/apps/gtk/icons/*.svg")
set(LT48_TOOLBAR_RESOURCE_C "${CMAKE_CURRENT_BINARY_DIR}/free48-toolbar-resources.c")
add_custom_command(OUTPUT "${LT48_TOOLBAR_RESOURCE_C}"
  COMMAND "${GLIB_COMPILE_RESOURCES}"
          "${CMAKE_CURRENT_SOURCE_DIR}/c/apps/gtk/toolbar.gresource.xml"
          --sourcedir=${CMAKE_CURRENT_SOURCE_DIR}/c/apps/gtk
          --target=${LT48_TOOLBAR_RESOURCE_C} --generate-source --c-name=free48_toolbar
  DEPENDS c/apps/gtk/toolbar.gresource.xml ${LT48_TOOLBAR_ICONS}
  VERBATIM)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  # GLib emits embedded resource bytes as a long C string literal.
  set_source_files_properties("${LT48_TOOLBAR_RESOURCE_C}" PROPERTIES
      COMPILE_OPTIONS "-Wno-overlength-strings")
endif()
add_executable(labtool48-gtk c/apps/gtk/main.c c/apps/gtk/property_sheet.c
               c/apps/gtk/toolbar_icons.c "${LT48_TOOLBAR_RESOURCE_C}")
target_link_libraries(labtool48-gtk PRIVATE LabTool48::core PkgConfig::GTK4 ${CMAKE_DL_LIBS})
# The search index depends on operation-support code, not the entire shared
# library: reader identity, report and USB changes cannot alter these flags.
get_target_property(lt48_support_sources labtool48_core SOURCES)
list(FILTER lt48_support_sources EXCLUDE REGEX
  "(^|/)(usb_libusb|reader_identity|operation_report|fx2_firmware|contact_check|hardware_test)\\.c$")
file(GLOB_RECURSE lt48_support_headers CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/c/src/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/c/src/*.inc"
  "${CMAKE_CURRENT_SOURCE_DIR}/c/include/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/NewDeviceLib/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/NewDeviceLib/*.inc")
set(lt48_index_inputs ${lt48_support_sources} ${lt48_support_headers}
  c/apps/gtk/catalogue_filter.inc c/apps/gtk/catalogue_index.inc core_sources.cmake)
list(REMOVE_DUPLICATES lt48_index_inputs)
list(SORT lt48_index_inputs)
set(lt48_index_source_digests "")
foreach(source IN LISTS lt48_index_inputs)
  if(IS_ABSOLUTE "${source}")
    set(absolute_source "${source}")
  else()
    set(absolute_source "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
  endif()
  file(SHA256 "${absolute_source}" source_digest)
  string(APPEND lt48_index_source_digests "${source}:${source_digest}\n")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${absolute_source}")
endforeach()
string(APPEND lt48_index_source_digests
  "compiler:${CMAKE_C_COMPILER_ID}:${CMAKE_C_COMPILER_VERSION}\n"
  "flags:${CMAKE_C_FLAGS}:${CMAKE_C_FLAGS_RELEASE}:${CMAKE_BUILD_TYPE}\n")
string(SHA256 lt48_index_support_fingerprint "${lt48_index_source_digests}")
target_compile_definitions(labtool48-gtk PRIVATE
  LT48_CATALOGUE_SUPPORT_FINGERPRINT="${lt48_index_support_fingerprint}")
foreach(target labtool48_core labtool48 labtool48-gtk)
 set_target_properties(${target} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS NO INSTALL_RPATH "$ORIGIN/../lib")
 if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
 endif()
endforeach()
install(TARGETS labtool48_core labtool48 labtool48-gtk RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY c/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES packaging/labtool48.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES custom/Free48.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME labtool48-uxp.svg)
install(FILES custom/Free48.png DESTINATION ${CMAKE_INSTALL_DATADIR}/labtool48)
install(FILES "custom/Laboratorio di Ashurbanipal.png"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/labtool48)
install(DIRECTORY c/applets/identity/ DESTINATION ${CMAKE_INSTALL_DATADIR}/labtool48/identity
        PATTERN "build" EXCLUDE PATTERN ".gitignore" EXCLUDE)
install(FILES packaging/70-labtool48.rules DESTINATION ${CMAKE_INSTALL_LIBDIR}/udev/rules.d)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/NewDeviceLib/library.json" new_device_index)
install(FILES NewDeviceLib/library.json NewDeviceLib/README.md DESTINATION ${CMAKE_INSTALL_DATADIR}/labtool48/NewDeviceLib)
foreach(empty_dir bundles applets bitstreams)
 install(DIRECTORY DESTINATION "${CMAKE_INSTALL_DATADIR}/labtool48/NewDeviceLib/${empty_dir}")
endforeach()
foreach(section records resources bundles)
 string(JSON count LENGTH "${new_device_index}" ${section})
 if(count GREATER 0)
  math(EXPR last "${count}-1")
  foreach(i RANGE ${last})
   string(JSON relative GET "${new_device_index}" ${section} ${i} path)
   string(JSON expected GET "${new_device_index}" ${section} ${i} sha256)
   if(relative MATCHES "(^/|\\\\|(^|/)\\.\\.?(/|$)|:)")
    message(FATAL_ERROR "Invalid NewDeviceLib path: ${relative}")
   endif()
   file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/NewDeviceLib/${relative}" actual)
   if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "NewDeviceLib hash mismatch: ${relative}")
   endif()
   get_filename_component(parent "${relative}" DIRECTORY)
   install(FILES "NewDeviceLib/${relative}" DESTINATION "${CMAKE_INSTALL_DATADIR}/labtool48/NewDeviceLib/${parent}")
  endforeach()
 endif()
endforeach()
include(CTest)
if(BUILD_TESTING)
 add_executable(labtool48-package-test packaging/test_release.c)
 target_link_libraries(labtool48-package-test PRIVATE LabTool48::core)
  add_test(NAME package-offline COMMAND labtool48-package-test)
  add_executable(labtool48-identity-test packaging/test_identity.c)
  target_link_libraries(labtool48-identity-test PRIVATE LabTool48::core)
  if(ORIGINAL_IDENTITY_APPLET)
    target_compile_definitions(labtool48-identity-test PRIVATE ORIGINAL_IDENTITY_APPLET=1)
  endif()
  add_test(NAME reader-identity-offline COMMAND labtool48-identity-test)
  # Local-only development tests live in the ignored custom/local tree.
  # They are wired in only when that private directory is present.
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/custom/local/packaging/test_parallel_byte.c")
    add_executable(labtool48-parallel-byte-test
      custom/local/packaging/test_parallel_byte.c)
    target_link_libraries(labtool48-parallel-byte-test PRIVATE LabTool48::core)
    add_test(NAME parallel-byte-offline COMMAND labtool48-parallel-byte-test)
  endif()
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/custom/local/packaging/test_m29w160eb1440_read.c")
    add_executable(labtool48-m29w160eb1440-test
      custom/local/packaging/test_m29w160eb1440_read.c)
    target_link_libraries(labtool48-m29w160eb1440-test PRIVATE LabTool48::core)
    add_test(NAME m29w160eb1440-read-reference
      COMMAND labtool48-m29w160eb1440-test)
    set_tests_properties(m29w160eb1440-read-reference
      PROPERTIES SKIP_RETURN_CODE 77)
  endif()
endif()
