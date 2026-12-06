cmake_minimum_required(VERSION 3.20)

project(InfinityStudio VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
include(GNUInstallDirs)

qt_standard_project_setup()

qt_add_executable(InfinityStudio
    src/main.cpp
    src/MainWindow.cpp
    src/MainWindow.h
    src/DashboardPage.cpp
    src/DashboardPage.h
    src/NewProjectDialog.cpp
    src/NewProjectDialog.h
    src/ProjectPage.cpp
    src/ProjectPage.h
    src/ProfileEditorDialog.cpp
    src/ProfileEditorDialog.h
)
set_target_properties(InfinityStudio PROPERTIES OUTPUT_NAME infinity-studio)

target_link_libraries(InfinityStudio
    PRIVATE Qt6::Widgets
)

install(TARGETS InfinityStudio
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES resources/org.evans.InfinityStudio.desktop
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications
)
install(FILES assets/org.evans.InfinityStudio.svg
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps
)
install(FILES resources/org.evans.InfinityStudio.metainfo.xml
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/metainfo
)
