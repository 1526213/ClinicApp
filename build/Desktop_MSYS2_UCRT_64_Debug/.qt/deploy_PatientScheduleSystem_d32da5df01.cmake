include("C:/PatientScheduleSystem/build/Desktop_MSYS2_UCRT_64_Debug/.qt/QtDeploySupport.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/PatientScheduleSystem-plugins.cmake" OPTIONAL)
set(__QT_DEPLOY_I18N_CATALOGS "qtbase")

qt6_deploy_runtime_dependencies(
    EXECUTABLE "C:/PatientScheduleSystem/build/Desktop_MSYS2_UCRT_64_Debug/PatientScheduleSystem.exe"
    GENERATE_QT_CONF
)
