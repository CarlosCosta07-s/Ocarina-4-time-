cmake_minimum_required(VERSION 3.16)
project(ocarina_4_time_core VERSION 0.12.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(ocarina_4_time_core
    src/SplitScreen.cpp
    src/PartyInteraction.cpp
    src/LocalSession.cpp
    src/OnlineSession.cpp
    src/CameraRig.cpp
    src/InputBridge.cpp
    src/PlayerContext.cpp
    src/PartyRuntime.cpp
    src/PlayerMovement.cpp
    src/ShipwrightMovementAdapter.cpp
    src/CharacterCustomization.cpp
    src/CharacterCustomizationPersistence.cpp
)
target_include_directories(ocarina_4_time_core PUBLIC include)

if(MSVC)
    target_compile_options(ocarina_4_time_core PRIVATE /W4 /WX /permissive-)
else()
    target_compile_options(ocarina_4_time_core PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

option(PARTY_BUILD_TESTS "Build standalone core tests" ON)
if(PARTY_BUILD_TESTS)
    enable_testing()

    add_executable(party_core_tests tests/party_core_tests.cpp)
    target_link_libraries(party_core_tests PRIVATE ocarina_4_time_core)

    add_executable(input_bridge_tests tests/input_bridge_tests.cpp)
    target_link_libraries(input_bridge_tests PRIVATE ocarina_4_time_core)

    add_executable(player_context_tests tests/player_context_tests.cpp)
    target_link_libraries(player_context_tests PRIVATE ocarina_4_time_core)

    add_executable(shipwright_input_adapter_tests tests/shipwright_input_adapter_tests.cpp)
    target_link_libraries(shipwright_input_adapter_tests PRIVATE ocarina_4_time_core)

    add_executable(party_runtime_tests tests/party_runtime_tests.cpp)
    target_link_libraries(party_runtime_tests PRIVATE ocarina_4_time_core)

    add_executable(player_movement_tests tests/player_movement_tests.cpp)
    target_link_libraries(player_movement_tests PRIVATE ocarina_4_time_core)

    add_executable(shipwright_movement_adapter_tests tests/shipwright_movement_adapter_tests.cpp)
    target_link_libraries(shipwright_movement_adapter_tests PRIVATE ocarina_4_time_core)

    add_executable(online_session_tests tests/online_session_tests.cpp)
    target_link_libraries(online_session_tests PRIVATE ocarina_4_time_core)

    add_executable(character_customization_tests tests/character_customization_tests.cpp)
    target_link_libraries(character_customization_tests PRIVATE ocarina_4_time_core)

    add_executable(character_mesh_bounds_tests tests/character_mesh_bounds_tests.cpp)
    target_link_libraries(character_mesh_bounds_tests PRIVATE ocarina_4_time_core)
    add_executable(character_customization_persistence_tests tests/character_customization_persistence_tests.cpp)
    target_link_libraries(character_customization_persistence_tests PRIVATE ocarina_4_time_core)

    if(MSVC)
        target_compile_options(party_core_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(input_bridge_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(player_context_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(shipwright_input_adapter_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(party_runtime_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(player_movement_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(shipwright_movement_adapter_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(online_session_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(character_customization_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(character_mesh_bounds_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
        target_compile_options(character_customization_persistence_tests PRIVATE /W4 /WX /permissive- /UNDEBUG)
    else()
        target_compile_options(party_core_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(input_bridge_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(player_context_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(shipwright_input_adapter_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(party_runtime_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(player_movement_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(shipwright_movement_adapter_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(online_session_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(character_customization_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(character_mesh_bounds_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
        target_compile_options(character_customization_persistence_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
    endif()

    add_test(NAME party_core_tests COMMAND party_core_tests)
    add_test(NAME input_bridge_tests COMMAND input_bridge_tests)
    add_test(NAME player_context_tests COMMAND player_context_tests)
    add_test(NAME shipwright_input_adapter_tests COMMAND shipwright_input_adapter_tests)
    add_test(NAME party_runtime_tests COMMAND party_runtime_tests)
    add_test(NAME player_movement_tests COMMAND player_movement_tests)
    add_test(NAME shipwright_movement_adapter_tests COMMAND shipwright_movement_adapter_tests)
    add_test(NAME online_session_tests COMMAND online_session_tests)
    add_test(NAME character_customization_tests COMMAND character_customization_tests)
    add_test(NAME character_mesh_bounds_tests COMMAND character_mesh_bounds_tests)
    add_test(NAME character_customization_persistence_tests COMMAND character_customization_persistence_tests)
endif()
