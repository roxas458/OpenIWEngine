# SPDX-License-Identifier: GPL-3.0-only
# The separately built upstream CLI is deliberately not linked into the native core.
set(OPENIW_OAT_UNLINKER "" CACHE FILEPATH "Path to OpenAssetTools Unlinker executable")
set(OPENIW_OAT_ZONE "" CACHE FILEPATH "Path to a local FastFile to inspect")
if(OPENIW_OAT_UNLINKER AND OPENIW_OAT_ZONE)
    if(NOT EXISTS "${OPENIW_OAT_UNLINKER}" OR NOT EXISTS "${OPENIW_OAT_ZONE}")
        message(FATAL_ERROR "Unlinker and FastFile paths must exist")
    endif()
    get_filename_component(zone_extension "${OPENIW_OAT_ZONE}" EXT)
    string(TOLOWER "${zone_extension}" zone_extension)
    if(NOT zone_extension STREQUAL ".ff")
        message(FATAL_ERROR "OPENIW_OAT_ZONE must refer to a .ff file")
    endif()
    get_filename_component(zone_absolute "${OPENIW_OAT_ZONE}" ABSOLUTE)
    get_filename_component(unlinker_absolute "${OPENIW_OAT_UNLINKER}" ABSOLUTE)
    add_custom_target(openiw-oat-list
        COMMAND "${unlinker_absolute}" --no-color --list "${zone_absolute}"
        VERBATIM USES_TERMINAL)
endif()
