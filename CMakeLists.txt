cmake_minimum_required(VERSION 3.25)

project(MegamanXMaverickHunter LANGUAGES NONE)

option(
    PSPRECOMP_MANIFEST_ONLY
    "Configure only local input-manifest verification; no runtime target is produced"
    OFF
)

file(
    STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/psprecomp.pin"
    PSPRECOMP_PIN_LINES
    REGEX "^sha = [0-9a-f]+$"
)
list(LENGTH PSPRECOMP_PIN_LINES PSPRECOMP_PIN_LINE_COUNT)
if(NOT PSPRECOMP_PIN_LINE_COUNT EQUAL 1)
    message(FATAL_ERROR
        "psprecomp.pin must contain exactly one 'sha = <40 lowercase hex>' line."
    )
endif()
list(GET PSPRECOMP_PIN_LINES 0 PSPRECOMP_PIN_LINE)
string(REGEX REPLACE "^sha = " "" PSPRECOMP_PIN_SHA "${PSPRECOMP_PIN_LINE}")
string(LENGTH "${PSPRECOMP_PIN_SHA}" PSPRECOMP_PIN_SHA_LENGTH)
if(NOT PSPRECOMP_PIN_SHA_LENGTH EQUAL 40)
    message(FATAL_ERROR "psprecomp.pin SHA must contain exactly 40 hex digits.")
endif()

find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)

set(PSPRECOMP_GAME_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/game.toml")
set(PSPRECOMP_GAME_SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/seeds/entrypoints.toml")
set(PSPRECOMP_VERIFY_INPUT "${CMAKE_CURRENT_SOURCE_DIR}/tools/verify_input_manifest.py")
set(PSPRECOMP_AUDIT_REPO "${CMAKE_CURRENT_SOURCE_DIR}/tools/audit_repo.py")
set(PSPRECOMP_VERIFIED_DIR "${CMAKE_CURRENT_BINARY_DIR}/verified-inputs")
set(PSPRECOMP_VERIFIED_CONTRACT "${CMAKE_CURRENT_BINARY_DIR}/verified-input.json")

add_custom_target(
    repo-purity ALL
    COMMAND
        "${Python3_EXECUTABLE}" "${PSPRECOMP_AUDIT_REPO}"
        --root "${CMAKE_CURRENT_SOURCE_DIR}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Auditing thin-repository allowlist and worktree/index purity"
    VERBATIM
    USES_TERMINAL
)

add_custom_target(
    verify-game-input ALL
    COMMAND
        "${Python3_EXECUTABLE}" "${PSPRECOMP_VERIFY_INPUT}"
        --manifest "${PSPRECOMP_GAME_MANIFEST}"
        --materialize-dir "${PSPRECOMP_VERIFIED_DIR}"
        --contract "${PSPRECOMP_VERIFIED_CONTRACT}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Validating and materializing the ignored PSP input"
    VERBATIM
    USES_TERMINAL
)
add_dependencies(verify-game-input repo-purity)

add_custom_target(
    verify-game-contract ALL
    COMMAND
        "${Python3_EXECUTABLE}" "${PSPRECOMP_VERIFY_INPUT}"
        --check-contract "${PSPRECOMP_VERIFIED_CONTRACT}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Rechecking the content-addressed verified-input contract"
    VERBATIM
    USES_TERMINAL
)
add_dependencies(verify-game-contract verify-game-input)

enable_testing()
add_test(
    NAME repository-purity
    COMMAND
        "${Python3_EXECUTABLE}" "${PSPRECOMP_AUDIT_REPO}"
        --root "${CMAKE_CURRENT_SOURCE_DIR}"
)
add_test(
    NAME game-input-live-gate
    COMMAND
        "${Python3_EXECUTABLE}" "${PSPRECOMP_VERIFY_INPUT}"
        --manifest "${PSPRECOMP_GAME_MANIFEST}"
        --materialize-dir "${PSPRECOMP_VERIFIED_DIR}"
        --contract "${PSPRECOMP_VERIFIED_CONTRACT}"
)
add_test(
    NAME input-manifest-verifier-tests
    COMMAND
        "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_verify_input_manifest.py"
)
add_test(
    NAME repository-purity-tests
    COMMAND
        "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_repo_purity.py"
)
set_tests_properties(
    repository-purity repository-purity-tests
    PROPERTIES LABELS "purity"
)
set_tests_properties(
    game-input-live-gate input-manifest-verifier-tests
    PROPERTIES LABELS "manifest"
)

if(PSPRECOMP_MANIFEST_ONLY)
    message(STATUS "Manifest-only mode: no game runtime target will be produced")
    return()
endif()

find_package(psprecomp CONFIG QUIET)
if(NOT psprecomp_FOUND)
    message(FATAL_ERROR
        "The pinned PSPrecomp core does not expose its CMake package yet. "
        "When the core provides psprecompConfig.cmake, set CMAKE_PREFIX_PATH "
        "to its install prefix. For input verification now, configure with "
        "-DPSPRECOMP_MANIFEST_ONLY=ON. Required core commit: "
        "${PSPRECOMP_PIN_SHA}."
    )
endif()

if(NOT DEFINED PSPRECOMP_CORE_COMMIT)
    message(FATAL_ERROR
        "The PSPrecomp package does not publish PSPRECOMP_CORE_COMMIT, so its "
        "identity cannot be checked against psprecomp.pin. Install a package "
        "that implements the pin-verification contract."
    )
endif()
string(TOLOWER "${PSPRECOMP_CORE_COMMIT}" PSPRECOMP_PACKAGE_SHA)
if(NOT PSPRECOMP_PACKAGE_SHA STREQUAL PSPRECOMP_PIN_SHA)
    message(FATAL_ERROR
        "PSPrecomp package commit ${PSPRECOMP_PACKAGE_SHA} does not match "
        "psprecomp.pin (${PSPRECOMP_PIN_SHA}). Install the pinned core or "
        "perform a deliberate, annotated pin bump."
    )
endif()

if(NOT TARGET psp-runtime)
    message(FATAL_ERROR
        "The PSPrecomp package was found, but it does not export the required "
        "psp-runtime target. Install a core package matching psprecomp.pin."
    )
endif()

if(NOT COMMAND psprecomp_add_game)
    message(FATAL_ERROR
        "The PSPrecomp package was found, but it does not export the required "
        "psprecomp_add_game integration command. Install a core package "
        "matching psprecomp.pin."
    )
endif()

psprecomp_add_game(
    TARGET megaman-x-maverick-hunter
    MANIFEST "${PSPRECOMP_GAME_MANIFEST}"
    SEEDS "${PSPRECOMP_GAME_SEEDS}"
    VERIFIED_INPUT_CONTRACT "${PSPRECOMP_VERIFIED_CONTRACT}"
)

if(NOT TARGET megaman-x-maverick-hunter)
    message(FATAL_ERROR
        "psprecomp_add_game returned without creating the requested "
        "megaman-x-maverick-hunter target."
    )
endif()

add_dependencies(megaman-x-maverick-hunter verify-game-contract)
