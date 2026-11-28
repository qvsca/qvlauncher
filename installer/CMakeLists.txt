# QVLauncher Setup: the installer's (and uninstaller's) interface. scripts/build-installer.ps1 packs it together with
# the installed application into QVLauncher-Setup.exe.
configure_file(qvsetup.rc.in qvsetup.rc @ONLY)
configure_file(${CMAKE_SOURCE_DIR}/program_info/qvsetup.ico qvsetup.ico COPYONLY)
qt_add_resources(QVSETUP_RESOURCES qvsetup.qrc)

add_executable(qvsetup WIN32 qvsetup.cpp ${QVSETUP_RESOURCES} ${CMAKE_CURRENT_BINARY_DIR}/qvsetup.rc)
target_link_libraries(qvsetup Qt${QT_VERSION_MAJOR}::Widgets dwmapi)
target_compile_definitions(qvsetup PRIVATE
    QV_NAME="${Launcher_DisplayName}"
    QV_COMMON="${Launcher_Name}"  # program_info exports the common name as Launcher_Name
    QV_BINARY="${Launcher_APP_BINARY_NAME}"
    QV_VERSION="${Launcher_VERSION_NAME}")
