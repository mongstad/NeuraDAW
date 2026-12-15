# SPDX-License-Identifier: GPL-3.0-only
# Compare the GNU download with the copy included in the headless executable.
file(SHA256 "${SOURCE_DIR}/LICENSE" digest)
if(NOT digest STREQUAL "3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986")
    message(FATAL_ERROR "LICENSE differs from the official GPLv3 text")
endif()
file(READ "${SOURCE_DIR}/LICENSE" gpl)
execute_process(COMMAND "${APP}" --license OUTPUT_VARIABLE output RESULT_VARIABLE result)
string(FIND "${output}" "${gpl}" offset)
if(NOT result EQUAL 0 OR offset LESS 0 OR NOT output MATCHES "GPL-3.0-only")
    message(FATAL_ERROR "Expected the GPL-3.0-only notice and full GPLv3 in --license")
endif()
