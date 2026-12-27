# Integrates Ocarina 4 Time into the Shipwright executable target.
#
# In the Shipwright root CMakeLists.txt, add this directory immediately after:
#   add_subdirectory(soh)
#
# Example:
#   add_subdirectory(path/to/Ocarina-4-time/integration/shipwright)

if(NOT TARGET soh)
    message(FATAL_ERROR
        "Ocarina 4 Time integration requires the Shipwright 'soh' target. "
        "Add this directory after add_subdirectory(soh) in the Shipwright root CMakeLists.txt.")
endif()

get_filename_component(OCARINA_4_TIME_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

target_include_directories(soh PRIVATE
    "${OCARINA_4_TIME_ROOT}/include"
)

target_sources(soh PRIVATE
    # Standalone multiplayer/session core
    "${OCARINA_4_TIME_ROOT}/src/SplitScreen.cpp"
    "${OCARINA_4_TIME_ROOT}/src/PartyInteraction.cpp"
    "${OCARINA_4_TIME_ROOT}/src/LocalSession.cpp"
    "${OCARINA_4_TIME_ROOT}/src/OnlineSession.cpp"
    "${OCARINA_4_TIME_ROOT}/src/CameraRig.cpp"
    "${OCARINA_4_TIME_ROOT}/src/InputBridge.cpp"
    "${OCARINA_4_TIME_ROOT}/src/PlayerContext.cpp"
    "${OCARINA_4_TIME_ROOT}/src/PartyRuntime.cpp"
    "${OCARINA_4_TIME_ROOT}/src/PlayerMovement.cpp"
    "${OCARINA_4_TIME_ROOT}/src/ShipwrightMovementAdapter.cpp"
    "${OCARINA_4_TIME_ROOT}/src/CharacterCustomization.cpp"
    "${OCARINA_4_TIME_ROOT}/src/CharacterCustomizationPersistence.cpp"

    # Shipwright engine adapters
    "${CMAKE_CURRENT_LIST_DIR}/CoopAvatarActor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/PartyRuntimeBridge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/PartyMenu.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/InGameCharacterMenu.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/CharacterAssetScanner.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/CharacterModelRenderer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/OnlineRelayClient.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/CharacterAssetScanner.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/CharacterModelRenderer.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/CoopAvatarActor.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PartyRuntimeBridge.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/InGameCharacterMenu.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/OnlineRelayClient.hpp"
)

message(STATUS "Ocarina 4 Time sources attached to target 'soh'")
