cmake_minimum_required(VERSION 3.22)
project(nebula-store VERSION 2.0 LANGUAGES CXX)

# Nébula Store — C++17 / Qt 6 (Widgets, Svg, Network)
set(CMAKE_CXX_STANDARD 17)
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

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Svg Network)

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
    src/mainwindow.cpp src/mainwindow.h
    resources.qrc
)

target_link_libraries(nebula-store PRIVATE Qt6::Widgets Qt6::Svg Qt6::Network)
# Pas de conversions implicites coûteuses, pas de messages de debug en Release
target_compile_definitions(nebula-store PRIVATE $<$<CONFIG:Release>:QT_NO_DEBUG_OUTPUT>)
# Développement : retrouve les fonds d'écran de l'arborescence live-build
target_compile_definitions(nebula-store PRIVATE NEBULA_DEV_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")

# ── Optimisations ───────────────────────────────────────────────────
# LTO : optimisation de tout le programme à l'édition de liens
include(CheckIPOSupported)
check_ipo_supported(RESULT NEBULA_IPO OUTPUT NEBULA_IPO_MSG LANGUAGES CXX)
if(NEBULA_IPO)
    set_property(TARGET nebula-store PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
endif()

if(MSVC)
    target_compile_options(nebula-store PRIVATE /utf-8 /W3 /permissive- /guard:cf /GS $<$<CONFIG:Release>:/O2 /Gy /Gw>)
    target_link_options(nebula-store PRIVATE /guard:cf /DYNAMICBASE /HIGHENTROPYVA $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)
else()
    target_compile_options(nebula-store PRIVATE -Wall -Wextra -Wformat -Wformat-security
        # Durcissement (coût négligeable) : pile protégée, sauts contrôlés, vérification des tampons
        -fstack-protector-strong -fstack-clash-protection -fcf-protection
        $<$<CONFIG:Release>:-O2 -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3 -ffunction-sections -fdata-sections -fno-plt
                            -fvisibility=hidden -fvisibility-inlines-hidden>)
    # code mort supprimé, bibliothèques inutiles non liées, durcissement (RELRO)
    target_link_options(nebula-store PRIVATE
        $<$<CONFIG:Release>:-Wl,--gc-sections -Wl,-O1 -Wl,--as-needed>)
    if(NOT WIN32)  # RELRO : propre aux binaires ELF (Linux)
        target_link_options(nebula-store PRIVATE $<$<CONFIG:Release>:-Wl,-z,relro,-z,now>)
    endif()
endif()

include(GNUInstallDirs)
install(TARGETS nebula-store RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
