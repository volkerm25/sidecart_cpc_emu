# Writes a copy of frank-cpc's fdc.cpp into the build directory with the
# disc drives' tracks taken from cpcdisk (rp/src/cpc/cpcdisk.cpp). The
# submodule itself stays untouched.
#
# Input:  FDC_SOURCE (the original file), FDC_PATCHED (output path)
#
# Caprice32's t_drive holds every track of a disc (about 168 KB), too much
# for the RP2040. fdc.cpp reaches a track in exactly one way, at the start of
# each command:
#     active_track = &active_drive->track[active_drive->current_track][side];
# The copy asks cpcdisk instead, which keeps the one track in RAM and
# allocates only the drive's fields before the track array. Every
# replacement must find its text, or the build stops.

file(READ "${FDC_SOURCE}" source)

function(fdc_replace from to count)
    string(LENGTH "${source}" before)
    string(REPLACE "${from}" "${to}" patched "${source}")
    string(LENGTH "${patched}" after)
    string(LENGTH "${from}" fromLength)
    string(LENGTH "${to}" toLength)
    math(EXPR expected "${before} + ${count} * (${toLength} - ${fromLength})")
    if(NOT after EQUAL expected)
        message(FATAL_ERROR "patch_fdc: expected ${count} times in fdc.cpp:\n${from}")
    endif()
    set(source "${patched}" PARENT_SCOPE)
endfunction()

fdc_replace(
    "#include \"z80.h\"\n"
    "#include \"z80.h\"\n#include \"cpcdisk.h\"\n"
    1)
fdc_replace(
    "active_track = &active_drive->track[active_drive->current_track][side];"
    "active_track = cpcdisk_track(active_drive, active_drive->current_track, side);"
    6)

file(WRITE "${FDC_PATCHED}" "${source}")
