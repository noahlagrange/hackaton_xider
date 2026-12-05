# Tests of the application.
#
# The scripting tests start Python but no window, so they run anywhere,
# including CI machines without a display or a GPU.

add_executable(${APP_NAME}_scripting_test
    ScriptingTest.cpp
)

target_link_libraries(${APP_NAME}_scripting_test PRIVATE
    ${APP_NAME}_scripting
)

# The application's real script: catches a syntax error or a hook that no
# longer matches the bindings.
add_test(NAME scripting.app_script
    COMMAND ${APP_NAME}_scripting_test ${CMAKE_SOURCE_DIR}/scripts app
)

# Fixture scripts for the behaviour of the host bindings.
add_test(NAME scripting.bindings
    COMMAND ${APP_NAME}_scripting_test
        ${CMAKE_CURRENT_SOURCE_DIR}/scripts fixture
)

# The tour of the mais runtime (platforms/desktop/ScriptingTour.cpp with
# scripts/features.py): one check per feature, without a window. It runs the
# application itself, from its runtime directory, where the scripts are
# copied.
add_test(NAME scripting.tour
    COMMAND ${APP_NAME} --scripting-tour
    WORKING_DIRECTORY $<TARGET_FILE_DIR:${APP_NAME}>
)
set_tests_properties(scripting.tour PROPERTIES
    PASS_REGULAR_EXPRESSION "all checks passed"
    TIMEOUT 120
)

# The room model (src/room/RoomModel.*): plain C++, built into the test
# itself so it needs neither guillaume nor a window.
add_executable(${APP_NAME}_room_test
    RoomModelTest.cpp
    ${CMAKE_SOURCE_DIR}/src/room/Blocks.cpp
    ${CMAKE_SOURCE_DIR}/src/room/WallItems.cpp
    ${CMAKE_SOURCE_DIR}/src/room/RoomModel.cpp
)
target_include_directories(${APP_NAME}_room_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)
target_compile_features(${APP_NAME}_room_test PRIVATE cxx_std_20)
add_test(NAME room.model COMMAND ${APP_NAME}_room_test)

# Opens the window, draws 120 frames and exits. Off by default because it
# needs a display and a Vulkan driver: -DAPP_ENABLE_GPU_TESTS=ON.
if(APP_ENABLE_GPU_TESTS)
    add_test(NAME app.smoke
        COMMAND ${APP_NAME}
        WORKING_DIRECTORY $<TARGET_FILE_DIR:${APP_NAME}>
    )
    set_tests_properties(app.smoke PROPERTIES
        ENVIRONMENT "GETTING_STARTED_MAX_FRAMES=120"
        PASS_REGULAR_EXPRESSION "app.py: stopped after 120 frames"
        TIMEOUT 120
    )
endif()
