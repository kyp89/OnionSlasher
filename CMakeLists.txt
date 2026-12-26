cmake_minimum_required(VERSION 3.26)
project(OnionSlasher LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Domyślnie Debug (wersję do wydania buduje się z -DCMAKE_BUILD_TYPE=Release)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

include(FetchContent)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 6.2
)

# Wersja przeglądarkowa (emcmake cmake ...): raylib budowany na platformę Web (WebGL)
if(EMSCRIPTEN)
    set(PLATFORM Web CACHE STRING "Platforma raylib" FORCE)
endif()

FetchContent_MakeAvailable(raylib)


# --- Gra ---
add_executable(OnionSlasher
    src/main.cpp
    src/AnimPose.cpp
    src/Audio.cpp
    src/Boss.cpp
    src/Bottles.cpp
    src/ButtonIcons.cpp
    src/CharacterMenu.cpp
    src/CombatLog.cpp
    src/Display.cpp
    src/Dummy.cpp
    src/EnemyPool.cpp
    src/GameInput.cpp
    src/GameMap.cpp
    src/GameSounds.cpp
    src/Lang.cpp
    src/LanguageMenu.cpp
    src/MapMenu.cpp
    src/Lightning.cpp
    src/Medkits.cpp
    src/MenuUi.cpp
    src/Music.cpp
    src/Platform.cpp
    src/Player.cpp
    src/Portal.cpp
    src/SeeThrough.cpp
    src/Settings.cpp
    src/SettingsMenu.cpp
    src/Shooting.cpp
    src/SkillMenu.cpp
    src/Support.cpp
    src/Skills.cpp
    src/SpringBones.cpp
    src/ThirdPersonCamera.cpp
    src/ToonShader.cpp
    src/Ui.cpp
    src/WeaponWheel.cpp
    src/Weapons.cpp
    src/World.cpp
)

target_include_directories(OnionSlasher PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(${PROJECT_NAME} PRIVATE raylib)

# Kopiuj assets obok .exe (żeby gra działała też po uruchomieniu prosto z katalogu buildu)
if(NOT EMSCRIPTEN)
    # Osobny cel, a nie POST_BUILD: kopiuje przy każdym buildzie, także gdy zmieniły się tylko assets
    add_custom_target(copy_assets ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
                ${CMAKE_SOURCE_DIR}/assets
                $<TARGET_FILE_DIR:OnionSlasher>/assets
        VERBATIM
    )
    add_dependencies(OnionSlasher copy_assets)
endif()

# Windows (MinGW):
#  - Debug: okno konsoli z logami,
#  - Release: samo okno gry i statyczne linkowanie - exe działa bez DLL-i MinGW (libstdc++ itp.)
if(MINGW)
    target_link_options(OnionSlasher PRIVATE
        $<IF:$<CONFIG:Release>,-mwindows,-mconsole>
        $<$<CONFIG:Release>:-static>
    )
endif()

# Przeglądarka (Emscripten): OnionSlasher.html + .js + .wasm + .data (spakowane assets)
#  - ASYNCIFY: pętle while z main.cpp i ekranów menu czekają na klatkę przeglądarki (platform::NextFrame)
#  - assets trafiają do wirtualnego systemu plików pod /assets
if(EMSCRIPTEN)
    set(CMAKE_EXECUTABLE_SUFFIX ".html")
    target_link_options(OnionSlasher PRIVATE
        -sUSE_GLFW=3
        -sGL_ENABLE_GET_PROC_ADDRESS
        -sASYNCIFY
        -sALLOW_MEMORY_GROWTH=1
        -sSTACK_SIZE=1048576
        -sEXPORTED_RUNTIME_METHODS=HEAPF32 # Platform.cpp (mysz z przeglądarki) zapisuje do HEAPF32
        --preload-file ${CMAKE_SOURCE_DIR}/assets@/assets
        --shell-file ${CMAKE_SOURCE_DIR}/web/shell.html
    )
    set_property(TARGET OnionSlasher APPEND PROPERTY LINK_DEPENDS ${CMAKE_SOURCE_DIR}/web/shell.html)
endif()

# --- Paczka do dystrybucji (np. itch.io): cmake --build <katalog> --target dist ---
# Windows:      dist/OnionSlasher-windows/ (exe + assets + README) i dist/OnionSlasher-windows.zip
# Przeglądarka: dist/OnionSlasher-web/ (index.html + js/wasm/data) i dist/OnionSlasher-web.zip
#               - pliki w głównym katalogu ZIP-a, tak jak oczekuje itch.io
set(DIST_DIR ${CMAKE_SOURCE_DIR}/dist)
if(EMSCRIPTEN)
    set(DIST_NAME OnionSlasher-web)
    set(WEB_FILES OnionSlasher.js OnionSlasher.wasm OnionSlasher.data)
    add_custom_target(dist
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${DIST_DIR}/${DIST_NAME} ${DIST_DIR}/${DIST_NAME}.zip
        COMMAND ${CMAKE_COMMAND} -E make_directory ${DIST_DIR}/${DIST_NAME}
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:OnionSlasher> ${DIST_DIR}/${DIST_NAME}/index.html
        COMMAND ${CMAKE_COMMAND} -E copy ${WEB_FILES} ${DIST_DIR}/${DIST_NAME}/
        COMMAND ${CMAKE_COMMAND} -E chdir ${DIST_DIR}/${DIST_NAME}
                ${CMAKE_COMMAND} -E tar cf ../${DIST_NAME}.zip --format=zip index.html ${WEB_FILES}
        WORKING_DIRECTORY $<TARGET_FILE_DIR:OnionSlasher>
        DEPENDS OnionSlasher
        COMMENT "Pakowanie ${DIST_NAME}.zip do ${DIST_DIR}"
        VERBATIM
    )
else()
    set(DIST_NAME OnionSlasher-windows)
    add_custom_target(dist
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${DIST_DIR}/${DIST_NAME} ${DIST_DIR}/${DIST_NAME}.zip
        COMMAND ${CMAKE_COMMAND} -E make_directory ${DIST_DIR}/${DIST_NAME}
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:OnionSlasher> ${DIST_DIR}/${DIST_NAME}/
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets ${DIST_DIR}/${DIST_NAME}/assets
        COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/README.md ${CMAKE_SOURCE_DIR}/README.pl.md
                ${DIST_DIR}/${DIST_NAME}/
        COMMAND ${CMAKE_COMMAND} -E chdir ${DIST_DIR} ${CMAKE_COMMAND} -E tar cf ${DIST_NAME}.zip --format=zip ${DIST_NAME}
        DEPENDS OnionSlasher
        COMMENT "Pakowanie ${DIST_NAME}.zip do ${DIST_DIR}"
        VERBATIM
    )
endif()
