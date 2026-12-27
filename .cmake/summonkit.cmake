function(ffnx_deploy_summonkit_game game_path driver_name)
  if(NOT IS_DIRECTORY "${game_path}")
    return()
  endif()

  if(NOT EXISTS "${game_path}/FFNx.toml")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/misc/FFNx.toml" DESTINATION "${game_path}")
  endif()
  add_custom_command(
    TARGET ${RELEASE_NAME}
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "Copying ${RELEASE_NAME} ${_DLL_VERSION} release to ${game_path}..."
    COMMAND ${CMAKE_COMMAND} -E rename "${game_path}/FFNx.toml" "${game_path}/FFNx.toml.bak"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_BINARY_DIR}/bin" "${game_path}"
    COMMAND ${CMAKE_COMMAND} -E rm -f "${game_path}/${driver_name}"
    COMMAND ${CMAKE_COMMAND} -E rename "${game_path}/FFNx.dll" "${game_path}/${driver_name}"
    COMMAND ${CMAKE_COMMAND} -E rm "${game_path}/FFNx.toml"
    COMMAND ${CMAKE_COMMAND} -E rename "${game_path}/FFNx.toml.bak" "${game_path}/FFNx.toml"
    VERBATIM)
endfunction()

ffnx_deploy_summonkit_game("$ENV{FFNX_SUMMONKIT_FF7_GAME_PATH}" "AF3DN.P")
ffnx_deploy_summonkit_game("$ENV{FFNX_SUMMONKIT_FF8_GAME_PATH}" "eax.dll")
