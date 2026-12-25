# SPDX-FileCopyrightText: 2026 Pascal Klose
# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_dbus_adaptor(kurodlg_adaptor_SRCS
    progress/net.kurokyuu.kurodlg.ProgressDialog.xml
    progress/progresscontroller.h
    Kurodlg::Progress::ProgressController
)

add_executable(kurodlg
    main.cpp

    # What the command line asks for: the console, opening a window, one file per mode.
    app/aboutmode.cpp
    app/console.cpp
    app/console.h
    app/formmode.cpp
    app/modes.h
    app/options.h
    app/passivepopupmode.cpp
    app/progressmode.cpp
    app/textviewmode.cpp
    app/window.cpp
    app/window.h

    # --form and --file: the fields, their presets, the TOML profiles, and the form window's controller.
    form/fieldspec.cpp
    form/fieldspec.h
    form/formconfig.cpp
    form/formconfig.h
    form/formcontroller.cpp
    form/formcontroller.h
    form/formkeys.h
    form/presetspec.cpp
    form/presetspec.h

    # --configure: the editor of a profile file.
    configure/configcontroller.cpp
    configure/configcontroller.h

    # --progress and --textbox: the window and the Plasma job, driven over D-Bus.
    progress/progresscontroller.cpp
    progress/progresscontroller.h
    progress/progressjob.cpp
    progress/progressjob.h

    ${kurodlg_adaptor_SRCS}
)

# The includes name the folder: "form/fieldspec.h". qmltyperegistrar includes a registered class's header by its bare
# file name, so the folders of the three controllers are include directories too, as in istar-wheelstar.
target_include_directories(kurodlg PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} configure form progress)

# The windows. The module name is what main() loads them by. QTP0001 puts the module under :/qt/qml, the
# import path every Qt Quick application searches by default.
qt_policy(SET QTP0001 NEW)
qt_add_qml_module(kurodlg
    URI net.kurokyuu.kurodlg
    VERSION 1.0
    QML_FILES
        qml/AboutWindow.qml
        qml/ConfigureWindow.qml
        qml/FormWindow.qml
        qml/ProgressWindow.qml
)

# Bytecode only: the C++ that qmlcachegen generates otherwise uses Qt's private API, which ties the package
# to one Qt minor version and blocks the system's next Qt update.
set_target_properties(kurodlg PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")

# The distribution's libtomlplusplus is built with exceptions and has only the throwing parse().
kde_source_files_enable_exceptions(form/formconfig.cpp)

target_compile_definitions(kurodlg PRIVATE KURODLG_VERSION="${PROJECT_VERSION}")

target_link_libraries(kurodlg PRIVATE
    Qt6::Widgets
    Qt6::DBus
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    KF6::CoreAddons
    KF6::Crash
    KF6::I18n
    KF6::I18nQml
    KF6::JobWidgets
    KF6::Notifications
    KF6::IconThemes
    KF6::WindowSystem
    tomlplusplus::tomlplusplus
    Istar::Kirigami
    Istar::Quick
)

install(TARGETS kurodlg ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES progress/net.kurokyuu.kurodlg.ProgressDialog.xml
        DESTINATION ${KDE_INSTALL_DBUSINTERFACEDIR})

# NoDisplay, so it is not an entry in the application menu: this exists because the panel matches a
# window to a task through its desktop entry, and only a matched task can carry a progress bar.
# The full path in Exec: a Plasma session does not have ~/.local/bin in its PATH, and GLib drops a desktop
# entry whose program it cannot find - the portal then reports "App info not found for 'kurodlg'".
configure_file(kurodlg.desktop.in kurodlg.desktop @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/kurodlg.desktop DESTINATION ${KDE_INSTALL_APPDIR})
