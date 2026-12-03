cmake_minimum_required(VERSION 3.19)
project(ClinicApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network Test Sql)

add_library(clinic_core STATIC
    src/core/Patient.h
    src/core/Patient.cpp
    src/core/Doctor.h
    src/core/Doctor.cpp
    src/core/TimeSlot.h
    src/core/TimeSlot.cpp
    src/core/Appointment.h
    src/core/Appointment.cpp
    src/core/DataRepository.h
    src/core/DataRepository.cpp
)
target_include_directories(clinic_core PUBLIC src)
target_link_libraries(clinic_core PUBLIC Qt6::Core Qt6::Sql)


if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    target_compile_options(clinic_core PRIVATE --coverage -O0)
    target_link_options(clinic_core PRIVATE --coverage)
endif()

add_executable(clinic_server
    src/server/main_server.cpp
    src/server/TcpServerWorker.h
    src/server/TcpServerWorker.cpp
    src/server/ApiClient.h
    src/server/ApiClient.cpp
)
target_link_libraries(clinic_server PRIVATE clinic_core Qt6::Core Qt6::Network Qt6::Sql)

add_executable(clinic_client
    src/client/main_client.cpp
    src/client/MainWindow.h
    src/client/MainWindow.cpp
    src/client/NetworkClient.h
    src/client/NetworkClient.cpp
)
target_link_libraries(clinic_client PRIVATE clinic_core Qt6::Widgets Qt6::Network)


enable_testing()
add_executable(clinic_tests
    tests/test_timeslot.cpp
    tests/test_appointment.cpp
    tests/test_datarepository.cpp
)
target_link_libraries(clinic_tests PRIVATE clinic_core Qt6::Test)


if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    target_compile_options(clinic_core PRIVATE --coverage -O0)

    target_link_options(clinic_core PUBLIC --coverage)
endif()

add_test(NAME clinic_tests COMMAND clinic_tests)