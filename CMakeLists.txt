# SPDX-FileCopyrightText: 2026 Pascal Klose
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.20)

project(kurodlg VERSION 0.2 LANGUAGES CXX)

set(QT_MIN_VERSION 6.7.0)
# 6.8 is where KLocalizedContext was replaced by KLocalizedQmlContext.
set(KF_MIN_VERSION 6.8.0)

# What every Istarlabs KDE application starts with: https://github.com/Istarlabs/istar-common
# The third version number is the git height, counted as Scripts/rpm.py counts it; then ECM, the KDE settings
# and C++26.
include(external/istar-common/cmake/IstarProject.cmake)
istar_git_version()
istar_kde_defaults(${KF_MIN_VERSION})

# Istar::Kirigami: the Quick Controls style, the About data, the progress bar on the task. Istar::Quick: the shared
# QML parts.
set(ISTAR_COMMON_KIRIGAMI ON)
add_subdirectory(external/istar-common)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Widgets DBus Qml Quick QuickControls2 Test)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS
    CoreAddons
    Crash
    I18n
    JobWidgets
    Notifications
    IconThemes
    WindowSystem
    Kirigami
)

# The windows are QML. Kirigami and kirigami-addons are only loaded at run time, but a build that cannot
# find them would produce a program that fails on its first window, so they are checked here.
find_package(KF6KirigamiAddons REQUIRED)

# --file reads form profiles from TOML. Fedora: tomlplusplus-devel.
find_package(tomlplusplus 3 REQUIRED)

add_subdirectory(src)

# Compiles every po/<lang>/kurodlg.po to a .mo and installs it where KLocalizedString looks. The
# domain it is found under is the one main() passes to setApplicationDomain().
ki18n_install(po)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
