cmake_minimum_required(VERSION 3.25)
project(MaverickHunterXRecomp LANGUAGES NONE)
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)

# Reuse the qualified private corresponding-source package, not an invented core API.
set(MHX_SOURCE "" CACHE PATH "External corresponding-source Source folder")
set(MHX_IMAGE "" CACHE FILEPATH "External matching USA v1.01 ISO")
add_custom_target(repo-purity ALL
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/audit_repo.py"
    --root "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
if(MHX_SOURCE)
    add_custom_target(verify-checkpoint ALL
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/build.py"
        --source "${MHX_SOURCE}" --verify-only VERBATIM)
    add_custom_target(mhx-runtime
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/build.py"
        --source "${MHX_SOURCE}" VERBATIM USES_TERMINAL)
    add_dependencies(verify-checkpoint repo-purity)
    add_dependencies(mhx-runtime verify-checkpoint)
endif()
if(MHX_IMAGE)
    add_custom_target(verify-game-input
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/build.py"
        --image "${MHX_IMAGE}" --verify-only VERBATIM)
    add_dependencies(verify-game-input repo-purity)
endif()
enable_testing()
add_test(NAME repository-purity COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/audit_repo.py" --root "${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME repository-purity-tests COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_repo_purity.py")
add_test(NAME checkpoint-tests COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_checkpoint.py")
