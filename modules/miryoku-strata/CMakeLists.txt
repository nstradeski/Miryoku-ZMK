# Miryoku Strata: a variant of the Strata status screen, see README.md.
# It provides zmk_display_status_screen(), as do the stock nice!view widget,
# the Corne-ish Zen board and the Toucan2's nice_view_gem shield, so those must
# be left out: the stock widget by Kconfig, the other two by the patches in
# this repo's patches/ (see README.md).
if(CONFIG_MIRYOKU_STRATA)
  if(CONFIG_NICE_VIEW_WIDGET_STATUS AND CONFIG_MIRYOKU_STRATA_PANEL_NICE_VIEW)
    message(FATAL_ERROR "CONFIG_MIRYOKU_STRATA replaces the stock nice!view status screen; "
      "set CONFIG_NICE_VIEW_WIDGET_STATUS=n")
  endif()

  set(MIRYOKU_STRATA_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/assets.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/draw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/screen.c
  )
  if(CONFIG_MIRYOKU_STRATA_HELPER)
    list(APPEND MIRYOKU_STRATA_SOURCES
      ${CMAKE_CURRENT_SOURCE_DIR}/src/behavior_helper.c
      ${CMAKE_CURRENT_SOURCE_DIR}/src/helper.c
      ${CMAKE_CURRENT_SOURCE_DIR}/src/helper_data.c
    )
  endif()
  target_sources(app PRIVATE ${MIRYOKU_STRATA_SOURCES})
  target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  if(CONFIG_MIRYOKU_STRATA_PANEL_ZEN)
    set_source_files_properties(${MIRYOKU_STRATA_SOURCES} TARGET_DIRECTORY app
      PROPERTIES COMPILE_DEFINITIONS "SV_WIDTH=80;SV_HEIGHT=128")
  elseif(CONFIG_MIRYOKU_STRATA_PANEL_144X168)
    set_source_files_properties(${MIRYOKU_STRATA_SOURCES} TARGET_DIRECTORY app
      PROPERTIES COMPILE_DEFINITIONS "SV_WIDTH=144;SV_HEIGHT=168")
  endif()
endif()
