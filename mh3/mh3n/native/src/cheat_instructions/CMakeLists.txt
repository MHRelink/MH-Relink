option(MH4N_INSTRUCTION_CHEATS "Run instruction-writing cheats through the existing interpreter" ON)

mh4n_module(
    SOURCES instruction_cheats.cpp
    DEPENDS mh4n_cpu_interp
)
target_include_directories(mh4n_cheat_instructions PUBLIC "${MH4N_SRC_DIR}")
if(MH4N_INSTRUCTION_CHEATS)
    target_compile_definitions(mh4n_cheat_instructions PUBLIC MH4N_INSTRUCTION_CHEATS_AVAILABLE=1)
endif()

if(MH4N_TESTS OR MH3G_MODULE_TESTS)
    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(WIN32)
        find_program(MH4N_TOOL_MINGW_CLANG NAMES x86_64-w64-mingw32-clang)
        set(instruction_cheats_cc "${MH4N_TOOL_MINGW_CLANG}")
    else()
        find_program(MH4N_TOOL_CLANG NAMES clang)
        set(instruction_cheats_cc "${MH4N_TOOL_CLANG}")
    endif()
    if(Python3_FOUND AND instruction_cheats_cc)
        set(instruction_cheats_data "${CMAKE_BINARY_DIR}/test-data/instruction-cheats")
        file(GLOB_RECURSE instruction_cheats_tools CONFIGURE_DEPENDS
             "${MH4N_ROOT}/../tools/recomp/*.py" "${MH4N_ROOT}/../tools/recomp/runtime/*.h"
             "${MH4N_ROOT}/../tools/recomp/runtime/*.c" "${MH4N_ROOT}/../tools/recomp/runtime/*.inc")
        add_custom_command(
            OUTPUT "${instruction_cheats_data}/instruction_cheats.so" "${instruction_cheats_data}/instruction_cheats_det.so" "${instruction_cheats_data}/code.bin"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/make_test_data.py"
                    "${instruction_cheats_data}" --cc "${instruction_cheats_cc}"
            DEPENDS make_test_data.py ${instruction_cheats_tools} "${MH4N_ROOT}/../tools/recompile.py"
            COMMENT "Building synthetic instruction-cheat test code (no game data)" VERBATIM)
        add_custom_target(mh4n_instruction_cheats_test_data DEPENDS
                          "${instruction_cheats_data}/instruction_cheats.so" "${instruction_cheats_data}/instruction_cheats_det.so" "${instruction_cheats_data}/code.bin")
        target_compile_definitions(mh4n_cheat_instructions PUBLIC
                                   "MH4N_INSTRUCTION_CHEATS_TEST_DIR=\"${instruction_cheats_data}\"")
    endif()
endif()
