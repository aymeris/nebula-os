cmake_minimum_required(VERSION 3.22)
project(nebula-store VERSION 2.0 LANGUAGES CXX)

# Nébula Store et outils du système — C++20 / Qt 6 (Widgets, Svg, Network ; Core seul pour les outils root)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
# Exécutable à adresse aléatoire (PIE / ASLR)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
include(CheckPIESupported)
check_pie_supported(OUTPUT_VARIABLE NEBULA_PIE_MSG LANGUAGES CXX)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Widgets Svg Network)

# Moteur des modes de performance (Qt Core seul) : partagé par le store, nebula-perf et l'outil root
add_library(nebula-perfcore STATIC src/perfcore.cpp src/perfcore.h)
target_link_libraries(nebula-perfcore PUBLIC Qt6::Core)
target_include_directories(nebula-perfcore PUBLIC src)

add_executable(nebula-perf src/perfcli.cpp)
target_link_libraries(nebula-perf PRIVATE nebula-perfcore)
add_executable(nebula-perfmode-helper src/perfhelper.cpp)
target_link_libraries(nebula-perfmode-helper PRIVATE nebula-perfcore)
# Actions d'administration de la boîte à outils (root via pkexec) — Linux seulement
if(UNIX)
    add_executable(nebula-helper src/nebulahelper.cpp)
    target_link_libraries(nebula-helper PRIVATE Qt6::Core)
    # Outils du système (instantanés, rapport, autotune…) : un programme, une commande par lien
    add_executable(nebula-system src/nebulasystem.cpp src/deploy.cpp src/deploy.h src/screencolors.cpp src/screencolors.h)
    target_link_libraries(nebula-system PRIVATE Qt6::Core)
    # Commandes du terminal (img, qrc, titre…) : C++ seul, sans Qt (démarrage instantané)
    add_executable(nebula-cli src/nebulacli.cpp)
endif()
# Dictionnaires de traduction anglaise (développement et CI, non installé) : ./nebula-i18n --help
add_executable(nebula-i18n i18n/nebula-i18n.cpp)
target_link_libraries(nebula-i18n PRIVATE Qt6::Core)
target_include_directories(nebula-i18n PRIVATE src)
target_compile_definitions(nebula-i18n PRIVATE NEBULA_STORE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
# Tests sur un faux /sys (sans root) : ./perf-tests
add_executable(perf-tests tests/perf_tests.cpp)
target_link_libraries(perf-tests PRIVATE Qt6::Core)
target_compile_definitions(perf-tests PRIVATE NEBULA_DEV_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
add_dependencies(perf-tests nebula-perf nebula-perfmode-helper)
# Outils des tests de la CI : valeur d'une clé JSON (json-get) et profils ICC relus par lcms2 (icc-check),
# la bibliothèque que KWin utilise ; icc-check seulement si lcms2 est installé (liblcms2-dev).
# Images du système (fonds d'écran, démarrage, connexion…) : outil de développement, non installé
add_executable(nebula-artwork ../tools/nebula-artwork.cpp)
find_package(Threads REQUIRED)
target_link_libraries(nebula-artwork PRIVATE Qt6::Gui Qt6::Svg Threads::Threads)
target_compile_definitions(nebula-artwork PRIVATE NEBULA_DEV_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
# Curseurs (XCursor) et sons Nébula : générés en C++ à chaque compilation, dans build/generated
# (rien de binaire dans le dépôt) ; installés avec le thème (paquets Arch et Debian)
add_executable(nebula-theme-gen ../tools/nebula-theme-gen.cpp)
target_link_libraries(nebula-theme-gen PRIVATE Qt6::Gui)
if(UNIX)
    set(NEBULA_GENERATED ${CMAKE_BINARY_DIR}/generated)
    add_custom_command(OUTPUT ${NEBULA_GENERATED}/stamp
        COMMAND ${CMAKE_COMMAND} -E env QT_QPA_PLATFORM=offscreen $<TARGET_FILE:nebula-theme-gen> ${NEBULA_GENERATED}
        COMMAND ${CMAKE_COMMAND} -E touch ${NEBULA_GENERATED}/stamp
        DEPENDS nebula-theme-gen
        COMMENT "Curseurs et sons Nébula")
    add_custom_target(nebula-generated ALL DEPENDS ${NEBULA_GENERATED}/stamp)
endif()
add_executable(json-get tests/json_get.cpp)
target_link_libraries(json-get PRIVATE Qt6::Core)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(LCMS2 QUIET IMPORTED_TARGET lcms2)
endif()
if(TARGET PkgConfig::LCMS2)
    add_executable(icc-check tests/icc_check.cpp)
    target_link_libraries(icc-check PRIVATE PkgConfig::LCMS2)
endif()

add_executable(nebula-store WIN32
    src/main.cpp
    src/data.cpp src/data.h
    src/theme.cpp src/theme.h
    src/icons.cpp src/icons.h
    src/fx.cpp src/fx.h
    src/backend.cpp src/backend.h
    src/desktop.cpp src/desktop.h
    src/widgets.cpp src/widgets.h
    src/pages.cpp src/pages.h
    src/customize.cpp src/customize.h
    src/perf.cpp src/perf.h
    src/hud.cpp src/hud.h src/quicksettings.cpp src/quicksettings.h
    src/settingsindex.cpp src/settingsindex.h
    src/library.cpp src/library.h
    src/daylight.cpp src/daylight.h
    src/screencolors.cpp src/screencolors.h
    src/migration.cpp src/migration.h
    src/deploy.cpp src/deploy.h
    src/deploydialog.cpp src/deploydialog.h
    src/i18n.cpp src/i18n.h
    src/welcome.cpp src/welcome.h
    src/mainwindow.cpp src/mainwindow.h
    resources.qrc
)

target_link_libraries(nebula-store PRIVATE nebula-perfcore Qt6::Widgets Qt6::Svg Qt6::Network)
# Pas de conversions implicites coûteuses, pas de messages de debug en Release
target_compile_definitions(nebula-store PRIVATE $<$<CONFIG:Release>:QT_NO_DEBUG_OUTPUT>)
# Développement : retrouve les fonds d'écran de l'arborescence live-build
target_compile_definitions(nebula-store PRIVATE NEBULA_DEV_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")

# Widgets Nébula pour Plasma : plugin QML en C++ (org.nebula.widgets) + tests sur un faux /sys.
# Les widgets eux-mêmes (QML d'affichage) sont dans usr/share/plasma/plasmoids/org.nebula.*.
find_package(Qt6 6.4 QUIET COMPONENTS Qml)
if(TARGET Qt6::Qml)
    if(QT_KNOWN_POLICY_QTP0001)
        qt_policy(SET QTP0001 NEW)
    endif()
    qt_add_qml_module(nebulawidgets
        URI org.nebula.widgets
        VERSION 1.0
        PLUGIN_TARGET nebulawidgets
        OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/org/nebula/widgets
        SOURCES widgets/nebulasensors.cpp widgets/nebulasensors.h)
    target_include_directories(nebulawidgets PRIVATE widgets)
    add_executable(widget-tests tests/widget_tests.cpp widgets/nebulasensors.cpp widgets/nebulasensors.h)
    target_include_directories(widget-tests PRIVATE widgets)
    target_link_libraries(widget-tests PRIVATE Qt6::Core Qt6::Qml)
    if(MSVC)
        target_compile_options(widget-tests PRIVATE /utf-8)
        target_compile_options(nebulawidgets PRIVATE /utf-8)
    else()
        target_compile_options(nebulawidgets PRIVATE -Wall -Wextra)
        target_compile_options(widget-tests PRIVATE -Wall -Wextra)
    endif()
endif()

# ── Optimisations ───────────────────────────────────────────────────
# LTO : optimisation de tout le programme à l'édition de liens
include(CheckIPOSupported)
check_ipo_supported(RESULT NEBULA_IPO OUTPUT NEBULA_IPO_MSG LANGUAGES CXX)
set(NEBULA_TARGETS nebula-store nebula-perfcore nebula-perf nebula-perfmode-helper perf-tests nebula-i18n json-get nebula-artwork nebula-theme-gen)
if(TARGET icc-check)
    list(APPEND NEBULA_TARGETS icc-check)
endif()
if(UNIX)
    list(APPEND NEBULA_TARGETS nebula-helper nebula-system nebula-cli)
endif()
foreach(t ${NEBULA_TARGETS})
if(NEBULA_IPO)
    set_property(TARGET ${t} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
endif()

if(MSVC)
    target_compile_options(${t} PRIVATE /utf-8 /W3 /permissive- /guard:cf /GS $<$<CONFIG:Release>:/O2 /Gy /Gw>)
    target_link_options(${t} PRIVATE /guard:cf /DYNAMICBASE /HIGHENTROPYVA $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)
else()
    target_compile_options(${t} PRIVATE -Wall -Wextra -Wformat -Wformat-security
        # Durcissement (coût négligeable) : pile protégée, sauts contrôlés, vérification des tampons
        -fstack-protector-strong -fstack-clash-protection -fcf-protection
        $<$<CONFIG:Release>:-O2 -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3 -ffunction-sections -fdata-sections -fno-plt
                            -fvisibility=hidden -fvisibility-inlines-hidden>)
    # code mort supprimé, bibliothèques inutiles non liées, durcissement (RELRO)
    target_link_options(${t} PRIVATE
        $<$<CONFIG:Release>:-Wl,--gc-sections -Wl,-O1 -Wl,--as-needed>)
    if(NOT WIN32)  # RELRO : propre aux binaires ELF (Linux)
        target_link_options(${t} PRIVATE $<$<CONFIG:Release>:-Wl,-z,relro,-z,now>)
    endif()
endif()
endforeach()

include(GNUInstallDirs)
install(TARGETS nebula-store nebula-perf RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS nebula-perfmode-helper RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
if(UNIX)
    install(TARGETS nebula-helper RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
    install(TARGETS nebula-system RUNTIME DESTINATION lib/nebula)
    foreach(cmd snapshots system-setup report autotune autotune-session firstboot flatpak-firstboot install-osint)
        install(CODE "file(CREATE_LINK nebula-system \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/lib/nebula/${cmd}\" SYMBOLIC)")
    endforeach()
    install(TARGETS nebula-cli RUNTIME DESTINATION lib/nebula)
    foreach(cmd img gif vid qrc fond palette titre terminal-aide osint nebula-live-setup)
        install(CODE "file(CREATE_LINK ../lib/nebula/nebula-cli \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/bin/${cmd}\" SYMBOLIC)")
    endforeach()
endif()

# ── Fichiers du système et du thème (paquet Arch / CachyOS : « DESTDIR=… cmake --install ») ──
# Le paquet Debian les copie avec packaging/build-debs.sh ; sur Arch, CMake installe tout, réparti en
# composants : « Unspecified » (programmes), « system » (données, services, polkit…) et « theme ».
option(NEBULA_SYSTEM_FILES "Installer aussi les données, services et règles du système (paquet Arch)" OFF)
set(NEBULA_PACKAGE_VERSION "${PROJECT_VERSION}" CACHE STRING "Version écrite dans /usr/share/nebula/package-version")
if(UNIX AND NEBULA_SYSTEM_FILES)
    set(INC ${CMAKE_CURRENT_SOURCE_DIR}/../livebuild/config/includes.chroot_after_packages)
    set(ARCHF ${CMAKE_CURRENT_SOURCE_DIR}/../packaging/arch/files)
    set(SYS COMPONENT system)
    # données lues par le store et les outils
    install(FILES i18n/cli-en.json DESTINATION share/nebula/i18n ${SYS})
    install(FILES ${INC}/usr/share/nebula/perf-modes.json ${INC}/usr/share/nebula/logo.png
                  ${INC}/usr/share/nebula/fastfetch-logo.txt ${INC}/usr/share/nebula/kdeglobals.base
            DESTINATION share/nebula ${SYS})
    install(DIRECTORY ${INC}/usr/share/nebula/aide DESTINATION share/nebula ${SYS})
    install(CODE "file(WRITE \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/share/nebula/package-version\" \"version=${NEBULA_PACKAGE_VERSION}\n\")" ${SYS})
    # widgets Nébula pour Plasma : plugin QML en C++ et widgets QML
    if(TARGET nebulawidgets)
        install(TARGETS nebulawidgets LIBRARY DESTINATION lib/qt6/qml/org/nebula/widgets ${SYS})
        install(DIRECTORY ${CMAKE_BINARY_DIR}/qml/org/nebula/widgets/ DESTINATION lib/qt6/qml/org/nebula/widgets ${SYS}
                FILES_MATCHING PATTERN "qmldir" PATTERN "*.qmltypes")
    endif()
    install(DIRECTORY ${INC}/usr/share/plasma/plasmoids/org.nebula.monitor ${INC}/usr/share/plasma/plasmoids/org.nebula.perfmode
            DESTINATION share/plasma/plasmoids ${SYS})
    # droits (polkit), lanceurs, démarrage de session
    install(FILES ${INC}/usr/share/polkit-1/actions/org.nebula.tools.policy ${INC}/usr/share/polkit-1/actions/org.nebula.perfmode.policy
            DESTINATION share/polkit-1/actions ${SYS})
    install(FILES ${INC}/usr/share/applications/nebula-store.desktop ${INC}/usr/share/applications/nebula-customize.desktop
                  ${INC}/usr/share/applications/nebula-aide.desktop ${INC}/usr/share/applications/nebula-osint.desktop
                  ${ARCHF}/nebula-store-open.desktop
            DESTINATION share/applications ${SYS})
    install(FILES ${ARCHF}/nebula-alpm-package.xml DESTINATION share/mime/packages ${SYS})
    install(FILES ${INC}/etc/xdg/autostart/nebula-quicksettings.desktop ${INC}/etc/xdg/autostart/nebula-perf.desktop
                  ${INC}/etc/xdg/autostart/nebula-autotune-session.desktop
            DESTINATION /etc/xdg/autostart ${SYS})
    # services systemd : installés, jamais activés d'office (interrupteurs du store)
    install(FILES ${INC}/usr/lib/systemd/system/nebula-battery-limit.service ${INC}/usr/lib/systemd/system/nebula-clean.service
                  ${INC}/usr/lib/systemd/system/nebula-clean.timer ${INC}/etc/systemd/system/nebula-autotune.service
                  ${INC}/etc/systemd/system/nebula-perfmode.service
                  ${ARCHF}/nebula-updates-download.service ${ARCHF}/nebula-updates-download.timer
            DESTINATION lib/systemd/system ${SYS})
    install(FILES ${INC}/etc/systemd/user/nebula-flatpak-update.service ${INC}/etc/systemd/user/nebula-flatpak-update.timer
            DESTINATION lib/systemd/user ${SYS})

    # thème : fonds d'écran, couleurs, thème global Plasma, icônes, curseurs, sons, connexion et démarrage
    foreach(d wallpapers color-schemes plasma/look-and-feel icons/hicolor icons/Nebula sounds/nebula
              plymouth/themes/nebula sddm/themes/nebula)
        if(EXISTS ${INC}/usr/share/${d})
            get_filename_component(parent share/${d} DIRECTORY)
            install(DIRECTORY ${INC}/usr/share/${d} DESTINATION ${parent} COMPONENT theme)
        endif()
    endforeach()
    # curseurs et sons générés à la compilation (liens des noms de curseurs conservés)
    install(DIRECTORY ${NEBULA_GENERATED}/icons/ DESTINATION share/icons COMPONENT theme)
    install(DIRECTORY ${NEBULA_GENERATED}/sounds/ DESTINATION share/sounds COMPONENT theme)
endif()
