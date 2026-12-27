cmake_minimum_required(VERSION 3.20)
project(BeepFP LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

# MinHook sources
set(MINHOOK_DIR "${CMAKE_SOURCE_DIR}/third_party/minhook")
set(MINHOOK_SOURCES
    "${MINHOOK_DIR}/src/buffer.c"
    "${MINHOOK_DIR}/src/hook.c"
    "${MINHOOK_DIR}/src/trampoline.c"
    "${MINHOOK_DIR}/src/hde/hde64.c"
)

# Dear ImGui sources (Win32 + D3D11 backends)
set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/third_party/imgui")
set(IMGUI_SOURCES
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_win32.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_dx11.cpp"
)

# BeepFP plugin sources
set(BEEPF_SOURCES
    src/dllmain.cpp
    src/core/log.cpp
    src/core/config.cpp
    src/core/sigscan.cpp
    src/engine/ogre_bridge.cpp
    src/engine/mygui_bridge.cpp
    src/engine/kenshi_api.cpp
    src/input/input_manager.cpp
    src/camera/fp_camera.cpp
    src/camera/fp_viewmodel.cpp
    src/viewmodel/fp_animator.cpp
    src/viewmodel/melee_choreography.cpp
    src/movement/wasd_move.cpp
    src/combat/limb_hitboxes.cpp
    src/combat/blade_sweep.cpp
    src/combat/manual_combat.cpp
    src/rpg/fp_interact.cpp
    src/rpg/fp_inventory.cpp
    src/rpg/fp_notifications.cpp
    src/rpg/fp_hud.cpp
    src/rpg/weapon_mods.cpp
    src/rpg/dev_range.cpp
    src/rpg/quest_engine.cpp
    src/rpg/quest_content.cpp
    src/rpg/quests_saga_1.cpp
    src/rpg/quests_saga_2.cpp
    src/rpg/quests_saga_3.cpp
    src/rpg/quests_saga_4.cpp
    src/rpg/quests_saga_5.cpp
    src/rpg/quests_saga_6.cpp
    src/rpg/quests_saga_7.cpp
    src/rpg/quests_saga_8.cpp
    src/rpg/quests_saga_9.cpp
    src/rpg/quests_saga_10.cpp
    src/rpg/quest_ui.cpp
    src/overlay/d3d11_overlay.cpp
)

add_library(BeepFP_x64 SHARED
    ${MINHOOK_SOURCES}
    ${IMGUI_SOURCES}
    ${BEEPF_SOURCES}
    src/BeepFP.def
)

set_target_properties(BeepFP_x64 PROPERTIES
    PREFIX ""
    OUTPUT_NAME "BeepFP_x64"
    SUFFIX ".dll"
)

target_include_directories(BeepFP_x64 PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${MINHOOK_DIR}/include"
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends"
)

target_compile_definitions(BeepFP_x64 PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    DIRECTINPUT_VERSION=0x0800
    IMGUI_DISABLE_OBSOLETE_FUNCTIONS
)

target_compile_options(BeepFP_x64 PRIVATE
    -O2
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)

target_link_options(BeepFP_x64 PRIVATE
    -static-libgcc
    -static-libstdc++
    -Wl,--kill-at
)

target_link_libraries(BeepFP_x64 PRIVATE
    kernel32
    user32
    gdi32
    d3d11
    dxgi
    d3dcompiler
    dinput8
    dxguid
    winmm
    dwmapi
)
