# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Debug")
  file(REMOVE_RECURSE
  [[CMakeFiles\clinic_client_autogen.dir\AutogenUsed.txt]]
  [[CMakeFiles\clinic_client_autogen.dir\ParseCache.txt]]
  [[CMakeFiles\clinic_core_autogen.dir\AutogenUsed.txt]]
  [[CMakeFiles\clinic_core_autogen.dir\ParseCache.txt]]
  [[CMakeFiles\clinic_server_autogen.dir\AutogenUsed.txt]]
  [[CMakeFiles\clinic_server_autogen.dir\ParseCache.txt]]
  [[CMakeFiles\clinic_tests_autogen.dir\AutogenUsed.txt]]
  [[CMakeFiles\clinic_tests_autogen.dir\ParseCache.txt]]
  "clinic_client_autogen"
  "clinic_core_autogen"
  "clinic_server_autogen"
  "clinic_tests_autogen"
  )
endif()
